#include "ipc/channel/channel_state.h"

#include <algorithm>
#include <limits>
#include <new>
#include <utility>

namespace motedeck::ipc {
namespace {

std::atomic<ConnectionGeneration> lastGeneration{};
constexpr auto maxId = std::numeric_limits<std::uint64_t>::max();

ConnectionGeneration allocateGeneration() noexcept
{
    auto latest = lastGeneration.load();
    while (latest < maxId && !lastGeneration.compare_exchange_weak(latest, latest + 1)) {}
    return latest < maxId ? latest + 1 : 0;
}

ChannelLimits bounded(ChannelLimits limits) noexcept
{
    limits.messageCount = std::min<std::size_t>(limits.messageCount, 64);
    limits.messageBytes = std::min<std::size_t>(limits.messageBytes, 65536);
    limits.requestCount = std::min<std::size_t>(limits.requestCount, 16);
    limits.budget = std::clamp(limits.budget, std::chrono::milliseconds(1), std::chrono::milliseconds(5000));
    return limits;
}

} // namespace

void SessionWake::consumer() noexcept
{
    if (dispatch_ && !scheduled_.exchange(true, std::memory_order_acq_rel)) {
        dispatch_->scheduleDispatch();
    }
}

bool SessionWake::enterExternal() noexcept
{
    const std::lock_guard lock(externalMutex_);
    if (retired_) { return false; }
    ++externalUsers_;
    return true;
}

void SessionWake::leaveExternal() noexcept
{
    const std::lock_guard lock(externalMutex_);
    if (--externalUsers_ == 0) { externalChanged_.notify_all(); }
}

void SessionWake::retireExternal() noexcept
{
    const std::lock_guard lock(externalMutex_);
    retired_ = true;
}

void SessionWake::waitExternal()
{
    std::unique_lock lock(externalMutex_);
    externalChanged_.wait(lock, [this] { return externalUsers_ == 0; });
}

bool ControlLease::permitsInput() const noexcept
{
    return !wake_.expired() && status_.load(std::memory_order_acquire) == enabled;
}

bool ControlLease::invalidate(InputInvalidation reason) const noexcept
{
    const auto code = static_cast<std::uint8_t>(reason);
    if (code == pending || code > static_cast<std::uint8_t>(InputInvalidation::Closed)) { return false; }
    auto wake = wake_.lock();
    if (!wake || !wake->enterExternal()) { return false; }
    bool first;
    {
        const std::lock_guard lock(gate_);
        const auto old = status_.load(std::memory_order_relaxed);
        first = old == pending || old == enabled;
        if (first) { status_.store(code, std::memory_order_release); }
    }
    if (first) {
        wake->worker();
        wake->consumer();
    }
    wake->leaveExternal();
    return first;
}

bool ControlLease::enable() noexcept
{
    const std::lock_guard lock(gate_);
    auto old = pending;
    return status_.compare_exchange_strong(old, enabled, std::memory_order_acq_rel);
}

void ControlLease::seal(InputInvalidation reason) noexcept
{
    const std::lock_guard lock(gate_);
    const auto old = status_.load(std::memory_order_relaxed);
    if (old == pending || old == enabled) {
        status_.store(static_cast<std::uint8_t>(reason), std::memory_order_release);
    }
}

bool ControlLease::submitSnapshot(LocalTransport& transport, OperationTicket ticket, const std::uint8_t* bytes,
                                  std::size_t size, IoCompletion& completion) noexcept
{
    const std::lock_guard lock(gate_);
    if (status_.load(std::memory_order_relaxed) != enabled) { return false; }
    completion = transport.write(ticket, bytes, size);
    return true;
}

std::optional<InputInvalidation> ControlLease::blocked() const noexcept
{
    const auto status = status_.load(std::memory_order_acquire);
    if (status == pending || status == enabled) { return {}; }
    return static_cast<InputInvalidation>(status);
}

struct DeliveryQuota::Ticket {
    Ticket(std::shared_ptr<DeliveryQuota> owner, std::size_t bytes) noexcept
        : owner(std::move(owner)), bytes(bytes) {}
    ~Ticket() { owner->release(bytes); }

    std::shared_ptr<DeliveryQuota> owner;
    std::size_t bytes;
};

EnqueueResult DeliveryQuota::tryEnqueue(std::size_t bytes, std::shared_ptr<void>& ticket)
{
    const std::lock_guard lock(mutex_);
    if (closed_) { return EnqueueResult::Closed; }
    if (count_ >= limits_.messageCount || bytes > limits_.messageBytes - bytes_) {
        return EnqueueResult::Full;
    }
    ticket = std::make_shared<Ticket>(shared_from_this(), bytes);
    ++count_;
    bytes_ += bytes;
    return EnqueueResult::Accepted;
}

bool DeliveryQuota::empty() const noexcept
{
    const std::lock_guard lock(mutex_);
    return count_ == 0;
}

void DeliveryQuota::close() noexcept
{
    const std::lock_guard lock(mutex_);
    closed_ = true;
}

void DeliveryQuota::release(std::size_t bytes) noexcept
{
    const std::lock_guard lock(mutex_);
    --count_;
    bytes_ -= bytes;
}

ChannelSession::State::State(EndpointSpec endpoint, std::unique_ptr<LocalTransport> transport,
                             std::shared_ptr<const IpcClock> clock, std::shared_ptr<IpcIdSource> ids,
                             std::shared_ptr<DispatchWake> dispatch, ChannelEvents& events,
                             ChannelLimits limits)
    : endpoint_(std::move(endpoint)), transport_(std::move(transport)), clock_(std::move(clock)),
      ids_(std::move(ids)), wake_(std::make_shared<SessionWake>(transport_ ? transport_->signal() : nullptr,
                                                             std::move(dispatch))),
      events_(events), limits_(bounded(limits)), incomingQuota_(std::make_shared<DeliveryQuota>(limits_))
{}

ChannelSession::State::~State()
{
    Life life;
    {
        const std::lock_guard lock(mutex_);
        life = life_;
    }
    if (life == Life::Idle) { return; }
    if (close() == SubmitResult::Queued || life != Life::Closed || worker_.joinable()) {
        std::terminate();
    }
    const std::lock_guard lock(mutex_);
    if (!closedDelivered_ || dispatching_ || !incomingQuota_->empty() || !wake_->quiescent()) {
        std::terminate();
    }
}

bool ChannelSession::State::isControl() const noexcept { return endpoint_.channel == Channel::ReceiverControl; }
bool ChannelSession::State::isHealth() const noexcept { return endpoint_.channel == Channel::ReceiverHealth; }
bool ChannelSession::State::creator() const noexcept { return endpoint_.side == EndpointSide::Creator; }
EndpointSide ChannelSession::State::peerSide() const noexcept
{
    return creator() ? EndpointSide::Connector : EndpointSide::Creator;
}

bool ChannelSession::State::validEndpointSpec() const noexcept
{
    if (!transport_ || !clock_ || !ids_ || !wake_->valid() || !validEndpoint(endpoint_.channel, endpoint_.role, endpoint_.side)
        || (endpoint_.expectedPeer && !endpoint_.expectedPeer->valid())) { return false; }
    if ((isControl() || isHealth() || endpoint_.channel == Channel::ServiceHealth) && !endpoint_.bindings) {
        return false;
    }
    return !isControl() || endpoint_.expectedPeer.has_value();
}

SubmitResult ChannelSession::State::open()
{
    const std::lock_guard lock(mutex_);
    if (life_ != Life::Idle) { return life_ == Life::Closed || life_ == Life::Closing ? SubmitResult::Closing : SubmitResult::Busy; }
    if (!validEndpointSpec()) { return SubmitResult::Invalid; }
    generation_ = allocateGeneration();
    if (!generation_) { return SubmitResult::Invalid; }
    life_ = Life::Opening;
    try {
        std::shared_ptr<QueryConnection> query;
        if (endpoint_.channel == Channel::Management || endpoint_.channel == Channel::Settings) {
            query.reset(new QueryConnection(endpoint_.channel, generation_));
        }
        worker_ = std::thread(&State::run, this);
        queryConnection_ = std::move(query);
    } catch (...) {
        life_ = Life::Idle;
        return SubmitResult::Busy;
    }
    return SubmitResult::Queued;
}

std::shared_ptr<const QueryConnection> ChannelSession::State::queryConnection() const noexcept
{
    const std::lock_guard lock(mutex_);
    return queryConnection_;
}

SubmitResult ChannelSession::State::admissionLocked() const noexcept
{
    if (life_ == Life::Ready) {
        const auto blocked = lease_ ? lease_->blocked() : std::nullopt;
        return blocked && *blocked != InputInvalidation::Stopped ? SubmitResult::Closing : SubmitResult::Queued;
    }
    return life_ == Life::Closing || life_ == Life::Closed ? SubmitResult::Closing : SubmitResult::NotReady;
}

bool ChannelSession::State::queueLocked(Outgoing entry)
{
    const auto* rule = messageRule(messageType(entry.message));
    if (!rule || !permitsMessage(*rule, endpoint_.channel, endpoint_.side)) { return false; }
    entry.bytes = rule->headerSize() + rule->maximumPayload;
    if (entry.priority) {
        outgoing_.push_front(std::move(entry));
    } else {
        if (sendCount_ >= limits_.messageCount || entry.bytes > limits_.messageBytes - sendBytes_) {
            return false;
        }
        const auto bytes = entry.bytes;
        outgoing_.push_back(std::move(entry));
        ++sendCount_;
        sendBytes_ += bytes;
    }
    wake_->worker();
    return true;
}

void ChannelSession::State::releaseOutgoingLocked(const Outgoing& entry) noexcept
{
    if (!entry.priority) {
        --sendCount_;
        sendBytes_ -= entry.bytes;
    } else if (entry.purpose == Purpose::StopReply) {
        stopReplySlot_ = false;
    }
}

RequestSubmission ChannelSession::State::queueRequestLocked(Message message, Purpose purpose,
    std::shared_ptr<const BindingView> binding, bool internal)
{
    const auto* rule = messageRule(messageType(message));
    const auto stop = purpose == Purpose::Stop;
    if (!rule || rule->kind != MessageKind::Request
        || !permitsMessage(*rule, endpoint_.channel, endpoint_.side)) { return {SubmitResult::Invalid}; }
    if ((stop ? stopSlot_ : requestSlots_ >= limits_.requestCount) || localSerial_ == maxId) {
        return {SubmitResult::Busy};
    }
    const auto registration = purpose == Purpose::Registration || purpose == Purpose::Revocation;
    const auto bytes = rule->headerSize() + rule->maximumPayload;
    if (!stop && (sendCount_ >= limits_.messageCount || bytes > limits_.messageBytes - sendBytes_)) {
        return {SubmitResult::Busy};
    }
    const RequestHandle handle{generation_, ++localSerial_, false, internal};
    try {
        if (!requests_.emplace(handle.serial, Request{handle, rule->reply, purpose, 0, Deadline::max(), binding}).second) {
            return {SubmitResult::Busy};
        }
        if (!queueLocked({std::move(message), purpose, handle.serial, 0, binding, 0, stop})) {
            requests_.erase(handle.serial);
            return {SubmitResult::Busy};
        }
    } catch (const std::bad_alloc&) {
        requests_.erase(handle.serial);
        return {SubmitResult::Busy};
    }
    if (registration) {
        const auto result = endpoint_.bindings->beginRegistration(*binding, generation_, handle.serial,
                                                                  purpose == Purpose::Revocation, wake_);
        if (result != ReceiverBindings::RegistrationAdmission::Committed) {
            discardRequestWriteLocked(handle.serial);
            requests_.erase(handle.serial);
            return {result == ReceiverBindings::RegistrationAdmission::Busy ? SubmitResult::Busy
                                                                             : SubmitResult::Invalid};
        }
    }
    if (stop) {
        stopSlot_ = true;
        stopCompletion_ = handle;
    } else {
        ++requestSlots_;
    }
    return {SubmitResult::Queued, handle};
}

RequestSubmission ChannelSession::State::request(Message message)
{
    const std::lock_guard lock(mutex_);
    if (auto result = admissionLocked(); result != SubmitResult::Queued) { return {result}; }
    if (!std::holds_alternative<GetStatus>(message) && !std::holds_alternative<QueryService>(message)) {
        return {SubmitResult::Invalid};
    }
    return queueRequestLocked(std::move(message), Purpose::Normal);
}

SubmitResult ChannelSession::State::reply(RequestHandle handle, Message message)
{
    const std::lock_guard lock(mutex_);
    if (auto result = admissionLocked(); result != SubmitResult::Queued) { return result; }
    if (handle.connection != generation_ || !handle.incoming || handle.internal) { return SubmitResult::Invalid; }
    const auto item = incoming_.find(handle.serial);
    if (item == incoming_.end() || item->second.queued || clock_->monotonic() >= item->second.deadline
        || item->second.reply != messageType(message)) { return SubmitResult::Invalid; }
    if (!queueLocked({std::move(message), Purpose::Normal, 0, item->second.wireId, {}, 0, false, handle.serial, item->second.deadline})) {
        return SubmitResult::Busy;
    }
    item->second.queued = true;
    return SubmitResult::Queued;
}

SubmitResult ChannelSession::State::publish(Message message)
{
    const std::lock_guard lock(mutex_);
    if (auto result = admissionLocked(); result != SubmitResult::Queued) { return result; }
    const auto* rule = messageRule(messageType(message));
    if (!rule || rule->kind != MessageKind::Event || !permitsMessage(*rule, endpoint_.channel, endpoint_.side)) {
        return SubmitResult::Invalid;
    }
    const auto purpose = Purpose::Normal;
    std::shared_ptr<const BindingView> permit;
    if (const auto* snapshot = std::get_if<UsageSnapshot>(&message)) {
        if (!lease_ || !lease_->permitsInput() || snapshot->receiverSessionId != sessionId_) {
            return SubmitResult::Invalid;
        }
        if (!codec::validSnapshot(*snapshot)) {
            blockLocked(InputInvalidation::Malformed);
            return SubmitResult::Invalid;
        }
        if (!checkSnapshotLocked(*snapshot, lastSentCapture_)) { return SubmitResult::Invalid; }
        if (!queueLocked({std::move(message), purpose, 0, 0, {}, 0, false})) {
            blockLocked(InputInvalidation::QueueFull);
            return SubmitResult::Busy;
        }
        return SubmitResult::Queued;
    }
    const auto* service = std::get_if<ServiceProgress>(&message);
    const auto& progress = service ? service->progress : std::get<ReceiverProgress>(message).progress;
    if (!codec::validProgress(progress, !service) || !checkProgressLocked(progress, true, permit)) {
        return SubmitResult::Invalid;
    }
    const auto submitted = progress;
    if (!queueLocked({std::move(message), purpose, 0, 0, std::move(permit), 0, false})) {
        return SubmitResult::Busy;
    }
    lastSentProgress_ = submitted;
    return SubmitResult::Queued;
}

RequestSubmission ChannelSession::State::registerReceiver()
{
    const std::lock_guard lock(mutex_);
    if (auto result = admissionLocked(); result != SubmitResult::Queued) { return {result}; }
    if (endpoint_.role != ProcessRole::Service || endpoint_.channel != Channel::ServiceHealth) {
        return {SubmitResult::Invalid};
    }
    if (endpoint_.bindings->hasRegistrationWork()) { return {SubmitResult::Busy}; }
    auto view = endpoint_.bindings->reserved();
    if (!view || !view->valid() || view->service() != transport_->localInstance()
        || endpoint_.bindings->registered()) { return {SubmitResult::Invalid}; }
    const RegisterReceiver value{view->session(), view->receiver()};
    return queueRequestLocked(value, Purpose::Registration, std::move(view));
}

RequestSubmission ChannelSession::State::unregisterReceiver()
{
    const std::lock_guard lock(mutex_);
    if (auto result = admissionLocked(); result != SubmitResult::Queued) { return {result}; }
    if (endpoint_.role != ProcessRole::Service || endpoint_.channel != Channel::ServiceHealth) {
        return {SubmitResult::Invalid};
    }
    if (endpoint_.bindings->hasRegistrationWork()) { return {SubmitResult::Busy}; }
    auto view = endpoint_.bindings->pendingRevocation();
    if (!view || view->registrationConnection() != generation_ || !endpoint_.bindings->mayUnregister(*view)) {
        return {SubmitResult::Invalid};
    }
    const UnregisterReceiver value{view->session()};
    return queueRequestLocked(value, Purpose::Revocation, std::move(view));
}

RequestSubmission ChannelSession::State::bindStream()
{
    const std::lock_guard lock(mutex_);
    if (auto result = admissionLocked(); result != SubmitResult::Queued) { return {result}; }
    if (!creator() || !isControl() || control_ != Control::Unbound || !lease_ || lease_->blocked()) {
        return {SubmitResult::Invalid};
    }
    auto view = endpoint_.bindings->registered();
    if (!view || !view->valid() || view->session() != sessionId_ || view->controlConnection() != generation_
        || view->service() != transport_->localInstance() || view->receiver() != peer_->instance()) {
        return {SubmitResult::Invalid};
    }
    const BindStream value{view->entity(), view->session()};
    auto submission = queueRequestLocked(value, Purpose::Bind, std::move(view));
    if (submission.result == SubmitResult::Queued) { control_ = Control::Binding; }
    return submission;
}

std::optional<RequestOutcome> ChannelSession::State::finishLocked(std::uint64_t serial, RequestOutcome outcome,
                                                                 std::optional<Message> reply)
{
    const auto item = requests_.find(serial);
    if (item == requests_.end()) { return std::nullopt; }
    const auto purpose = item->second.purpose;
    if (purpose == Purpose::Registration || purpose == Purpose::Revocation) {
        std::optional<bool> accepted;
        if (reply) {
            accepted = purpose == Purpose::Registration ? std::get<Registered>(*reply).accepted
                                                       : std::get<Unregistered>(*reply).accepted;
        }
        outcome = endpoint_.bindings->completeRegistration(generation_, serial, outcome, accepted);
        if (outcome != RequestOutcome::Replied) { reply.reset(); }
    }
    finished_[(finishedHead_ + finishedCount_) % finished_.size()] =
        {item->second.handle, outcome, std::move(reply), purpose};
    ++finishedCount_;
    requests_.erase(item);
    return outcome;
}

void ChannelSession::State::cancelUnsentLocked(Purpose purpose)
{
    for (auto item = outgoing_.begin(); item != outgoing_.end();) {
        if (item->purpose != purpose) { ++item; continue; }
        finishLocked(item->localSerial, RequestOutcome::NotSent);
        if (item->incomingSerial) { incoming_.erase(item->incomingSerial); }
        releaseOutgoingLocked(*item);
        item = outgoing_.erase(item);
    }
}

void ChannelSession::State::removeQueuedSnapshotsLocked() noexcept
{
    for (auto item = outgoing_.begin(); item != outgoing_.end();) {
        if (std::holds_alternative<UsageSnapshot>(item->message)) {
            releaseOutgoingLocked(*item);
            item = outgoing_.erase(item);
        } else {
            ++item;
        }
    }
}

void ChannelSession::State::blockLocked(InputInvalidation reason) noexcept
{
    if (lease_) { lease_->seal(reason); }
    wake_->worker();
}

RequestSubmission ChannelSession::State::stopLocked(bool internal)
{
    if (stopSlot_) { return {SubmitResult::Busy}; }
    if (stoppedConfirmed_) { return {SubmitResult::AlreadyConfirmed}; }
    control_ = Control::Stopping;
    blockLocked(InputInvalidation::Stopped);
    try {
        endpoint_.bindings->controlBlocked(generation_);
    } catch (const std::bad_alloc&) {
        rejectLocked(DiagnosticReason::Capacity);
        return {SubmitResult::Closing};
    }
    cancelUnsentLocked(Purpose::Bind);
    for (auto item = requests_.begin(); item != requests_.end();) {
        const auto current = item++;
        if (current->second.purpose == Purpose::Bind) {
            finishLocked(current->first, RequestOutcome::Unknown);
        }
    }
    const auto submission = queueRequestLocked(StopStream{sessionId_}, Purpose::Stop, {}, internal);
    if (submission.result == SubmitResult::Queued) { return submission; }
    rejectLocked(submission.result == SubmitResult::Busy ? DiagnosticReason::Capacity : DiagnosticReason::Protocol);
    return {SubmitResult::Closing};
}

RequestSubmission ChannelSession::State::requestStop()
{
    const std::lock_guard lock(mutex_);
    if (creator() && isControl()
        && (life_ == Life::Opening || life_ == Life::Verifying || life_ == Life::Handshaking)) {
        closingLocked(InputInvalidation::Closed);
        return {SubmitResult::OpeningCancelled};
    }
    if (auto result = admissionLocked(); result != SubmitResult::Queued) { return {result}; }
    if (!creator() || !isControl()) { return {SubmitResult::Invalid}; }
    return stopLocked(false);
}

SubmitResult ChannelSession::State::reportCleanup(const InputLease& lease, bool clean)
{
    const std::lock_guard lock(mutex_);
    if (auto result = admissionLocked(); result != SubmitResult::Queued) { return result; }
    if (!isControl() || creator() || lease_.get() != &lease || !stopReceived_) { return SubmitResult::Invalid; }
    const auto now = clock_->monotonic();
    freezeFirstStopLocked(now);
    if (!cleanup_.value_or(false)) { cleanup_ = clean; }
    freezeFirstStopLocked(now);
    if (clean) { endpoint_.bindings->confirmLocalCleanup(sessionId_); }
    wake_->worker();
    return SubmitResult::Queued;
}

SubmitResult ChannelSession::State::close() noexcept
{
    const std::lock_guard lock(mutex_);
    if (life_ == Life::Closing || life_ == Life::Closed) { return SubmitResult::Closing; }
    if (life_ == Life::Idle) {
        wake_->retireExternal();
        life_ = Life::Closed;
        workerDone_ = true;
        closedPending_ = true;
        incomingQuota_->close();
        wake_->consumer();
        return SubmitResult::Queued;
    }
    const auto blocked = lease_ ? lease_->blocked() : std::nullopt;
    if (blocked && *blocked != InputInvalidation::Stopped) {
        closingLocked(*blocked, inputFailure(*blocked));
    } else {
        closingLocked(InputInvalidation::Closed);
    }
    return SubmitResult::Queued;
}

void ChannelSession::State::rejectLocked(DiagnosticReason reason, std::uint32_t systemError) noexcept
{
    if (life_ == Life::Closing || life_ == Life::Closed) { return; }
    if (everReady_) { diagnosticLocked(DiagnosticEvent::Reject, reason, systemError); }
    closingLocked(reason == DiagnosticReason::Clock ? InputInvalidation::Clock
        : reason == DiagnosticReason::Protocol ? InputInvalidation::Malformed : InputInvalidation::Disconnected,
        reason, systemError);
}

DiagnosticReason ChannelSession::State::inputFailure(InputInvalidation reason) noexcept
{
    switch (reason) {
    case InputInvalidation::Clock: return DiagnosticReason::Clock;
    case InputInvalidation::Malformed:
    case InputInvalidation::Decode: return DiagnosticReason::Protocol;
    case InputInvalidation::QueueFull: return DiagnosticReason::Capacity;
    case InputInvalidation::Disconnected: return DiagnosticReason::Transport;
    default: return DiagnosticReason::Closed;
    }
}

void ChannelSession::State::closingLocked(InputInvalidation reason, DiagnosticReason cause,
                                           std::uint32_t systemError) noexcept
{
    closeCause_ = !everReady_ && cause == DiagnosticReason::None ? DiagnosticReason::Closed : cause;
    closeSystemError_ = systemError;
    if (queryConnection_) {
        queryConnection_->state_.store(QueryConnectionState::Retired, std::memory_order_release);
    }
    life_ = Life::Closing;
    wake_->retireExternal();
    blockLocked(reason);
    if (endpoint_.bindings) {
        if (isControl()) { endpoint_.bindings->controlBlocked(generation_); }
        if (isHealth()) { endpoint_.bindings->healthClosed(generation_); }
        if (endpoint_.channel == Channel::ServiceHealth) { endpoint_.bindings->serviceHealthClosed(generation_); }
    }
}

bool ChannelSession::State::diagnosticLocked(DiagnosticEvent event, DiagnosticReason reason,
    std::uint32_t systemError, std::optional<ValidatedRequest> correlation)
{
    if (diagnosticCount_ == diagnosticCapacity) { return false; }
    auto& slot = diagnostics_[(diagnosticHead_ + diagnosticCount_) % diagnosticCapacity];
    slot = {{event, event == DiagnosticEvent::Reject ? DiagnosticResult::Rejected : DiagnosticResult::Succeeded,
             reason, systemError, correlation, 0, 0}, std::exchange(unavailableTail_, 0)};
    ++diagnosticCount_;
    return true;
}

void ChannelSession::State::finishDiagnosticsLocked(std::uint32_t cleanupError) noexcept
{
    if (cleanupError && closeCause_ == DiagnosticReason::None) {
        closeCause_ = DiagnosticReason::Transport;
        closeSystemError_ = cleanupError;
    }
    if (!everReady_) {
        connectDiagnostic_ = Diagnostic{DiagnosticEvent::Connect, DiagnosticResult::Failed,
                                        closeCause_, closeSystemError_, {}, 0, 0};
        return;
    }
    const auto result = closeCause_ == DiagnosticReason::None ? DiagnosticResult::Succeeded : DiagnosticResult::Failed;
    disconnectDiagnostic_ = Diagnostic{DiagnosticEvent::Disconnect, result, closeCause_, closeSystemError_, {},
                                       writtenFrames_, acceptedFrames_};
}

Diagnostic ChannelSession::State::takeDiagnosticLocked() noexcept
{
    if (connectDiagnostic_) { return std::exchange(connectDiagnostic_, std::nullopt).value(); }
    const Diagnostic unavailable{DiagnosticEvent::CorrelationUnavailable, DiagnosticResult::Failed,
                                 DiagnosticReason::TraceUnavailable, 0, {}, 0, 0};
    if (!diagnosticCount_) {
        if (!unavailableTail_) { return std::exchange(disconnectDiagnostic_, std::nullopt).value(); }
        --unavailableTail_;
        return unavailable;
    }
    auto& slot = diagnostics_[diagnosticHead_];
    if (slot.preceding) {
        --slot.preceding;
        return unavailable;
    }
    const auto result = std::exchange(slot, {}).event;
    diagnosticHead_ = (diagnosticHead_ + 1) % diagnosticCapacity;
    --diagnosticCount_;
    return result;
}

bool ChannelSession::State::diagnoseRequestLocked(DiagnosticEvent event, std::uint64_t id,
                                                 const TraceId& trace, bool local)
{
    if (trace == TraceId{}) {
        if (event == DiagnosticEvent::Request) {
            ++unavailableTail_;
        }
        return false;
    }
    const auto endpoints = *channelEndpoints(endpoint_.channel);
    const auto initiator = local ? endpoint_.role : (creator() ? endpoints.connector : endpoints.creator);
    return diagnosticLocked(event, DiagnosticReason::None, 0, ValidatedRequest{endpoint_.channel, initiator, id, trace});
}

bool ChannelSession::State::hasCallbacksLocked() const noexcept
{
    return readyPending_ || (lease_ && lease_->blocked() && !invalidationDelivered_)
        || finishedCount_ != 0 || !messages_.empty() || connectDiagnostic_ || disconnectDiagnostic_
        || diagnosticCount_ || unavailableTail_ || closedPending_;
}

void ChannelSession::State::consumeFinished(const Finished& item) noexcept
{
    events_.onRequestFinished(item.handle, item.outcome, item.reply);
    const std::lock_guard lock(mutex_);
    if (isControl() && creator() && stopSlot_ && stopCompletion_.serial == item.handle.serial) {
        stopSlot_ = false;
    } else {
        --requestSlots_;
    }
    if (item.purpose == Purpose::Registration || item.purpose == Purpose::Revocation) {
        endpoint_.bindings->releaseRegistrationCompletion(item.handle.connection, item.handle.serial);
    }
}

void ChannelSession::State::dispatchPending() noexcept
{
    std::unique_lock lock(mutex_);
    if (dispatching_) { return; }
    dispatching_ = true;
    for (std::size_t dispatched = 0; dispatched < 64 && hasCallbacksLocked(); ++dispatched) {
        const auto invalidation = lease_ ? lease_->blocked() : std::nullopt;
        if (invalidation && !invalidationDelivered_) {
            invalidationDelivered_ = true;
            const auto lease = lease_;
            lock.unlock();
            events_.onInputInvalidated(generation_, lease, *invalidation);
        } else if (readyPending_) {
            readyPending_ = false;
            const auto lease = lease_;
            lock.unlock();
            events_.onReady(generation_, lease);
        } else if (connectDiagnostic_ || ((diagnosticCount_ || unavailableTail_)
                   && (preferDiagnostic_ || (finishedCount_ == 0 && messages_.empty())))) {
            const auto item = takeDiagnosticLocked();
            preferDiagnostic_ = false;
            lock.unlock();
            events_.onDiagnostic(generation_, item);
        } else if (finishedCount_ != 0) {
            preferDiagnostic_ = true;
            const auto item = std::exchange(finished_[finishedHead_], {});
            finishedHead_ = (finishedHead_ + 1) % finished_.size();
            --finishedCount_;
            lock.unlock();
            consumeFinished(item);
        } else if (!messages_.empty()) {
            preferDiagnostic_ = true;
            auto item = std::move(messages_.front());
            messages_.pop_front();
            const auto verified = life_ == Life::Ready && revalidatePeer();
            auto current = verified;
            auto requestId = std::uint64_t{};
            if (current && item.request) {
                const auto entry = incoming_.find(item.request->serial);
                current = entry != incoming_.end() && clock_->monotonic() < entry->second.deadline;
                if (current) { requestId = entry->second.wireId; }
            }
            if (life_ == Life::Ready && !verified) { rejectLocked(DiagnosticReason::Identity); }
            lock.unlock();
            bool fresh = true;
            if (current && item.inputLease && item.inputLease->permitsInput()) {
                const auto now = clock_->sample();
                const auto& value = std::get<UsageSnapshot>(item.value);
                fresh = now && checkInputTime(value.capturedAt, std::nullopt, now->now, now->oneSecond)
                    == InputTime::Valid;
                if (!fresh) { item.inputLease->invalidate(InputInvalidation::Clock); }
            }
            if (current && fresh && (!item.inputLease || item.inputLease->permitsInput())
                && (!item.progressPermit || (item.progressPermit->valid() && item.progressPermit->instancesAlive()))) {
                bool delivered;
                {
                    const std::lock_guard admitted(mutex_);
                    const auto identity = life_ == Life::Ready && revalidatePeer();
                    if (life_ == Life::Ready && !identity) { rejectLocked(DiagnosticReason::Identity); }
                    delivered = identity && (!item.inputLease || item.inputLease->permitsInput())
                        && (!item.progressPermit || item.progressPermit->instancesAlive());
                    if (item.request) {
                        const auto request = incoming_.find(item.request->serial);
                        delivered = delivered && request != incoming_.end()
                            && clock_->monotonic() < request->second.deadline;
                        if (delivered) {
                            request->second.logged = diagnoseRequestLocked(DiagnosticEvent::Request, requestId, request->second.traceId, false);
                        }
                    }
                    if (delivered) { ++acceptedFrames_; }
                }
                if (delivered) { events_.onMessage(std::move(item)); }
            }
        } else if (disconnectDiagnostic_) {
            const auto item = takeDiagnosticLocked();
            lock.unlock();
            events_.onDiagnostic(generation_, item);
        } else {
            closedPending_ = false;
            lock.unlock();
            events_.onClosed(generation_);
            lock.lock();
            closedDelivered_ = true;
            break;
        }
        lock.lock();
    }
    wake_->resetConsumer();
    const auto more = hasCallbacksLocked();
    dispatching_ = false;
    lock.unlock();
    if (more) { wake_->consumer(); }
    wake_->changed.notify_all();
}

void ChannelSession::State::schedule() noexcept
{
    bool needsWake{};
    {
        const std::lock_guard lock(mutex_);
        needsWake = hasCallbacksLocked();
    }
    if (needsWake) { wake_->consumer(); }
}

ClosedResult ChannelSession::State::waitClosed(std::chrono::milliseconds timeout)
{
    const auto deadline = std::chrono::steady_clock::now() + std::clamp(timeout,
        std::chrono::milliseconds(0), std::chrono::milliseconds(5000));
    std::unique_lock lock(mutex_);
    while (life_ != Life::Closed || !workerDone_ || !closedDelivered_ || dispatching_ || !wake_->quiescent()
           || !incomingQuota_->empty()) {
        const auto now = std::chrono::steady_clock::now();
        if (now >= deadline) { return ClosedResult::Timeout; }
        wake_->changed.wait_until(lock, std::min(deadline, now + std::chrono::milliseconds(10)));
    }
    if (worker_.joinable()) { worker_.join(); }
    transport_.reset();
    wake_->release();
    return ClosedResult::Complete;
}

ChannelSession::ChannelSession(EndpointSpec endpoint, std::unique_ptr<LocalTransport> transport,
                               std::shared_ptr<const IpcClock> clock, std::shared_ptr<IpcIdSource> ids,
                               std::shared_ptr<DispatchWake> dispatchWake, ChannelEvents& events, ChannelLimits limits)
    : state_(std::make_unique<State>(std::move(endpoint), std::move(transport), std::move(clock),
                                    std::move(ids), std::move(dispatchWake), events, limits))
{}

ChannelSession::~ChannelSession() = default;
SubmitResult ChannelSession::open() { return state_->open(); }
std::shared_ptr<const QueryConnection> ChannelSession::queryConnection() const noexcept { return state_->queryConnection(); }
RequestSubmission ChannelSession::request(Message message) { return state_->request(std::move(message)); }
SubmitResult ChannelSession::reply(RequestHandle handle, Message message) { return state_->reply(handle, std::move(message)); }
SubmitResult ChannelSession::publish(Message message) { return state_->publish(std::move(message)); }
RequestSubmission ChannelSession::registerReceiver() { return state_->registerReceiver(); }
RequestSubmission ChannelSession::unregisterReceiver() { return state_->unregisterReceiver(); }
RequestSubmission ChannelSession::bindStream() { return state_->bindStream(); }
RequestSubmission ChannelSession::requestStop() { return state_->requestStop(); }
SubmitResult ChannelSession::reportCleanup(const InputLease& lease, bool clean) { return state_->reportCleanup(lease, clean); }
SubmitResult ChannelSession::close() noexcept { return state_->close(); }
void ChannelSession::dispatchPending() noexcept { state_->dispatchPending(); }
ClosedResult ChannelSession::waitClosed(std::chrono::milliseconds timeout) { return state_->waitClosed(timeout); }

} // namespace motedeck::ipc

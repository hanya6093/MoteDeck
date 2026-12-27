#include "ipc/channel/channel_state.h"

#include <algorithm>
#include <limits>

namespace motedeck::ipc {
namespace {

const Progress& progressValue(const Message& value) noexcept
{
    const auto* service = std::get_if<ServiceProgress>(&value);
    return service ? service->progress : std::get<ReceiverProgress>(value).progress;
}

bool nondecreasing(const Progress& current, const Progress& previous) noexcept
{
    if (current.sentAt < previous.sentAt) { return false; }
    for (std::size_t i = 0; i < current.slots.size(); ++i) {
        if (current.slots[i].completedProbe < previous.slots[i].completedProbe) { return false; }
    }
    return true;
}

} // namespace

void ChannelSession::State::handleFrame(const codec::DecodeResult& decoded, std::size_t bytes)
{
    const auto& header = decoded.header;
    const auto& message = *decoded.message;
    const auto* rule = messageRule(header.type);
    const auto deadline = clock_->monotonic() + limits_.budget;
    std::shared_ptr<const PeerProof> receiverProof;
    if (const auto* registration = std::get_if<RegisterReceiver>(&message)) {
        receiverProof = transport_->verifyProcess(ProcessRole::Receiver, registration->receiver);
    }

    const std::lock_guard lock(mutex_);
    if (life_ != Life::Ready) { return; }
    if (!revalidatePeer()) {
        rejectLocked(DiagnosticReason::Identity);
        return;
    }
    expireLocked(clock_->monotonic());
    if (life_ != Life::Ready || !codec::validTarget(message, sessionId_)) { return; }
    switch (rule->kind) {
    case MessageKind::Request:
        if (header.requestId > latestIncomingId_) {
            latestIncomingId_ = header.requestId;
            handleRequestLocked(header, message, bytes, std::move(receiverProof), deadline);
        }
        break;
    case MessageKind::Reply:
        handleReplyLocked(header, message);
        break;
    case MessageKind::Event:
        handleEventLocked(message, bytes);
        break;
    case MessageKind::Handshake:
        rejectLocked(DiagnosticReason::Protocol);
        break;
    }
}

void ChannelSession::State::acceptBindLocked(const Header& request, const BindStream& value, Deadline deadline)
{
    if (control_ == Control::Stopping) { return; }
    const auto accepted = control_ == Control::Unbound && !lease_->blocked()
        && endpoint_.bindings->acceptBinding(sessionId_, value.entity, peer_->instance(),
                                             transport_->localInstance(), generation_);
    if (accepted) {
        control_ = Control::Binding;
    }
    queueAutomaticReplyLocked(Bound{sessionId_, accepted}, Purpose::BindReply, request, deadline);
}

void ChannelSession::State::acceptStopLocked(const Header& request)
{
    if (stopRead_ && stopReplySlot_) {
        rejectLocked(DiagnosticReason::Protocol);
        return;
    }
    for (auto item = outgoing_.begin(); item != outgoing_.end();) {
        if (item->purpose == Purpose::StopReply) {
            releaseOutgoingLocked(*item);
            item = outgoing_.erase(item);
        } else {
            ++item;
        }
    }
    const bool first = !stopReceived_;
    stopReceived_ = true;
    control_ = Control::Stopping;
    blockLocked(InputInvalidation::Stopped);
    endpoint_.bindings->controlBlocked(generation_);
    cancelUnsentLocked(Purpose::BindReply);
    removeQueuedSnapshotsLocked();
    const auto now = clock_->monotonic();
    constexpr auto delay = std::chrono::seconds(4);
    stopRead_ = StopRead{request.requestId, first ? now + delay : now,
                         first ? std::nullopt : std::optional<bool>{cleanup_.value_or(false)},
                         now + limits_.budget, *request.traceId};
    ++acceptedFrames_;
    stopRead_->logged = diagnoseRequestLocked(DiagnosticEvent::Request, request.requestId, *request.traceId, false);
    queueStopReplyLocked(now);
}

void ChannelSession::State::freezeFirstStopLocked(Deadline now)
{
    if (stopRead_ && !stopRead_->frozen) {
        if (now >= stopRead_->deadline) { stopRead_->frozen = false; }
        else if (cleanup_) { stopRead_->frozen = *cleanup_; }
    }
}

void ChannelSession::State::queueStopReplyLocked(Deadline now)
{
    freezeFirstStopLocked(now);
    if (!stopRead_) { return; }
    if (now >= stopRead_->replyDeadline) {
        rejectLocked(DiagnosticReason::Timeout);
        return;
    }
    if (stopReplySlot_ || !stopRead_->frozen) { return; }
    const auto request = *stopRead_;
    stopRead_.reset();
    if (!queueLocked({Stopped{sessionId_, *request.frozen}, Purpose::StopReply, 0,
                      request.requestId, {}, 0, true, 0, request.replyDeadline, request.logged, request.traceId})) {
        rejectLocked(DiagnosticReason::Capacity);
        return;
    }
    stopReplySlot_ = true;
}

void ChannelSession::State::handleRequestLocked(const Header& header, const Message& message, std::size_t bytes,
                                                std::shared_ptr<const PeerProof> receiverProof, Deadline deadline)
{
    if (clock_->monotonic() >= deadline) { return; }
    if (!std::holds_alternative<StopStream>(message) && incoming_.size() >= limits_.requestCount) {
        rejectLocked(DiagnosticReason::Capacity);
        return;
    }
    if (const auto* registration = std::get_if<RegisterReceiver>(&message)) {
        const auto accepted = endpoint_.bindings->acceptRegistration(registration->receiverSessionId, peer_,
                                                                     std::move(receiverProof), generation_);
        queueAutomaticReplyLocked(Registered{registration->receiverSessionId, accepted},
                                  Purpose::RegistrationReply, header, deadline);
        return;
    }
    if (const auto* removal = std::get_if<UnregisterReceiver>(&message)) {
        const auto accepted = endpoint_.bindings->acceptRevocation(removal->receiverSessionId, peer_->instance(),
                                                                   generation_);
        queueAutomaticReplyLocked(Unregistered{removal->receiverSessionId, accepted},
                                  Purpose::RevocationReply, header, deadline);
        return;
    }
    if (const auto* binding = std::get_if<BindStream>(&message)) {
        acceptBindLocked(header, *binding, deadline);
        return;
    }
    if (std::holds_alternative<StopStream>(message)) {
        acceptStopLocked(header);
        return;
    }
    if (incoming_.size() >= limits_.requestCount || localSerial_ == std::numeric_limits<std::uint64_t>::max()) {
        rejectLocked(DiagnosticReason::Capacity);
        return;
    }
    const RequestHandle handle{generation_, ++localSerial_, true, false};
    if (deliverLocked(message, bytes, handle)) {
        incoming_.emplace(handle.serial, Incoming{header.requestId, messageRule(header.type)->reply,
                                                  deadline, false, false, *header.traceId});
    }
}

bool ChannelSession::State::queueAutomaticReplyLocked(Message value, Purpose purpose,
                                                       const Header& request, Deadline deadline)
{
    if (incoming_.size() >= limits_.requestCount || localSerial_ == std::numeric_limits<std::uint64_t>::max()) {
        rejectLocked(DiagnosticReason::Capacity);
        return false;
    }
    const auto serial = ++localSerial_;
    if (!queueLocked({std::move(value), purpose, 0, request.requestId, {}, 0, false, serial, deadline})) {
        rejectLocked(DiagnosticReason::Capacity);
        return false;
    }
    incoming_.emplace(serial, Incoming{request.requestId, MessageType{}, deadline, true, false, *request.traceId});
    ++acceptedFrames_;
    incoming_.at(serial).logged = diagnoseRequestLocked(DiagnosticEvent::Request, request.requestId, *request.traceId, false);
    return true;
}

void ChannelSession::State::handleReplyLocked(const Header& header, const Message& message)
{
    for (const auto& item : requests_) {
        const auto serial = item.first;
        const auto& request = item.second;
        if (request.wireId != header.requestId || request.reply != header.type) { continue; }
        if (request.traceId != *header.traceId) {
            diagnosticLocked(DiagnosticEvent::Reject, DiagnosticReason::Protocol);
            return;
        }
        bool initiateStop{};
        auto outcome = RequestOutcome::Replied;
        if (const auto* registered = std::get_if<Registered>(&message)) {
            if (registered->receiverSessionId != request.binding->session()) { return; }

        } else if (const auto* removed = std::get_if<Unregistered>(&message)) {
            if (removed->receiverSessionId != request.binding->session()) { return; }

        } else if (const auto* bound = std::get_if<Bound>(&message)) {
            if (control_ != Control::Binding) { return; }
            if (!request.binding->valid() || lease_->blocked()) {
                outcome = RequestOutcome::Unknown;
                initiateStop = true;
            } else if (bound->accepted) {
                if (endpoint_.bindings->allowBound(*request.binding, generation_, lease_)) {
                    control_ = Control::Bound;
                } else {
                    outcome = RequestOutcome::Unknown;
                    initiateStop = true;
                }
            } else {
                initiateStop = true;
            }
        } else if (const auto* stopped = std::get_if<Stopped>(&message)) {
            if (stopped->clean) {
                stoppedConfirmed_ = true;
                endpoint_.bindings->confirmRemoteCleanup(sessionId_);
            }
        }
        const auto logged = request.writtenLogged;
        const auto result = finishLocked(serial, outcome,
            outcome == RequestOutcome::Replied ? std::optional<Message>{message} : std::nullopt);
        if (result == RequestOutcome::Replied) {
            ++acceptedFrames_;
            if (writing_ && writing_->outgoing.localSerial == serial && writing_->requestId == header.requestId) {
                writing_->earlyReply = true;
            } else if (logged) {
                diagnoseRequestLocked(DiagnosticEvent::Reply, header.requestId, *header.traceId, true);
            }
        }
        if (initiateStop) { stopLocked(true); }
        return;
    }
}

bool ChannelSession::State::deliverLocked(Message value, std::size_t bytes, std::optional<RequestHandle> handle,
                                          std::shared_ptr<const BindingView> permit)
{
    std::shared_ptr<void> ticket;
    if (incomingQuota_->tryEnqueue(bytes, ticket) != EnqueueResult::Accepted) {
        blockLocked(InputInvalidation::QueueFull);
        rejectLocked(DiagnosticReason::Capacity);
        return false;
    }
    const auto lease = std::holds_alternative<UsageSnapshot>(value) ? lease_ : nullptr;
    messages_.push_back({generation_, std::move(value), handle, lease, std::move(permit), CapacityReceipt(std::move(ticket))});
    return true;
}

bool ChannelSession::State::checkSnapshotLocked(const UsageSnapshot& value, std::optional<CaptureTicks>& previous)
{
    const auto clock = clock_->sample();
    if (!clock || checkInputTime(value.capturedAt, previous, clock->now, clock->oneSecond) != InputTime::Valid) {
        blockLocked(InputInvalidation::Clock);
        return false;
    }
    previous = value.capturedAt;
    return true;
}

bool ChannelSession::State::checkProgressLocked(const Progress& value, bool locally,
                                                std::shared_ptr<const BindingView>& permit)
{
    permit = isHealth() ? endpoint_.bindings->healthPermit(generation_) : endpoint_.bindings->registered();
    if (permit && (!permit->valid() || !permit->instancesAlive())) { permit.reset(); }
    if ((!permit && (value.receiverSessionId || isHealth()))
        || (permit && value.receiverSessionId != permit->session())) { return false; }
    const auto instance = locally ? transport_->localInstance() : peer_->instance();
    if (value.instance != instance) {
        if (!locally) { rejectLocked(DiagnosticReason::Identity); }
        return false;
    }

    auto& previous = locally ? lastSentProgress_ : lastReceivedProgress_;
    const auto version = permit ? permit->version() : 0;
    if (!locally && lastReceivedProgressVersion_ != version) { previous.reset(); }
    if (locally && previous && previous->receiverSessionId != value.receiverSessionId) { previous.reset(); }
    const auto clock = clock_->sample();
    if (!clock || !clock->now || !clock->oneSecond
        || (value.sentAt > clock->now && value.sentAt - clock->now > 1)
        || (previous && !nondecreasing(value, *previous))) {
        if (!locally) { rejectLocked(DiagnosticReason::Clock); }
        return false;
    }
    if (!locally) {
        previous = value;
        lastReceivedProgressVersion_ = version;
    }
    return true;
}

void ChannelSession::State::handleEventLocked(const Message& message, std::size_t bytes)
{
    if (const auto* snapshot = std::get_if<UsageSnapshot>(&message)) {
        if (lease_->blocked()) { return; }
        if (control_ != Control::Bound || !lease_->permitsInput()) {
            rejectLocked(DiagnosticReason::Binding);
            return;
        }
        if (checkSnapshotLocked(*snapshot, lastReceivedCapture_)) { deliverLocked(message, bytes); }
        return;
    }
    std::shared_ptr<const BindingView> permit;
    if (checkProgressLocked(progressValue(message), false, permit)) {
        deliverLocked(message, bytes, {}, std::move(permit));
    }
}

} // namespace motedeck::ipc

#include "ipc/channel/channel_state.h"
#include "ipc/channel/connection_ids.h"

#include <algorithm>
#include <limits>
#include <set>
#include <utility>

namespace motedeck::ipc {
namespace {

constexpr auto maxId = std::numeric_limits<std::uint64_t>::max();
constexpr auto retryDelay = std::chrono::milliseconds(50);

std::mutex idMutex;
std::set<std::uint64_t> activeIds;
std::mutex traceMutex;
std::array<TraceId, 85> activeTraces;

std::chrono::milliseconds remaining(std::chrono::steady_clock::time_point now,
                                    std::chrono::steady_clock::time_point deadline) noexcept
{
    if (deadline == std::chrono::steady_clock::time_point::max()) { return std::chrono::milliseconds::max(); }
    if (deadline <= now) { return std::chrono::milliseconds(0); }
    return std::chrono::ceil<std::chrono::milliseconds>(deadline - now);
}

} // namespace

TraceReservation::~TraceReservation() { release(); }

TraceReservation::TraceReservation(TraceReservation&& other) noexcept
    : trace_(other.trace_), slot_(std::exchange(other.slot_, capacity)) {}

TraceReservation& TraceReservation::operator=(TraceReservation&& other) noexcept
{
    if (this != &other) {
        release();
        trace_ = other.trace_;
        slot_ = std::exchange(other.slot_, capacity);
    }
    return *this;
}

void TraceReservation::release() noexcept
{
    if (slot_ == capacity) { return; }
    const std::lock_guard lock(traceMutex);
    activeTraces[std::exchange(slot_, capacity)] = {};
}

TraceReservation TraceReservation::claim(IpcIdSource& source) noexcept
{
    {
        const std::lock_guard lock(traceMutex);
        if (std::find(activeTraces.begin(), activeTraces.end(), TraceId{}) == activeTraces.end()) { return {}; }
    }
    for (int attempt = 0; attempt < 4; ++attempt) {
        const auto candidate = source.nextTrace();
        if (!candidate || *candidate == TraceId{}) { continue; }
        const std::lock_guard lock(traceMutex);
        const auto free = std::find(activeTraces.begin(), activeTraces.end(), TraceId{});
        if (free == activeTraces.end()) { return {}; }
        if (std::find(activeTraces.begin(), activeTraces.end(), *candidate) != activeTraces.end()) { continue; }
        *free = *candidate;
        return TraceReservation(*candidate, static_cast<std::size_t>(free - activeTraces.begin()));
    }
    return {};
}

std::uint64_t claimIpcId(IpcIdSource& source, bool requestStart, std::initializer_list<std::uint64_t> exclude)
{
    for (int attempt = 0; attempt < 16; ++attempt) {
        const auto random = source.next();
        if (!random) { return 0; }
        const auto candidate = requestStart ? (*random & (maxId >> 1)) : *random;
        if (!candidate || std::find(exclude.begin(), exclude.end(), candidate) != exclude.end()) { continue; }
        const std::lock_guard lock(idMutex);
        if (activeIds.insert(candidate).second) {
            return candidate;
        }
    }
    return 0;
}

void releaseIpcId(std::uint64_t available) noexcept
{
    const std::lock_guard lock(idMutex);
    activeIds.erase(available);
}

std::uint64_t ChannelSession::State::newId(bool requestStart)
{
    const auto id = claimIpcId(*ids_, requestStart, {sessionId_, connectionId_, handshakeId_});
    if (id) { ownedIds_.push_back(id); }
    return id;
}

OperationTicket ChannelSession::State::nextOperation() noexcept
{
    return {generation_, ++operation_};
}

bool ChannelSession::State::validatePrerequisites(bool beforeOpen)
{
    const auto self = transport_->localInstance();
    if (!self.valid()) { return false; }
    if (isControl() && creator()) {
        auto registration = endpoint_.bindings->registered();
        if (beforeOpen && (!registration || !registration->valid()
            || registration->service() != self || registration->receiver() != *endpoint_.expectedPeer
            || !endpoint_.bindings->beginControl(*registration, generation_, wake_))) { return false; }
        registration = endpoint_.bindings->registered();
        if (!registration || !registration->valid() || registration->controlConnection() != generation_) { return false; }
        sessionId_ = registration->session();
        controlRegistration_ = std::move(registration);
    }
    if (isHealth()) {
        if (beforeOpen) {
            const auto binding = endpoint_.bindings->registered();
            if (!binding || !binding->valid() || !binding->instancesAlive()) { return false; }
            healthPermit_ = endpoint_.bindings->healthPermit(binding->receiver(), binding->session(), generation_);
            if (!healthPermit_) { return false; }
            sessionId_ = healthPermit_->session();
        }
        return healthPermit_ && healthPermit_->valid() && healthPermit_->instancesAlive();
    }
    return true;
}

bool ChannelSession::State::checkCandidateLocked(Deadline deadline)
{
    if (life_ == Life::Closing || life_ == Life::Closed) { return false; }
    if (isControl() && creator() && endpoint_.bindings->controlPermitLost(generation_)) {
        rejectLocked(DiagnosticReason::Binding);
        return false;
    }
    if (clock_->monotonic() >= deadline) {
        rejectLocked(DiagnosticReason::Timeout);
        return false;
    }
    if (peer_ && !revalidatePeer()) {
        rejectLocked(DiagnosticReason::Identity);
        return false;
    }
    return true;
}

std::optional<IoCompletion> ChannelSession::State::submitCandidateIo(IoKind kind, OperationTicket ticket,
    Deadline deadline, std::uint8_t* bytes, std::size_t size)
{
    const std::lock_guard lock(mutex_);
    if (!checkCandidateLocked(deadline)) { return std::nullopt; }
    std::unique_lock<std::mutex> permit;
    if (isControl() && creator()) {
        permit = endpoint_.bindings->lockControlCandidate(generation_);
        if (!permit.owns_lock()) {
            rejectLocked(DiagnosticReason::Binding);
            return std::nullopt;
        }
    }
    switch (kind) {
    case IoKind::Open: return transport_->open(ticket);
    case IoKind::Read: return transport_->read(ticket, bytes, size);
    case IoKind::Write: return transport_->write(ticket, bytes, size);
    }
    return std::nullopt;
}

std::optional<IoCompletion> ChannelSession::State::await(IoCompletion completion, OperationTicket ticket,
                                                        IoKind kind, Deadline deadline)
{
    for (;;) {
        {
            const std::lock_guard lock(mutex_);
            if (!checkCandidateLocked(deadline)) { return {}; }
        }
        if (completion.status != IoStatus::Pending && completion.ticket.generation == generation_
            && completion.ticket.operation == ticket.operation && completion.kind == kind) {
            return completion;
        }
        transport_->wait(remaining(clock_->monotonic(), deadline));
        completion = transport_->poll(kind);
    }
}

bool ChannelSession::State::establishTransport(Deadline& deadline)
{
    deadline = creator() ? Deadline::max() : clock_->monotonic() + limits_.budget;
    for (;;) {
        const auto ticket = nextOperation();
        const auto started = submitCandidateIo(IoKind::Open, ticket, deadline);
        if (!started) { return false; }
        const auto completed = await(*started, ticket, IoKind::Open, deadline);
        if (!completed) { return false; }
        if (completed->status == IoStatus::Complete) {
            if (creator()) { deadline = clock_->monotonic() + limits_.budget; }
            return true;
        }
        if (creator() || completed->status != IoStatus::Retry) {
            const std::lock_guard lock(mutex_);
            rejectLocked(DiagnosticReason::Transport, completed->systemError);
            return false;
        }
        const auto retry = std::min(deadline, clock_->monotonic() + retryDelay);
        while (clock_->monotonic() < retry) {
            {
                const std::lock_guard lock(mutex_);
                if (!checkCandidateLocked(deadline)) { return false; }
            }
            transport_->wait(remaining(clock_->monotonic(), retry));
        }
    }
}

bool ChannelSession::State::revalidatePeer() noexcept
{
    return peer_ && transport_->revalidate(*peer_);
}

bool ChannelSession::State::establish()
{
    Deadline deadline{};
    if (!validatePrerequisites(true)) {
        const std::lock_guard lock(mutex_);
        rejectLocked(DiagnosticReason::Binding);
        return false;
    }
    if (!establishTransport(deadline)) { return false; }
    {
        const std::lock_guard lock(mutex_);
        if (!checkCandidateLocked(deadline)) { return false; }
        life_ = Life::Verifying;
    }
    auto expected = endpoint_.expectedPeer;
    if (isHealth() && creator()) {
        if (expected && *expected != healthPermit_->receiver()) {
            const std::lock_guard lock(mutex_);
            rejectLocked(DiagnosticReason::Binding);
            return false;
        }
        expected = healthPermit_->receiver();
    }
    auto peer = transport_->identify(expected);
    {
        const std::lock_guard lock(mutex_);
        if (!checkCandidateLocked(deadline)) { return false; }
        peer_ = std::move(peer);
        if (!revalidatePeer()) {
            rejectLocked(DiagnosticReason::Identity);
            return false;
        }
        if (!validatePrerequisites(false)) {
            rejectLocked(DiagnosticReason::Binding);
            return false;
        }
        life_ = Life::Handshaking;
    }
    if (!doHandshake(deadline)) { return false; }

    const std::lock_guard lock(mutex_);
    if (!checkCandidateLocked(deadline)) { return false; }
    if (!validatePrerequisites(false)) {
        rejectLocked(DiagnosticReason::Binding);
        return false;
    }
    std::shared_ptr<ControlLease> lease;
    if (isControl()) { lease = std::make_shared<ControlLease>(sessionId_, generation_, wake_); }
    if (!checkCandidateLocked(deadline)) { return false; }
    if (lease) {
        if (creator() && !endpoint_.bindings->controlHandshakeReady(*controlRegistration_, generation_)) {
            rejectLocked(DiagnosticReason::Binding);
            return false;
        }
        lease_ = std::move(lease);
    }
    life_ = Life::Ready;
    readyPending_ = true;
    everReady_ = true;
    connectDiagnostic_ = Diagnostic{DiagnosticEvent::Connect, DiagnosticResult::Succeeded, DiagnosticReason::None, 0, {}, 0, 0};
    if (queryConnection_) {
        queryConnection_->state_.store(QueryConnectionState::Active, std::memory_order_release);
    }
    return true;
}

bool ChannelSession::State::checkHandshake(const Header& header, bool first) const noexcept
{
    if (header.sequence != receiveSequence_ || header.requestId > (maxId >> 1)) { return false; }
    if (first) {
        if (!isControl() && !isHealth() && header.sessionId != header.connectionId) { return false; }
        return !sessionId_ || sessionId_ == header.sessionId;
    }
    return header.connectionId == connectionId_ && header.sessionId == sessionId_ && header.requestId == handshakeId_;
}

bool ChannelSession::State::handshakeWrite(Message message, Deadline deadline)
{
    auto& frame = handshakeBuffer_;
    const Header header{kWireVersion, messageType(message), 0, handshakeId_, sessionId_, sendSequence_, connectionId_};
    if (codec::encode(header, endpoint_.channel, endpoint_.side, message, frame) != codec::Error::None) { return false; }
    const auto ticket = nextOperation();
    const auto started = submitCandidateIo(IoKind::Write, ticket, deadline, frame.bytes.data(), frame.size);
    if (!started) { return false; }
    const auto result = await(*started, ticket, IoKind::Write, deadline);
    if (!result || result->status != IoStatus::Complete || result->bytes != frame.size) {
        if (result) {
            const std::lock_guard lock(mutex_);
            rejectLocked(DiagnosticReason::Transport, result->systemError);
        }
        return false;
    }
    ++sendSequence_;
    return true;
}

std::optional<codec::DecodeResult> ChannelSession::State::handshakeRead(MessageType expected, Deadline deadline)
{
    const auto ticket = nextOperation();
    const auto started = submitCandidateIo(IoKind::Read, ticket, deadline, readBuffer_.bytes.data(), readBuffer_.bytes.size());
    if (!started) { return {}; }
    const auto result = await(*started, ticket, IoKind::Read, deadline);
    if (!result) { return {}; }
    if (result->status != IoStatus::Complete) {
        const std::lock_guard lock(mutex_);
        rejectLocked(DiagnosticReason::Transport, result->systemError);
        return {};
    }
    auto decoded = codec::decode({readBuffer_.bytes.data(), result->bytes}, endpoint_.channel, peerSide());
    if (!decoded.message || decoded.header.type != expected
        || !checkHandshake(decoded.header, expected == MessageType::Offer)) { return {}; }
    ++receiveSequence_;
    return decoded;
}

bool ChannelSession::State::doHandshake(Deadline deadline)
{
    const auto channel = endpoint_.channel;
    nextRequestId_ = newId(true);
    if (!nextRequestId_) { return false; }
    if (creator()) {
        handshakeId_ = nextRequestId_++;
        connectionId_ = newId(false);
        if (!connectionId_) { return false; }
        if (!sessionId_) { sessionId_ = connectionId_; }
        if (!handshakeWrite(Offer{channel}, deadline) || !handshakeRead(MessageType::Accept, deadline)) { return false; }
        readyId_ = newId(false);
        if (!readyId_ || !handshakeWrite(Ready{channel, readyId_}, deadline)) { return false; }
        const auto confirmed = handshakeRead(MessageType::Confirm, deadline);
        return confirmed && std::get<Confirm>(*confirmed->message).readyId == readyId_;
    }
    const auto offer = handshakeRead(MessageType::Offer, deadline);
    if (!offer) { return false; }
    handshakeId_ = offer->header.requestId;
    latestIncomingId_ = handshakeId_;
    connectionId_ = offer->header.connectionId;
    sessionId_ = offer->header.sessionId;
    if (!handshakeWrite(Accept{channel}, deadline)) { return false; }
    const auto ready = handshakeRead(MessageType::Ready, deadline);
    if (!ready) { return false; }
    readyId_ = std::get<Ready>(*ready->message).readyId;
    return readyId_ != connectionId_ && readyId_ != sessionId_ && readyId_ != handshakeId_
        && handshakeWrite(Confirm{channel, readyId_}, deadline);
}

ChannelSession::State::Deadline ChannelSession::State::nextDeadlineLocked() const
{
    auto next = writing_ ? writing_->deadline : Deadline::max();
    if (stopRead_) { next = std::min(next, stopRead_->replyDeadline);
        if (!stopRead_->frozen) { next = std::min(next, stopRead_->deadline); }
    }
    for (const auto& request : requests_) { next = std::min(next, request.second.deadline); }
    for (const auto& request : incoming_) { next = std::min(next, request.second.deadline); }
    if (isHealth() || (isControl() && creator() && (control_ == Control::Binding || control_ == Control::Unbound))) {
        next = std::min(next, clock_->monotonic() + retryDelay);
    }
    return next;
}

void ChannelSession::State::expireLocked(Deadline now)
{
    bool stop{};
    for (auto item = requests_.begin(); item != requests_.end();) {
        const auto current = item++;
        const auto& request = current->second;
        const auto staleRecovery = request.purpose == Purpose::Registration
            && endpoint_.bindings->recoveryStale(generation_, current->first);
        if (staleRecovery && !request.wireId) {
            discardRequestWriteLocked(current->first);
            finishLocked(current->first, RequestOutcome::NotSent);
            continue;
        }
        if (now < request.deadline && !staleRecovery) { continue; }
        stop = stop || request.purpose == Purpose::Bind;
        finishLocked(current->first, RequestOutcome::Unknown);
    }
    expireIncomingLocked(now);
    if (isControl() && creator() && (control_ == Control::Unbound || control_ == Control::Binding)) {
        stop = stop || endpoint_.bindings->controlPermitLost(generation_);
    }
    if (stop) { stopLocked(true); }
    queueStopReplyLocked(now);
    if (writing_ && now >= writing_->deadline) {
        rejectLocked(DiagnosticReason::Timeout);
    }
}

void ChannelSession::State::discardRequestWriteLocked(std::uint64_t serial) noexcept
{
    const auto item = std::find_if(outgoing_.begin(), outgoing_.end(),
        [serial](const Outgoing& outgoing) { return outgoing.localSerial == serial; });
    if (item == outgoing_.end()) { return; }
    releaseOutgoingLocked(*item);
    outgoing_.erase(item);
}

void ChannelSession::State::expireIncomingLocked(Deadline now)
{
    for (auto entry = outgoing_.begin(); entry != outgoing_.end();) {
        if (now < entry->replyDeadline) { ++entry; continue; }
        if (entry->purpose != Purpose::Normal) { rejectLocked(DiagnosticReason::Timeout); }
        releaseOutgoingLocked(*entry);
        entry = outgoing_.erase(entry);
    }
    for (auto entry = messages_.begin(); entry != messages_.end();) {
        if (!entry->request) { ++entry; continue; }
        const auto item = incoming_.find(entry->request->serial);
        if (item == incoming_.end() || now >= item->second.deadline) {
            entry = messages_.erase(entry);
        } else {
            ++entry;
        }
    }
    for (auto item = incoming_.begin(); item != incoming_.end();) {
        if (now >= item->second.deadline) { item = incoming_.erase(item); } else { ++item; }
    }
}

void ChannelSession::State::takeWriteLocked()
{
    while (!writing_ && !outgoing_.empty() && life_ == Life::Ready) {
        auto entry = std::move(outgoing_.front());
        outgoing_.pop_front();
        const auto* rule = messageRule(messageType(entry.message));
        const auto request = requests_.find(entry.localSerial);
        if (entry.binding && !entry.binding->valid()) {
            finishLocked(entry.localSerial, RequestOutcome::NotSent);
            releaseOutgoingLocked(entry);
            if (entry.purpose == Purpose::Bind && control_ != Control::Stopping) { stopLocked(true); }
            continue;
        }
        if (auto* snapshot = std::get_if<UsageSnapshot>(&entry.message)) {
            if (!lease_ || !lease_->permitsInput()) { releaseOutgoingLocked(entry); continue; }
            snapshot->sequence = sendSequence_;
        }
        if (sendSequence_ >= maxId || (request != requests_.end() && nextRequestId_ >= maxId)) {
            releaseOutgoingLocked(entry);
            rejectLocked(DiagnosticReason::Protocol);
            return;
        }
        const auto id = request != requests_.end() ? nextRequestId_ : entry.replyId;
        auto traceReservation = TraceReservation{};
        auto traceId = entry.traceId;
        if (request != requests_.end()) {
            traceReservation = TraceReservation::claim(*ids_);
            traceId = traceReservation.value();
        } else if (entry.incomingSerial) {
            const auto incoming = incoming_.find(entry.incomingSerial);
            if (incoming != incoming_.end()) { traceId = incoming->second.traceId; }
        }
        const Header header{kWireVersion, rule->type, 0, id, sessionId_, sendSequence_, connectionId_, traceId};
        writing_.emplace(PendingWrite{std::move(entry), {}, {}, nextOperation(), clock_->monotonic() + limits_.budget});
        writing_->traceReservation = std::move(traceReservation);
        writing_->outgoing.traceId = traceId;
        if (codec::encode(header, endpoint_.channel, endpoint_.side, writing_->outgoing.message, writing_->frame)
            != codec::Error::None) {
            rejectLocked(DiagnosticReason::Protocol);
            return;
        }
        auto& outgoing = writing_->outgoing;
        auto incoming = incoming_.find(outgoing.incomingSerial);
        if (clock_->monotonic() >= outgoing.replyDeadline
            || (outgoing.incomingSerial && (incoming == incoming_.end() || !incoming->second.queued))) {
            if (outgoing.purpose != Purpose::Normal) { rejectLocked(DiagnosticReason::Timeout); }
            if (incoming != incoming_.end()) { incoming_.erase(incoming); }
            releaseOutgoingLocked(outgoing);
            writing_.reset();
            continue;
        }
        const auto ticket = writing_->ticket;
        const auto* bytes = writing_->frame.bytes.data();
        const auto size = writing_->frame.size;
        auto& completion = writing_->completion;
        bool submitted = true;
        if (outgoing.purpose == Purpose::Bind) {
            submitted = endpoint_.bindings->submitBind(*outgoing.binding, generation_, *transport_,
                                                        ticket, bytes, size, completion);
        } else if (outgoing.purpose == Purpose::Registration || outgoing.purpose == Purpose::Revocation) {
            submitted = endpoint_.bindings->submitRegistration(generation_, outgoing.localSerial, *transport_,
                                                                 ticket, bytes, size, completion);
        } else if (std::holds_alternative<UsageSnapshot>(outgoing.message)) {
            submitted = lease_->submitSnapshot(*transport_, ticket, bytes, size, completion);
        } else {
            completion = transport_->write(ticket, bytes, size);
        }
        if (!submitted) {
            const auto bind = outgoing.purpose == Purpose::Bind;
            finishLocked(outgoing.localSerial, RequestOutcome::NotSent);
            releaseOutgoingLocked(outgoing);
            writing_.reset();
            if (bind) { stopLocked(true); }
            continue;
        }
        if (incoming != incoming_.end()) {
            outgoing.correlated = incoming->second.logged;
            incoming_.erase(incoming);
        }
        if (request != requests_.end()) {
            request->second.wireId = nextRequestId_++;
            request->second.traceId = *traceId;
            request->second.deadline = writing_->deadline;
        }
        writing_->requestId = id;
        ++sendSequence_;
        if (writing_->completion.ticket.generation != generation_
            || writing_->completion.ticket.operation != writing_->ticket.operation) {
            writing_->completion.status = IoStatus::Pending;
        }
    }
}

void ChannelSession::State::completeWriteLocked(IoCompletion result)
{
    if (!writing_ || result.ticket.generation != generation_
        || result.ticket.operation != writing_->ticket.operation || result.kind != IoKind::Write) { return; }
    if (result.status == IoStatus::Pending) { return; }
    if (result.status != IoStatus::Complete || result.bytes != writing_->frame.size) {
        rejectLocked(DiagnosticReason::Transport, result.systemError);
        return;
    }
    const auto& entry = writing_->outgoing;
    if (entry.localSerial && writing_->requestId) {
        const auto& trace = *entry.traceId;
        const auto logged = diagnoseRequestLocked(DiagnosticEvent::Request, writing_->requestId, trace, true);
        const auto request = requests_.find(entry.localSerial);
        if (request != requests_.end()) {
            request->second.writtenLogged = logged;
            request->second.traceReservation = std::move(writing_->traceReservation);
        }
        if (logged && writing_->earlyReply) {
            diagnoseRequestLocked(DiagnosticEvent::Reply, writing_->requestId, trace, true);
        }
    } else if (entry.replyId && entry.correlated) {
        diagnoseRequestLocked(DiagnosticEvent::Reply, entry.replyId, *entry.traceId, false);
    }
    if (entry.purpose == Purpose::BindReply && std::get<Bound>(entry.message).accepted
        && control_ == Control::Binding && lease_->enable()) {
        control_ = Control::Bound;
        endpoint_.bindings->controlReady(generation_, lease_);
    }
    ++writtenFrames_;
    if (entry.purpose == Purpose::Registration || entry.purpose == Purpose::Revocation) {
        endpoint_.bindings->registrationWriteReclaimed(generation_, entry.localSerial);
    }
    releaseOutgoingLocked(entry);
    writing_.reset();
}

void ChannelSession::State::beginRead()
{
    const std::lock_guard lock(mutex_);
    if (life_ != Life::Ready || activeRead_) { return; }
    readTicket_ = nextOperation();
    activeRead_ = transport_->read(readTicket_, readBuffer_.bytes.data(), readBuffer_.bytes.size());
    if (activeRead_->ticket.generation != generation_ || activeRead_->ticket.operation != readTicket_.operation) {
        activeRead_->status = IoStatus::Pending;
    }
}

void ChannelSession::State::completeRead(IoCompletion completion)
{
    if (!activeRead_ || completion.ticket.generation != generation_
        || completion.ticket.operation != readTicket_.operation || completion.kind != IoKind::Read
        || completion.status == IoStatus::Pending) { return; }
    activeRead_.reset();
    {
        const std::lock_guard lock(mutex_);
        if (life_ != Life::Ready) { return; }
        if (completion.status != IoStatus::Complete) {
            rejectLocked(completion.status == IoStatus::Oversize ? DiagnosticReason::Protocol
                : DiagnosticReason::Transport, completion.systemError);
            return;
        }
        if (!revalidatePeer()) { rejectLocked(DiagnosticReason::Identity); return; }
    }
    const codec::Bytes bytes{readBuffer_.bytes.data(), completion.bytes};
    Header header;
    if (codec::readHeader(bytes, header) != codec::Error::None) {
        const std::lock_guard lock(mutex_);
        rejectLocked(DiagnosticReason::Protocol);
        return;
    }
    if (header.connectionId && header.sessionId
        && (header.connectionId != connectionId_ || header.sessionId != sessionId_)) { return; }
    if (header.sequence && header.sequence < receiveSequence_) { return; }
    auto decoded = codec::decode(bytes, endpoint_.channel, peerSide());
    if (!decoded.message || header.sequence != receiveSequence_ || receiveSequence_ >= maxId
        || messageRule(header.type)->kind == MessageKind::Handshake) {
        const std::lock_guard lock(mutex_);
        rejectLocked(DiagnosticReason::Protocol);
        return;
    }
    ++receiveSequence_;
    handleFrame(decoded, bytes.size);
}

void ChannelSession::State::runReady()
{
    for (;;) {
        bool sentImmediately{};
        {
            const std::lock_guard lock(mutex_);
            if (life_ != Life::Ready) { break; }
            if (!revalidatePeer()) {
                if (activeRead_) {
                    const auto read = activeRead_->status == IoStatus::Pending ? transport_->poll(IoKind::Read) : *activeRead_;
                    if (read.ticket.generation == generation_ && read.ticket.operation == readTicket_.operation
                        && read.kind == IoKind::Read && read.status == IoStatus::Disconnected) {
                        rejectLocked(DiagnosticReason::Transport, read.systemError);
                        break;
                    }
                }
                rejectLocked(peer_ && !peer_->alive() ? DiagnosticReason::Transport : DiagnosticReason::Identity);
                break;
            }
            if (isHealth() && (!healthPermit_->valid() || !healthPermit_->instancesAlive())) {
                rejectLocked(DiagnosticReason::Binding);
                break;
            }
            if (const auto reason = lease_ ? lease_->blocked() : std::nullopt) {
                removeQueuedSnapshotsLocked();
                if (*reason != InputInvalidation::Stopped || control_ != Control::Stopping) {
                    rejectLocked(inputFailure(*reason));
                    break;
                }
            }
            expireLocked(clock_->monotonic());
            if (life_ != Life::Ready) { break; }
            if (writing_) {
                const auto result = writing_->completion.status == IoStatus::Pending
                    ? transport_->poll(IoKind::Write) : writing_->completion;
                completeWriteLocked(result);
            }
            if (life_ != Life::Ready) { break; }
            takeWriteLocked();
            if (life_ != Life::Ready) { break; }
            sentImmediately = writing_ && writing_->completion.status != IoStatus::Pending;
            if (sentImmediately) { completeWriteLocked(writing_->completion); }
        }
        schedule();

        beginRead();
        if (!activeRead_) { break; }
        const auto result = activeRead_->status == IoStatus::Pending ? transport_->poll(IoKind::Read) : *activeRead_;
        completeRead(result);
        schedule();
        std::chrono::milliseconds delay{};
        {
            const std::lock_guard lock(mutex_);
            if (life_ != Life::Ready) { break; }
            if (sentImmediately || !activeRead_ || (!writing_ && !outgoing_.empty())) { continue; }
            delay = remaining(clock_->monotonic(), nextDeadlineLocked());
        }
        transport_->wait(delay);
    }
}

void ChannelSession::State::closeWorker() noexcept
{
    {
        const std::lock_guard lock(mutex_);
        if (life_ != Life::Closing) { rejectLocked(DiagnosticReason::Protocol); }
        if (lease_ && !lease_->blocked()) { blockLocked(InputInvalidation::Disconnected); }
    }
    wake_->waitExternal();
    const auto cleanupError = transport_->cancelAndDrain();
    for (const auto id : ownedIds_) { releaseIpcId(id); }
    const std::lock_guard lock(mutex_);
    if (endpoint_.bindings) {
        if (isControl()) { endpoint_.bindings->controlClosed(generation_); }
        if (isHealth()) { endpoint_.bindings->healthClosed(generation_); }
        if (endpoint_.channel == Channel::ServiceHealth) { endpoint_.bindings->serviceHealthClosed(generation_); }
    }
    peer_.reset();
    if (writing_ && (writing_->outgoing.purpose == Purpose::Registration || writing_->outgoing.purpose == Purpose::Revocation)) {
        endpoint_.bindings->registrationWriteReclaimed(generation_, writing_->outgoing.localSerial);
    }
    writing_.reset();
    outgoing_.clear();
    incoming_.clear();
    messages_.clear();
    incomingQuota_->close();
    while (!requests_.empty()) {
        const auto item = requests_.begin();
        const auto& request = item->second;
        finishLocked(item->first, request.wireId ? RequestOutcome::Unknown : RequestOutcome::NotSent);
    }
    finishDiagnosticsLocked(cleanupError);
    life_ = Life::Closed;
    closedPending_ = true;
}

void ChannelSession::State::run() noexcept
{
    try {
        if (establish()) {
            schedule();
            runReady();
        }
    } catch (...) {
        const std::lock_guard lock(mutex_);
        rejectLocked(DiagnosticReason::Transport);
    }
    closeWorker();
    schedule();
    {
        const std::lock_guard lock(mutex_);
        workerDone_ = true;
    }
    wake_->changed.notify_all();
}

} // namespace motedeck::ipc

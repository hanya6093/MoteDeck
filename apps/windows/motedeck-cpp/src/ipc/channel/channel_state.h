#pragma once

#include "ipc/channel/channel_session.h"
#include "ipc/channel/connection_ids.h"
#include "ipc/codec/codec.h"

#include <condition_variable>
#include <deque>
#include <map>
#include <thread>
#include <vector>

namespace motedeck::ipc {

class SessionWake final {
public:
    SessionWake(std::shared_ptr<TransportSignal> signal, std::shared_ptr<DispatchWake> dispatch)
        : signal_(std::move(signal)), dispatch_(std::move(dispatch)) {}

    void worker() noexcept { if (signal_) { signal_->wake(); } }
    void consumer() noexcept;
    void resetConsumer() noexcept { scheduled_.store(false, std::memory_order_release); }
    bool quiescent() const noexcept { return !dispatch_ || dispatch_->quiescent(); }
    bool valid() const noexcept { return signal_ && dispatch_; }
    bool enterExternal() noexcept;
    void leaveExternal() noexcept;
    void retireExternal() noexcept;
    void waitExternal();
    void release() noexcept { signal_.reset(); dispatch_.reset(); }

    std::condition_variable changed;
private:
    std::shared_ptr<TransportSignal> signal_;
    std::shared_ptr<DispatchWake> dispatch_;
    std::atomic<bool> scheduled_{false};
    std::mutex externalMutex_;
    std::condition_variable externalChanged_;
    std::size_t externalUsers_{};
    bool retired_{};
};

class ControlLease final : public InputLease {
public:
    ControlLease(ReceiverSessionId id, ConnectionGeneration generation, std::weak_ptr<SessionWake> wake)
        : id_(id), generation_(generation), wake_(std::move(wake)) {}

    ReceiverSessionId receiverSessionId() const noexcept override { return id_; }
    ConnectionGeneration connectionGeneration() const noexcept override { return generation_; }
    bool permitsInput() const noexcept override;
    bool invalidate(InputInvalidation reason) const noexcept override;
    bool enable() noexcept;
    bool submitSnapshot(LocalTransport& transport, OperationTicket ticket, const std::uint8_t* bytes,
                        std::size_t size, IoCompletion& completion) noexcept;
    void seal(InputInvalidation reason) noexcept;
    std::optional<InputInvalidation> blocked() const noexcept;

private:
    friend class ReceiverBindings;
    static constexpr std::uint8_t pending = 0;
    static constexpr std::uint8_t enabled = 255;
    ReceiverSessionId id_;
    ConnectionGeneration generation_;
    std::weak_ptr<SessionWake> wake_;
    mutable std::mutex gate_;
    mutable std::atomic<std::uint8_t> status_{pending};
};

class DeliveryQuota final : public std::enable_shared_from_this<DeliveryQuota> {
public:
    explicit DeliveryQuota(ChannelLimits limits) noexcept : limits_(limits) {}
    EnqueueResult tryEnqueue(std::size_t bytes, std::shared_ptr<void>& ticket);
    bool empty() const noexcept;
    void close() noexcept;

private:
    struct Ticket;
    void release(std::size_t bytes) noexcept;

    ChannelLimits limits_;
    mutable std::mutex mutex_;
    std::size_t count_{}, bytes_{};
    bool closed_{};
};

class ChannelSession::State {
public:
    using Deadline = std::chrono::steady_clock::time_point;

    State(EndpointSpec endpoint, std::unique_ptr<LocalTransport> transport,
          std::shared_ptr<const IpcClock> clock, std::shared_ptr<IpcIdSource> ids,
          std::shared_ptr<DispatchWake> dispatch, ChannelEvents& events, ChannelLimits limits);
    ~State();

    SubmitResult open();
    std::shared_ptr<const QueryConnection> queryConnection() const noexcept;
    RequestSubmission request(Message message);
    SubmitResult reply(RequestHandle handle, Message message);
    SubmitResult publish(Message message);
    RequestSubmission registerReceiver();
    RequestSubmission unregisterReceiver();
    RequestSubmission bindStream();
    RequestSubmission requestStop();
    SubmitResult reportCleanup(const InputLease& lease, bool clean);
    SubmitResult close() noexcept;
    void dispatchPending() noexcept;
    ClosedResult waitClosed(std::chrono::milliseconds timeout);

private:
    enum class Life { Idle, Opening, Verifying, Handshaking, Ready, Closing, Closed };
    enum class Control { Unbound, Binding, Bound, Stopping };
    enum class Purpose { Normal, Registration, RegistrationReply, Revocation, RevocationReply, Bind, BindReply, Stop, StopReply };
    struct Outgoing {
        Message message;
        Purpose purpose{};
        std::uint64_t localSerial{};
        std::uint64_t replyId{};
        std::shared_ptr<const BindingView> binding;
        std::size_t bytes{};
        bool priority{};
        std::uint64_t incomingSerial{};
        Deadline replyDeadline{Deadline::max()};
        bool correlated{true};
        std::optional<TraceId> traceId;
    };

    struct Request {
        RequestHandle handle;
        MessageType reply{};
        Purpose purpose{};
        std::uint64_t wireId{};
        Deadline deadline{Deadline::max()};
        std::shared_ptr<const BindingView> binding;
        bool writtenLogged{};
        TraceId traceId{};
        TraceReservation traceReservation;
    };
    struct Incoming {
        std::uint64_t wireId{};
        MessageType reply{};
        Deadline deadline{};
        bool queued{};
        bool logged{};
        TraceId traceId{};
    };
    struct Finished {
        RequestHandle handle;
        RequestOutcome outcome{};
        std::optional<Message> reply;
        Purpose purpose{};
    };
    struct StopRead {
        std::uint64_t requestId{};
        Deadline deadline{};
        std::optional<bool> frozen;
        Deadline replyDeadline{};
        TraceId traceId{};
        bool logged{};
    };
    struct PendingWrite {
        Outgoing outgoing;
        codec::Frame frame;
        IoCompletion completion;
        OperationTicket ticket;
        Deadline deadline{};
        std::uint64_t requestId{};
        bool earlyReply{};
        TraceReservation traceReservation;
    };

    bool isControl() const noexcept;
    bool isHealth() const noexcept;
    bool creator() const noexcept;
    EndpointSide peerSide() const noexcept;
    SubmitResult admissionLocked() const noexcept;
    bool validEndpointSpec() const noexcept;
    RequestSubmission queueRequestLocked(Message message, Purpose purpose,
                                         std::shared_ptr<const BindingView> binding = {}, bool internal = false);
    bool queueLocked(Outgoing entry);
    void releaseOutgoingLocked(const Outgoing& entry) noexcept;
    std::optional<RequestOutcome> finishLocked(std::uint64_t serial, RequestOutcome outcome, std::optional<Message> reply = {});
    void blockLocked(InputInvalidation reason) noexcept;
    RequestSubmission stopLocked(bool internal);
    void rejectLocked(DiagnosticReason reason, std::uint32_t systemError = 0) noexcept;
    bool diagnosticLocked(DiagnosticEvent event, DiagnosticReason reason, std::uint32_t systemError = 0,
                          std::optional<ValidatedRequest> correlation = {});
    bool diagnoseRequestLocked(DiagnosticEvent event, std::uint64_t id, const TraceId& trace, bool local);
    void cancelUnsentLocked(Purpose purpose);
    void removeQueuedSnapshotsLocked() noexcept;

    void run() noexcept;
    bool establish();
    bool validatePrerequisites(bool beforeOpen);
    bool establishTransport(Deadline& deadline);
    bool checkCandidateLocked(Deadline deadline);
    std::optional<IoCompletion> submitCandidateIo(IoKind kind, OperationTicket ticket, Deadline deadline,
                                                  std::uint8_t* bytes = nullptr, std::size_t size = 0);
    bool doHandshake(Deadline deadline);
    bool handshakeWrite(Message message, Deadline deadline);
    std::optional<codec::DecodeResult> handshakeRead(MessageType expected, Deadline deadline);
    bool checkHandshake(const Header& header, bool first) const noexcept;
    std::optional<IoCompletion> await(IoCompletion completion, OperationTicket ticket, IoKind kind, Deadline deadline);
    std::uint64_t newId(bool requestStart);
    OperationTicket nextOperation() noexcept;
    void runReady();
    void freezeFirstStopLocked(Deadline now);
    void queueStopReplyLocked(Deadline now);
    bool queueAutomaticReplyLocked(Message value, Purpose purpose, const Header& request, Deadline deadline);
    void expireIncomingLocked(Deadline now);
    void discardRequestWriteLocked(std::uint64_t serial) noexcept;
    static DiagnosticReason inputFailure(InputInvalidation reason) noexcept;
    void closingLocked(InputInvalidation reason, DiagnosticReason cause = DiagnosticReason::None,
                       std::uint32_t systemError = 0) noexcept;
    void finishDiagnosticsLocked(std::uint32_t cleanupError) noexcept;
    Diagnostic takeDiagnosticLocked() noexcept;
    Deadline nextDeadlineLocked() const;
    void expireLocked(Deadline now);
    void takeWriteLocked();
    void completeWriteLocked(IoCompletion result);
    void beginRead();
    void completeRead(IoCompletion completion);
    void handleFrame(const codec::DecodeResult& decoded, std::size_t bytes);
    void handleRequestLocked(const Header& header, const Message& message, std::size_t bytes,
                             std::shared_ptr<const PeerProof> receiverProof, Deadline deadline);
    void handleReplyLocked(const Header& header, const Message& message);
    void handleEventLocked(const Message& message, std::size_t bytes);
    void acceptStopLocked(const Header& request);
    void acceptBindLocked(const Header& request, const BindStream& message, Deadline deadline);
    bool deliverLocked(Message value, std::size_t bytes, std::optional<RequestHandle> handle = {},
                       std::shared_ptr<const BindingView> permit = {});
    bool checkSnapshotLocked(const UsageSnapshot& value, std::optional<CaptureTicks>& previous);
    bool checkProgressLocked(const Progress& value, bool locally, std::shared_ptr<const BindingView>& permit);
    void closeWorker() noexcept;
    bool revalidatePeer() noexcept;

    bool hasCallbacksLocked() const noexcept;
    void consumeFinished(const Finished& item) noexcept;
    void schedule() noexcept;

    EndpointSpec endpoint_;
    std::unique_ptr<LocalTransport> transport_;
    std::shared_ptr<const IpcClock> clock_;
    std::shared_ptr<IpcIdSource> ids_;
    std::shared_ptr<SessionWake> wake_;
    ChannelEvents& events_;
    ChannelLimits limits_;
    std::shared_ptr<DeliveryQuota> incomingQuota_;

    mutable std::mutex mutex_;
    std::thread worker_;
    Life life_{Life::Idle};
    Control control_{Control::Unbound};
    ConnectionGeneration generation_{};
    std::shared_ptr<QueryConnection> queryConnection_;
    std::uint64_t localSerial_{}, operation_{}, connectionId_{}, sessionId_{}, handshakeId_{}, readyId_{};
    std::uint64_t sendSequence_{1}, receiveSequence_{1}, nextRequestId_{}, latestIncomingId_{};
    std::vector<std::uint64_t> ownedIds_;
    std::shared_ptr<const PeerProof> peer_;
    std::shared_ptr<ControlLease> lease_;
    std::shared_ptr<const BindingView> controlRegistration_, healthPermit_;
    std::optional<CaptureTicks> lastSentCapture_, lastReceivedCapture_;
    std::optional<Progress> lastSentProgress_, lastReceivedProgress_;
    std::uint64_t lastReceivedProgressVersion_{};
    std::optional<IoCompletion> activeRead_;
    OperationTicket readTicket_{};
    codec::Frame readBuffer_, handshakeBuffer_;
    std::optional<PendingWrite> writing_;
    std::deque<Outgoing> outgoing_;
    std::map<std::uint64_t, Request> requests_;
    std::map<std::uint64_t, Incoming> incoming_;
    std::deque<ReceivedMessage> messages_;
    std::array<Finished, 17> finished_; // Up to 16 ordinary requests and the reserved stop.
    std::size_t finishedHead_{}, finishedCount_{};
    static constexpr std::size_t diagnosticCapacity = 64;
    struct DiagnosticSlot { Diagnostic event; std::uint64_t preceding{}; };
    std::array<DiagnosticSlot, diagnosticCapacity> diagnostics_;
    std::size_t diagnosticHead_{}, diagnosticCount_{};
    std::uint64_t unavailableTail_{};
    std::optional<Diagnostic> connectDiagnostic_, disconnectDiagnostic_;
    DiagnosticReason closeCause_{DiagnosticReason::None};
    std::uint32_t closeSystemError_{};
    bool everReady_{}, preferDiagnostic_{};
    std::optional<StopRead> stopRead_;
    std::optional<bool> cleanup_;
    std::uint64_t writtenFrames_{}, acceptedFrames_{};
    std::size_t sendBytes_{}, sendCount_{}, requestSlots_{};
    RequestHandle stopCompletion_{};
    bool stopSlot_{}, stopReplySlot_{}, stoppedConfirmed_{}, stopReceived_{};
    bool readyPending_{}, invalidationDelivered_{}, closedPending_{}, closedDelivered_{}, dispatching_{}, workerDone_{};
};

} // namespace motedeck::ipc

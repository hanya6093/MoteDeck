#pragma once

#include "ipc/channel/receiver_bindings.h"

#include <atomic>
#include <utility>

namespace motedeck::ipc {

enum class SubmitResult { Queued, NotReady, Invalid, Busy, Closing, AlreadyConfirmed, OpeningCancelled };
enum class ClosedResult { Complete, Timeout };
enum class EnqueueResult { Accepted, Full, Closed };
enum class DiagnosticEvent { Connect, Request, Reply, Reject, Disconnect, CorrelationUnavailable };
enum class DiagnosticResult { Succeeded, Rejected, Failed };
enum class DiagnosticReason { None, Identity, Protocol, Timeout, Transport, Capacity, Clock, Binding, Closed, TraceUnavailable };

struct EndpointSpec {
    ProcessRole role{};
    Channel channel{};
    EndpointSide side{};
    std::optional<ProcessInstance> expectedPeer;
    std::shared_ptr<ReceiverBindings> bindings;
};

struct ChannelLimits {
    std::size_t messageCount{64};
    std::size_t messageBytes{65536};
    std::size_t requestCount{16};
    std::chrono::milliseconds budget{5000};
};

struct RequestHandle {
    ConnectionGeneration connection{};
    std::uint64_t serial{};
    bool incoming{};
    bool internal{};
};

struct RequestSubmission {
    SubmitResult result{SubmitResult::Invalid};
    RequestHandle handle{};
};

struct ValidatedRequest {
    Channel channel{};
    ProcessRole initiator{};
    std::uint64_t requestId{};
    TraceId traceId{};
};

struct Diagnostic {
    DiagnosticEvent event{};
    DiagnosticResult result{};
    DiagnosticReason reason{};
    std::uint32_t systemError{};
    std::optional<ValidatedRequest> correlation;
    std::uint64_t writtenFrames{};
    std::uint64_t acceptedFrames{};
};

class CapacityReceipt final {
public:
    CapacityReceipt() = default;
    explicit CapacityReceipt(std::shared_ptr<void> reservation) noexcept : reservation_(std::move(reservation)) {}
    CapacityReceipt(const CapacityReceipt&) = delete;
    CapacityReceipt& operator=(const CapacityReceipt&) = delete;
    CapacityReceipt(CapacityReceipt&&) noexcept = default;
    CapacityReceipt& operator=(CapacityReceipt&&) noexcept = default;
    void release() noexcept { reservation_.reset(); }
private:
    std::shared_ptr<void> reservation_;
};

struct ReceivedMessage {
    ConnectionGeneration connection{};
    Message value;
    std::optional<RequestHandle> request;
    std::shared_ptr<const InputLease> inputLease;
    std::shared_ptr<const BindingView> progressPermit;
    CapacityReceipt capacity;
};

class DispatchWake {
public:
    virtual ~DispatchWake() = default;
    // Post one wake to the owner thread without calling dispatchPending inline.
    virtual void scheduleDispatch() noexcept = 0;
    // Report whether all previously posted runs have exited.
    virtual bool quiescent() const noexcept = 0;
};

class ChannelEvents {
public:
    virtual ~ChannelEvents() = default;
    virtual void onReady(ConnectionGeneration connection, std::shared_ptr<const InputLease> lease) noexcept = 0;
    virtual void onMessage(ReceivedMessage value) noexcept = 0;
    virtual void onRequestFinished(RequestHandle handle, RequestOutcome outcome, std::optional<Message> reply) noexcept = 0;
    virtual void onInputInvalidated(ConnectionGeneration connection, std::shared_ptr<const InputLease> lease,
                                    InputInvalidation reason) noexcept = 0;
    virtual void onClosed(ConnectionGeneration connection) noexcept = 0;
    virtual void onDiagnostic(ConnectionGeneration connection, Diagnostic diagnostic) noexcept = 0;
};

class QueryConnection;

class ChannelSession final {
public:
    ChannelSession(EndpointSpec endpoint, std::unique_ptr<LocalTransport> transport,
                   std::shared_ptr<const IpcClock> clock, std::shared_ptr<IpcIdSource> ids,
                   std::shared_ptr<DispatchWake> dispatchWake, ChannelEvents& events,
                   ChannelLimits limits = {});
    ~ChannelSession();

    ChannelSession(const ChannelSession&) = delete;
    ChannelSession& operator=(const ChannelSession&) = delete;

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
    // The manager must keep the session alive until the owner drains callbacks and this returns Complete.
    ClosedResult waitClosed(std::chrono::milliseconds timeout = std::chrono::seconds(5));

private:
    friend class QueryConnection;
    class State;
    std::unique_ptr<State> state_;
};

enum class QueryConnectionState : std::uint8_t { Opening, Active, Retired };

class QueryConnection final {
public:
    QueryConnection(const QueryConnection&) = delete;
    QueryConnection& operator=(const QueryConnection&) = delete;

    Channel channel() const noexcept { return channel_; }
    ConnectionGeneration generation() const noexcept { return generation_; }
    QueryConnectionState state() const noexcept { return state_.load(std::memory_order_acquire); }
    bool active() const noexcept { return state() == QueryConnectionState::Active; }

private:
    friend class ChannelSession::State;
    static_assert(std::atomic<QueryConnectionState>::is_always_lock_free);

    QueryConnection(Channel channel, ConnectionGeneration generation) noexcept
        : channel_(channel), generation_(generation) {}

    const Channel channel_;
    const ConnectionGeneration generation_;
    std::atomic<QueryConnectionState> state_{QueryConnectionState::Opening};
};

} // namespace motedeck::ipc

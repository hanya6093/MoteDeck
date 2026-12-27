#pragma once

#include <array>
#include <atomic>
#include <mutex>

#include "app/process/ipc_log_adapter.h"
#include "platform/windows/ipc/windows_ipc.h"
#include "platform/windows/process/entry_signal.h"
#include "platform/windows/process/known_peer.h"

namespace motedeck::app {

class RoleRuntime;
class EndpointOwner;

enum class Presence { Unknown, Absent, Present };
enum class Reception { Unknown, Stopped, Receiving };
enum class QueryStep { None, Management, Settings, Complete };

struct ServicePresence {
    std::uint64_t version{};
    Presence value = Presence::Unknown;
    std::shared_ptr<const windows::KnownPeer> instance;
};

struct ReceptionState {
    std::uint64_t version{};
    Reception value = Reception::Unknown;
};

struct AttachEvidence {
    std::shared_ptr<const windows::KnownPeer> watchdog;
    std::shared_ptr<const windows::KnownPeer> service;
    bool noService = false;
};

struct QueryView {
    static constexpr std::uint64_t MaxRound = UINT64_MAX >> 8;
    std::uint64_t round{};
    QueryStep step{};
    std::optional<bool> servicePresent;
    std::optional<bool> receiving;
    bool finished = false;

    std::uint64_t publication() const noexcept;
};

enum class RuntimeAdmission { Queued, Busy, NotReady, Invalid };
enum class EndpointPhase { Opened, Ready, Closed, Reclaimed };

class RuntimeOwner {
public:
    virtual ~RuntimeOwner() = default;
    virtual std::optional<ipc::WindowsIpc> makeEndpoint(ProcessRole role, ipc::Channel channel,
                                                        ipc::EndpointSide side) = 0;
    virtual AttachEvidence attachEvidence() { return {}; }
    virtual ServicePresence servicePresence() noexcept { return {}; }
    virtual ReceptionState receptionState() noexcept { return {}; }
    virtual void runtimeAvailable(RoleRuntime&) noexcept {}
    virtual void endpointChanged(ipc::Channel, EndpointPhase) noexcept {}
    virtual void requestCompleted(ipc::Channel, ipc::RequestOutcome) noexcept {}
    virtual void queryCompleted(QueryView) noexcept {}
};

// Each entry links only its own behavior. All callbacks below run on the role thread.
class RoleBehavior {
public:
    virtual ~RoleBehavior() = default;
    virtual bool attach(RoleRuntime& runtime, AttachEvidence evidence) = 0;
    virtual void beginQuery(RoleRuntime&) noexcept {}
    virtual void ready(RoleRuntime&, EndpointOwner&) noexcept {}
    virtual void message(RoleRuntime&, EndpointOwner&, ipc::ReceivedMessage) noexcept {}
    virtual void requestFinished(RoleRuntime&, EndpointOwner&, ipc::RequestHandle,
                                 ipc::RequestOutcome, std::optional<ipc::Message>) noexcept {}
    virtual void closed(RoleRuntime&, EndpointOwner&) noexcept {}
    virtual void stopping(RoleRuntime&) noexcept {}
};

class EndpointOwner final : private ipc::ChannelEvents {
public:
    EndpointOwner(RoleRuntime& runtime, ipc::Channel channel, diagnostics::EventSink sink, IpcLogContext& logContext);
    ~EndpointOwner();

    ipc::Channel channel() const noexcept { return channel_; }
    ipc::ConnectionGeneration generation() const noexcept { return generation_; }
    bool closed() const noexcept { return closed_; }
    bool ready() const noexcept;
    ipc::RequestSubmission request(ipc::Message message) noexcept;
    void reply(ipc::RequestHandle handle, ipc::Message message) noexcept;
    void rejectedSubmission(ipc::SubmitResult result) noexcept;
    void unconfirmed() noexcept;

private:
    class Wake;
    friend class RoleRuntime;

    bool dispatch() noexcept;
    bool matches(ipc::ConnectionGeneration generation) noexcept;
    void close() noexcept;
    void onReady(ipc::ConnectionGeneration generation, std::shared_ptr<const InputLease>) noexcept override;
    void onMessage(ipc::ReceivedMessage message) noexcept override;
    void onRequestFinished(ipc::RequestHandle handle, ipc::RequestOutcome outcome,
                           std::optional<ipc::Message> reply) noexcept override;
    void onInputInvalidated(ipc::ConnectionGeneration, std::shared_ptr<const InputLease>,
                            InputInvalidation) noexcept override;
    void onClosed(ipc::ConnectionGeneration generation) noexcept override;
    void onDiagnostic(ipc::ConnectionGeneration generation, ipc::Diagnostic diagnostic) noexcept override;

    RoleRuntime& runtime_;
    const ipc::Channel channel_;
    IpcLogAdapter log_;
    std::shared_ptr<const windows::KnownPeer> known_;
    std::shared_ptr<const ipc::PeerProof> proof_;
    std::shared_ptr<Wake> wake_;
    std::unique_ptr<ipc::ChannelSession> session_;
    ipc::ConnectionGeneration generation_{};
    std::atomic<bool> reclaim_{false};
    std::atomic<bool> reclaimed_{false};
    bool ready_ = false;
    bool closed_ = false;
};

class RoleRuntime final {
public:
    RoleRuntime(ProcessRole role, RuntimeOwner& owner, std::unique_ptr<RoleBehavior> behavior,
                diagnostics::EventSink sink, const std::atomic<bool>& stopping, windows::EntrySignal& managerWake);
    ~RoleRuntime();

    bool start() noexcept;
    RuntimeAdmission attach() noexcept;
    RuntimeAdmission query() noexcept;
    QueryView queryView() const noexcept;

    // Role thread only.
    ipc::SubmitResult open(ipc::Channel channel, std::shared_ptr<const windows::KnownPeer> known = {}) noexcept;
    EndpointOwner* endpoint(ipc::Channel channel) noexcept;
    RuntimeOwner& owner() noexcept { return owner_; }
    bool verifiedService(const windows::KnownPeer& instance) const noexcept;
    void publishQuery(QueryView view, bool completed) noexcept;

    // Manager thread only.
    void stop() noexcept;
    void reclaim() noexcept;
    void join() noexcept;
    bool failed() const noexcept { return failed_.load(std::memory_order_acquire); }
    bool done() const noexcept { return done_.load(std::memory_order_acquire); }
    bool usedIpc() const noexcept { return opened_.load(std::memory_order_acquire); }
    std::uint64_t diagnosticLosses() const noexcept { return logContext_.losses(); }

private:
    friend class EndpointOwner;
    bool stopping() const noexcept;
    void run() noexcept;
    void takeAttach() noexcept;
    void retireEndpoints() noexcept;
    bool dispatchEndpoints() noexcept;
    void removeReclaimed() noexcept;

    const ProcessRole role_;
    RuntimeOwner& owner_;
    std::unique_ptr<RoleBehavior> behavior_;
    diagnostics::EventSink sink_;
    IpcLogContext logContext_;
    std::shared_ptr<ipc::ReceiverBindings> bindings_;
    std::shared_ptr<const ipc::PeerProof> serviceProof_;
    const std::atomic<bool>& processStopping_;
    windows::EntrySignal& managerWake_;
    windows::EntrySignal roleWake_;
    std::thread dispatchThread_;
    std::mutex endpointMutex_;
    std::array<std::shared_ptr<EndpointOwner>, 3> endpoints_{};
    std::size_t nextEndpoint_ = 0;
    std::atomic<std::uint64_t> queryView_{0};
    std::atomic<bool> attachPending_{true};
    enum class QueryWork { Idle, Requested, Starting, Running, Stopped };
    std::atomic<QueryWork> queryWork_{QueryWork::Idle};
    std::atomic<bool> attached_{false};
    std::atomic<bool> stopped_{false};
    std::atomic<bool> failed_{false};
    std::atomic<bool> done_{false};
    std::atomic<bool> opened_{false};
};

} // namespace motedeck::app

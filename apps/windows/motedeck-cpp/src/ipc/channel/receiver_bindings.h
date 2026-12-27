#pragma once

#include "ipc/transport/local_transport.h"

#include <atomic>
#include <mutex>

namespace motedeck::ipc {

class ReceiverBindings;
class ControlLease;
class SessionWake;
class RegistrationEvidence;
class ReceiverRecoveryOwner;
class ChannelSession;

enum class RequestOutcome { Replied, NotSent, Unknown };
enum class ReservationRelease { Invalid, Busy, NotPermitted, Released };

class BindingView final {
public:
    std::uint64_t version() const noexcept { return version_; }
    ReceiverSessionId session() const noexcept { return session_; }
    ProcessInstance service() const noexcept { return service_; }
    ProcessInstance receiver() const noexcept { return receiver_; }
    const EntityKey& entity() const noexcept { return entity_; }
    ConnectionGeneration registrationConnection() const noexcept { return registrationConnection_; }
    ConnectionGeneration controlConnection() const noexcept { return controlConnection_; }
    ConnectionGeneration healthConnection() const noexcept { return healthConnection_; }
    ConnectionGeneration unconfirmedRecoveryConnection() const noexcept { return unconfirmedRecoveryConnection_; }
    bool valid() const noexcept { return valid_.load(std::memory_order_acquire); }
    bool instancesAlive() const noexcept;

private:
    friend class ReceiverBindings;
    std::uint64_t version_{};
    ReceiverSessionId session_{};
    ProcessInstance service_{}, receiver_{};
    EntityKey entity_{};
    ConnectionGeneration registrationConnection_{}, controlConnection_{}, healthConnection_{};
    ConnectionGeneration unconfirmedRecoveryConnection_{};
    std::weak_ptr<RegistrationEvidence> evidence_;
    bool requiresEvidence_{};
    std::weak_ptr<const InputLease> controlLease_;
    bool requiresControl_{};
    std::atomic<bool> valid_{true};
};

class ReceiverBindings final {
public:
    explicit ReceiverBindings(ProcessRole owner) noexcept : owner_(owner) {}
    ~ReceiverBindings();

    bool reserve(IpcIdSource& ids, EntityKey entity, ProcessInstance service, ProcessInstance receiver);
    std::shared_ptr<const BindingView> reserved() const;
    std::shared_ptr<const BindingView> registered() const;
    std::shared_ptr<const BindingView> pendingRevocation() const;
    ReservationRelease releaseUnregistered(const BindingView& reservation);
    void confirmLocalCleanup(ReceiverSessionId session);

private:
    friend class ChannelSession;
    friend class ReceiverRecoveryOwner;
    enum class RegistrationAdmission { Committed, Busy, Invalid };
    RegistrationAdmission beginRegistration(const BindingView& view, ConnectionGeneration connection,
                                            std::uint64_t serial, bool revoke, std::weak_ptr<SessionWake> wake);
    bool hasRegistrationWork() const;
    RequestOutcome completeRegistration(ConnectionGeneration connection, std::uint64_t serial,
                                        RequestOutcome outcome, std::optional<bool> accepted);
    bool recoveryStale(ConnectionGeneration connection, std::uint64_t serial) const;
    bool submitRegistration(ConnectionGeneration connection, std::uint64_t serial, LocalTransport& transport,
                            OperationTicket ticket, const std::uint8_t* bytes, std::size_t size, IoCompletion& completion);
    void registrationWriteReclaimed(ConnectionGeneration connection, std::uint64_t serial);
    void releaseRegistrationCompletion(ConnectionGeneration connection, std::uint64_t serial);
    bool acceptRegistration(ReceiverSessionId session, std::shared_ptr<const PeerProof> service,
                            std::shared_ptr<const PeerProof> receiver, ConnectionGeneration connection);

    bool beginControl(const BindingView& registration, ConnectionGeneration connection, std::weak_ptr<SessionWake> wake);
    bool submitBind(const BindingView& registration, ConnectionGeneration connection, LocalTransport& transport,
                    OperationTicket ticket, const std::uint8_t* bytes, std::size_t size, IoCompletion& completion);
    bool allowBound(const BindingView& registration, ConnectionGeneration connection, std::shared_ptr<ControlLease> lease);
    bool controlHandshakeReady(const BindingView& registration, ConnectionGeneration connection);
    bool controlPermitLost(ConnectionGeneration connection) const;
    std::unique_lock<std::mutex> lockControlCandidate(ConnectionGeneration connection);
    bool acceptBinding(ReceiverSessionId session, EntityKey entity, ProcessInstance service,
                       ProcessInstance receiver, ConnectionGeneration control);
    void controlReady(ConnectionGeneration control, std::shared_ptr<const InputLease> lease);
    void controlBlocked(ConnectionGeneration control);
    void controlClosed(ConnectionGeneration control);

    std::shared_ptr<const BindingView> healthPermit(ProcessInstance receiver, ReceiverSessionId session,
                                                    ConnectionGeneration health);
    std::shared_ptr<const BindingView> healthPermit(ConnectionGeneration health) const;
    void healthClosed(ConnectionGeneration health);
    void serviceHealthClosed(ConnectionGeneration health);

    bool mayUnregister(const BindingView& view) const;
    bool acceptRevocation(ReceiverSessionId session, ProcessInstance service, ConnectionGeneration connection);
    void confirmRemoteCleanup(ReceiverSessionId session);
    bool authorizeRecovery(const BindingView& verified);
    bool confirmRecoveredCleanup(const BindingView& verified);
    bool workMatchesLocked(ConnectionGeneration connection, std::uint64_t serial) const noexcept;
    bool liveControlLocked(const ControlLease& lease) const noexcept;
    void reapRegistrationLocked();
    bool recoveryValidLocked(const ControlLease& lease) const noexcept;
    enum class Registration { None, Active, Suspended, Revoked };
    void publishLocked(bool registrationChanged = true);
    bool matchesLocked(const BindingView& view) const noexcept;
    void finishLocked();
    void retireEvidenceLocked();

    ProcessRole owner_;
    mutable std::mutex mutex_;
    std::uint64_t version_{};
    ReceiverSessionId session_{};
    ProcessInstance service_{}, receiver_{};
    EntityKey entity_{};
    Registration registration_{Registration::None};
    ConnectionGeneration serviceHealth_{}, control_{}, receiverHealth_{};
    bool controlEntered_{}, controlEstablished_{}, controlSubmitted_{}, controlReady_{}, controlClosed_{true};
    bool controlPermitLost_{}, remoteClean_{}, localClean_{}, revocationAttempted_{};
    std::weak_ptr<const BindingView> recoveryAuthorization_;
    std::weak_ptr<ControlLease> recoveryLease_;
    ConnectionGeneration uncertainRecovery_{};
    std::shared_ptr<RegistrationEvidence> evidence_;
    std::weak_ptr<SessionWake> controlWake_;
    std::weak_ptr<const InputLease> controlLease_;
    enum class FirstResult { Unsubmitted, NotSent, Refused, RemoteResponsibility };
    struct RegistrationWork {
        ConnectionGeneration connection;
        std::uint64_t serial;
        bool recovery;
        bool revoke;
        bool terminal{};
        bool writePending{};
        bool writeSubmitted{};
        bool completionReleased{};
        std::shared_ptr<const BindingView> view;
        std::weak_ptr<ControlLease> lease;
        std::weak_ptr<SessionWake> wake;
    };
    FirstResult first_{FirstResult::Unsubmitted};
    std::optional<RegistrationWork> work_;
    std::shared_ptr<BindingView> view_, registrationView_, reservation_;
};

} // namespace motedeck::ipc

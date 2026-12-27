#include "ipc/channel/receiver_bindings.h"
#include "ipc/channel/channel_state.h"
#include "ipc/channel/connection_ids.h"

#include <limits>
#include <utility>

namespace motedeck::ipc {
namespace {

void notifyWorker(const std::shared_ptr<SessionWake>& wake) noexcept
{
    if (wake && wake->enterExternal()) {
        wake->worker();
        wake->leaveExternal();
    }
}

} // namespace

class RegistrationEvidence final {
public:
    RegistrationEvidence(std::shared_ptr<const PeerProof> service, std::shared_ptr<const PeerProof> receiver)
        : service_(std::move(service)), receiver_(std::move(receiver)) {}

    bool alive() const noexcept
    {
        const std::lock_guard lock(mutex_);
        return service_ && receiver_ && service_->alive() && receiver_->alive();
    }

    void retire() noexcept
    {
        const std::lock_guard lock(mutex_);
        service_.reset();
        receiver_.reset();
    }
private:
    mutable std::mutex mutex_;
    std::shared_ptr<const PeerProof> service_, receiver_;
};

bool BindingView::instancesAlive() const noexcept
{
    if (requiresControl_) {
        const auto control = controlLease_.lock();
        if (!control || !control->permitsInput()) { return false; }
    }
    if (!requiresEvidence_) { return valid(); }
    const auto evidence = evidence_.lock();
    return valid() && evidence && evidence->alive() && valid();
}

ReceiverBindings::~ReceiverBindings()
{
    if (view_) { view_->valid_.store(false, std::memory_order_release); }
    if (registrationView_) { registrationView_->valid_.store(false, std::memory_order_release); }
    retireEvidenceLocked();
    if (owner_ == ProcessRole::Service && session_) { releaseIpcId(session_); }
}

void ReceiverBindings::publishLocked(bool registrationChanged)
{
    if (view_) { view_->valid_.store(false, std::memory_order_release); }
    view_.reset();
    if (registrationChanged && registrationView_) {
        registrationView_->valid_.store(false, std::memory_order_release);
        registrationView_.reset();
    }
    if (!session_ || version_ == std::numeric_limits<std::uint64_t>::max()) { return; }
    auto next = std::make_shared<BindingView>();
    next->version_ = ++version_;
    next->session_ = session_;
    next->service_ = service_;
    next->receiver_ = receiver_;
    next->entity_ = entity_;
    next->registrationConnection_ = serviceHealth_;
    next->controlConnection_ = control_;
    next->healthConnection_ = receiverHealth_;
    next->unconfirmedRecoveryConnection_ = uncertainRecovery_;
    next->evidence_ = evidence_;
    next->requiresEvidence_ = owner_ == ProcessRole::Watchdog;
    next->controlLease_ = controlLease_;
    next->requiresControl_ = owner_ == ProcessRole::Receiver;
    if (registrationChanged && owner_ == ProcessRole::Watchdog && registration_ == Registration::Active) {
        auto registration = std::make_shared<BindingView>();
        registration->version_ = next->version_;
        registration->session_ = next->session_;
        registration->service_ = next->service_;
        registration->receiver_ = next->receiver_;
        registration->registrationConnection_ = next->registrationConnection_;
        registration->evidence_ = evidence_;
        registration->requiresEvidence_ = true;
        registrationView_ = std::move(registration);
    }
    view_ = std::move(next);
}

bool ReceiverBindings::matchesLocked(const BindingView& view) const noexcept
{
    return session_ == view.session() && service_ == view.service() && receiver_ == view.receiver()
        && entity_ == view.entity();
}

bool ReceiverBindings::reserve(IpcIdSource& ids, EntityKey entity, ProcessInstance service,
                               ProcessInstance receiver)
{
    if (owner_ != ProcessRole::Service || !validEntity(entity)
        || !service.valid() || !receiver.valid()) { return false; }
    const auto session = claimIpcId(ids, false, {});
    if (!session) { return false; }
    const std::lock_guard lock(mutex_);
    if (session_ || version_ == std::numeric_limits<std::uint64_t>::max()) {
        releaseIpcId(session);
        return false;
    }
    session_ = session;
    entity_ = entity;
    service_ = service;
    receiver_ = receiver;
    publishLocked();
    reservation_ = view_;
    return true;
}

std::shared_ptr<const BindingView> ReceiverBindings::reserved() const
{
    const std::lock_guard lock(mutex_);
    if (owner_ != ProcessRole::Service || registration_ == Registration::Revoked || uncertainRecovery_
        || (registration_ == Registration::Suspended && recoveryAuthorization_.lock() != view_)) { return {}; }
    return view_;
}

std::shared_ptr<const BindingView> ReceiverBindings::registered() const
{
    const std::lock_guard lock(mutex_);
    return registration_ == Registration::Active
        ? (owner_ == ProcessRole::Watchdog ? registrationView_ : view_) : nullptr;
}

std::shared_ptr<const BindingView> ReceiverBindings::pendingRevocation() const
{
    const std::lock_guard lock(mutex_);
    return view_;
}

ReservationRelease ReceiverBindings::releaseUnregistered(const BindingView& reservation)
{
    const std::lock_guard lock(mutex_);
    if (owner_ != ProcessRole::Service || reservation_.get() != &reservation || !matchesLocked(reservation)) {
        return ReservationRelease::Invalid;
    }
    if (work_) { return ReservationRelease::Busy; }
    if (first_ == FirstResult::RemoteResponsibility || registration_ == Registration::Active
        || controlEntered_ || !recoveryAuthorization_.expired()) { return ReservationRelease::NotPermitted; }
    localClean_ = true;
    registration_ = Registration::Revoked;
    finishLocked();
    publishLocked();
    return ReservationRelease::Released;
}

bool ReceiverBindings::hasRegistrationWork() const
{
    const std::lock_guard lock(mutex_);
    return work_.has_value();
}

ReceiverBindings::RegistrationAdmission ReceiverBindings::beginRegistration(const BindingView& view,
    ConnectionGeneration connection, std::uint64_t serial, bool revoke, std::weak_ptr<SessionWake> wake)
{
    const std::lock_guard lock(mutex_);
    if (work_) { return RegistrationAdmission::Busy; }
    if (owner_ != ProcessRole::Service || uncertainRecovery_ || view_.get() != &view || !view.valid()) {
        return RegistrationAdmission::Invalid;
    }
    const auto hasRemote = first_ == FirstResult::RemoteResponsibility;
    const auto recovery = hasRemote && !revoke;
    std::shared_ptr<ControlLease> lease;
    std::unique_lock<std::mutex> leaseLock;
    if (revoke) {
        if (!hasRemote || revocationAttempted_ || serviceHealth_ != connection || registration_ == Registration::Revoked
            || (controlEstablished_ && !remoteClean_) || (controlEntered_ && !controlEstablished_ && !controlClosed_)) {
            return RegistrationAdmission::Invalid;
        }
    } else if (recovery) {
        lease = recoveryLease_.lock();
        if (!lease || recoveryAuthorization_.lock() != view_) { return RegistrationAdmission::Invalid; }
        leaseLock = std::unique_lock(lease->gate_);
        if (!liveControlLocked(*lease)) { return RegistrationAdmission::Invalid; }
    } else if (first_ != FirstResult::Unsubmitted) {
        return RegistrationAdmission::Invalid;
    }

    work_.emplace(RegistrationWork{connection, serial, recovery, revoke, false, false, false, false,
                                    view_, lease, std::move(wake)});
    if (revoke) { revocationAttempted_ = true; }
    if (recovery) { recoveryAuthorization_.reset(); }
    return RegistrationAdmission::Committed;
}

bool ReceiverBindings::workMatchesLocked(ConnectionGeneration connection, std::uint64_t serial) const noexcept
{
    return work_ && work_->connection == connection && work_->serial == serial;
}

bool ReceiverBindings::liveControlLocked(const ControlLease& lease) const noexcept
{
    return registration_ == Registration::Suspended && controlReady_ && !controlClosed_ && !localClean_
        && !remoteClean_ && lease.receiverSessionId() == session_ && lease.connectionGeneration() == control_
        && lease.permitsInput();
}

bool ReceiverBindings::recoveryValidLocked(const ControlLease& lease) const noexcept
{
    return !uncertainRecovery_ && work_->view == view_ && work_->view->valid() && liveControlLocked(lease);
}

bool ReceiverBindings::recoveryStale(ConnectionGeneration connection, std::uint64_t serial) const
{
    const std::lock_guard lock(mutex_);
    if (!workMatchesLocked(connection, serial) || work_->terminal || !work_->recovery) { return false; }
    const auto lease = work_->lease.lock();
    if (!lease) { return true; }
    const std::lock_guard leaseLock(lease->gate_);
    return !recoveryValidLocked(*lease);
}

bool ReceiverBindings::submitRegistration(ConnectionGeneration connection, std::uint64_t serial,
    LocalTransport& transport, OperationTicket ticket, const std::uint8_t* bytes, std::size_t size,
    IoCompletion& completion)
{
    const std::lock_guard lock(mutex_);
    if (!workMatchesLocked(connection, serial) || work_->terminal || work_->writeSubmitted
        || work_->view != view_ || !work_->view->valid()) { return false; }
    auto lease = work_->lease.lock();
    std::unique_lock<std::mutex> leaseLock;
    if (work_->recovery) {
        if (!lease) { return false; }
        leaseLock = std::unique_lock(lease->gate_);
        if (!recoveryValidLocked(*lease)) { return false; }
    }
    completion = transport.write(ticket, bytes, size);
    work_->writeSubmitted = work_->writePending = true;
    return true;
}

RequestOutcome ReceiverBindings::completeRegistration(ConnectionGeneration connection, std::uint64_t serial,
                                                       RequestOutcome outcome, std::optional<bool> accepted)
{
    const std::lock_guard lock(mutex_);
    if (!workMatchesLocked(connection, serial) || work_->terminal) { return RequestOutcome::Unknown; }
    work_->terminal = true;
    std::shared_ptr<ControlLease> lease;
    std::unique_lock<std::mutex> leaseLock;
    if (work_->recovery && outcome == RequestOutcome::Replied) {
        lease = work_->lease.lock();
        if (lease) { leaseLock = std::unique_lock(lease->gate_); }
        if (!lease || !recoveryValidLocked(*lease)) {
            outcome = RequestOutcome::Unknown;
            accepted.reset();
        }
    }
    if (work_->revoke) {
        registration_ = accepted.value_or(false) ? Registration::Revoked : Registration::Suspended;
    } else if (work_->recovery) {
        if (accepted.value_or(false)) {
            serviceHealth_ = connection;
            registration_ = Registration::Active;
        } else if (work_->writeSubmitted && outcome == RequestOutcome::Unknown) {
            uncertainRecovery_ = connection;
        }
    } else if (outcome == RequestOutcome::NotSent) {
        first_ = FirstResult::NotSent;
    } else if (accepted == false) {
        first_ = FirstResult::Refused;
    } else {
        first_ = FirstResult::RemoteResponsibility;
        serviceHealth_ = connection;
        registration_ = accepted.value_or(false) ? Registration::Active : Registration::Suspended;
    }
    publishLocked();
    return outcome;
}

void ReceiverBindings::reapRegistrationLocked()
{
    if (!work_->terminal || work_->writePending || !work_->completionReleased) { return; }
    work_.reset();
    finishLocked();
    if (!session_) { publishLocked(); }
}

void ReceiverBindings::releaseRegistrationCompletion(ConnectionGeneration connection, std::uint64_t serial)
{
    const std::lock_guard lock(mutex_);
    if (!workMatchesLocked(connection, serial) || !work_->terminal) { return; }
    work_->completionReleased = true;
    reapRegistrationLocked();
}

void ReceiverBindings::registrationWriteReclaimed(ConnectionGeneration connection, std::uint64_t serial)
{
    const std::lock_guard lock(mutex_);
    if (!workMatchesLocked(connection, serial)) { return; }
    work_->writePending = false;
    reapRegistrationLocked();
}

bool ReceiverBindings::acceptRegistration(ReceiverSessionId session, std::shared_ptr<const PeerProof> service,
                                           std::shared_ptr<const PeerProof> receiver, ConnectionGeneration connection)
{
    if (owner_ != ProcessRole::Watchdog || !session || !service || !receiver
        || !service->alive() || !receiver->alive()) { return false; }
    const auto serviceId = service->instance();
    const auto receiverId = receiver->instance();
    const std::lock_guard lock(mutex_);
    if (session_ && (registration_ != Registration::Suspended || session_ != session
                     || service_ != serviceId || receiver_ != receiverId)) { return false; }
    session_ = session;
    service_ = serviceId;
    receiver_ = receiverId;
    retireEvidenceLocked();
    evidence_ = std::make_shared<RegistrationEvidence>(std::move(service), std::move(receiver));
    registration_ = Registration::Active;
    serviceHealth_ = connection;
    receiverHealth_ = 0;
    publishLocked();
    return true;
}

bool ReceiverBindings::beginControl(const BindingView& registration, ConnectionGeneration connection,
                                    std::weak_ptr<SessionWake> wake)
{
    const std::lock_guard lock(mutex_);
    if (owner_ != ProcessRole::Service || registration_ != Registration::Active
        || view_.get() != &registration || control_) { return false; }
    control_ = connection;
    controlWake_ = std::move(wake);
    controlEntered_ = true;
    controlClosed_ = false;
    publishLocked();
    return true;
}

bool ReceiverBindings::submitBind(const BindingView& registration, ConnectionGeneration connection,
                                  LocalTransport& transport, OperationTicket ticket, const std::uint8_t* bytes,
                                  std::size_t size, IoCompletion& completion)
{
    const std::lock_guard lock(mutex_);
    if (owner_ != ProcessRole::Service || registration_ != Registration::Active
        || !view_ || view_.get() != &registration || control_ != connection || controlClosed_
        || controlSubmitted_) { return false; }
    completion = transport.write(ticket, bytes, size);
    controlSubmitted_ = true;
    return true;
}

bool ReceiverBindings::controlHandshakeReady(const BindingView& registration, ConnectionGeneration connection)
{
    const std::lock_guard lock(mutex_);
    if (owner_ != ProcessRole::Service || registration_ != Registration::Active || view_.get() != &registration
        || control_ != connection || controlClosed_) { return false; }
    controlEstablished_ = true;
    return true;
}

bool ReceiverBindings::allowBound(const BindingView& registration, ConnectionGeneration connection,
                                  std::shared_ptr<ControlLease> lease)
{
    const std::lock_guard lock(mutex_);
    if (owner_ != ProcessRole::Service || registration_ != Registration::Active || view_.get() != &registration
        || control_ != connection || !controlSubmitted_ || controlClosed_ || controlPermitLost_ || !lease->enable()) { return false; }
    controlReady_ = true;
    recoveryLease_ = std::move(lease);
    publishLocked();
    return true;
}

bool ReceiverBindings::controlPermitLost(ConnectionGeneration connection) const
{
    const std::lock_guard lock(mutex_);
    return control_ == connection && controlPermitLost_;
}

std::unique_lock<std::mutex> ReceiverBindings::lockControlCandidate(ConnectionGeneration connection)
{
    std::unique_lock lock(mutex_);
    if (control_ != connection || controlPermitLost_ || controlClosed_ || controlEstablished_
        || registration_ != Registration::Active) {
        lock.unlock();
    }
    return lock;
}

bool ReceiverBindings::acceptBinding(ReceiverSessionId session, EntityKey entity, ProcessInstance service,
                                     ProcessInstance receiver, ConnectionGeneration control)
{
    if (owner_ != ProcessRole::Receiver || !session || !validEntity(entity)) { return false; }
    const std::lock_guard lock(mutex_);
    if (session_) { return false; }
    session_ = session;
    entity_ = entity;
    service_ = service;
    receiver_ = receiver;
    control_ = control;
    controlClosed_ = false;
    registration_ = Registration::Active;
    publishLocked();
    return true;
}

void ReceiverBindings::controlReady(ConnectionGeneration control, std::shared_ptr<const InputLease> lease)
{
    const std::lock_guard lock(mutex_);
    if (control_ != control || controlClosed_) { return; }
    controlReady_ = true;
    controlLease_ = std::move(lease);
    publishLocked();
}

void ReceiverBindings::controlBlocked(ConnectionGeneration control)
{
    std::shared_ptr<SessionWake> wake;
    {
        const std::lock_guard lock(mutex_);
        if (control_ != control || !controlReady_) { return; }
        controlReady_ = false;
        receiverHealth_ = 0;
        recoveryAuthorization_.reset();
        if (work_ && work_->recovery) { wake = work_->wake.lock(); }
        publishLocked();
    }
    notifyWorker(wake);
}

void ReceiverBindings::controlClosed(ConnectionGeneration control)
{
    const std::lock_guard lock(mutex_);
    if (control_ != control) { return; }
    controlClosed_ = true;
    controlReady_ = false;
    receiverHealth_ = 0;
    if (owner_ == ProcessRole::Receiver) { registration_ = Registration::Revoked; }
    finishLocked();
    publishLocked();
}

std::shared_ptr<const BindingView> ReceiverBindings::healthPermit(ProcessInstance receiver,
                                                                 ReceiverSessionId session,
                                                                 ConnectionGeneration health)
{
    const std::lock_guard lock(mutex_);
    if (registration_ != Registration::Active || receiver_ != receiver || session_ != session
        || receiverHealth_ || (owner_ == ProcessRole::Receiver && !controlReady_)
        || (owner_ != ProcessRole::Watchdog && owner_ != ProcessRole::Receiver)) { return {}; }
    receiverHealth_ = health;
    publishLocked(false);
    return view_;
}

std::shared_ptr<const BindingView> ReceiverBindings::healthPermit(ConnectionGeneration health) const
{
    const std::lock_guard lock(mutex_);
    return health && registration_ == Registration::Active && receiverHealth_ == health ? view_ : nullptr;
}

void ReceiverBindings::healthClosed(ConnectionGeneration health)
{
    const std::lock_guard lock(mutex_);
    if (receiverHealth_ != health) { return; }
    receiverHealth_ = 0;
    publishLocked(false);
}

void ReceiverBindings::serviceHealthClosed(ConnectionGeneration health)
{
    std::shared_ptr<SessionWake> wake;
    {
        const std::lock_guard lock(mutex_);
        if (serviceHealth_ != health || registration_ != Registration::Active) { return; }
        registration_ = Registration::Suspended;
        retireEvidenceLocked();
        receiverHealth_ = 0;
        recoveryAuthorization_.reset();
        if (control_ && !controlReady_) {
            controlPermitLost_ = true;
            wake = controlWake_.lock();
        }
        publishLocked();
    }
    notifyWorker(wake);
}

bool ReceiverBindings::mayUnregister(const BindingView& view) const
{
    const std::lock_guard lock(mutex_);
    return owner_ == ProcessRole::Service && !uncertainRecovery_ && view_.get() == &view
        && (registration_ == Registration::Active || registration_ == Registration::Suspended)
        && (remoteClean_ || !controlSubmitted_);
}

bool ReceiverBindings::acceptRevocation(ReceiverSessionId session, ProcessInstance service,
                                        ConnectionGeneration connection)
{
    const std::lock_guard lock(mutex_);
    if (owner_ != ProcessRole::Watchdog || registration_ != Registration::Active
        || session_ != session || service_ != service || serviceHealth_ != connection) { return false; }
    receiverHealth_ = serviceHealth_ = 0;
    retireEvidenceLocked();
    session_ = 0;
    registration_ = Registration::None;
    publishLocked();
    return true;
}

void ReceiverBindings::retireEvidenceLocked()
{
    if (evidence_) { evidence_->retire(); }
    evidence_.reset();
}

void ReceiverBindings::confirmRemoteCleanup(ReceiverSessionId session)
{
    const std::lock_guard lock(mutex_);
    if (owner_ == ProcessRole::Service && session_ == session) { remoteClean_ = true; }
}

void ReceiverBindings::confirmLocalCleanup(ReceiverSessionId session)
{
    std::unique_lock lock(mutex_);
    if (!session || session_ != session) { return; }
    if (localClean_) { return; }
    localClean_ = true;
    auto wake = work_ && work_->recovery ? work_->wake.lock() : nullptr;
    finishLocked();
    // Do not replace the view used by a pending normal revocation.
    if (!session_ || !work_ || !work_->revoke) { publishLocked(); }
    lock.unlock();
    notifyWorker(wake);
}

bool ReceiverBindings::authorizeRecovery(const BindingView& verified)
{
    const std::lock_guard lock(mutex_);
    const auto lease = recoveryLease_.lock();
    if (owner_ != ProcessRole::Service || work_ || uncertainRecovery_ || !lease || recoveryAuthorization_.lock() == view_
        || view_.get() != &verified || !verified.valid()) { return false; }
    const std::lock_guard leaseLock(lease->gate_);
    if (!liveControlLocked(*lease)) { return false; }
    publishLocked();
    recoveryAuthorization_ = view_;
    return true;
}

bool ReceiverBindings::confirmRecoveredCleanup(const BindingView& verified)
{
    const std::lock_guard lock(mutex_);
    if (view_.get() != &verified || !verified.valid() || work_
        || registration_ != Registration::Suspended || !controlClosed_ || !localClean_) { return false; }
    // The trusted recovery owner has verified every responsibility on this current view.
    recoveryAuthorization_.reset();
    uncertainRecovery_ = 0;
    registration_ = Registration::Revoked;
    finishLocked();
    publishLocked();
    return true;
}

void ReceiverBindings::finishLocked()
{
    if (registration_ == Registration::Revoked && controlClosed_ && localClean_ && !work_ && !uncertainRecovery_) {
        if (owner_ == ProcessRole::Service) { releaseIpcId(session_); }
        session_ = 0;
        service_ = receiver_ = {};
        entity_ = {};
        controlLease_.reset();
        controlWake_.reset();
        retireEvidenceLocked();
        reservation_.reset();
        first_ = FirstResult::Unsubmitted;
        controlEntered_ = controlEstablished_ = false;
        serviceHealth_ = control_ = receiverHealth_ = 0;
        registration_ = Registration::None;
        controlSubmitted_ = controlReady_ = remoteClean_ = localClean_ = revocationAttempted_ = controlPermitLost_ = false;
        recoveryAuthorization_.reset();
        recoveryLease_.reset();
        uncertainRecovery_ = 0;
    }
}

} // namespace motedeck::ipc

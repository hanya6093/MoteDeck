#include "app/process/role_runtime.h"

#include <algorithm>
#include <utility>

namespace motedeck::app {
namespace log = diagnostics;
namespace {

std::optional<std::size_t> slotFor(ipc::Channel channel) noexcept
{
    switch (channel) {
    case ipc::Channel::Management: return 0;
    case ipc::Channel::ServiceHealth: return 1;
    case ipc::Channel::Settings: return 2;
    default: return {};
    }
}

log::Reason submissionFailure(ipc::SubmitResult result) noexcept
{
    switch (result) {
    case ipc::SubmitResult::Busy: return log::Reason::Busy;
    case ipc::SubmitResult::Invalid: return log::Reason::Invalid;
    case ipc::SubmitResult::NotReady: return log::Reason::Unavailable;
    default: return log::Reason::Unconfirmed;
    }
}

std::uint64_t packValue(std::optional<bool> value) noexcept
{
    return value ? (*value ? 2 : 1) : 0;
}

std::optional<bool> unpackValue(std::uint64_t value) noexcept
{
    return value ? std::optional<bool>{value == 2} : std::nullopt;
}

} // namespace

std::uint64_t QueryView::publication() const noexcept
{
    return (round << 8) | static_cast<std::uint64_t>(step) | (packValue(servicePresent) << 2)
        | (packValue(receiving) << 4) | (finished ? std::uint64_t{64} : 0);
}

class EndpointOwner::Wake final : public ipc::DispatchWake {
public:
    explicit Wake(windows::EntrySignal& signal) noexcept : signal_(signal) {}

    void scheduleDispatch() noexcept override
    {
        state_.fetch_add(Entering, std::memory_order_acq_rel);
        state_.fetch_or(Pending, std::memory_order_acq_rel);
        signal_.notify();
        state_.fetch_sub(Entering, std::memory_order_release);
    }

    bool quiescent() const noexcept override
    {
        return state_.load(std::memory_order_acquire) == 0;
    }

    bool begin() noexcept
    {
        auto state = state_.load(std::memory_order_acquire);
        while (state & Pending) {
            if (state_.compare_exchange_weak(state, (state & ~Pending) | Running, std::memory_order_acq_rel)) {
                return true;
            }
        }
        return false;
    }

    void end() noexcept { state_.fetch_and(~Running, std::memory_order_release); }

private:
    static constexpr unsigned Pending = 1;
    static constexpr unsigned Running = 2;
    static constexpr unsigned Entering = 4;

    windows::EntrySignal& signal_;
    std::atomic<unsigned> state_{0};
};

EndpointOwner::EndpointOwner(RoleRuntime& runtime, ipc::Channel channel, log::EventSink sink, IpcLogContext& logContext)
    : runtime_(runtime), channel_(channel), log_(runtime.role_, channel, std::move(sink), logContext),
      wake_(std::make_shared<Wake>(runtime.roleWake_))
{
}

EndpointOwner::~EndpointOwner() = default;

bool EndpointOwner::dispatch() noexcept
{
    if (!wake_->begin()) {
        return false;
    }
    session_->dispatchPending();
    wake_->end();
    return true;
}

bool EndpointOwner::matches(ipc::ConnectionGeneration generation) noexcept
{
    if (!generation_ && !closed_) {
        generation_ = generation;
    }
    return generation != 0 && generation_ == generation && !closed_;
}

bool EndpointOwner::ready() const noexcept
{
    return ready_ && !closed_ && runtime_.attached_.load(std::memory_order_acquire)
        && (!known_ || (known_->life() == windows::PeerLife::Alive && proof_ && proof_->alive()))
        && !runtime_.stopping();
}

ipc::RequestSubmission EndpointOwner::request(ipc::Message message) noexcept
{
    if (!ready()) {
        return {ipc::SubmitResult::NotReady};
    }
    try {
        return session_->request(std::move(message));
    } catch (...) {
        return {ipc::SubmitResult::Busy};
    }
}

void EndpointOwner::reply(ipc::RequestHandle handle, ipc::Message message) noexcept
{
    if (handle.connection != generation_ || !handle.incoming || handle.internal || !ready()) {
        unconfirmed();
        return;
    }
    try {
        const auto result = session_->reply(handle, std::move(message));
        if (result == ipc::SubmitResult::Queued) {
            return;
        }
        rejectedSubmission(result);
    } catch (...) {
        log_.unconfirmed(log::Reason::Capacity);
    }
}

void EndpointOwner::rejectedSubmission(ipc::SubmitResult result) noexcept
{
    log_.unconfirmed(submissionFailure(result));
}

void EndpointOwner::unconfirmed() noexcept
{
    log_.unconfirmed(log::Reason::Unconfirmed);
}

void EndpointOwner::close() noexcept
{
    if (!reclaim_.exchange(true, std::memory_order_acq_rel)) {
        session_->close();
        runtime_.managerWake_.notify();
    }
}

void EndpointOwner::onReady(ipc::ConnectionGeneration generation, std::shared_ptr<const InputLease>) noexcept
{
    if (!matches(generation)) {
        return;
    }
    ready_ = true;
    if (ready()) {
        runtime_.owner_.endpointChanged(channel_, EndpointPhase::Ready);
        if (!runtime_.stopping()) {
            runtime_.behavior_->ready(runtime_, *this);
        }
    }
}

void EndpointOwner::onMessage(ipc::ReceivedMessage message) noexcept
{
    if (matches(message.connection) && ready()) {
        runtime_.behavior_->message(runtime_, *this, std::move(message));
    }
}

void EndpointOwner::onRequestFinished(ipc::RequestHandle handle, ipc::RequestOutcome outcome,
                                      std::optional<ipc::Message> reply) noexcept
{
    if (matches(handle.connection)) {
        runtime_.owner_.requestCompleted(channel_, outcome);
        runtime_.behavior_->requestFinished(runtime_, *this, handle, outcome, std::move(reply));
    }
}

void EndpointOwner::onInputInvalidated(ipc::ConnectionGeneration, std::shared_ptr<const InputLease>,
                                       InputInvalidation) noexcept
{
}

void EndpointOwner::onClosed(ipc::ConnectionGeneration generation) noexcept
{
    if (!matches(generation)) {
        return;
    }
    ready_ = false;
    closed_ = true;
    runtime_.behavior_->closed(runtime_, *this);
    runtime_.owner_.endpointChanged(channel_, EndpointPhase::Closed);
    reclaim_.store(true, std::memory_order_release);
    runtime_.managerWake_.notify();
}

void EndpointOwner::onDiagnostic(ipc::ConnectionGeneration generation, ipc::Diagnostic diagnostic) noexcept
{
    if (matches(generation)) {
        log_.observe(generation, diagnostic);
    }
}

RoleRuntime::RoleRuntime(ProcessRole role, RuntimeOwner& owner, std::unique_ptr<RoleBehavior> behavior,
                         log::EventSink sink, const std::atomic<bool>& stopping, windows::EntrySignal& managerWake)
    : role_(role), owner_(owner), behavior_(std::move(behavior)), sink_(std::move(sink)),
      processStopping_(stopping), managerWake_(managerWake)
{
}

RoleRuntime::~RoleRuntime() = default;

void RoleRuntime::join() noexcept
{
    if (dispatchThread_.joinable()) {
        dispatchThread_.join();
    }
}

bool RoleRuntime::start() noexcept
{
    if (!behavior_ || !roleWake_.valid()) {
        return false;
    }
    try {
        dispatchThread_ = std::thread(&RoleRuntime::run, this);
        return true;
    } catch (...) {
        return false;
    }
}

bool RoleRuntime::stopping() const noexcept
{
    return stopped_.load(std::memory_order_acquire) || processStopping_.load(std::memory_order_acquire);
}

RuntimeAdmission RoleRuntime::attach() noexcept
{
    if (stopping()) {
        return RuntimeAdmission::NotReady;
    }
    if (attachPending_.exchange(true, std::memory_order_acq_rel)) {
        return RuntimeAdmission::Busy;
    }
    roleWake_.notify();
    return RuntimeAdmission::Queued;
}

RuntimeAdmission RoleRuntime::query() noexcept
{
    if (role_ != ProcessRole::Widget) {
        return RuntimeAdmission::Invalid;
    }
    if (stopping() || !attached_.load(std::memory_order_acquire)) {
        return RuntimeAdmission::NotReady;
    }
    if ((queryView_.load(std::memory_order_acquire) >> 8) == QueryView::MaxRound) {
        return RuntimeAdmission::Invalid;
    }
    auto idle = QueryWork::Idle;
    if (!queryWork_.compare_exchange_strong(idle, QueryWork::Requested, std::memory_order_acq_rel)) {
        return idle == QueryWork::Stopped ? RuntimeAdmission::NotReady : RuntimeAdmission::Busy;
    }
    roleWake_.notify();
    return RuntimeAdmission::Queued;
}

QueryView RoleRuntime::queryView() const noexcept
{
    const auto work = queryWork_.load(std::memory_order_acquire);
    const auto view = queryView_.load(std::memory_order_acquire);
    if (work == QueryWork::Requested || work == QueryWork::Starting
        || queryWork_.load(std::memory_order_acquire) != work || queryView_.load(std::memory_order_acquire) != view) {
        return {view >> 8, QueryStep::Management};
    }
    return {view >> 8, static_cast<QueryStep>(view & 3), unpackValue((view >> 2) & 3), unpackValue((view >> 4) & 3),
            (view & 64) != 0};
}

void RoleRuntime::publishQuery(QueryView view, bool completed) noexcept
{
    queryView_.store(view.publication(), std::memory_order_release);
    if (completed) {
        queryWork_.store(stopping() || view.round == QueryView::MaxRound ? QueryWork::Stopped : QueryWork::Idle,
                         std::memory_order_release);
        owner_.queryCompleted(view);
    } else {
        auto starting = QueryWork::Starting;
        queryWork_.compare_exchange_strong(starting, QueryWork::Running, std::memory_order_acq_rel);
    }
}

EndpointOwner* RoleRuntime::endpoint(ipc::Channel channel) noexcept
{
    const auto index = slotFor(channel);
    return index ? endpoints_[*index].get() : nullptr;
}

ipc::SubmitResult RoleRuntime::open(ipc::Channel channel, std::shared_ptr<const windows::KnownPeer> known) noexcept
{
    const auto index = slotFor(channel);
    const auto roles = ipc::channelEndpoints(channel);
    if (!index || !roles || (role_ != roles->creator && role_ != roles->connector)) {
        return ipc::SubmitResult::Invalid;
    }
    if (stopping()) {
        return ipc::SubmitResult::Closing;
    }
    if (endpoint(channel)) {
        return ipc::SubmitResult::Busy;
    }
    const auto side = role_ == roles->creator ? ipc::EndpointSide::Creator : ipc::EndpointSide::Connector;
    const auto peerRole = side == ipc::EndpointSide::Creator ? roles->connector : roles->creator;
    IpcLogAdapter failedOpen(role_, channel, sink_, logContext_);
    if ((channel == ipc::Channel::ServiceHealth && !known)
        || (known && (known->role() != peerRole || known->life() != windows::PeerLife::Alive))) {
        failedOpen.openFailed(log::Reason::Identity);
        return ipc::SubmitResult::Invalid;
    }
    try {
        auto factory = owner_.makeEndpoint(role_, channel, side);
        const auto self = windows::currentInstance();
        if (!factory || !factory->transport || !self.valid() || factory->transport->localInstance() != self) {
            failedOpen.openFailed(log::Reason::Unavailable);
            return ipc::SubmitResult::NotReady;
        }
        const auto localProof = factory->transport->verifyProcess(role_, self);
        const auto peerProof = known ? factory->transport->verifyProcess(peerRole, known->instance()) : nullptr;
        if (!localProof || !localProof->alive()
            || (known && (!peerProof || !peerProof->alive() || known->life() != windows::PeerLife::Alive))) {
            failedOpen.openFailed(log::Reason::Identity);
            return ipc::SubmitResult::Invalid;
        }
        auto owner = std::make_shared<EndpointOwner>(*this, channel, sink_, logContext_);
        owner->known_ = std::move(known);
        owner->proof_ = peerProof;
        if (channel == ipc::Channel::ServiceHealth && !bindings_) {
            bindings_ = std::make_shared<ipc::ReceiverBindings>(role_);
        }
        ipc::EndpointSpec spec{role_, channel, side, {}, channel == ipc::Channel::ServiceHealth ? bindings_ : nullptr};
        if (owner->known_) {
            spec.expectedPeer = owner->known_->instance();
        }
        owner->session_ = std::make_unique<ipc::ChannelSession>(
            std::move(spec), std::move(factory->transport), std::move(factory->clock), std::move(factory->ids),
            owner->wake_, static_cast<ipc::ChannelEvents&>(*owner));
        {
            const std::lock_guard lock(endpointMutex_);
            if (stopping()) {
                return ipc::SubmitResult::Closing;
            }
            const auto result = owner->session_->open();
            if (result != ipc::SubmitResult::Queued) {
                failedOpen.openFailed(submissionFailure(result));
                return result;
            }
            endpoints_[*index] = owner;
        }
        owner->log_.opening();
        if (channel == ipc::Channel::ServiceHealth && role_ == ProcessRole::Watchdog) {
            serviceProof_ = peerProof;
        }
        opened_.store(true, std::memory_order_release);
        owner_.endpointChanged(channel, EndpointPhase::Opened);
        return ipc::SubmitResult::Queued;
    } catch (...) {
        failedOpen.openFailed(log::Reason::Capacity);
        return ipc::SubmitResult::Busy;
    }
}

bool RoleRuntime::verifiedService(const windows::KnownPeer& instance) const noexcept
{
    return instance.role() == ProcessRole::Service && instance.life() == windows::PeerLife::Alive
        && serviceProof_ && serviceProof_->instance() == instance.instance() && serviceProof_->alive();
}

void RoleRuntime::takeAttach() noexcept
{
    if (stopping() || !attachPending_.exchange(false, std::memory_order_acq_rel)) {
        return;
    }
    const bool previouslyAttached = attached_.load(std::memory_order_relaxed);
    try {
        auto evidence = owner_.attachEvidence();
        if (!stopping() && behavior_->attach(*this, std::move(evidence)) && !stopping()) {
            attached_.store(true, std::memory_order_release);
            if (!previouslyAttached && !stopping()) {
                owner_.runtimeAvailable(*this);
            }
            return;
        }
    } catch (...) {
        // A partially opened context is drained by the manager.
    }
    if (!previouslyAttached && !stopping()) {
        failed_.store(true, std::memory_order_release);
        managerWake_.notify();
    }
}

void RoleRuntime::retireEndpoints() noexcept
{
    for (auto& endpoint : endpoints_) {
        if (endpoint) {
            endpoint->close();
        }
    }
}

bool RoleRuntime::dispatchEndpoints() noexcept
{
    bool didWork = false;
    for (std::size_t count = 0; count < endpoints_.size(); ++count) {
        const auto index = (nextEndpoint_ + count) % endpoints_.size();
        if (const auto& endpoint = endpoints_[index]) {
            didWork |= endpoint->dispatch();
        }
    }
    nextEndpoint_ = (nextEndpoint_ + 1) % endpoints_.size();
    return didWork;
}

void RoleRuntime::removeReclaimed() noexcept
{
    for (auto& endpoint : endpoints_) {
        if (endpoint && endpoint->reclaimed_.load(std::memory_order_acquire)) {
            const auto channel = endpoint->channel();
            {
                const std::lock_guard lock(endpointMutex_);
                endpoint.reset();
            }
            owner_.endpointChanged(channel, EndpointPhase::Reclaimed);
        }
    }
}

void RoleRuntime::run() noexcept
{
    bool cleaning = false;
    for (;;) {
        removeReclaimed();
        takeAttach();
        auto requested = QueryWork::Requested;
        if (queryWork_.compare_exchange_strong(requested, QueryWork::Starting, std::memory_order_acq_rel)) {
            behavior_->beginQuery(*this);
        }
        if (stopping()) {
            if (!cleaning) {
                auto idle = QueryWork::Idle;
                if (!queryWork_.compare_exchange_strong(idle, QueryWork::Stopped, std::memory_order_acq_rel)
                    && idle == QueryWork::Requested) {
                    continue;
                }
                cleaning = true;
                behavior_->stopping(*this);
                retireEndpoints();
            }
            if (std::none_of(endpoints_.begin(), endpoints_.end(), [](const auto& endpoint) { return bool(endpoint); })) {
                break;
            }
        }
        if (!dispatchEndpoints()) {
            roleWake_.wait();
        }
    }
    serviceProof_.reset();
    bindings_.reset();
    done_.store(true, std::memory_order_release);
    managerWake_.notify();
}

void RoleRuntime::stop() noexcept
{
    stopped_.store(true, std::memory_order_release);
    roleWake_.notify();
}

void RoleRuntime::reclaim() noexcept
{
    for (std::size_t index = 0; index < endpoints_.size(); ++index) {
        std::shared_ptr<EndpointOwner> endpoint;
        {
            const std::lock_guard lock(endpointMutex_);
            endpoint = endpoints_[index];
        }
        if (endpoint && endpoint->reclaim_.load(std::memory_order_acquire)
            && !endpoint->reclaimed_.load(std::memory_order_relaxed)
            && endpoint->session_->waitClosed() == ipc::ClosedResult::Complete) {
            auto* retired = endpoint.get();
            // The role slot owns the last reference until it observes reclamation.
            endpoint.reset();
            retired->reclaimed_.store(true, std::memory_order_release);
            roleWake_.notify();
        }
    }
}

} // namespace motedeck::app

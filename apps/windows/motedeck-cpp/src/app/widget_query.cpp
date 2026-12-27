#include "app/widget_query.h"

#include "app/process/role_runtime.h"

namespace motedeck::app {
namespace {

bool sameRequest(ipc::RequestHandle left, ipc::RequestHandle right) noexcept
{
    return left.connection == right.connection && left.serial == right.serial
        && left.incoming == right.incoming && left.internal == right.internal;
}

class WidgetQuery final : public RoleBehavior {
public:
    bool attach(RoleRuntime& runtime, AttachEvidence evidence) override
    {
        if (runtime.endpoint(ipc::Channel::Management)) {
            return false;
        }
        if (runtime.endpoint(ipc::Channel::Settings)
            && (static_cast<bool>(service_) != static_cast<bool>(evidence.service)
                || (service_ && service_->instance() != evidence.service->instance()))) {
            return false;
        }
        if (runtime.open(ipc::Channel::Management, std::move(evidence.watchdog)) != ipc::SubmitResult::Queued) {
            return false;
        }
        service_ = std::move(evidence.service);
        return true;
    }

    void beginQuery(RoleRuntime& runtime) noexcept override
    {
        state_ = {state_.round + 1, QueryStep::Management};
        active_ = true;
        runtime.publishQuery(state_, false);
        management_ = runtime.endpoint(ipc::Channel::Management);
        if (!management_ || management_->closed()) {
            finish(runtime, QueryStep::Management);
        } else if (management_->generation()) {
            submit(runtime, *management_, ipc::QueryService{});
        }
    }

    void ready(RoleRuntime& runtime, EndpointOwner& endpoint) noexcept override
    {
        if (!active_ || pending_) {
            return;
        }
        if (&endpoint == management_ && state_.step == QueryStep::Management) {
            submit(runtime, endpoint, ipc::QueryService{});
        } else if (&endpoint == settings_ && state_.step == QueryStep::Settings) {
            submit(runtime, endpoint, ipc::GetStatus{});
        }
    }

    void requestFinished(RoleRuntime& runtime, EndpointOwner& endpoint, ipc::RequestHandle handle,
                         ipc::RequestOutcome outcome, std::optional<ipc::Message> reply) noexcept override
    {
        if (!active_ || !pending_ || !sameRequest(handle, *pending_)
            || &endpoint != (state_.step == QueryStep::Management ? management_ : settings_)) {
            return;
        }
        pending_.reset();
        if (!endpoint.ready() || !management_ || !management_->ready()
            || outcome != ipc::RequestOutcome::Replied || !reply) {
            endpoint.unconfirmed();
            finish(runtime, state_.step);
            return;
        }
        if (state_.step == QueryStep::Management) {
            const auto* service = std::get_if<ipc::ServiceState>(&*reply);
            if (!service) {
                finish(runtime, QueryStep::Management);
                return;
            }
            state_.servicePresent = service->servicePresent;
            if (!service->servicePresent) {
                finish(runtime, QueryStep::Complete);
                return;
            }
            beginSettings(runtime);
            return;
        }
        const auto* status = std::get_if<ipc::Status>(&*reply);
        if (status) {
            state_.receiving = status->receiving;
        }
        finish(runtime, status ? QueryStep::Complete : QueryStep::Settings);
    }

    void closed(RoleRuntime& runtime, EndpointOwner& endpoint) noexcept override
    {
        if (&endpoint == management_) {
            management_ = nullptr;
            state_.servicePresent.reset();
            state_.receiving.reset();
            invalidate(runtime, QueryStep::Management, true);
        } else if (&endpoint == settings_) {
            settings_ = nullptr;
            state_.receiving.reset();
            invalidate(runtime, QueryStep::Settings, state_.step == QueryStep::Settings);
        }
    }

    void stopping(RoleRuntime& runtime) noexcept override
    {
        state_.servicePresent.reset();
        state_.receiving.reset();
        if (active_) {
            finish(runtime, state_.step);
        } else {
            runtime.publishQuery(state_, false);
        }
    }

private:
    void beginSettings(RoleRuntime& runtime) noexcept
    {
        state_.step = QueryStep::Settings;
        settings_ = runtime.endpoint(ipc::Channel::Settings);
        if (!settings_) {
            if (runtime.open(ipc::Channel::Settings, service_) != ipc::SubmitResult::Queued) {
                finish(runtime, QueryStep::Settings);
                return;
            }
            settings_ = runtime.endpoint(ipc::Channel::Settings);
        }
        if (settings_->generation()) {
            submit(runtime, *settings_, ipc::GetStatus{});
        }
    }

    void submit(RoleRuntime& runtime, EndpointOwner& endpoint, ipc::Message message) noexcept
    {
        const auto submission = endpoint.request(std::move(message));
        if (submission.result == ipc::SubmitResult::Queued) {
            pending_ = submission.handle;
        } else {
            endpoint.rejectedSubmission(submission.result);
            finish(runtime, state_.step);
        }
    }

    void invalidate(RoleRuntime& runtime, QueryStep step, bool appliesToActive) noexcept
    {
        if (active_ && appliesToActive) {
            finish(runtime, step);
        } else {
            runtime.publishQuery(state_, false);
        }
    }

    void finish(RoleRuntime& runtime, QueryStep step) noexcept
    {
        state_.step = step;
        state_.finished = true;
        active_ = false;
        pending_.reset();
        runtime.publishQuery(state_, true);
    }

    QueryView state_;
    bool active_ = false;
    std::optional<ipc::RequestHandle> pending_;
    std::shared_ptr<const windows::KnownPeer> service_;
    EndpointOwner* management_ = nullptr;
    EndpointOwner* settings_ = nullptr;
};

} // namespace

std::unique_ptr<RoleBehavior> makeWidgetQuery()
{
    return std::make_unique<WidgetQuery>();
}

} // namespace motedeck::app

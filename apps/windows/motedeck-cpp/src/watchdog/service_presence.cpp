#include "watchdog/service_presence.h"

#include "app/process/role_runtime.h"

namespace motedeck::app {
namespace {

class WatchdogPresence final : public RoleBehavior {
public:
    bool attach(RoleRuntime& runtime, AttachEvidence evidence) override
    {
        if (evidence.noService) {
            const auto presence = runtime.owner().servicePresence();
            if (evidence.service || !presence.version || presence.value != Presence::Absent) {
                return false;
            }
        } else if (!runtime.endpoint(ipc::Channel::ServiceHealth)
                   && runtime.open(ipc::Channel::ServiceHealth, std::move(evidence.service)) != ipc::SubmitResult::Queued) {
            return false;
        }
        return runtime.endpoint(ipc::Channel::Management)
            || runtime.open(ipc::Channel::Management) == ipc::SubmitResult::Queued;
    }

    void message(RoleRuntime& runtime, EndpointOwner& endpoint, ipc::ReceivedMessage message) noexcept override
    {
        if (endpoint.channel() != ipc::Channel::Management || !message.request
            || !std::holds_alternative<ipc::QueryService>(message.value)) {
            return;
        }
        const auto current = runtime.owner().servicePresence();
        const auto present = current.value == Presence::Present && current.instance
            && runtime.verifiedService(*current.instance);
        const auto absent = current.value == Presence::Absent
            && (!current.instance || current.instance->life() == windows::PeerLife::Exited);
        const auto confirm = runtime.owner().servicePresence();
        if (!current.version || current.version != confirm.version || current.value != confirm.value
            || current.instance != confirm.instance || (!present && !absent)) {
            endpoint.unconfirmed();
            return;
        }
        endpoint.reply(*message.request, ipc::ServiceState{present});
    }
};

} // namespace

std::unique_ptr<RoleBehavior> makeWatchdogPresence()
{
    return std::make_unique<WatchdogPresence>();
}

} // namespace motedeck::app

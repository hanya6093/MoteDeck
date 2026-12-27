#include "app/service_status.h"

#include "app/process/role_runtime.h"

namespace motedeck::app {
namespace {

class ServiceStatus final : public RoleBehavior {
public:
    bool attach(RoleRuntime& runtime, AttachEvidence evidence) override
    {
        const auto health = runtime.endpoint(ipc::Channel::ServiceHealth)
            || runtime.open(ipc::Channel::ServiceHealth, std::move(evidence.watchdog)) == ipc::SubmitResult::Queued;
        return health && (runtime.endpoint(ipc::Channel::Settings)
            || runtime.open(ipc::Channel::Settings) == ipc::SubmitResult::Queued);
    }

    void message(RoleRuntime& runtime, EndpointOwner& endpoint, ipc::ReceivedMessage message) noexcept override
    {
        if (endpoint.channel() != ipc::Channel::Settings || !message.request
            || !std::holds_alternative<ipc::GetStatus>(message.value)) {
            return;
        }
        const auto current = runtime.owner().receptionState();
        const auto confirm = runtime.owner().receptionState();
        if (current.version == 0 || current.version != confirm.version || current.value != confirm.value
            || (current.value != Reception::Receiving && current.value != Reception::Stopped)) {
            endpoint.unconfirmed();
            return;
        }
        endpoint.reply(*message.request, ipc::Status{current.value == Reception::Receiving});
    }
};

} // namespace

std::unique_ptr<RoleBehavior> makeServiceStatus()
{
    return std::make_unique<ServiceStatus>();
}

} // namespace motedeck::app

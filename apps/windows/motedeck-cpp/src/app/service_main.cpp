#include <algorithm>
#include <string_view>

#include <QCoreApplication>

#include "app/process/translation_preparation.h"
#include "app/service_status.h"
#include "buttons/ordinary_buttons.h"
#include "core/remote_profile.h"
#include "services/profile_support.h"

namespace {

bool validServiceProfile() noexcept
{
    const auto& buttonIds = motedeck::buttons::ordinaryButtonIds();
    return motedeck::services::supportsProfile(motedeck::kRemoteProfileId) && buttonIds.size() == 14
        && std::find(buttonIds.begin(), buttonIds.end(), std::string_view{}) == buttonIds.end();
}

class ServiceResources final : public motedeck::app::TranslationRoleResources {
public:
    explicit ServiceResources(motedeck::app::RoleCheck check) noexcept
        : TranslationRoleResources(motedeck::resources::Audience::Service), check_(check)
    {
    }

    motedeck::app::RoleInitialization initialize() override
    {
        return {check_(), nullptr, {}, motedeck::app::makeServiceStatus};
    }

private:
    const motedeck::app::RoleCheck check_;
};

motedeck::app::EntryResult runService(int& argc, char** argv, motedeck::ProcessRole role, motedeck::app::RoleCheck check)
{
    QCoreApplication application(argc, argv);
    ServiceResources resources(check);
    return motedeck::app::runApplication(application, role, resources, QCoreApplication::exec);
}

} // namespace

int main(int argc, char** argv)
{
    return motedeck::app::runEntry(argc, argv, motedeck::ProcessRole::Service, runService, validServiceProfile);
}

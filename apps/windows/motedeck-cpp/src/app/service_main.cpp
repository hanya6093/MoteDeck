#include <algorithm>
#include <string_view>

#include "app/process/entry.h"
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

} // namespace

int main(int argc, char** argv)
{
    return motedeck::app::runCoreEntry(argc, argv, motedeck::ProcessRole::Service, validServiceProfile);
}

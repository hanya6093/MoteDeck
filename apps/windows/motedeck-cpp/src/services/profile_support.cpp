#include "services/profile_support.h"

#include "core/remote_profile.h"

namespace motedeck::services {

bool supportsProfile(std::string_view id) noexcept
{
    return id == kRemoteProfileId;
}

} // namespace motedeck::services

#include "device/discovery/identity.h"

#include "core/remote_profile.h"

#include <new>

namespace motedeck::device {

std::optional<Failure> validateRequest(std::string_view profileId,
                                       const config::EntityKey* target) noexcept
{
    if (profileId != kRemoteProfileId) {
        return Failure{Step::Request, Reason::InvalidProfile};
    }
    if (!target) {
        return std::nullopt;
    }

    constexpr std::string_view legacySimulationKey =
        "c3deaf3a900eb588360bffa1f485ca8d980bb7e84931615a2cbd3dc163767fce";
    try {
        const auto parsed = config::parseEntityKey(target->text);
        if (const auto* issue = std::get_if<config::Issue>(&parsed)) {
            const auto reason = issue->reason == config::Reason::Capacity
                ? Reason::Capacity : Reason::InvalidKey;
            return Failure{Step::Request, reason};
        }
        if (target->text == legacySimulationKey) {
            return Failure{Step::Request, Reason::InvalidKey};
        }
    } catch (const std::bad_alloc&) {
        return Failure{Step::Request, Reason::Capacity};
    } catch (...) {
        return Failure{Step::Request, Reason::Unexpected};
    }
    return std::nullopt;
}

} // namespace motedeck::device

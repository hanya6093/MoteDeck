#pragma once

#include "config/entity_key.h"
#include "device/discovery/failure.h"

#include <optional>
#include <string_view>

namespace motedeck::device {

std::optional<Failure> validateRequest(std::string_view profileId,
                                       const config::EntityKey* target) noexcept;

} // namespace motedeck::device

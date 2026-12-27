#pragma once

#include "device/discovery/paired.h"

#include <array>
#include <map>

namespace motedeck::device::detail {

using ContainerBytes = std::array<std::uint8_t, 16>;

struct ContainerOwners {
    std::map<std::string, ContainerBytes, std::less<>> byKey;
    std::map<ContainerBytes, std::string> byContainer;
};

enum class SelectionScope { ObservationOnly, ForInventory };

struct SelectedMatch {
    std::shared_ptr<const SelectedObservation> observation;
    std::shared_ptr<const ContainerOwners> owners;
};

using MatchResult = std::variant<SelectedMatch, Failure>;

MatchResult matchSelectedImpl(const PairedBatch& batch, std::string_view profileId,
                              const config::EntityKey& target, const QueryControl* control,
                              SelectionScope scope) noexcept;

} // namespace motedeck::device::detail

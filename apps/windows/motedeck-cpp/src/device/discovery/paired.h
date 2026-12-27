#pragma once

#include "config/entity_key.h"
#include "device/discovery/failure.h"
#include "device/discovery/query_control.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace motedeck::device {

enum class NameClass { Blank, Chromecast, GoogleTV, Other };
enum class Link { Connected, Disconnected, Unknown };

using NameMask = std::uint8_t;

constexpr NameMask nameBit(NameClass name) noexcept
{
    return name == NameClass::Chromecast ? 1 : name == NameClass::GoogleTV ? 2 : 0;
}

struct NameClassification {
    NameClass candidate;
    NameClass selected;
};

NameClassification classifyName(std::u16string_view name) noexcept;

struct PairedRecord {
    bool paired;
    std::optional<std::string> container;
    NameClassification name;
    Link link;
    std::uint32_t endpoint;
    bool ble;
};

using PairedBatch = std::vector<PairedRecord>;
// Ownership handles transfer complete batches without moving MSVC debug containers.
using PairedRead = std::variant<std::shared_ptr<const PairedBatch>, Failure>;

class PairedSource {
public:
    virtual ~PairedSource() = default;
    virtual PairedRead read(const QueryControl& control) = 0;
};

struct Candidate {
    Candidate(const config::EntityKey& entity, std::string_view profile, NameMask names, Link observed)
        : key(entity), profileId(profile), nameMask(names), link(observed)
    {
    }

    config::EntityKey key;
    std::string_view profileId;
    NameMask nameMask;
    Link link;
};

using CandidateRows = std::vector<Candidate>;
using CandidateResult = std::variant<std::shared_ptr<const CandidateRows>, Failure>;

CandidateResult buildCandidates(const PairedBatch& batch, std::string_view profileId,
                                const QueryControl* control = nullptr) noexcept;

struct SelectedObservation {
    SelectedObservation(const config::EntityKey& entity, NameMask names, Link observed, std::size_t count)
        : key(entity), nameMask(names), link(observed), endpointCount(count)
    {
    }

    config::EntityKey key;
    NameMask nameMask;
    Link link;
    std::size_t endpointCount;
};

using SelectedResult = std::variant<std::shared_ptr<const SelectedObservation>, Failure>;

SelectedResult matchSelected(const PairedBatch& batch, std::string_view profileId,
                             const config::EntityKey& target,
                             const QueryControl* control = nullptr) noexcept;

} // namespace motedeck::device

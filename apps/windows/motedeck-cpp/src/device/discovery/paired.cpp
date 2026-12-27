#include "device/discovery/paired.h"

#include "core/remote_profile.h"
#include "device/discovery/identity.h"
#include "device/discovery/selected_match_p.h"

#include <algorithm>
#include <array>
#include <map>
#include <new>
#include <set>
#include <utility>

namespace motedeck::device {
namespace {

constexpr std::size_t maximumRawRows = 4096;
constexpr std::size_t maximumCandidates = 128;
using Container = detail::ContainerBytes;

bool isSpace(char16_t character) noexcept
{
    return (character >= 0x0009 && character <= 0x000d)
        || (character >= 0x001c && character <= 0x0020)
        || (character >= 0x2000 && character <= 0x200a)
        || character == 0x0085 || character == 0x00a0 || character == 0x1680
        || character == 0x2028 || character == 0x2029 || character == 0x202f
        || character == 0x205f || character == 0x3000;
}

bool matchesName(std::u16string_view name, std::u16string_view expected, bool caseFold) noexcept
{
    for (auto character : name) {
        if (character >= u'A' && character <= u'Z') {
            character += u'a' - u'A';
        }
        if (caseFold && character == 0x017f) {
            character = u's';
        }
        if (caseFold && (character == 0xfb05 || character == 0xfb06)) {
            if (expected.substr(0, 2) != u"st") {
                return false;
            }
            expected.remove_prefix(2);
            continue;
        }
        if (expected.empty() || character != expected.front()) {
            return false;
        }
        expected.remove_prefix(1);
    }
    return expected.empty();
}

NameClass classify(std::u16string_view name, bool caseFold) noexcept
{
    if (matchesName(name, u"chromecast remote", caseFold)) {
        return NameClass::Chromecast;
    }
    if (matchesName(name, u"google tv remote", caseFold)) {
        return NameClass::GoogleTV;
    }
    return NameClass::Other;
}

enum class NameGroup { Supported, Blank, Other };

NameGroup nameGroup(NameClass name) noexcept
{
    if (nameBit(name) != 0) {
        return NameGroup::Supported;
    }
    return name == NameClass::Blank ? NameGroup::Blank : NameGroup::Other;
}

struct Observation {
    void merge(NameClass name, Link next) noexcept
    {
        nameMask |= nameBit(name);
        mergeLink(next);
    }

    void mergeLink(Link next) noexcept
    {
        if (!seen) {
            seen = true;
            link = next;
        } else if (link != next) {
            link = Link::Unknown;
        }
    }

    NameMask nameMask = 0;
    Link link = Link::Unknown;
    bool seen = false;
};

Container validatedContainerBytes(std::string_view text) noexcept
{
    // The public 007 conversion already validated the complete UUID syntax.
    constexpr std::string_view lower = "0123456789abcdef";
    constexpr std::string_view upper = "0123456789ABCDEF";
    Container bytes{};
    std::size_t nibble = 0;
    for (const auto character : text) {
        if (character == '-' || character == '{' || character == '}') {
            continue;
        }
        auto digit = lower.find(character);
        if (digit == std::string_view::npos) {
            digit = upper.find(character);
        }
        const auto shift = nibble % 2 == 0 ? 4 : 0;
        bytes[nibble / 2] |= static_cast<std::uint8_t>(digit << shift);
        ++nibble;
    }
    return bytes;
}

struct Entity {
    explicit Entity(const config::EntityKey& entity) : key(entity), records(std::size_t{0}) {}

    config::EntityKey key;
    std::vector<const PairedRecord*> records;
};

using Inventory = std::map<Container, Entity>;
using InventoryResult = std::variant<Inventory, Failure>;

std::optional<Failure> interruption(const QueryControl* control) noexcept
{
    return control ? control->interruption() : std::nullopt;
}

InventoryResult collectInventory(const PairedBatch& batch, std::size_t limit, const QueryControl* control)
{
    if (batch.size() > maximumRawRows) {
        return Failure{Step::ReadPaired, Reason::Capacity};
    }
    Inventory inventory;
    for (const auto& record : batch) {
        if (const auto stopped = interruption(control)) {
            return *stopped;
        }
        if (!record.paired || !record.container) {
            continue;
        }
        auto key = config::entityKeyFromContainer(*record.container);
        if (const auto* issue = std::get_if<config::Issue>(&key)) {
            if (issue->reason == config::Reason::Capacity) {
                return Failure{Step::Match, Reason::Capacity};
            }
            continue;
        }
        const auto bytes = validatedContainerBytes(*record.container);
        auto& entity = inventory.try_emplace(bytes, std::get<config::EntityKey>(key))
                           .first->second;
        if (inventory.size() > limit) {
            return Failure{Step::Match, Reason::Capacity};
        }
        entity.records.push_back(&record);
    }
    std::set<std::string_view> keys;
    for (const auto& entry : inventory) {
        if (const auto stopped = interruption(control)) {
            return *stopped;
        }
        if (!keys.insert(entry.second.key.text).second) {
            return Failure{Step::Match, Reason::IdentityConflict};
        }
    }
    return inventory;
}

struct Endpoint {
    const Entity* entity;
    NameGroup group;
    bool ble;
    Observation observation;
};

using Endpoints = std::map<std::uint32_t, Endpoint>;

bool addEndpoint(Endpoints& endpoints, const Entity& entity, const PairedRecord& record, NameClass name)
{
    const auto group = nameGroup(name);
    auto& endpoint = endpoints.try_emplace(record.endpoint, Endpoint{&entity, group, record.ble, {}})
                         .first->second;
    if (endpoint.entity != &entity || endpoint.group != group || endpoint.ble != record.ble) {
        return false;
    }
    endpoint.observation.merge(name, record.link);
    return true;
}

std::optional<Failure> checkCandidateEndpoints(const Inventory& inventory, const QueryControl* control)
{
    Endpoints endpoints;
    for (const auto& entry : inventory) {
        const auto& entity = entry.second;
        for (const auto* record : entity.records) {
            if (const auto stopped = interruption(control)) {
                return stopped;
            }
            if (record->endpoint != 0 && !addEndpoint(endpoints, entity, *record, record->name.candidate)) {
                return Failure{Step::Match, Reason::IdentityConflict};
            }
        }
    }
    return std::nullopt;
}

struct CandidateObservation {
    const Entity* entity;
    Observation observation;
};

bool compareCandidates(const CandidateObservation& left, const CandidateObservation& right) noexcept
{
    return left.entity->key.text < right.entity->key.text;
}

CandidateResult makeCandidateRows(const Inventory& inventory, const QueryControl* control)
{
    if (const auto failure = checkCandidateEndpoints(inventory, control)) {
        return *failure;
    }

    std::vector<CandidateObservation> observations(std::size_t{0});
    observations.reserve(inventory.size());
    for (const auto& entry : inventory) {
        const auto& entity = entry.second;
        Observation observation;
        bool unsupported = false;
        for (const auto* record : entity.records) {
            if (const auto stopped = interruption(control)) {
                return *stopped;
            }
            const auto name = record->name.candidate;
            unsupported = unsupported || nameBit(name) == 0;
            observation.merge(name, record->link);
        }
        if (observation.nameMask == 0) {
            continue;
        }
        if (unsupported) {
            return Failure{Step::Match, Reason::ProfileConflict};
        }
        observations.push_back({&entity, observation});
    }
    std::sort(observations.begin(), observations.end(), compareCandidates);
    // The range constructor can report a debug iterator allocation failure.
    auto rows = std::make_shared<CandidateRows>(std::initializer_list<Candidate>{});
    rows->reserve(observations.size());
    for (const auto& row : observations) {
        if (const auto stopped = interruption(control)) {
            return *stopped;
        }
        rows->emplace_back(row.entity->key, kRemoteProfileId, row.observation.nameMask, row.observation.link);
    }
    return std::shared_ptr<const CandidateRows>(std::move(rows));
}

std::optional<Failure> checkSelectedEndpoints(const Inventory& inventory, const Entity& selected,
                                              const Endpoints& endpoints, const QueryControl* control)
{
    for (const auto& entry : inventory) {
        if (&entry.second == &selected) {
            continue;
        }
        for (const auto* record : entry.second.records) {
            if (const auto stopped = interruption(control)) {
                return stopped;
            }
            if (endpoints.find(record->endpoint) != endpoints.end()) {
                return Failure{Step::Match, Reason::IdentityConflict};
            }
        }
    }
    return std::nullopt;
}

SelectedResult observeSelected(const Inventory& inventory, const Entity& selected, const QueryControl* control)
{
    Endpoints endpoints;
    bool hasBle = false;
    for (const auto* record : selected.records) {
        if (const auto stopped = interruption(control)) {
            return *stopped;
        }
        if (record->endpoint == 0) {
            continue;
        }
        if (!addEndpoint(endpoints, selected, *record, record->name.selected)) {
            return Failure{Step::Match, Reason::IdentityConflict};
        }
        hasBle = hasBle || record->ble;
    }
    if (const auto failure = checkSelectedEndpoints(inventory, selected, endpoints, control)) {
        return *failure;
    }

    Observation observation;
    std::size_t count = 0;
    for (const auto& entry : endpoints) {
        if (const auto stopped = interruption(control)) {
            return *stopped;
        }
        const auto& endpoint = entry.second;
        if ((hasBle && !endpoint.ble) || endpoint.group == NameGroup::Other) {
            continue;
        }
        observation.nameMask |= endpoint.observation.nameMask;
        observation.mergeLink(endpoint.observation.link);
        ++count;
    }
    if (count == 0) {
        return Failure{Step::Match, Reason::Unconfirmed};
    }
    return std::make_shared<const SelectedObservation>(selected.key, observation.nameMask, observation.link, count);
}

detail::MatchResult retainSelection(const Inventory& inventory, const Container& selected,
                                   const config::EntityKey& target, SelectedResult observation,
                                   const QueryControl* control, detail::SelectionScope scope)
{
    if (const auto* failure = std::get_if<Failure>(&observation)) {
        return *failure;
    }
    auto selectedObservation = std::get<std::shared_ptr<const SelectedObservation>>(std::move(observation));
    if (scope == detail::SelectionScope::ObservationOnly) {
        return detail::SelectedMatch{std::move(selectedObservation), {}};
    }
    if (!selectedObservation || selectedObservation->key != target) {
        return Failure{Step::Match, Reason::Unconfirmed};
    }

    auto owners = std::make_shared<detail::ContainerOwners>();
    for (const auto& entry : inventory) {
        if (const auto stopped = interruption(control)) {
            return *stopped;
        }
        if (!owners->byKey.try_emplace(entry.second.key.text, entry.first).second
            || !owners->byContainer.try_emplace(entry.first, entry.second.key.text).second) {
            return Failure{Step::Match, Reason::IdentityConflict};
        }
    }
    const auto keyOwner = owners->byKey.find(target.text);
    const auto containerOwner = owners->byContainer.find(selected);
    if (keyOwner == owners->byKey.end() || keyOwner->second != selected
        || containerOwner == owners->byContainer.end() || containerOwner->second != target.text) {
        return Failure{Step::Match, Reason::Unconfirmed};
    }
    return detail::SelectedMatch{std::move(selectedObservation), std::move(owners)};
}

} // namespace

NameClassification classifyName(std::u16string_view name) noexcept
{
    while (!name.empty() && isSpace(name.front())) {
        name.remove_prefix(1);
    }
    while (!name.empty() && isSpace(name.back())) {
        name.remove_suffix(1);
    }
    if (name.empty()) {
        return {NameClass::Blank, NameClass::Blank};
    }
    const auto candidate = classify(name, false);
    return {candidate, candidate == NameClass::Other ? classify(name, true) : candidate};
}

CandidateResult buildCandidates(const PairedBatch& batch, std::string_view profileId,
                                const QueryControl* control) noexcept
{
    if (const auto failure = validateRequest(profileId, nullptr)) {
        return *failure;
    }
    try {
        auto collected = collectInventory(batch, maximumCandidates, control);
        if (const auto* failure = std::get_if<Failure>(&collected)) {
            return *failure;
        }
        return makeCandidateRows(std::get<Inventory>(collected), control);
    } catch (const std::bad_alloc&) {
        return Failure{Step::Match, Reason::Capacity};
    } catch (...) {
        return Failure{Step::Match, Reason::Unexpected};
    }
}

SelectedResult matchSelected(const PairedBatch& batch, std::string_view profileId,
                             const config::EntityKey& target, const QueryControl* control) noexcept
{
    auto result = detail::matchSelectedImpl(batch, profileId, target, control, detail::SelectionScope::ObservationOnly);
    if (const auto* failure = std::get_if<Failure>(&result)) {
        return *failure;
    }
    return std::move(std::get<detail::SelectedMatch>(result).observation);
}

detail::MatchResult detail::matchSelectedImpl(const PairedBatch& batch, std::string_view profileId,
                                             const config::EntityKey& target, const QueryControl* control,
                                             SelectionScope scope) noexcept
{
    if (const auto failure = validateRequest(profileId, &target)) {
        return *failure;
    }
    try {
        const auto collected = collectInventory(batch, maximumRawRows, control);
        if (const auto* failure = std::get_if<Failure>(&collected)) {
            return *failure;
        }
        for (const auto& entry : std::get<Inventory>(collected)) {
            if (const auto stopped = interruption(control)) {
                return *stopped;
            }
            if (entry.second.key == target) {
                const auto& inventory = std::get<Inventory>(collected);
                return retainSelection(inventory, entry.first, target,
                                       observeSelected(inventory, entry.second, control), control, scope);
            }
        }
        return Failure{Step::Match, Reason::NotFound};
    } catch (const std::bad_alloc&) {
        return Failure{Step::Match, Reason::Capacity};
    } catch (...) {
        return Failure{Step::Match, Reason::Unexpected};
    }
}

} // namespace motedeck::device

#include "platform/windows/device/hid/selected_interfaces.h"

#include "platform/windows/device/hid/association_p.h"
#include "platform/windows/device/hid/device_info_set.h"
#include "platform/windows/device/paired/paired_work_p.h"

#include <algorithm>

namespace motedeck::device {

LocalInterfaces::LocalInterfaces(std::shared_ptr<const SelectedObservation> observation)
    : m_observation(std::move(observation)), m_summary{m_observation->nameMask, m_observation->link},
      m_nodes(std::size_t{0})
{
}

namespace hid_detail {

std::optional<Failure> checkOwner(const detail::ContainerOwners& index, std::string_view key,
                                  const detail::ContainerBytes& container) noexcept
{
    const auto byKey = index.byKey.find(key);
    const auto byContainer = index.byContainer.find(container);
    if ((byKey != index.byKey.end() && byKey->second != container)
        || (byContainer != index.byContainer.end() && byContainer->second != key)) {
        return Failure{Step::Container, Reason::IdentityConflict};
    }
    return std::nullopt;
}

std::optional<std::wstring_view> LocalInterfaceAccess::pathAt(const LocalInterfaces& interfaces,
                                                              std::size_t node, std::size_t path) noexcept
{
    if (node >= interfaces.m_nodes.size() || path >= interfaces.m_nodes[node]->paths.size()) {
        return std::nullopt;
    }
    return *interfaces.m_nodes[node]->paths[path];
}

namespace {

using InventoryResult = QuerySlot<LocalInterfaces>::Outcome;
constexpr detail::ContainerBytes nullContainer{};
constexpr detail::ContainerBytes rootContainer{0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1};

struct Owner {
    Owner(const detail::ContainerBytes& bytes, const config::EntityKey* entity)
        : container(bytes)
    {
        if (entity) {
            key.emplace(*entity);
        }
    }

    detail::ContainerBytes container;
    std::optional<config::EntityKey> key;
};

std::variant<Owner, Failure> normalizeContainer(const GUID& guid)
{
    paired_detail::GuidFields fields{guid.Data1, guid.Data2, guid.Data3, {}};
    std::copy(std::begin(guid.Data4), std::end(guid.Data4), fields.data4.begin());
    const auto projected = paired_detail::projectGuid(fields);
    if (projected.bytes == nullContainer) {
        return Failure{Step::Container, Reason::Unconfirmed};
    }
    if (projected.bytes == rootContainer) {
        return std::variant<Owner, Failure>(std::in_place_type<Owner>, projected.bytes, nullptr);
    }
    auto parsed = config::entityKeyFromContainer({projected.text.data(), projected.text.size()});
    if (const auto* issue = std::get_if<config::Issue>(&parsed)) {
        return Failure{Step::Container, issue->reason == config::Reason::Capacity ? Reason::Capacity : Reason::Malformed};
    }
    return std::variant<Owner, Failure>(std::in_place_type<Owner>, projected.bytes,
                                        &std::get<config::EntityKey>(parsed));
}

struct InventoryPath {
    std::unique_ptr<std::wstring> value;
    DEVINST node;
};

struct InventoryNode {
    SP_DEVINFO_DATA data;
    detail::ContainerBytes container;
    bool target = false;
    std::size_t rawPaths = 0;
};

} // namespace

class Association {
public:
    Association(DeviceInfoSet& set, const QueryControl& control, const detail::SelectedMatch& match,
                const detail::ContainerBytes& target)
        : m_set(set), m_control(control), m_match(match), m_target(target),
          m_paths(std::size_t{0}), m_nodes(std::size_t{0})
    {
    }

    InventoryResult run()
    {
        for (DWORD index = 0;; ++index) {
            auto entry = m_set.enumerate(index);
            if (const auto* failure = std::get_if<Failure>(&entry)) {
                return *failure;
            }
            auto* data = std::get_if<SP_DEVICE_INTERFACE_DATA>(&entry);
            if (!data) {
                break;
            }
            if (isActive(*data)) {
                if (const auto failure = record(*data)) {
                    return *failure;
                }
            }
        }
        return collectStartedNodes();
    }

private:
    std::variant<bool, Failure> hasPath(const InterfaceDetail& data) noexcept
    {
        for (const auto& path : m_paths) {
            const auto comparison = m_set.samePath(*path.value, *data.path);
            if (const auto* failure = std::get_if<Failure>(&comparison)) {
                return *failure;
            }
            if (std::get<bool>(comparison)) {
                if (path.node != data.node.DevInst) {
                    return Failure{Step::Interface, Reason::IdentityConflict};
                }
                return true;
            }
        }
        return false;
    }

    std::optional<Failure> record(SP_DEVICE_INTERFACE_DATA& data)
    {
        auto detail = m_set.readDetail(data);
        if (const auto* failure = std::get_if<Failure>(&detail)) {
            return *failure;
        }
        auto& entry = std::get<InterfaceDetail>(detail);
        const auto guid = m_set.readContainer(entry.node);
        if (const auto* failure = std::get_if<Failure>(&guid)) {
            return *failure;
        }
        // Ownership allocations have their own bounded failure domain.
        PathComparison duplicate;
        try {
            const auto identity = normalizeContainer(std::get<GUID>(guid));
            if (const auto* failure = std::get_if<Failure>(&identity)) {
                return *failure;
            }
            duplicate = hasPath(entry);
            if (const auto* failure = std::get_if<Failure>(&duplicate)) {
                return *failure;
            }
            if (const auto failure = recordOwner(entry.node, std::get<Owner>(identity))) {
                return failure;
            }
        } catch (const std::bad_alloc&) {
            return Failure{Step::Container, Reason::Capacity};
        } catch (...) {
            return Failure{Step::Container, Reason::Unexpected};
        }
        if (!std::get<bool>(duplicate)) {
            m_paths.push_back({std::move(entry.path), entry.node.DevInst});
        }
        return std::nullopt;
    }

    std::optional<Failure> recordOwner(const SP_DEVINFO_DATA& data, const Owner& identity)
    {
        if (const auto stopped = m_control.interruption()) {
            return stopped;
        }
        InventoryNode* existing = nullptr;
        for (auto& node : m_nodes) {
            if (node.data.DevInst == data.DevInst) {
                existing = &node;
                break;
            }
        }
        if (existing && existing->container != identity.container) {
            return Failure{Step::Container, Reason::IdentityConflict};
        }
        if (identity.key) {
            const auto& key = identity.key->text;
            if (const auto failure = checkOwner(*m_match.owners, key, identity.container)) {
                return failure;
            }
            if (const auto failure = checkOwner(m_hidOwners, key, identity.container)) {
                return failure;
            }
            m_hidOwners.byKey.try_emplace(key, identity.container);
            m_hidOwners.byContainer.try_emplace(identity.container, key);
        }
        if (existing) {
            ++existing->rawPaths;
        } else {
            const bool target = identity.key && *identity.key == m_match.observation->key
                && identity.container == m_target;
            m_nodes.push_back({data, identity.container, target, 1});
        }
        return std::nullopt;
    }

    InventoryResult collectStartedNodes()
    {
        std::unique_ptr<LocalInterfaces> result(new LocalInterfaces(m_match.observation));
        std::optional<HardwareModel> common;
        for (auto& node : m_nodes) {
            if (const auto stopped = m_control.interruption()) {
                return *stopped;
            }
            if (!node.target) {
                continue;
            }
            const auto hardware = m_set.readModel(node.data);
            if (const auto* failure = std::get_if<Failure>(&hardware)) {
                return *failure;
            }
            const auto model = std::get<std::optional<HardwareModel>>(hardware);
            if (!model) {
                continue;
            }
            if (common && !(*common == *model)) {
                return Failure{Step::Hardware, Reason::IdentityConflict};
            }
            if (const auto failure = m_set.requireStarted(node.data.DevInst)) {
                return *failure;
            }
            common = model;
            auto selected = std::unique_ptr<LocalInterfaces::Node>(new LocalInterfaces::Node{
                model->vid, model->pid, model->revision, true, std::vector<std::unique_ptr<std::wstring>>(std::size_t{0})
            });
            for (auto& path : m_paths) {
                if (path.node == node.data.DevInst) {
                    selected->paths.push_back(std::move(path.value));
                }
            }
            result->m_summary.rawCount += node.rawPaths;
            result->m_summary.interfaceCount += selected->paths.size();
            result->m_nodes.push_back(std::move(selected));
        }
        if (!common) {
            return Failure{Step::EnumerateHid, Reason::NoInterface};
        }
        result->m_summary.vid = common->vid;
        result->m_summary.pid = common->pid;
        result->m_summary.revision = common->revision;
        result->m_summary.nodesStarted = true;
        if (const auto stopped = m_control.interruption()) {
            return *stopped;
        }
        return std::shared_ptr<const LocalInterfaces>(std::move(result));
    }

    DeviceInfoSet& m_set;
    const QueryControl& m_control;
    const detail::SelectedMatch& m_match;
    const detail::ContainerBytes& m_target;
    std::vector<InventoryPath> m_paths;
    std::vector<InventoryNode> m_nodes;
    detail::ContainerOwners m_hidOwners;
};

namespace {

InventoryResult associateInterfaces(DeviceInfoSet& set, const QueryControl& control,
                                    const detail::SelectedMatch& match, const detail::ContainerBytes& target) noexcept
{
    try {
        Association association(set, control, match, target);
        return association.run();
    } catch (const std::bad_alloc&) {
        return Failure{Step::Interface, Reason::Capacity};
    } catch (...) {
        return Failure{Step::Interface, Reason::Unexpected};
    }
}

struct InspectSelected {
    std::shared_ptr<PairedSource> source;
    std::shared_ptr<HidInventoryApi> api;
    config::EntityKey target;
    std::optional<NameClass> requiredUniqueName;

    InventoryResult operator()(const QueryControl& control) const
    {
        const auto result = paired_detail::readSelected(source.get(), target, requiredUniqueName, control,
                                                        detail::SelectionScope::ForInventory);
        if (const auto* failure = std::get_if<Failure>(&result)) {
            return *failure;
        }
        const auto& match = std::get<detail::SelectedMatch>(result);
        if (!match.observation || !match.owners || match.observation->key != target) {
            return Failure{Step::Match, Reason::Unconfirmed};
        }
        const auto owner = match.owners->byKey.find(target.text);
        if (owner == match.owners->byKey.end()) {
            return Failure{Step::Match, Reason::Unconfirmed};
        }
        if (const auto stopped = control.interruption()) {
            return *stopped;
        }
        if (!api) {
            return Failure{Step::EnumerateHid, Reason::Unexpected};
        }
        DeviceInfoSet set(*api, control);
        auto interfaces = set.creationFailure() ? InventoryResult{*set.creationFailure()}
            : associateInterfaces(set, control, match, owner->second);
        if (const auto cleanup = set.close()) {
            if (std::holds_alternative<std::shared_ptr<const LocalInterfaces>>(interfaces)) {
                return *cleanup;
            }
        }
        return interfaces;
    }
};

void noAcceptanceEffect() noexcept {}

} // namespace
} // namespace hid_detail

SelectedInterfaces::SelectedInterfaces(std::shared_ptr<PairedSource> source)
    : SelectedInterfaces(std::move(source), hid_detail::makeWindowsHidInventoryApi())
{
}

SelectedInterfaces::SelectedInterfaces(std::shared_ptr<PairedSource> source,
                                       std::shared_ptr<hid_detail::HidInventoryApi> api,
                                       std::unique_ptr<Clock> clock, std::unique_ptr<Worker> worker)
    : m_source(std::move(source)), m_api(std::move(api)), m_slot(std::move(clock), std::move(worker))
{
}

StartResult SelectedInterfaces::startSelected(std::string_view profileId, const config::EntityKey& target,
                                              std::optional<NameClass> requiredUniqueName,
                                              std::optional<MonotonicTime> deadline)
{
    const auto work = [this, &target, requiredUniqueName] {
        const hid_detail::InspectSelected request{m_source, m_api, target, requiredUniqueName};
        return QuerySlot<LocalInterfaces>::Work(request);
    };
    return m_slot.start(profileId, &target, deadline, work, hid_detail::noAcceptanceEffect);
}

} // namespace motedeck::device

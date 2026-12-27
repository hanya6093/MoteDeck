#pragma once

#include "device/discovery/paired.h"
#include "device/discovery/query_slot.h"

namespace motedeck::device {

namespace hid_detail {
class HidInventoryApi;
class Association;
class LocalInterfaceAccess;
}

struct InterfaceSummary {
    NameMask names = 0;
    Link link = Link::Unknown;
    std::uint16_t vid = 0;
    std::uint16_t pid = 0;
    std::uint16_t revision = 0;
    bool nodesStarted = false;
    std::size_t rawCount = 0;
    std::size_t interfaceCount = 0;
};

class LocalInterfaces {
public:
    LocalInterfaces(LocalInterfaces&&) = default;
    LocalInterfaces& operator=(LocalInterfaces&&) = default;
    LocalInterfaces(const LocalInterfaces&) = delete;
    LocalInterfaces& operator=(const LocalInterfaces&) = delete;

    const InterfaceSummary& summary() const noexcept { return m_summary; }

private:
    friend class hid_detail::Association;
    friend class hid_detail::LocalInterfaceAccess;

    struct Node {
        std::uint16_t vid;
        std::uint16_t pid;
        std::uint16_t revision;
        bool started;
        std::vector<std::unique_ptr<std::wstring>> paths;
    };

    explicit LocalInterfaces(std::shared_ptr<const SelectedObservation> observation);

    std::shared_ptr<const SelectedObservation> m_observation;
    InterfaceSummary m_summary;
    std::vector<std::unique_ptr<Node>> m_nodes;
};

class SelectedInterfaces {
public:
    explicit SelectedInterfaces(std::shared_ptr<PairedSource> source);
    SelectedInterfaces(std::shared_ptr<PairedSource> source,
                       std::shared_ptr<hid_detail::HidInventoryApi> api,
                       std::unique_ptr<Clock> clock = {}, std::unique_ptr<Worker> worker = {});

    StartResult startSelected(std::string_view profileId, const config::EntityKey& target,
                              std::optional<NameClass> requiredUniqueName = std::nullopt,
                              std::optional<MonotonicTime> deadline = std::nullopt);
    PollResult<LocalInterfaces> poll() noexcept { return m_slot.poll(); }
    CancelResult cancel() noexcept { return m_slot.cancel(); }
    CloseResult close() noexcept { return m_slot.close(); }
    WaitResult waitClosed() noexcept { return m_slot.waitClosed(); }

private:
    std::shared_ptr<PairedSource> m_source;
    std::shared_ptr<hid_detail::HidInventoryApi> m_api;
    QuerySlot<LocalInterfaces> m_slot;
};

} // namespace motedeck::device

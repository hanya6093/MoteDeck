#pragma once

#include "probe_control.h"

namespace motedeck::device::manual {

class InterfaceRecheck final : public InterfaceProbeQuery {
public:
    explicit InterfaceRecheck(std::shared_ptr<PairedSource> source) : m_query(std::move(source)) {}
    InterfaceRecheck(std::shared_ptr<PairedSource> source, std::shared_ptr<hid_detail::HidInventoryApi> api)
        : m_query(std::move(source), std::move(api))
    {
    }

    StartResult startSelected(std::string_view profile, const config::EntityKey& key, NameClass name) override
    {
        return m_query.startSelected(profile, key, name);
    }
    PollResult<InterfaceSummary> poll() noexcept override
    {
        const auto result = m_query.poll();
        std::shared_ptr<const InterfaceSummary> summary;
        if (result.value) {
            summary = std::shared_ptr<const InterfaceSummary>(result.value, &result.value->summary());
        }
        return {result.status, std::move(summary), result.failure, result.cleanup};
    }
    CancelResult cancel() noexcept override { return m_query.cancel(); }
    CloseResult close() noexcept override { return m_query.close(); }
    WaitResult waitClosed() noexcept override { return m_query.waitClosed(); }

private:
    SelectedInterfaces m_query;
};

} // namespace motedeck::device::manual

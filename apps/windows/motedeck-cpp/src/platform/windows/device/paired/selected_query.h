#pragma once

#include "device/discovery/paired.h"
#include "device/discovery/query_slot.h"

namespace motedeck::device {

class SelectedQuery {
public:
    explicit SelectedQuery(std::shared_ptr<PairedSource> source,
                           std::unique_ptr<Clock> clock = {}, std::unique_ptr<Worker> worker = {});

    StartResult startSelected(std::string_view profileId, const config::EntityKey& target,
                              std::optional<NameClass> requiredUniqueName = std::nullopt,
                              std::optional<MonotonicTime> deadline = std::nullopt);
    PollResult<SelectedObservation> poll() noexcept { return m_slot.poll(); }
    CancelResult cancel() noexcept { return m_slot.cancel(); }
    CloseResult close() noexcept { return m_slot.close(); }
    WaitResult waitClosed() noexcept { return m_slot.waitClosed(); }

private:
    std::shared_ptr<PairedSource> m_source;
    QuerySlot<SelectedObservation> m_slot;
};

} // namespace motedeck::device

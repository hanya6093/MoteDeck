#pragma once

#include <memory>

#include "common/diagnostics/event.h"

namespace motedeck::diagnostics {

enum class SubmitResult { Accepted, Suppressed, Dropped, Rejected, Closed };

class EventSink {
public:
    EventSink() noexcept = default;
    SubmitResult trySubmit(const Event& event) const noexcept;

private:
    struct Control;
    friend class ProcessLog;

    explicit EventSink(std::shared_ptr<Control> control) noexcept;

    std::shared_ptr<Control> control_;
};

} // namespace motedeck::diagnostics

#pragma once

#include <optional>

#include "app/process/entry.h"

namespace motedeck::diagnostics {
class QtLogBridge;
}

namespace motedeck::app {

class EntryDiagnostics {
public:
    EntryDiagnostics(ProcessRole role, EntryOwner& owner) noexcept;
    ~EntryDiagnostics();

    bool start() noexcept;
    diagnostics::EventSink prepareRuntime() noexcept;
    void submit(diagnostics::EventKind kind, diagnostics::Result result,
                std::optional<diagnostics::Reason> reason = {},
                std::optional<diagnostics::Stage> stage = {}) const noexcept;
    void close(EntryResult& result) noexcept;

private:
    ProcessRole role_;
    EntryOwner& owner_;
    std::optional<diagnostics::ProcessLog> log_;
    std::unique_ptr<diagnostics::QtLogBridge> bridge_;
    diagnostics::EventSink sink_;
    diagnostics::StartResult startResult_ = diagnostics::StartResult::Unavailable;
};

} // namespace motedeck::app

#include "app/process/entry_diagnostics.h"

#include <chrono>
#include <utility>

#include "common/diagnostics/log_platform.h"
#include "common/diagnostics/qt_log_bridge.h"

namespace motedeck::app {
namespace log = diagnostics;

EntryDiagnostics::EntryDiagnostics(ProcessRole role, EntryOwner& owner) noexcept : role_(role), owner_(owner) {}
EntryDiagnostics::~EntryDiagnostics() = default;

bool EntryDiagnostics::start() noexcept
{
    std::unique_ptr<log::LogPlatform> platform;
    try {
        platform = owner_.makeLogPlatform();
    } catch (...) {
        // The privacy filter can still use an empty diagnostic sink.
    }
    log_.emplace(role_, std::move(platform));
    try {
        startResult_ = log_->start();
    } catch (...) {
        startResult_ = log::StartResult::Unavailable;
    }
    sink_ = log_->sink();
    submit(log::EventKind::ProcessStart, log::Result::Begin);
    owner_.observe(EntryPhase::WriterStarted);

    try {
        bridge_ = std::make_unique<log::QtLogBridge>(sink_);
    } catch (...) {
        return false;
    }
    if (bridge_->installed()) {
        owner_.observe(EntryPhase::BridgeBound);
    }
    return bridge_->installed() && startResult_ != log::StartResult::InvalidRole;
}

log::EventSink EntryDiagnostics::prepareRuntime() noexcept
{
    owner_.configureRuntimeLog(*log_);
    return sink_;
}

void EntryDiagnostics::submit(log::EventKind kind, log::Result result, std::optional<log::Reason> reason,
                              std::optional<log::Stage> stage) const noexcept
{
    log::Event event;
    event.kind = kind;
    event.result = result;
    event.reason = reason;
    event.stage = stage;
    sink_.trySubmit(event);
}

void EntryDiagnostics::close(EntryResult& result) noexcept
{
    const bool bridgeWasBound = bridge_ && bridge_->installed();
    bridge_.reset();
    if (bridgeWasBound) {
        owner_.observe(EntryPhase::BridgeUnbound);
    }

    result.writerStart = startResult_;
    result.log = LogResult::Waiting;
    log::FlushResult closed;
    do {
        closed = log_->close(std::chrono::seconds{1});
    } while (closed == log::FlushResult::Timeout);

    switch (closed) {
    case log::FlushResult::Complete:
        result.log = LogResult::Complete;
        break;
    case log::FlushResult::Closed:
        result.log = startResult_ == log::StartResult::Started ? LogResult::Incomplete : LogResult::Unavailable;
        break;
    case log::FlushResult::Incomplete:
    case log::FlushResult::Timeout:
        result.log = LogResult::Incomplete;
        break;
    }
    sink_ = {};
    log_.reset();
    owner_.observe(EntryPhase::WriterClosed);
}

} // namespace motedeck::app

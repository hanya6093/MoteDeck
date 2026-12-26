#pragma once

#include <chrono>
#include <memory>

#include "common/diagnostics/event_sink.h"

namespace motedeck::diagnostics {

class LogPlatform;
class LocalFlushCoordinator;

enum class StartResult { Started, InvalidRole, Unavailable };
enum class FlushResult { Complete, Incomplete, Timeout, Closed };

class ProcessLog {
public:
    ProcessLog(ProcessRole role, std::unique_ptr<LogPlatform> platform) noexcept;
    ~ProcessLog();

    ProcessLog(const ProcessLog&) = delete;
    ProcessLog& operator=(const ProcessLog&) = delete;

    StartResult start();
    EventSink sink() const noexcept;
    void setDetailed(bool enabled) noexcept;
    FlushResult flush(std::chrono::milliseconds timeout = std::chrono::milliseconds{1000});
    // The management owner retains the log until close has finished joining its writer.
    FlushResult close(std::chrono::milliseconds timeout = std::chrono::milliseconds{1000});

private:
    friend class LocalFlushCoordinator;
    struct State;
    ProcessRole role_;
    std::shared_ptr<State> state_;
};

} // namespace motedeck::diagnostics

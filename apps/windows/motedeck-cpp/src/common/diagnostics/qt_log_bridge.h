#pragma once

#include "common/diagnostics/event_sink.h"

namespace motedeck::diagnostics {

class QtMessageGuard {
public:
    QtMessageGuard() noexcept;
    ~QtMessageGuard();

    QtMessageGuard(const QtMessageGuard&) = delete;
    QtMessageGuard& operator=(const QtMessageGuard&) = delete;

    bool installed() const noexcept;
    bool restore() noexcept;

private:
    bool installed_ = false;
    bool restored_ = true;
};

class QtLogBridge {
public:
    explicit QtLogBridge(EventSink sink);
    ~QtLogBridge();

    QtLogBridge(const QtLogBridge&) = delete;
    QtLogBridge& operator=(const QtLogBridge&) = delete;

    bool installed() const noexcept;

private:
    EventSink sink_;
    bool installed_ = false;
};

} // namespace motedeck::diagnostics

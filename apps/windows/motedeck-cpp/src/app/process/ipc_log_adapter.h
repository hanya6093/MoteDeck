#pragma once

#include "common/diagnostics/event_sink.h"
#include "ipc/channel/channel_session.h"

namespace motedeck::app {

class IpcLogContext {
public:
    std::uint64_t nextSpan() noexcept;
    void recordLoss() noexcept;
    std::uint64_t losses() const noexcept { return losses_; }

private:
    std::uint64_t lastSpan_ = 0;
    std::uint64_t losses_ = 0;
};

class IpcLogAdapter {
public:
    IpcLogAdapter(ProcessRole role, ipc::Channel channel, diagnostics::EventSink sink, IpcLogContext& context) noexcept;

    void opening() noexcept;
    void openFailed(diagnostics::Reason reason) noexcept;
    void unconfirmed(diagnostics::Reason reason) noexcept;
    void observe(ipc::ConnectionGeneration connection, const ipc::Diagnostic& diagnostic) noexcept;

private:
    void submit(diagnostics::Event event) noexcept;
    void correlationFailure() noexcept;
    void observeRequest(const ipc::Diagnostic& diagnostic) noexcept;

    ProcessRole role_;
    ipc::Channel channel_;
    diagnostics::EventSink sink_;
    IpcLogContext& context_;
    ipc::ConnectionGeneration connection_{};
    std::uint64_t span_ = 0;
    bool connected_ = false;
    bool ended_ = false;
};

} // namespace motedeck::app

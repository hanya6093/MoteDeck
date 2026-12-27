#pragma once

#include <memory>

#include "ipc/protocol/messages.h"
#include "platform/windows/diagnostics/windows_files.h"

namespace motedeck::windows {

enum class PeerLife { Alive, Exited, Unknown };

ipc::ProcessInstance currentInstance() noexcept;

class KnownPeer final {
public:
    static std::shared_ptr<const KnownPeer> pin(HANDLE original, ProcessRole role);

    ProcessRole role() const noexcept { return role_; }
    ipc::ProcessInstance instance() const noexcept { return instance_; }
    PeerLife life() const noexcept;

private:
    KnownPeer(diagnostics_detail::Handle&& handle, ProcessRole role, ipc::ProcessInstance instance) noexcept;

    diagnostics_detail::Handle handle_;
    ProcessRole role_;
    ipc::ProcessInstance instance_;
};

} // namespace motedeck::windows

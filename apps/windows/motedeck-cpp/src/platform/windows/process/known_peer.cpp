#include "platform/windows/process/known_peer.h"

#include <utility>

namespace motedeck::windows {
namespace {

ipc::ProcessInstance instanceOf(HANDLE handle) noexcept
{
    FILETIME created{}, exited{}, kernel{}, user{};
    if (!::GetProcessTimes(handle, &created, &exited, &kernel, &user)) {
        return {};
    }
    return {::GetProcessId(handle), (static_cast<std::uint64_t>(created.dwHighDateTime) << 32)
                                   | created.dwLowDateTime};
}

} // namespace

ipc::ProcessInstance currentInstance() noexcept
{
    return instanceOf(::GetCurrentProcess());
}

KnownPeer::KnownPeer(diagnostics_detail::Handle&& handle, ProcessRole role, ipc::ProcessInstance instance) noexcept
    : handle_(std::move(handle)), role_(role), instance_(instance)
{
}

std::shared_ptr<const KnownPeer> KnownPeer::pin(HANDLE original, ProcessRole role)
{
    if (!original || original == INVALID_HANDLE_VALUE || processRoleName(role).empty()) {
        return {};
    }
    const auto instance = instanceOf(original);
    const auto self = ::GetCurrentProcess();
    HANDLE duplicate{};
    if (!instance.valid() || instance.pid == ::GetCurrentProcessId()
        || !::DuplicateHandle(self, original, self, &duplicate, PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE,
                              FALSE, 0)) {
        return {};
    }
    diagnostics_detail::Handle handle{duplicate};
    if (instanceOf(handle.get()) != instance || ::WaitForSingleObject(handle.get(), 0) == WAIT_FAILED) {
        return {};
    }
    return std::shared_ptr<const KnownPeer>(new KnownPeer(std::move(handle), role, instance));
}

PeerLife KnownPeer::life() const noexcept
{
    const auto wait = ::WaitForSingleObject(handle_.get(), 0);
    if (instanceOf(handle_.get()) != instance_) {
        return PeerLife::Unknown;
    }
    if (wait == WAIT_TIMEOUT) {
        return PeerLife::Alive;
    }
    return wait == WAIT_OBJECT_0 ? PeerLife::Exited : PeerLife::Unknown;
}

} // namespace motedeck::windows

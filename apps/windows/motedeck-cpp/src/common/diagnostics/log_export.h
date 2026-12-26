#pragma once

#include <atomic>
#include <filesystem>
#include <memory>

#include "common/diagnostics/log_platform.h"

namespace motedeck::diagnostics {

class RoleSet {
public:
    explicit constexpr RoleSet(unsigned bits) noexcept : bits_(bits) {}

    static constexpr RoleSet all() noexcept
    {
        return RoleSet{15};
    }

    static constexpr RoleSet only(ProcessRole role) noexcept
    {
        const auto index = static_cast<unsigned>(role);
        return RoleSet{index < kProcessRoles.size() ? 1u << index : 0u};
    }

    constexpr bool valid() const noexcept
    {
        return bits_ != 0 && bits_ <= all().bits_;
    }

    constexpr bool contains(ProcessRole role) const noexcept
    {
        return (bits_ & only(role).bits_) != 0;
    }

private:
    unsigned bits_;
};

enum class ExportStatus {
    Exported, InvalidSelection, InvalidDestination, Cancelled, ReadFailed, NoLogs, WriteFailed,
};

enum class ExportPhase { Temporary, Publish };

struct ExportRequest {
    RoleSet roles = RoleSet::all();
    std::filesystem::path destination;
    CancelFlag cancelled;
};

struct ExportResult {
    ExportStatus status;
    std::size_t fileCount = 0;
    bool incomplete = false;
    std::optional<ExportPhase> phase;
    bool cleanupFailed = false;
};

} // namespace motedeck::diagnostics

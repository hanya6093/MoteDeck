#pragma once

#include <chrono>
#include <atomic>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "common/diagnostics/event.h"

namespace motedeck::diagnostics {

enum class LogSlot : std::uint8_t { Current, Backup };
enum class LocationStatus : std::uint8_t { Ready, Missing, Unavailable };
enum class WriterState : std::uint8_t { Offline, Occupied, Unknown };
enum class SlotStatus : std::uint8_t { Ready, Missing, Unreadable };
enum class DestinationStatus : std::uint8_t { Ready, Invalid, Unavailable };
enum class PublishStatus : std::uint8_t { Published, Cancelled, Failed };
using CancelFlag = std::shared_ptr<const std::atomic<bool>>;

struct LogLocation {
    LocationStatus status = LocationStatus::Unavailable;
    std::filesystem::path directory;
};

struct LogFailure {
    Reason reason;
    std::optional<std::uint32_t> code;
};

using IoStatus = std::optional<LogFailure>;

struct PendingLogItem {
    PendingLogItem* next = nullptr;
    Event event;
    UtcTime time;
    std::uint64_t barrier = 0;
};

class LogQueue {
public:
    virtual ~LogQueue() = default;
    virtual bool publish(const Event& event, UtcTime time, bool priority) noexcept = 0;
    virtual void publishBarrier(std::uint64_t generation) noexcept = 0;
    virtual PendingLogItem* takePending() noexcept = 0;
    virtual void release(PendingLogItem* item) noexcept = 0;
    virtual void notify() noexcept = 0;
    virtual void wait(std::chrono::milliseconds timeout) noexcept = 0;
};

struct SlotStamp {
    SlotStatus status = SlotStatus::Unreadable;
    std::uint64_t volume = 0;
    std::array<unsigned char, 16> id{};
    std::uint64_t length = 0;
    std::uint64_t modified = 0;
};

struct SlotRead {
    SlotStamp stamp;
    std::string bytes;
};

struct SourceDirectory {
    std::wstring path;
    std::uint64_t volume;
    std::array<unsigned char, 16> id;
};

inline bool operator==(const SourceDirectory& left, const SourceDirectory& right) noexcept
{
    return left.path == right.path && left.volume == right.volume && left.id == right.id;
}

struct SourceKey {
    std::vector<unsigned char> user;
    std::uint32_t session;
    std::uint64_t logon;
    std::wstring mutexDomain;
    std::vector<SourceDirectory> directories;
    std::vector<std::wstring> missing;
};

inline bool operator==(const SourceKey& left, const SourceKey& right) noexcept
{
    return left.user == right.user && left.session == right.session && left.logon == right.logon
        && left.mutexDomain == right.mutexDomain && left.directories == right.directories && left.missing == right.missing;
}

class SnapshotSource {
public:
    virtual ~SnapshotSource() = default;
    virtual const SourceKey& key() const noexcept = 0;
    virtual bool verify() const = 0;
    virtual WriterState writerState(ProcessRole role) const = 0;
    virtual SlotStamp inspectSlot(ProcessRole role, LogSlot slot) const = 0;
    virtual SlotRead readSlot(ProcessRole role, LogSlot slot) const = 0;
    virtual void bindProbeThread() noexcept = 0;
    virtual void cancelProbeIo() noexcept = 0;
};

class ArchiveTarget {
public:
    virtual ~ArchiveTarget() = default;
    virtual bool createTemporary() = 0;
    virtual bool write(std::string_view bytes) = 0;
    virtual bool flush() = 0;
    virtual PublishStatus publish(const CancelFlag& stop) = 0;
    virtual bool discard() noexcept = 0;
};

struct ArchiveDestination {
    DestinationStatus status = DestinationStatus::Invalid;
    std::unique_ptr<ArchiveTarget> target;
};

class LogPlatform {
public:
    virtual ~LogPlatform() = default;

    virtual UtcTime utcNow() const noexcept = 0;
    virtual std::chrono::steady_clock::time_point steadyNow() const noexcept = 0;
    virtual std::uint64_t newRunId() = 0;
    virtual std::unique_ptr<LogQueue> createQueue() = 0;
    virtual void bindWriterThread() noexcept = 0;
    virtual void cancelWriterIo() noexcept = 0;

    virtual IoStatus openWriter(ProcessRole role) = 0;
    virtual std::size_t currentSize() const noexcept = 0;
    virtual IoStatus append(std::string_view line) = 0;
    virtual IoStatus truncateCurrent(std::size_t length) = 0;
    virtual IoStatus flushWriter() = 0;
    virtual IoStatus rotate() = 0;
    virtual std::optional<SourceKey> writerSource() { return {}; }
    virtual void suspendWriter() noexcept = 0;
    virtual void closeWriter() noexcept = 0;
    virtual bool tryDebugOutput(std::string_view canonicalLine) noexcept = 0;

    virtual LogLocation location() = 0;
    virtual std::shared_ptr<SnapshotSource> openSnapshotSource() { return {}; }
    virtual WriterState writerState(ProcessRole role) = 0;
    virtual SlotStamp inspectSlot(ProcessRole role, LogSlot slot) = 0;
    virtual SlotRead readSlot(ProcessRole role, LogSlot slot) = 0;
    virtual ArchiveDestination prepareArchive(const std::filesystem::path& target) = 0;
};

} // namespace motedeck::diagnostics

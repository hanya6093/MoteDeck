#include "process/fixture.h"

#include <utility>

#include "diagnostics/fixtures.h"

namespace motedeck::process::test {
namespace log = diagnostics;
namespace {

constexpr std::uint32_t kDebugByteLimit = 4u * 1024 * 1024;

class ObservedPlatform final : public log::LogPlatform {
public:
    ObservedPlatform(ProcessRole role, std::unique_ptr<LogPlatform> platform)
        : role_(role), platform_(std::move(platform))
    {
        std::string control = R"({"event":"start","level":"info","module":"process","result":"begin","role":")";
        control += processRoleName(role_);
        control += R"(","runId":"1","seq":"1","time":"2025-06-15T15:06:40.123Z","v":1})";
        control += '\n';
        DebugEvidence sample;
        evidence().debug.positiveSample = inspectDebugLine(role_, control, sample) && sample.attempts == 1
            && sample.bytes == control.size() && !sample.invalid;
    }

    log::UtcTime utcNow() const noexcept override { return platform_->utcNow(); }
    std::chrono::steady_clock::time_point steadyNow() const noexcept override { return platform_->steadyNow(); }
    std::uint64_t newRunId() override { return platform_->newRunId(); }
    std::unique_ptr<log::LogQueue> createQueue() override { return platform_->createQueue(); }
    void bindWriterThread() noexcept override { platform_->bindWriterThread(); }
    void cancelWriterIo() noexcept override { platform_->cancelWriterIo(); }
    log::IoStatus openWriter(ProcessRole role) override { return platform_->openWriter(role); }
    std::size_t currentSize() const noexcept override { return platform_->currentSize(); }
    log::IoStatus append(std::string_view line) override { return platform_->append(line); }
    log::IoStatus truncateCurrent(std::size_t length) override { return platform_->truncateCurrent(length); }
    log::IoStatus flushWriter() override { return platform_->flushWriter(); }
    log::IoStatus rotate() override { return platform_->rotate(); }
    std::optional<log::SourceKey> writerSource() override { return platform_->writerSource(); }
    void suspendWriter() noexcept override { platform_->suspendWriter(); }
    void closeWriter() noexcept override { platform_->closeWriter(); }
    bool tryDebugOutput(std::string_view line) noexcept override { return inspectDebugLine(role_, line, evidence().debug); }
    log::LogLocation location() override { return platform_->location(); }
    std::shared_ptr<log::SnapshotSource> openSnapshotSource() override { return platform_->openSnapshotSource(); }
    log::WriterState writerState(ProcessRole role) override { return platform_->writerState(role); }
    log::SlotStamp inspectSlot(ProcessRole role, log::LogSlot slot) override { return platform_->inspectSlot(role, slot); }
    log::SlotRead readSlot(ProcessRole role, log::LogSlot slot) override { return platform_->readSlot(role, slot); }
    log::ArchiveDestination prepareArchive(const std::filesystem::path& target) override
    {
        return platform_->prepareArchive(target);
    }

private:
    ProcessRole role_;
    std::unique_ptr<LogPlatform> platform_;
};

} // namespace

bool inspectDebugLine(ProcessRole role, std::string_view line, DebugEvidence& observed) noexcept
{
    if (observed.attempts < kDebugByteLimit) {
        ++observed.attempts;
    }
    if (line.empty() || line.size() > log::detail::kRecordLimit || line.size() > kDebugByteLimit - observed.bytes) {
        observed.invalid = true;
        return false;
    }
    observed.bytes += static_cast<std::uint32_t>(line.size());
    try {
        if (!containsMarker(line) && log::detail::decodeRecord(line, role)) {
            return true;
        }
    } catch (...) {
        // Only the invalid verdict crosses the observation boundary.
    }
    observed.invalid = true;
    return false;
}

std::unique_ptr<log::LogPlatform> makeObservedPlatform(ProcessRole role)
{
    const auto& launch = description();
    auto inner = log::test::platformForFixture(QString::fromWCharArray(launch.root.data()),
                                               QString::fromWCharArray(launch.prefix.data()));
    return inner ? std::make_unique<ObservedPlatform>(role, std::move(inner)) : nullptr;
}

} // namespace motedeck::process::test

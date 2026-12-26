#pragma once

#include <map>

#include <QByteArray>
#include <QString>
#include <QTemporaryDir>

#include "common/diagnostics/event_codec.h"
#include "common/diagnostics/log_snapshot.h"
#include "platform/windows/diagnostics/windows_session.h"

namespace motedeck::diagnostics::test {

namespace native = motedeck::windows::diagnostics_detail;

inline constexpr native::SessionGroup kTestSession{91, 123456789};
inline constexpr UtcTime kTime{std::chrono::milliseconds{1750000000123}};

struct Evidence {
    std::map<std::uint32_t, native::SessionQuery> sessionReplies;
    std::vector<std::uint32_t> visible{kTestSession.number};
    std::vector<native::SessionGroup> verifyLocks;
    mutable std::map<std::uint32_t, unsigned> observations;
    mutable std::map<std::uint32_t, unsigned> observationsWithFourLocks;
    mutable unsigned enumerations = 0;
    bool freezeClock = false;
    std::atomic<std::uint64_t> currentLogon{kTestSession.logon};
};

class ManagedLog : public ProcessLog {
public:
    using ProcessLog::ProcessLog;

    ~ManagedLog()
    {
        while (close() == FlushResult::Timeout) {
        }
    }
};

class Sandbox {
public:
    Sandbox();

    bool valid() const;
    QString base() const;
    QString prefix() const;
    std::filesystem::path archive() const;
    QString directory(native::SessionGroup group = kTestSession) const;
    QString slot(ProcessRole role, LogSlot slot, native::SessionGroup group = kTestSession) const;
    std::unique_ptr<LogPlatform> platform(std::shared_ptr<Evidence> evidence = {}) const;

private:
    QTemporaryDir temporary_;
    QString prefix_;
};

class DebugReceiver : public LogPlatform {
public:
    UtcTime utcNow() const noexcept override;
    std::chrono::steady_clock::time_point steadyNow() const noexcept override;
    std::uint64_t newRunId() override;
    std::unique_ptr<LogQueue> createQueue() override;
    void bindWriterThread() noexcept override;
    void cancelWriterIo() noexcept override;
    IoStatus openWriter(ProcessRole) override;
    std::size_t currentSize() const noexcept override;
    IoStatus append(std::string_view) override;
    IoStatus truncateCurrent(std::size_t) override;
    IoStatus flushWriter() override;
    IoStatus rotate() override;
    void suspendWriter() noexcept override;
    void closeWriter() noexcept override;
    bool tryDebugOutput(std::string_view line) noexcept override;
    LogLocation location() override;
    WriterState writerState(ProcessRole) override;
    SlotStamp inspectSlot(ProcessRole, LogSlot) override;
    SlotRead readSlot(ProcessRole, LogSlot) override;
    ArchiveDestination prepareArchive(const std::filesystem::path&) override;

    std::array<char, detail::kRecordLimit> observed{};
    std::size_t length = 0;
    bool reject = false;
};

Event event(EventKind kind, Result result = Result::Ok);
QByteArray encoded(ProcessRole role, const Event& event, std::uint64_t sequence, std::uint64_t run = 1);
QByteArray contents(const QString& path);
bool writeContents(const QString& path, const QByteArray& contents);
QString pathText(const std::filesystem::path& path);
std::optional<std::map<QByteArray, QByteArray>> readZip(const std::filesystem::path& path);
bool checkZipCrc(const QByteArray& archive, const std::map<QByteArray, QByteArray>& extracted);
int runRoleFixture(const QStringList& arguments);
std::unique_ptr<LogPlatform> platformForFixture(const QString& base, const QString& prefix);
int runGuardFixture(int argc, char** argv);
int runEmptyBridgeFixture(int argc, char** argv);
int runFatalFixture(int argc, char** argv, std::string_view mode, bool active);

} // namespace motedeck::diagnostics::test

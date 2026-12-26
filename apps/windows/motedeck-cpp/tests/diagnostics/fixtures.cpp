#include "fixtures.h"

#include <algorithm>
#include <cstring>
#include <future>
#include <iostream>
#include <utility>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QUuid>

#include "common/diagnostics/qt_log_bridge.h"
#include "platform/windows/diagnostics/windows_log_platform.h"
#include "platform/windows/diagnostics/windows_queue.h"

namespace motedeck::diagnostics::test {
namespace {

bool allWritersLocked(const native::LogContext& context, native::SessionGroup group, PSID user)
{
    for (const auto role : kProcessRoles) {
        native::WriterLock lock;
        if (lock.acquire(native::writerMutex(context, group, role), user, false) != native::LockState::Busy) {
            return false;
        }
    }
    return true;
}

class IsolatedEnvironment final : public native::LogEnvironment {
public:
    IsolatedEnvironment(const QString& root, const QString& prefix, std::shared_ptr<Evidence> evidence)
        : root_(native::parseLocalPath((QDir::toNativeSeparators(root) + QStringLiteral("\\MoteDeck\\logs\\cpp")).toStdWString())),
          prefix_(prefix.toStdWString()), evidence_(std::move(evidence))
    {
        HANDLE raw = nullptr;
        if (!::OpenProcessToken(::GetCurrentProcess(), TOKEN_QUERY, &raw)) {
            return;
        }
        const native::Handle token{raw};
        DWORD length = 0;
        ::GetTokenInformation(token.get(), TokenUser, nullptr, 0, &length);
        if (length < sizeof(TOKEN_USER)) {
            return;
        }
        data_.resize((length + sizeof(std::max_align_t) - 1) / sizeof(std::max_align_t));
        if (!::GetTokenInformation(token.get(), TokenUser, data_.data(), length, &length)) {
            data_.clear();
        }
    }

    std::optional<native::LogContext> context() const override
    {
        if (!root_ || !user()) {
            return std::nullopt;
        }
        auto current = kTestSession;
        if (evidence_) {
            current.logon = evidence_->currentLogon.load();
        }
        return native::LogContext{*root_, current, prefix_};
    }

    std::optional<native::LocalPath> managedRoot() const override { return root_; }

    std::chrono::steady_clock::time_point steadyNow() const noexcept override
    {
        return evidence_ && evidence_->freezeClock ? std::chrono::steady_clock::time_point{std::chrono::seconds{17}}
                                                   : std::chrono::steady_clock::now();
    }

    native::SessionQuery querySession(std::uint32_t session) const override
    {
        if (evidence_) {
            ++evidence_->observations[session];
            for (const auto group : evidence_->verifyLocks) {
                if (group.number == session) {
                    const auto current = context();
                    if (current && std::async(std::launch::async, allWritersLocked, *current, group, user()).get()) {
                        ++evidence_->observationsWithFourLocks[session];
                    }
                    break;
                }
            }
            const auto result = evidence_->sessionReplies.find(session);
            if (result != evidence_->sessionReplies.end()) {
                return result->second;
            }
        }
        if (session == kTestSession.number) {
            return {evidence_ ? evidence_->currentLogon.load() : kTestSession.logon, ERROR_SUCCESS};
        }
        return {std::nullopt, ERROR_ACCESS_DENIED};
    }

    std::optional<std::vector<std::uint32_t>> visibleSessions() const override
    {
        if (evidence_) {
            ++evidence_->enumerations;
            return evidence_->visible;
        }
        return std::nullopt;
    }

    PSID user() const noexcept override
    {
        return data_.empty() ? nullptr : reinterpret_cast<const TOKEN_USER*>(data_.data())->User.Sid;
    }

private:
    std::optional<native::LocalPath> root_;
    std::wstring prefix_;
    std::shared_ptr<Evidence> evidence_;
    std::vector<std::max_align_t> data_;
};

std::unique_ptr<LogPlatform> isolatedPlatform(const QString& base, const QString& prefix, std::shared_ptr<Evidence> evidence)
{
    return native::makeWindowsLogPlatform(std::make_unique<IsolatedEnvironment>(base, prefix, std::move(evidence)));
}

std::uint32_t referenceCrc(const QByteArray& contents)
{
    std::uint32_t remainder = 0xffffffffu;
    for (const auto byte : contents) {
        remainder ^= static_cast<unsigned char>(byte);
        for (int bit = 0; bit < 8; ++bit) {
            if (remainder % 2) {
                remainder = (remainder / 2) ^ 0xedb88320u;
            } else {
                remainder /= 2;
            }
        }
    }
    return ~remainder;
}

std::uint32_t integer(const QByteArray& bytes, int offset, int size)
{
    std::uint32_t result = 0;
    for (int index = 0; index < size; ++index) {
        result |= std::uint32_t{static_cast<unsigned char>(bytes.at(offset + index))} << (index * 8);
    }
    return result;
}

} // namespace

Sandbox::Sandbox()
    : prefix_(QStringLiteral("Local\\MoteDeck.Diagnostics.Test.") + QUuid::createUuid().toString(QUuid::WithoutBraces))
{
}

bool Sandbox::valid() const
{
    return temporary_.isValid();
}

QString Sandbox::base() const
{
    return temporary_.path();
}

QString Sandbox::prefix() const
{
    return prefix_;
}

std::filesystem::path Sandbox::archive() const
{
    return (base() + QStringLiteral("/Diagnostic export 样本.ZIP")).toStdWString();
}

QString Sandbox::directory(native::SessionGroup group) const
{
    return base() + QStringLiteral("/MoteDeck/logs/cpp/") + QString::fromStdWString(native::groupName(group));
}

QString Sandbox::slot(ProcessRole role, LogSlot slotValue, native::SessionGroup group) const
{
    return directory(group) + QLatin1Char('/') + QString::fromStdWString(native::logName(role, slotValue));
}

std::unique_ptr<LogPlatform> Sandbox::platform(std::shared_ptr<Evidence> evidence) const
{
    return isolatedPlatform(base(), prefix(), std::move(evidence));
}

std::unique_ptr<LogPlatform> platformForFixture(const QString& base, const QString& prefix)
{
    return isolatedPlatform(base, prefix, {});
}

UtcTime DebugReceiver::utcNow() const noexcept { return kTime; }
std::chrono::steady_clock::time_point DebugReceiver::steadyNow() const noexcept { return std::chrono::steady_clock::now(); }
std::uint64_t DebugReceiver::newRunId() { return 1; }
std::unique_ptr<LogQueue> DebugReceiver::createQueue() { return native::makeQueue(); }
void DebugReceiver::bindWriterThread() noexcept {}
void DebugReceiver::cancelWriterIo() noexcept {}
IoStatus DebugReceiver::openWriter(ProcessRole) { return LogFailure{Reason::Access, std::nullopt}; }
std::size_t DebugReceiver::currentSize() const noexcept { return 0; }
IoStatus DebugReceiver::append(std::string_view) { return LogFailure{Reason::Access, std::nullopt}; }
IoStatus DebugReceiver::truncateCurrent(std::size_t) { return LogFailure{Reason::Access, std::nullopt}; }
IoStatus DebugReceiver::flushWriter() { return LogFailure{Reason::Access, std::nullopt}; }
IoStatus DebugReceiver::rotate() { return LogFailure{Reason::Access, std::nullopt}; }
void DebugReceiver::suspendWriter() noexcept {}
void DebugReceiver::closeWriter() noexcept {}

bool DebugReceiver::tryDebugOutput(std::string_view line) noexcept
{
    if (reject || line.size() > observed.size()) {
        return false;
    }
    std::copy(line.begin(), line.end(), observed.begin());
    length = line.size();
    return true;
}

LogLocation DebugReceiver::location() { return {}; }
WriterState DebugReceiver::writerState(ProcessRole) { return WriterState::Unknown; }
SlotStamp DebugReceiver::inspectSlot(ProcessRole, LogSlot) { return {}; }
SlotRead DebugReceiver::readSlot(ProcessRole, LogSlot) { return {}; }
ArchiveDestination DebugReceiver::prepareArchive(const std::filesystem::path&) { return {}; }

Event event(EventKind kind, Result result)
{
    Event value;
    value.kind = kind;
    value.result = result;
    return value;
}

QByteArray encoded(ProcessRole role, const Event& event, std::uint64_t sequence, std::uint64_t run)
{
    const detail::Record row{event, role, {run, sequence, kTime}, std::nullopt, std::nullopt};
    const auto line = detail::encodeRecord(row);
    return {line.data(), static_cast<int>(line.size())};
}

QString pathText(const std::filesystem::path& path)
{
    return QString::fromStdWString(path.native());
}

QByteArray contents(const QString& path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray{};
}

bool writeContents(const QString& path, const QByteArray& bytes)
{
    if (!QDir().mkpath(QFileInfo(path).absolutePath())) {
        return false;
    }
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size();
}

std::optional<std::map<QByteArray, QByteArray>> readZip(const std::filesystem::path& path)
{
    QProcess unzip;
    auto variables = QProcessEnvironment::systemEnvironment();
    variables.insert(QStringLiteral("MOTEDECK_TEST_ZIP"), pathText(path));
    unzip.setProcessEnvironment(variables);
    const auto command = QStringLiteral(
        "$ErrorActionPreference='Stop'; Add-Type -AssemblyName System.IO.Compression.FileSystem; "
        "$archive=[IO.Compression.ZipFile]::OpenRead($env:MOTEDECK_TEST_ZIP); "
        "try { $members=@{}; foreach($entry in $archive.Entries) { "
        "if($members.ContainsKey($entry.FullName)) { throw 'Duplicate ZIP member' }; "
        "$stream=$entry.Open(); $buffer=New-Object IO.MemoryStream; "
        "try { $stream.CopyTo($buffer); $members.Add($entry.FullName,[Convert]::ToBase64String($buffer.ToArray())) } "
        "finally { $stream.Dispose(); $buffer.Dispose() } }; "
        "$members | ConvertTo-Json -Compress } finally { $archive.Dispose() }");
    unzip.start(QStringLiteral("powershell.exe"), {QStringLiteral("-NoProfile"), QStringLiteral("-NonInteractive"),
                                                  QStringLiteral("-Command"), command});
    if (!unzip.waitForFinished(8000) || unzip.exitStatus() != QProcess::NormalExit || unzip.exitCode() != 0) {
        return std::nullopt;
    }
    const auto document = QJsonDocument::fromJson(unzip.readAllStandardOutput());
    if (!document.isObject()) {
        return std::nullopt;
    }
    const auto object = document.object();
    std::map<QByteArray, QByteArray> members;
    for (auto member = object.begin(); member != object.end(); ++member) {
        if (!member.value().isString()) {
            return std::nullopt;
        }
        members.emplace(member.key().toLatin1(), QByteArray::fromBase64(member.value().toString().toLatin1()));
    }
    return members;
}

bool checkZipCrc(const QByteArray& archive, const std::map<QByteArray, QByteArray>& extracted)
{
    int cursor = 0;
    std::size_t lookedAt = 0;
    while (cursor <= archive.size() - 30 && integer(archive, cursor, 4) == 0x04034b50u) {
        const auto method = integer(archive, cursor + 8, 2);
        const auto crc = integer(archive, cursor + 14, 4);
        const auto stored = integer(archive, cursor + 18, 4);
        const auto length = integer(archive, cursor + 22, 4);
        const auto nameBytes = static_cast<int>(integer(archive, cursor + 26, 2));
        const auto extraBytes = integer(archive, cursor + 28, 2);
        cursor += 30;
        if (method != 0 || extraBytes != 0 || stored != length || nameBytes > archive.size() - cursor) {
            return false;
        }
        const auto name = archive.mid(cursor, nameBytes);
        const auto item = extracted.find(name);
        if (item == extracted.end() || item->second.size() < 0 || length != static_cast<std::uint32_t>(item->second.size())
            || crc != referenceCrc(item->second)) {
            return false;
        }
        cursor += nameBytes;
        if (length > static_cast<std::uint32_t>(archive.size() - cursor)
            || archive.mid(cursor, static_cast<int>(length)) != item->second) {
            return false;
        }
        cursor += static_cast<int>(length);
        ++lookedAt;
    }
    return lookedAt == extracted.size() && cursor <= archive.size() - 4
        && integer(archive, cursor, 4) == 0x02014b50u;
}

int runRoleFixture(const QStringList& arguments)
{
    if (arguments.size() != 5 || !arguments[3].startsWith(QStringLiteral("Local\\MoteDeck.Diagnostics.Test."))) {
        return 10;
    }
    bool valid = false;
    const auto index = arguments[4].toUInt(&valid);
    if (!valid || index >= kProcessRoles.size()) {
        return 11;
    }
    ManagedLog writer{kProcessRoles[index], isolatedPlatform(arguments[2], arguments[3], {})};
    if (writer.start() != StartResult::Started) {
        return 12;
    }
    const auto sink = writer.sink();
    {
        QtLogBridge bridge{sink};
        if (!bridge.installed() || sink.trySubmit(event(EventKind::ProcessStart, Result::Begin)) != SubmitResult::Accepted
            || writer.flush(std::chrono::seconds{3}) != FlushResult::Complete) {
            return 13;
        }
        std::cout << "ready" << std::endl;
        std::string command;
        if (!std::getline(std::cin, command) || command != "begin") {
            return 14;
        }
        constexpr std::array flow{EventKind::ConfigLoad, EventKind::Translation, EventKind::CommonStyle,
                                  EventKind::LightStyle, EventKind::DarkStyle, EventKind::DeviceSelect,
                                  EventKind::DeviceConnect, EventKind::InputReceive, EventKind::InputMap,
                                  EventKind::InputCancel, EventKind::InputRelease};
        for (const auto kind : flow) {
            if (sink.trySubmit(event(kind)) != SubmitResult::Accepted) {
                return 15;
            }
        }
        if (sink.trySubmit(event(EventKind::ProcessStop, Result::Stopped)) != SubmitResult::Accepted
            || sink.trySubmit(event(EventKind::ProcessExit)) != SubmitResult::Accepted) {
            return 16;
        }
    }
    return writer.close() == FlushResult::Complete ? 0 : 17;
}

} // namespace motedeck::diagnostics::test

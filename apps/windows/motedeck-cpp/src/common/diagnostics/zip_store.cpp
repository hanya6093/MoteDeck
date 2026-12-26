#include "common/diagnostics/snapshot_data.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

namespace motedeck::diagnostics::detail {
namespace {

constexpr std::size_t kManifestLimit = 8192;

struct ZipMember {
    std::string name;
    std::uint32_t crc;
    std::uint32_t length;
    std::uint32_t offset;
};

void put16(std::string& bytes, std::uint16_t value)
{
    bytes.push_back(static_cast<char>(value));
    bytes.push_back(static_cast<char>(value >> 8));
}

void put32(std::string& bytes, std::uint32_t value)
{
    put16(bytes, static_cast<std::uint16_t>(value));
    put16(bytes, static_cast<std::uint16_t>(value >> 16));
}

constexpr std::uint32_t crcEntry(std::uint32_t value) noexcept
{
    for (unsigned bit = 0; bit < 8; ++bit) {
        value = (value >> 1) ^ ((value & 1u) == 0 ? 0u : 0xedb88320u);
    }
    return value;
}

constexpr auto crcTable() noexcept
{
    std::array<std::uint32_t, 256> table{};
    for (std::uint32_t index = 0; index < table.size(); ++index) {
        table[index] = crcEntry(index);
    }
    return table;
}

std::uint32_t crc32(std::string_view bytes) noexcept
{
    constexpr auto table = crcTable();
    auto crc = std::uint32_t{0xffffffffu};
    for (const auto byte : bytes) {
        crc = (crc >> 8) ^ table[(crc ^ static_cast<unsigned char>(byte)) & 0xffu];
    }
    return crc ^ 0xffffffffu;
}

std::string memberName(const SnapshotFile& source)
{
    auto name = std::string{processRoleName(source.role)};
    name += source.slot == LogSlot::Backup ? ".log.1" : ".log";
    return name;
}

QString refreshName(RefreshStatus status)
{
    switch (status) {
    case RefreshStatus::Complete: return QStringLiteral("complete");
    case RefreshStatus::Offline: return QStringLiteral("offline");
    case RefreshStatus::Unknown: return QStringLiteral("unknown");
    case RefreshStatus::Unconfirmed: return QStringLiteral("unconfirmed");
    case RefreshStatus::Incomplete: return QStringLiteral("incomplete");
    }
    return {};
}

QString fileState(MemberStatus state)
{
    switch (state) {
    case MemberStatus::Included: return QStringLiteral("included");
    case MemberStatus::Missing: return QStringLiteral("missing");
    case MemberStatus::Unreadable: return QStringLiteral("unreadable");
    case MemberStatus::Filtered: return QStringLiteral("filtered");
    }
    return {};
}

QByteArray manifest(const Snapshot& snapshot)
{
    QJsonObject refresh;
    for (const auto role : kProcessRoles) {
        const auto status = snapshot.refresh[static_cast<std::size_t>(role)];
        if (status) {
            const auto name = processRoleName(role);
            refresh.insert(QString::fromLatin1(name.data(), static_cast<int>(name.size())), refreshName(*status));
        }
    }
    QJsonArray members;
    for (const auto& member : snapshot.files) {
        const auto label = memberName(member);
        members.append(QJsonObject{
            {QStringLiteral("name"), QString::fromLatin1(label.data(), static_cast<int>(label.size()))},
            {QStringLiteral("status"), fileState(member.status)},
            {QStringLiteral("bytes"), static_cast<int>(member.contents.size())},
            {QStringLiteral("discarded_lines"), static_cast<int>(member.discarded)},
            {QStringLiteral("truncated"), member.truncated},
            {QStringLiteral("changed"), member.changed}
        });
    }
    const QJsonObject metadata{
        {QStringLiteral("schema_version"), 1},
        {QStringLiteral("snapshot_attempts"), static_cast<int>(snapshot.attempts)},
        {QStringLiteral("snapshot_stable"), snapshot.stable},
        {QStringLiteral("incomplete"), snapshot.incomplete},
        {QStringLiteral("includes_configuration"), false},
        {QStringLiteral("includes_recordings"), false},
        {QStringLiteral("flush"), refresh},
        {QStringLiteral("files"), members}
    };
    return QJsonDocument{metadata}.toJson(QJsonDocument::Compact);
}

void writeCommonHeader(std::string& bytes, const ZipMember& member)
{
    put16(bytes, 20);
    put16(bytes, 0);
    put16(bytes, 0);
    put16(bytes, 0);
    put16(bytes, 33);
    put32(bytes, member.crc);
    put32(bytes, member.length);
    put32(bytes, member.length);
    put16(bytes, static_cast<std::uint16_t>(member.name.size()));
    put16(bytes, 0);
}

class ZipWriter {
public:
    explicit ZipWriter(ArchiveTarget& target)
        : target_(target)
    {
    }

    bool add(std::string name, std::string_view contents)
    {
        ZipMember member{std::move(name), crc32(contents), static_cast<std::uint32_t>(contents.size()), offset_};
        std::string header;
        put32(header, 0x04034b50u);
        writeCommonHeader(header, member);
        header += member.name;
        if (!write(header) || !write(contents)) {
            return false;
        }
        members_.push_back(std::move(member));
        return true;
    }

    bool seal()
    {
        const auto start = offset_;
        for (const auto& member : members_) {
            std::string header;
            put32(header, 0x02014b50u);
            put16(header, 20);
            writeCommonHeader(header, member);
            put16(header, 0);
            put16(header, 0);
            put16(header, 0);
            put32(header, 0);
            put32(header, member.offset);
            header += member.name;
            if (!write(header)) {
                return false;
            }
        }
        std::string end;
        put32(end, 0x06054b50u);
        put16(end, 0);
        put16(end, 0);
        put16(end, static_cast<std::uint16_t>(members_.size()));
        put16(end, static_cast<std::uint16_t>(members_.size()));
        put32(end, offset_ - start);
        put32(end, start);
        put16(end, 0);
        return write(end);
    }

private:
    bool write(std::string_view bytes)
    {
        if (!bytes.empty() && !target_.write(bytes)) {
            return false;
        }
        offset_ += static_cast<std::uint32_t>(bytes.size());
        return true;
    }

    ArchiveTarget& target_;
    std::uint32_t offset_ = 0;
    std::vector<ZipMember> members_;
};

ExportResult abandon(ArchiveTarget& target, ExportStatus status, std::optional<ExportPhase> phase = std::nullopt)
{
    return {status, 0, false, phase, !target.discard()};
}

} // namespace

ExportResult writeArchive(ArchiveTarget& target, const Snapshot& snapshot, const CancelFlag& stop)
{
    if (cancelled(stop)) {
        return {ExportStatus::Cancelled};
    }
    ZipWriter zip{target};
    std::size_t count = 0;
    try {
        if (!target.createTemporary()) {
            return abandon(target, ExportStatus::WriteFailed, ExportPhase::Temporary);
        }
        for (const auto& member : snapshot.files) {
            if (member.status != MemberStatus::Included) {
                continue;
            }
            if (cancelled(stop)) {
                return abandon(target, ExportStatus::Cancelled);
            }
            if (!zip.add(memberName(member), member.contents)) {
                return abandon(target, ExportStatus::WriteFailed, ExportPhase::Temporary);
            }
            ++count;
        }
        if (cancelled(stop)) {
            return abandon(target, ExportStatus::Cancelled);
        }
        const auto metadata = manifest(snapshot);
        const auto size = static_cast<std::size_t>(metadata.size());
        if (size > kManifestLimit || !zip.add("export-info.json", {metadata.constData(), size})
            || !zip.seal() || !target.flush()) {
            return abandon(target, ExportStatus::WriteFailed, ExportPhase::Temporary);
        }
    } catch (...) {
        return abandon(target, ExportStatus::WriteFailed, ExportPhase::Temporary);
    }
    if (cancelled(stop)) {
        return abandon(target, ExportStatus::Cancelled);
    }
    try {
        const auto result = target.publish(stop);
        if (result == PublishStatus::Published) {
            return {ExportStatus::Exported, count, snapshot.incomplete};
        }
        if (result == PublishStatus::Cancelled) {
            return abandon(target, ExportStatus::Cancelled);
        }
    } catch (...) {
        return abandon(target, ExportStatus::WriteFailed, ExportPhase::Publish);
    }
    return abandon(target, ExportStatus::WriteFailed, ExportPhase::Publish);
}

} // namespace motedeck::diagnostics::detail

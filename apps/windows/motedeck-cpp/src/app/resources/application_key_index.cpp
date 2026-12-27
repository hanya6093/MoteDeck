#include "app/resources/application_key_index.h"

#include <QCryptographicHash>
#include <QString>
#include <QtEndian>

namespace motedeck::resources {
namespace {

constexpr int magicSize = 16;
constexpr quint8 hashesTag = 0x42;
constexpr quint8 messagesTag = 0x69;
constexpr quint8 translationTag = 0x03;
constexpr quint8 commentTag = 0x08;
constexpr quint8 sourceTag = 0x06;
constexpr quint8 contextTag = 0x07;
constexpr quint8 endTag = 0x01;

class Fields
{
public:
    explicit Fields(QByteArray bytes) : bytes_(std::move(bytes)) {}

    bool atEnd() const { return offset_ == bytes_.size(); }

    bool tag(quint8 expected)
    {
        return !atEnd() && static_cast<quint8>(bytes_.at(offset_++)) == expected;
    }

    bool field(quint8 expected, QByteArray& value)
    {
        if (!tag(expected) || bytes_.size() - offset_ < 4) {
            return false;
        }
        const auto length = qFromBigEndian<quint32>(bytes_.constData() + offset_);
        offset_ += 4;
        if (length > static_cast<quint32>(bytes_.size() - offset_)) {
            return false;
        }
        value = QByteArray::fromRawData(bytes_.constData() + offset_, static_cast<int>(length));
        offset_ += static_cast<int>(length);
        return true;
    }

private:
    QByteArray bytes_;
    int offset_ = 0;
};

using GroupKey = std::pair<QByteArray, QByteArray>;
using LogicalGroups = std::map<GroupKey, std::map<QByteArray, QByteArray>>;

QByteArray digestTranslation(const QByteArray& utf16)
{
    QString text;
    text.resize(utf16.size() / 2);
    for (int i = 0; i < text.size(); ++i) {
        text[i] = QChar(qFromBigEndian<quint16>(utf16.constData() + i * 2));
    }
    return QCryptographicHash::hash(text.toUtf8(), QCryptographicHash::Sha256).toHex();
}

} // namespace

std::optional<ApplicationKeyIndex> ApplicationKeyIndex::build(const CheckedCatalog& catalog,
    const ApplicationLogicalKey* logicalKeys, size_t count)
{
    LogicalGroups logicalGroups;
    for (size_t i = 0; i < count; ++i) {
        const auto& key = logicalKeys[i];
        logicalGroups[{key.context, key.source}].emplace(key.comment, key.translationDigest);
    }

    const auto& bytes = catalog.bytes();
    if (bytes.size() <= magicSize) {
        return std::nullopt;
    }
    Fields blocks(QByteArray::fromRawData(bytes.constData() + magicSize, bytes.size() - magicSize));
    QByteArray hashes;
    QByteArray messages;
    if (!blocks.field(hashesTag, hashes) || !blocks.field(messagesTag, messages) || !blocks.atEnd()) {
        return std::nullopt;
    }

    ApplicationKeyIndex index;
    std::map<GroupKey, QByteArray> stripped;
    Fields records(messages);
    while (!records.atEnd()) {
        QByteArray utf16;
        QByteArray physical;
        QByteArray source;
        QByteArray context;
        if (!records.field(translationTag, utf16) || !records.field(commentTag, physical)
            || !records.field(sourceTag, source) || !records.field(contextTag, context)
            || !records.tag(endTag) || utf16.size() % 2 != 0) {
            return std::nullopt;
        }

        const GroupKey group(QByteArray(context.constData(), context.size()), QByteArray(source.constData(), source.size()));
        const auto logical = logicalGroups.find(group);
        if (!physical.isEmpty() || logical == logicalGroups.end()) {
            const QByteArray comment(physical.constData(), physical.size());
            index.comments_.emplace(Key(group.first, group.second, comment), comment);
            if (logical != logicalGroups.end()) {
                logical->second.erase(comment);
            }
        } else {
            stripped.emplace(group, digestTranslation(utf16));
        }
    }

    for (const auto& record : stripped) {
        const auto& group = record.first;
        const auto& candidates = logicalGroups.at(group);
        const QByteArray* match = nullptr;
        for (const auto& candidate : candidates) {
            if (candidate.second != record.second) {
                continue;
            }
            if (match) {
                match = nullptr;
                break;
            }
            match = &candidate.first;
        }
        if (match) {
            index.comments_.emplace(Key(group.first, group.second, *match), QByteArray(""));
        } else {
            index.hasAmbiguities_ = true;
        }
    }
    return index;
}

const QByteArray* ApplicationKeyIndex::physicalComment(const char* context, const char* source, const char* comment) const
{
    const auto entry = comments_.find(Key(context, source, comment ? comment : ""));
    return entry == comments_.end() ? nullptr : &entry->second;
}

} // namespace motedeck::resources

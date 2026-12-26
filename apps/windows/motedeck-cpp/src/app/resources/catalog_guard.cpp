#include "app/resources/catalog_guard.h"

#include <QMap>
#include <QString>
#include <QTextCodec>
#include <QtEndian>

#include <algorithm>
#include <set>
#include <tuple>
#include <utility>
#include <vector>

namespace motedeck::resources {
namespace {

constexpr char qmMagic[] = "\x3c\xb8\x64\x18\xca\xef\x9c\x95\xcd\x21\x1c\xbf\x60\xa1\xbd\xdd";
constexpr int qmMagicSize = sizeof(qmMagic) - 1;
constexpr quint8 hashesTag = 0x42;
constexpr quint8 messagesTag = 0x69;
constexpr quint8 translationTag = 0x03;
constexpr quint8 commentTag = 0x08;
constexpr quint8 sourceTag = 0x06;
constexpr quint8 contextTag = 0x07;
constexpr quint8 endTag = 0x01;
constexpr int indexEntrySize = 2 * sizeof(quint32);

class Cursor
{
public:
    explicit Cursor(const QByteArray& bytes)
        : next_(bytes.constData()), remaining_(bytes.size())
    {
    }

    bool atEnd() const noexcept { return remaining_ == 0; }
    const char* position() const noexcept { return next_; }

    bool readTag(quint8 tag)
    {
        if (atEnd() || static_cast<quint8>(*next_) != tag) {
            return false;
        }
        advance(1);
        return true;
    }

    bool readNumber(quint32& number)
    {
        if (remaining_ < static_cast<int>(sizeof(number))) {
            return false;
        }
        number = qFromBigEndian<quint32>(next_);
        advance(sizeof(number));
        return true;
    }

    bool readField(quint8 tag, QByteArray& field)
    {
        quint32 size = 0;
        if (!readTag(tag) || !readNumber(size) || size > static_cast<quint32>(remaining_)) {
            return false;
        }
        const auto length = static_cast<int>(size);
        field = QByteArray::fromRawData(next_, length);
        advance(length);
        return true;
    }

private:
    void advance(int size) noexcept
    {
        next_ += size;
        remaining_ -= size;
    }

    const char* next_;
    int remaining_;
};

CatalogInspection formatError(const QByteArray& snapshot, const char* at, const char* error)
{
    return {CatalogStatus::Format, std::nullopt, static_cast<int>(at - snapshot.constData()), error};
}

bool readUtf8(const QByteArray& bytes, QString& text)
{
    if (bytes.contains('\0')) {
        return false;
    }
    const auto* codec = QTextCodec::codecForName("UTF-8");
    QTextCodec::ConverterState state(QTextCodec::IgnoreHeader);
    text = codec->toUnicode(bytes.constData(), bytes.size(), &state);
    return state.invalidChars == 0 && state.remainingChars == 0;
}

bool readUtf16(const QByteArray& bytes, QString& text)
{
    if (bytes.size() % 2 != 0) {
        return false;
    }
    text.resize(bytes.size() / 2);
    bool needsLowSurrogate = false;
    for (int i = 0; i < text.size(); ++i) {
        const QChar character(qFromBigEndian<quint16>(bytes.constData() + 2 * i));
        if (character.isNull() || character.isLowSurrogate() != needsLowSurrogate) {
            return false;
        }
        needsLowSurrogate = character.isHighSurrogate();
        text[i] = character;
    }
    return !needsLowSurrogate;
}

// Qt Linguist indexes an uncompressed message by the ELF hash of source plus comment.
quint32 messageHash(const QByteArray& source, const QByteArray& comment)
{
    quint32 hash = 0;
    for (const auto* field : {&source, &comment}) {
        for (const auto byte : *field) {
            hash = (hash << 4) + static_cast<quint8>(byte);
            const quint32 highBits = hash & 0xf0000000u;
            hash = (hash ^ (highBits >> 24)) & ~highBits;
        }
    }
    return hash == 0 ? 1 : hash;
}

using Placeholders = QMap<QString, int>;

bool isAsciiDigit(QChar character)
{
    return character >= QLatin1Char('0') && character <= QLatin1Char('9');
}

bool countPlaceholders(QStringView text, Placeholders& counts)
{
    for (qsizetype position = 0; position < text.size(); ++position) {
        if (text[position] != QLatin1Char('%')) {
            continue;
        }
        const auto start = position;
        auto end = start + 1;
        if (end < text.size() && text[end] == QLatin1Char('L')) {
            ++end;
        }
        if (end == text.size()) {
            continue;
        }
        if (text[end] == QLatin1Char('n')) {
            ++end;
        } else if (text[end].digitValue() != -1) {
            const auto digits = end;
            do {
                if (!isAsciiDigit(text[end])) {
                    return false;
                }
                ++end;
            } while (end < text.size() && text[end].digitValue() != -1);
            if (text[digits] == QLatin1Char('0') || end - digits > 2) {
                return false;
            }
        } else {
            continue;
        }
        ++counts[text.mid(start, end - start).toString()];
        position = end - 1;
    }
    return true;
}

} // namespace

CheckedCatalog::CheckedCatalog(QByteArray bytes) noexcept
    : bytes_(std::move(bytes))
{
}

const QByteArray& CheckedCatalog::bytes() const noexcept
{
    return bytes_;
}

bool matchingPlaceholders(QStringView source, QStringView translation)
{
    Placeholders sourceCounts;
    Placeholders translationCounts;
    return countPlaceholders(source, sourceCounts)
        && countPlaceholders(translation, translationCounts)
        && sourceCounts == translationCounts;
}

CatalogInspection inspectCatalog(CatalogId id, const QByteArray& bytes)
{
    if (bytes.size() < qmMagicSize || !bytes.startsWith(qmMagic)) {
        return {CatalogStatus::Format, std::nullopt, 0, "invalid QM signature"};
    }

    // Own a snapshot even when the caller supplied a QByteArray backed by external memory.
    QByteArray snapshot(bytes.constData(), bytes.size());
    const auto blocks = QByteArray::fromRawData(snapshot.constData() + qmMagicSize, snapshot.size() - qmMagicSize);
    Cursor envelope(blocks);
    QByteArray hashes;
    QByteArray messages;
    if (!envelope.readField(hashesTag, hashes) || hashes.isEmpty() || hashes.size() % indexEntrySize != 0) {
        return formatError(snapshot, envelope.position(), "invalid QM hashes block");
    }
    if (!envelope.readField(messagesTag, messages) || messages.isEmpty() || !envelope.atEnd()) {
        return formatError(snapshot, envelope.position(), "invalid QM messages block or extra block data");
    }

    using MessageKey = std::tuple<QByteArray, QByteArray, QByteArray>;
    std::set<MessageKey> keys;
    using IndexEntry = std::pair<quint32, quint32>;
    std::vector<IndexEntry> expectedIndex;
    expectedIndex.reserve(hashes.size() / indexEntrySize);
    Cursor records(messages);
    CatalogStatus status = CatalogStatus::Ok;
    while (!records.atEnd()) {
        const auto* start = records.position();
        if (expectedIndex.size() == static_cast<size_t>(hashes.size() / indexEntrySize)) {
            return formatError(snapshot, start, "QM message count exceeds the index");
        }

        QByteArray translation;
        QByteArray comment;
        QByteArray source;
        QByteArray context;
        if (!records.readField(translationTag, translation)
            || !records.readField(commentTag, comment)
            || !records.readField(sourceTag, source)
            || !records.readField(contextTag, context)
            || !records.readTag(endTag)) {
            return formatError(snapshot, records.position(), "invalid QM message tags or field length");
        }

        QString sourceText;
        QString translatedText;
        QString ignoredText;
        if (source.isEmpty() || context.isEmpty()
            || !readUtf8(source, sourceText)
            || !readUtf8(context, ignoredText)
            || !readUtf8(comment, ignoredText)
            || !readUtf16(translation, translatedText)) {
            return formatError(snapshot, start, "invalid QM message text or encoding");
        }
        if (!keys.emplace(context, source, comment).second) {
            return formatError(snapshot, start, "duplicate QM message key");
        }
        if (id == CatalogId::ApplicationZh
            && (translatedText.trimmed().isEmpty() || !matchingPlaceholders(sourceText, translatedText))) {
            status = CatalogStatus::BadEntry;
        }

        const auto offset = static_cast<quint32>(start - messages.constData());
        expectedIndex.emplace_back(messageHash(source, comment), offset);
    }

    std::sort(expectedIndex.begin(), expectedIndex.end());
    Cursor index(hashes);
    for (const auto& entry : expectedIndex) {
        const auto* start = index.position();
        quint32 hash = 0;
        quint32 offset = 0;
        if (!index.readNumber(hash) || !index.readNumber(offset) || IndexEntry(hash, offset) != entry) {
            return formatError(snapshot, start, "QM hash or offset does not match the sorted message index");
        }
    }
    if (!index.atEnd()) {
        return formatError(snapshot, index.position(), "QM index has unmatched entries");
    }
    return {status, CheckedCatalog(std::move(snapshot))};
}

} // namespace motedeck::resources

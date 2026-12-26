#include "ts_catalog.h"

#include <QFile>
#include <QXmlStreamReader>

#include <limits>
#include <utility>

namespace motedeck::resources::tools {
namespace {

class TsReader
{
public:
    TsReader(const QString& path, const QByteArray& bytes)
        : path_(path), xml_(bytes)
    {
    }

    void start()
    {
        while (advance() != QXmlStreamReader::StartElement) {
            if (xml_.isEndDocument()) {
                fail(QStringLiteral("missing TS root"));
            }
        }
        if (!isNamed("TS") || attribute("language") != QLatin1String("zh_CN")) {
            fail(QStringLiteral("expected a TS root with language zh_CN"));
        }
    }

    void verifyEnvelope()
    {
        start();
        while (advance() != QXmlStreamReader::EndDocument) {
        }
    }

    TsCatalog read()
    {
        start();
        TsCatalog entries;
        while (nextChild()) {
            if (isNamed("context")) {
                readContext(entries);
            } else if (isNamed("defaultcodec") || xml_.name().startsWith(QLatin1String("extra-"))) {
                readText();
            } else {
                failUnexpectedElement();
            }
        }
        while (advance() != QXmlStreamReader::EndDocument) {
        }
        return entries;
    }

private:
    [[noreturn]] void fail(const QString& reason) const
    {
        throw CatalogError{path_, reason, xml_.lineNumber(), xml_.columnNumber()};
    }

    [[noreturn]] void failUnexpectedElement() const
    {
        fail(QStringLiteral("unexpected TS element <%1>").arg(xml_.name().toString()));
    }

    QXmlStreamReader::TokenType advance()
    {
        const auto token = xml_.readNext();
        switch (token) {
        case QXmlStreamReader::Invalid:
            fail(xml_.errorString());
        case QXmlStreamReader::DTD:
            if (xml_.text().trimmed() != QLatin1String("<!DOCTYPE TS>")) {
                fail(QStringLiteral("only a plain <!DOCTYPE TS> declaration is allowed"));
            }
            break;
        case QXmlStreamReader::EntityReference:
        case QXmlStreamReader::ProcessingInstruction:
            fail(QStringLiteral("external references and processing instructions are forbidden"));
        case QXmlStreamReader::StartElement:
            if (isNamed("dependencies") || isNamed("dependency")) {
                fail(QStringLiteral("catalog dependencies are forbidden"));
            }
            if (!xml_.namespaceUri().isEmpty() || !xml_.namespaceDeclarations().isEmpty()) {
                fail(QStringLiteral("TS namespaces are forbidden"));
            }
            for (const auto& attribute : xml_.attributes()) {
                if (!attribute.namespaceUri().isEmpty()) {
                    fail(QStringLiteral("namespaced TS attributes are forbidden"));
                }
            }
            break;
        default:
            break;
        }
        return token;
    }

    bool nextChild()
    {
        for (;;) {
            switch (advance()) {
            case QXmlStreamReader::StartElement:
                return true;
            case QXmlStreamReader::EndElement:
                return false;
            case QXmlStreamReader::Comment:
                break;
            case QXmlStreamReader::Characters:
                if (xml_.isWhitespace()) {
                    break;
                }
                [[fallthrough]];
            default:
                fail(QStringLiteral("expected a TS child element"));
            }
        }
    }

    bool isNamed(const char* name) const
    {
        return xml_.name() == QLatin1String(name);
    }

    QString attribute(const char* name) const
    {
        return xml_.attributes().value(QLatin1String(name)).toString();
    }

    QChar readByte()
    {
        auto value = attribute("value");
        int base = 10;
        if (value.startsWith(QLatin1Char('x'))) {
            value = value.mid(1);
            base = 16;
        }
        bool ok = false;
        const auto byte = value.toUShort(&ok, base);
        if (!ok || byte == 0 || byte > 255 || nextChild()) {
            fail(QStringLiteral("invalid TS byte element"));
        }
        return QChar(byte);
    }

    QString readText()
    {
        QString text;
        for (;;) {
            switch (advance()) {
            case QXmlStreamReader::Characters:
                text += xml_.text();
                break;
            case QXmlStreamReader::EndElement:
                return text;
            case QXmlStreamReader::Comment:
                break;
            case QXmlStreamReader::StartElement:
                if (isNamed("byte")) {
                    text += readByte();
                    break;
                }
                failUnexpectedElement();
            default:
                fail(QStringLiteral("expected TS text"));
            }
        }
    }

    void skipInactiveTranslation()
    {
        qsizetype depth = 1;
        while (depth > 0) {
            switch (advance()) {
            case QXmlStreamReader::StartElement:
                ++depth;
                break;
            case QXmlStreamReader::EndElement:
                --depth;
                break;
            case QXmlStreamReader::EndDocument:
                fail(QStringLiteral("unterminated inactive translation"));
            default:
                break;
            }
        }
    }

    void requireSingleVariant() const
    {
        if (attribute("variants") == QLatin1String("yes")) {
            fail(QStringLiteral("length variants are not allowed in active translations"));
        }
    }

    void readTranslation(TsEntry& entry)
    {
        if (entry.hasTranslation) {
            fail(QStringLiteral("duplicate translation element"));
        }
        entry.hasTranslation = true;
        const auto type = attribute("type");
        if (type == QLatin1String("obsolete") || type == QLatin1String("vanished")) {
            entry.inactive = true;
            skipInactiveTranslation();
            return;
        }
        if (type == QLatin1String("unfinished")) {
            entry.unfinished = true;
        } else if (!type.isNull()) {
            fail(QStringLiteral("unknown translation type"));
        }
        requireSingleVariant();
        if (!entry.numerus) {
            entry.translations.append(readText());
            return;
        }
        while (nextChild()) {
            if (!isNamed("numerusform")) {
                failUnexpectedElement();
            }
            requireSingleVariant();
            entry.translations.append(readText());
        }
    }

    void readMessage(const QString& context, TsCatalog& entries)
    {
        TsEntry entry;
        entry.line = xml_.lineNumber();
        const auto numerus = attribute("numerus");
        if (numerus == QLatin1String("yes")) {
            entry.numerus = true;
        } else if (!numerus.isNull() && numerus != QLatin1String("no")) {
            fail(QStringLiteral("invalid numerus value"));
        }

        QString source;
        QString comment;
        bool hasSource = false;
        bool hasComment = false;
        while (nextChild()) {
            if (isNamed("source") && !hasSource) {
                source = readText();
                hasSource = true;
            } else if (isNamed("comment") && !hasComment) {
                comment = readText();
                hasComment = true;
            } else if (isNamed("translation")) {
                readTranslation(entry);
            } else if (isNamed("location")) {
                if (nextChild()) {
                    failUnexpectedElement();
                }
            } else if (isNamed("oldsource") || isNamed("oldcomment") || isNamed("extracomment")
                || isNamed("translatorcomment") || isNamed("userdata")
                || xml_.name().startsWith(QLatin1String("extra-"))) {
                readText();
            } else {
                failUnexpectedElement();
            }
        }
        if (entry.inactive) {
            return;
        }
        if (source.isEmpty()) {
            fail(QStringLiteral("message source is missing or empty"));
        }
        auto key = TsKey(context, std::move(source), std::move(comment));
        if (!entries.emplace(std::move(key), std::move(entry)).second) {
            fail(QStringLiteral("duplicate active TS message key"));
        }
    }

    void readContext(TsCatalog& entries)
    {
        if (!nextChild() || !isNamed("name")) {
            fail(QStringLiteral("context name is missing"));
        }
        const auto name = readText();
        if (name.isEmpty()) {
            fail(QStringLiteral("context name is empty"));
        }
        while (nextChild()) {
            if (!isNamed("message")) {
                failUnexpectedElement();
            }
            readMessage(name, entries);
        }
    }

    QString path_;
    QXmlStreamReader xml_;
};

} // namespace

void checkTsEnvelope(const QString& path)
{
    TsReader(path, readTsBytes(path)).verifyEnvelope();
}

QByteArray readTsBytes(const QString& path)
{
    QFile input(path);
    if (!input.open(QIODevice::ReadOnly)) {
        throw CatalogError{path, QStringLiteral("cannot read TS: %1").arg(input.errorString())};
    }
    const auto size = input.size();
    if (size <= 0 || size > std::numeric_limits<int>::max()) {
        throw CatalogError{path, QStringLiteral("invalid TS file size")};
    }
    const auto bytes = input.readAll();
    if (input.error() != QFileDevice::NoError || bytes.size() != size || !input.atEnd()) {
        throw CatalogError{path, QStringLiteral("incomplete TS read")};
    }
    return bytes;
}

TsCatalog readTs(const QString& path)
{
    return readTs(path, readTsBytes(path));
}

TsCatalog readTs(const QString& path, const QByteArray& bytes)
{
    return TsReader(path, bytes).read();
}

} // namespace motedeck::resources::tools

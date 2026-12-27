#include "ts_catalog.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QFile>
#include <QSaveFile>
#include <QTextStream>

#include <cstdlib>
#include <set>

namespace motedeck::resources::tools {
namespace {

QByteArray escaped(const QByteArray& bytes)
{
    QByteArray result("\"");
    for (const unsigned char byte : bytes) {
        result += '\\';
        result += static_cast<char>('0' + (byte >> 6));
        result += static_cast<char>('0' + ((byte >> 3) & 7));
        result += static_cast<char>('0' + (byte & 7));
    }
    return result + '"';
}

QByteArray generate(const TsCatalog& catalog)
{
    std::set<std::pair<QString, QString>> disambiguated;
    for (const auto& [key, entry] : catalog) {
        const auto& [context, source, comment] = key;
        if (!entry.inactive && !comment.isEmpty()) {
            disambiguated.emplace(context, source);
        }
    }

    int count = 0;
    QByteArray rows;
    for (const auto& [key, entry] : catalog) {
        const auto& [context, source, comment] = key;
        if (entry.inactive || disambiguated.find({context, source}) == disambiguated.end()) {
            continue;
        }
        QByteArray digest;
        if (!entry.unfinished && entry.hasTranslation && entry.translations.size() == 1
            && !entry.translations.front().trimmed().isEmpty()) {
            digest = QCryptographicHash::hash(entry.translations.front().toUtf8(), QCryptographicHash::Sha256).toHex();
        }
        rows += "    {" + escaped(context.toUtf8()) + ", " + escaped(source.toUtf8()) + ", "
            + escaped(comment.toUtf8()) + ", " + escaped(digest) + "},\n";
        ++count;
    }

    return "#pragma once\n\n#include \"app/resources/application_key_index.h\"\n#include <array>\n\n"
        "namespace motedeck::resources {\nconstexpr std::array<ApplicationLogicalKey, "
        + QByteArray::number(count) + "> applicationLogicalKeys{{\n" + rows + "}};\n}\n";
}

bool publish(const QString& path, const QByteArray& content)
{
    QFile previous(path);
    if (previous.open(QIODevice::ReadOnly) && previous.readAll() == content && previous.error() == QFile::NoError) {
        return true;
    }
    previous.close();

    QSaveFile output(path);
    return output.open(QIODevice::WriteOnly) && output.write(content) == content.size() && output.commit();
}

int run(const QStringList& args)
{
    QTextStream errors(stderr);
    if (args.size() != 3) {
        errors << "Usage: motedeck_catalog_keys <catalog.ts> <output.h>\n";
        return EXIT_FAILURE;
    }
    try {
        if (publish(args[2], generate(readTs(args[1])))) {
            return EXIT_SUCCESS;
        }
        errors << "Cannot publish the application key table.\n";
    } catch (const CatalogError& error) {
        errors << "Cannot read the application key table input: " << error.reason
               << " at " << error.line << ':' << error.column << '\n';
    }
    return EXIT_FAILURE;
}

} // namespace
} // namespace motedeck::resources::tools

int main(int argc, char** argv)
{
    const QCoreApplication app(argc, argv);
    return motedeck::resources::tools::run(app.arguments());
}

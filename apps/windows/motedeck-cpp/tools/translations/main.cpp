#include "app/resources/catalog_guard.h"
#include "ts_catalog.h"

#include <QCoreApplication>
#include <QFile>
#include <QSaveFile>
#include <QTextStream>
#include <QTranslator>

#include <cstdio>
#include <cstdlib>
#include <limits>

namespace motedeck::resources::tools {
namespace {

CatalogInspection readQm(const QString& path, CatalogId id)
{
    QFile input(path);
    if (!input.open(QIODevice::ReadOnly)) {
        throw CatalogError{path, QStringLiteral("cannot read QM: %1").arg(input.errorString())};
    }
    const auto size = input.size();
    if (size <= 0 || size > std::numeric_limits<int>::max()) {
        throw CatalogError{path, QStringLiteral("invalid QM file size")};
    }
    const auto bytes = input.readAll();
    if (input.error() != QFileDevice::NoError || bytes.size() != size || !input.atEnd()) {
        throw CatalogError{path, QStringLiteral("incomplete QM read")};
    }
    auto inspected = inspectCatalog(id, bytes);
    if (inspected.status == CatalogStatus::Format) {
        throw CatalogError{path, QStringLiteral("%1 at byte %2")
            .arg(QString::fromLatin1(inspected.error)).arg(inspected.errorOffset)};
    }
    return inspected;
}

QString describe(const TsKey& key)
{
    const auto& [context, source, comment] = key;
    return QStringLiteral("%1 / %2 [%3]").arg(context, source, comment);
}

void checkKeys(const TsCatalog& reference, const TsCatalog& actual, const QString& path)
{
    for (const auto& [key, expected] : reference) {
        const auto found = actual.find(key);
        if (found == actual.end()) {
            throw CatalogError{path, QStringLiteral("missing TS entry: %1").arg(describe(key))};
        }
        if (found->second.numerus != expected.numerus) {
            throw CatalogError{path, QStringLiteral("numerus does not match the extracted source: %1")
                .arg(describe(key)), found->second.line};
        }
    }
    for (const auto& [key, entry] : actual) {
        if (reference.find(key) == reference.end()) {
            throw CatalogError{path, QStringLiteral("extra active TS entry: %1").arg(describe(key)), entry.line};
        }
    }
}

void checkFinishedTranslations(const TsCatalog& actual, const QString& path)
{
    for (const auto& [key, entry] : actual) {
        if (!entry.hasTranslation || entry.unfinished) {
            throw CatalogError{path, QStringLiteral("missing or unfinished translation: %1")
                .arg(describe(key)), entry.line};
        }
        if (entry.translations.size() != 1) {
            throw CatalogError{path, QStringLiteral("expected a single Chinese plural form: %1")
                .arg(describe(key)), entry.line};
        }
        const auto& translation = entry.translations.front();
        if (translation.trimmed().isEmpty()) {
            throw CatalogError{path, QStringLiteral("empty or blank translation: %1")
                .arg(describe(key)), entry.line};
        }
        if (!matchingPlaceholders(std::get<1>(key), translation)) {
            throw CatalogError{path, QStringLiteral("translation placeholders differ or are invalid: %1")
                .arg(describe(key)), entry.line};
        }
    }
}

void checkQmTranslations(const CatalogInspection& inspected, const TsCatalog& expected, const QString& path)
{
    const auto& bytes = inspected.catalog->bytes();
    QTranslator translator;
    if (!translator.load(reinterpret_cast<const uchar*>(bytes.constData()), bytes.size()) || translator.isEmpty()) {
        throw CatalogError{path, QStringLiteral("Qt failed to load the inspected QM")};
    }
    for (const auto& [key, entry] : expected) {
        const auto& [context, source, comment] = key;
        const auto contextUtf8 = context.toUtf8();
        const auto sourceUtf8 = source.toUtf8();
        const auto commentUtf8 = comment.toUtf8();
        const auto& translation = entry.translations.front();
        if (translator.translate(contextUtf8.constData(), sourceUtf8.constData(), commentUtf8.constData(),
                entry.numerus ? 1 : -1) != translation
            || (entry.numerus
                && translator.translate(contextUtf8.constData(), sourceUtf8.constData(), commentUtf8.constData(), 2)
                    != translation)) {
            throw CatalogError{path, QStringLiteral("QM translation missing or different: %1").arg(describe(key))};
        }
    }
    if (inspected.status == CatalogStatus::BadEntry) {
        throw CatalogError{path, QStringLiteral("QM contains a blank translation or invalid placeholders")};
    }
}

void preflight(const QStringList& arguments)
{
    checkTsEnvelope(arguments.at(2));
    readQm(arguments.at(3), CatalogId::ApplicationZh);
    readQm(arguments.at(4), CatalogId::QtWidgetsZh);
}

void check(const QStringList& arguments)
{
    const auto& referenceTs = arguments.at(2);
    const auto& sourceTs = arguments.at(3);
    const auto& applicationQm = arguments.at(4);
    const auto& referenceQm = arguments.at(5);

    const auto application = readQm(applicationQm, CatalogId::ApplicationZh);
    const auto fresh = readQm(referenceQm, CatalogId::ApplicationZh);
    if (arguments.size() == 7) {
        readQm(arguments.at(6), CatalogId::QtWidgetsZh);
    }
    if (application.catalog->bytes() != fresh.catalog->bytes()) {
        throw CatalogError{applicationQm, QStringLiteral("QM differs from fresh compilation: %1").arg(referenceQm)};
    }

    const auto reference = readTs(referenceTs);
    const auto actual = readTs(sourceTs);
    checkKeys(reference, actual, sourceTs);
    checkFinishedTranslations(actual, sourceTs);
    checkQmTranslations(application, actual, applicationQm);
    QTextStream out(stdout);
    out << "Verified " << static_cast<qulonglong>(actual.size()) << " active Chinese translations.\n";
}

void requireUnchangedSource(const QString& path, const QByteArray& snapshot)
{
    if (readTsBytes(path) != snapshot) {
        throw CatalogError{path, QStringLiteral("source TS changed since the maintenance snapshot")};
    }
}

void publishUpdate(const QStringList& arguments)
{
    const auto& referenceTs = arguments.at(2);
    const auto& snapshotTs = arguments.at(3);
    const auto& candidateTs = arguments.at(4);
    const auto& sourceTs = arguments.at(5);

    const auto snapshot = readTsBytes(snapshotTs);
    const auto candidate = readTsBytes(candidateTs);
    const auto reference = readTs(referenceTs);
    checkKeys(reference, readTs(candidateTs, candidate), candidateTs);
    requireUnchangedSource(sourceTs, snapshot);
    if (candidate == snapshot) {
        return;
    }

    QSaveFile output(sourceTs);
    output.setDirectWriteFallback(false);
    if (!output.open(QIODevice::WriteOnly)) {
        throw CatalogError{sourceTs, QStringLiteral("cannot open atomic TS output: %1").arg(output.errorString())};
    }
    if (output.write(candidate) != candidate.size()) {
        throw CatalogError{sourceTs, QStringLiteral("cannot write complete TS candidate: %1").arg(output.errorString())};
    }
    requireUnchangedSource(sourceTs, snapshot);
    if (!output.commit()) {
        throw CatalogError{sourceTs, QStringLiteral("cannot commit TS update: %1").arg(output.errorString())};
    }
}

void printError(const CatalogError& error)
{
    QTextStream out(stderr);
    out.setCodec("UTF-8");
    out << error.path;
    if (error.line > 0) {
        out << ':' << error.line;
        if (error.column > 0) {
            out << ':' << error.column;
        }
    }
    out << ": " << error.reason << '\n';
}

int run(const QStringList& arguments)
{
    try {
        const auto mode = arguments.value(1);
        if (mode == QLatin1String("--preflight") && arguments.size() == 5) {
            preflight(arguments);
            return EXIT_SUCCESS;
        }
        if (mode == QLatin1String("--check") && (arguments.size() == 6 || arguments.size() == 7)) {
            check(arguments);
            return EXIT_SUCCESS;
        }
        if (mode == QLatin1String("--publish-update") && arguments.size() == 6) {
            publishUpdate(arguments);
            return EXIT_SUCCESS;
        }
        QTextStream(stderr) << "Usage:\n"
            << "  motedeck_catalog_check --preflight <source.ts> <application.qm> <qt.qm>\n"
            << "  motedeck_catalog_check --check <reference.ts> <source.ts> <application.qm> <fresh.qm> [qt.qm]\n"
            << "  motedeck_catalog_check --publish-update <reference.ts> <snapshot.ts> <candidate.ts> <source.ts>\n";
    } catch (const CatalogError& error) {
        printError(error);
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

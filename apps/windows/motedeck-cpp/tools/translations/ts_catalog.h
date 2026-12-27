#pragma once

#include <QByteArray>
#include <QString>
#include <QStringList>

#include <map>
#include <tuple>

namespace motedeck::resources::tools {

struct CatalogError
{
    QString path;
    QString reason;
    qint64 line = 0;
    qint64 column = 0;
};

using TsKey = std::tuple<QString, QString, QString>;

struct TsEntry
{
    bool numerus = false;
    bool hasTranslation = false;
    bool unfinished = false;
    bool inactive = false;
    QStringList translations;
    qint64 line = 0;
};

using TsCatalog = std::map<TsKey, TsEntry>;

void checkTsEnvelope(const QString& path);
QByteArray readTsBytes(const QString& path);
TsCatalog readTs(const QString& path);
TsCatalog readTs(const QString& path, const QByteArray& bytes);

} // namespace motedeck::resources::tools

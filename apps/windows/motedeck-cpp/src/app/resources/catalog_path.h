#pragma once

#include "app/resources/catalog_guard.h"

#include <QString>

namespace motedeck::resources {
namespace detail {

inline QString deployedCatalogPath(const QString& directory, CatalogId id)
{
    if (directory.isEmpty() || directory.contains(QChar::Null)) {
        return {};
    }
    auto path = directory;
    path.replace(QLatin1Char('/'), QLatin1Char('\\'));

    const auto extended = QStringLiteral("\\\\?\\");
    const auto uncExtended = QStringLiteral("\\\\?\\UNC\\");
    const auto unc = QStringLiteral("\\\\");
    const bool isExtendedUnc = path.startsWith(uncExtended, Qt::CaseInsensitive);
    const bool isExtended = path.startsWith(extended);
    if (isExtendedUnc || (!isExtended && path.startsWith(unc))) {
        const auto root = path.mid(isExtendedUnc ? uncExtended.size() : unc.size());
        const auto separator = QLatin1Char('\\');
        const int serverEnd = root.indexOf(separator);
        if (serverEnd <= 0) {
            return {};
        }
        const auto server = root.left(serverEnd);
        const int shareEnd = root.indexOf(separator, serverEnd + 1);
        const auto share = root.mid(serverEnd + 1, shareEnd < 0 ? -1 : shareEnd - serverEnd - 1);
        if (server == QLatin1String(".") || server == QLatin1String("..") || server == QLatin1String("?")
            || share.isEmpty() || share == QLatin1String(".") || share == QLatin1String("..")) {
            return {};
        }
        path = uncExtended + root;
    } else {
        const auto root = isExtended ? path.mid(extended.size()) : path;
        if (root.size() < 3 || root.at(1) != QLatin1Char(':') || root.at(2) != QLatin1Char('\\')) {
            return {};
        }
        const auto drive = root.at(0);
        if (!(drive >= QLatin1Char('A') && drive <= QLatin1Char('Z'))
            && !(drive >= QLatin1Char('a') && drive <= QLatin1Char('z'))) {
            return {};
        }
        path = extended + root;
    }

    if (!path.endsWith(QLatin1Char('\\'))) {
        path += QLatin1Char('\\');
    }
    path += QStringLiteral("translations\\");
    path += id == CatalogId::QtWidgetsZh ? QStringLiteral("qt_zh_CN.qm") : QStringLiteral("motedeck_zh_CN.qm");
    return path;
}

} // namespace detail
} // namespace motedeck::resources

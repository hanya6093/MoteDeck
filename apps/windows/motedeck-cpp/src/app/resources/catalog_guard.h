#pragma once

#include <QByteArray>
#include <QStringView>

#include <optional>

namespace motedeck::resources {

enum class CatalogId { QtWidgetsZh, ApplicationZh };
enum class CatalogStatus { Format, Ok, BadEntry };

struct CatalogInspection;

class CheckedCatalog final
{
public:
    CheckedCatalog(CheckedCatalog&&) noexcept = default;
    CheckedCatalog& operator=(CheckedCatalog&&) noexcept = default;

    const QByteArray& bytes() const noexcept;

private:
    explicit CheckedCatalog(QByteArray bytes) noexcept;
    friend CatalogInspection inspectCatalog(CatalogId id, const QByteArray& bytes);

    QByteArray bytes_;
};

struct CatalogInspection
{
    CatalogStatus status;
    std::optional<CheckedCatalog> catalog;
    int errorOffset = -1;
    const char* error = nullptr;
};

CatalogInspection inspectCatalog(CatalogId id, const QByteArray& bytes);
bool matchingPlaceholders(QStringView source, QStringView translation);

} // namespace motedeck::resources

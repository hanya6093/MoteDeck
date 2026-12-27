#pragma once

#include <memory>
#include <optional>

#include <QString>

namespace motedeck::ui {

enum class AppearanceStatus {
    Loaded, NoRoot, MissingDirectory, MissingFile, MissingKey, Invalid, Access,
    Io, StartFailed, Cancelled, NotRequested
};

struct AppearanceRead {
    AppearanceStatus status = AppearanceStatus::NotRequested;
    std::optional<int> mode;
};

class AppearanceSource {
public:
    virtual ~AppearanceSource() = default;
    virtual AppearanceRead read() = 0;
};

// The root is only resolved by the source's read operation.
std::unique_ptr<AppearanceSource> makeProductAppearanceSource();
std::unique_ptr<AppearanceSource> makeLocalAppearanceSource(QString root);
AppearanceRead readFromLocalRoot(const QString& root);

} // namespace motedeck::ui

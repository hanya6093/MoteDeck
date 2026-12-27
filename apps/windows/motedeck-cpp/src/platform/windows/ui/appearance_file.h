#pragma once

#include <cstdint>

#include "ui/shell/appearance_source.h"

namespace motedeck::ui {

class AppearanceFile {
public:
    virtual ~AppearanceFile() = default;
    virtual std::optional<std::uint64_t> size() noexcept = 0;
    virtual std::optional<unsigned> read(char* buffer, unsigned capacity) noexcept = 0;
};

using OpenAppearanceFile = std::unique_ptr<AppearanceFile> (*)(const QString&, AppearanceStatus&);

AppearanceStatus appearanceOpenError(unsigned long error) noexcept;
std::unique_ptr<AppearanceFile> openAppearanceFile(const QString& path, AppearanceStatus& error);
AppearanceRead readFromLocalRoot(const QString& root, OpenAppearanceFile open);

} // namespace motedeck::ui

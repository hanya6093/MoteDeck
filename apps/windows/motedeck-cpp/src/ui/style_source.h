#pragma once

#include <memory>
#include <optional>

#include <QByteArray>

#include "app/resources/resource_notice.h"

namespace motedeck::ui {

enum class StyleId { Common, Light, Dark };

struct StyleRead
{
    QByteArray bytes;
    std::optional<resources::ResourceError> error;
};

class StyleSource
{
public:
    virtual ~StyleSource() = default;
    virtual StyleRead read(StyleId id) = 0;
};

std::unique_ptr<StyleSource> makeStyleSource();

} // namespace motedeck::ui

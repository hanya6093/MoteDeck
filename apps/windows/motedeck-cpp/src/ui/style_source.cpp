#include "ui/style_source.h"

#include <utility>

#include <QFile>
#include <QResource>

static bool registerStyles()
{
    Q_INIT_RESOURCE(motedeck_styles);
    return true;
}

namespace motedeck::ui {
namespace {

using resources::ResourceError;

QString stylePath(StyleId id)
{
    switch (id) {
    case StyleId::Common:
        return QStringLiteral(":/styles/common.qss");
    case StyleId::Light:
        return QStringLiteral(":/styles/light.qss");
    case StyleId::Dark:
        return QStringLiteral(":/styles/dark.qss");
    }
    return {};
}

ResourceError readError(QFileDevice::FileError error)
{
    return error == QFileDevice::PermissionsError ? ResourceError::Access : ResourceError::Io;
}

class EmbeddedStyleSource final : public StyleSource
{
public:
    StyleRead read(StyleId id) override
    {
        // The explicit reference pulls the resource object out of the static library.
        static const bool registered = registerStyles();
        Q_UNUSED(registered);

        QFile file(stylePath(id));
        if (!file.exists()) {
            return {{}, ResourceError::Missing};
        }
        if (!file.open(QIODevice::ReadOnly)) {
            return {{}, readError(file.error())};
        }

        auto bytes = file.readAll();
        if (file.error() != QFileDevice::NoError) {
            return {{}, readError(file.error())};
        }
        return {std::move(bytes), std::nullopt};
    }
};

} // namespace

std::unique_ptr<StyleSource> makeStyleSource()
{
    return std::make_unique<EmbeddedStyleSource>();
}

} // namespace motedeck::ui

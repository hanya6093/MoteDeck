#include "ui/widget_arguments.h"

#include <string_view>

namespace motedeck::ui {

WidgetArguments::WidgetArguments(int argc, char* const* argv)
{
    values_.emplace_back(argc > 0 && argv && argv[0] && argv[0][0] ? argv[0] : "MoteDeckWidget");
    for (int i = 1; argv && i < argc; ++i) {
        const std::string_view argument(argv[i]);
        if (argument == "-stylesheet" || argument == "--stylesheet") {
            ++i;
            continue;
        }
        if (argument.rfind("-stylesheet=", 0) == 0 || argument.rfind("--stylesheet=", 0) == 0) {
            continue;
        }
        values_.emplace_back(argument);
    }

    argc_ = static_cast<int>(values_.size());
    argv_.reserve(values_.size() + 1);
    for (auto& value : values_) {
        argv_.push_back(value.data());
    }
    argv_.push_back(nullptr);
}

} // namespace motedeck::ui

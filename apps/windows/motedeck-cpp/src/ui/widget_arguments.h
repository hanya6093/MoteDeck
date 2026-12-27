#pragma once

#include <string>
#include <vector>

namespace motedeck::ui {

class WidgetArguments final
{
public:
    WidgetArguments(int argc, char* const* argv);

    WidgetArguments(const WidgetArguments&) = delete;
    WidgetArguments& operator=(const WidgetArguments&) = delete;

    int& argc() { return argc_; }
    char** argv() { return argv_.data(); }

private:
    int argc_ = 0;
    std::vector<std::string> values_;
    std::vector<char*> argv_;
};

} // namespace motedeck::ui

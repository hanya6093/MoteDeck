#pragma once

#include <optional>

namespace motedeck::device::test {

enum class ConsoleChild { Initial, Recheck, LaunchFailure, NoReady, AbnormalExit };
enum class ConsoleOutputFault { None, Peek, Read };

// Used only by the current test executable within its own headless pseudoconsole.
std::optional<ConsoleChild> consoleChildMode() noexcept;
bool confirmPrivateConsoleChild() noexcept;
bool announceActiveConsoleQuery() noexcept;
bool announceClosedConsoleQuery() noexcept;

struct ConsoleChildResult {
    bool launched = false;
    bool active = false;
    bool inputSent = false;
    bool exited = false;
    bool passed = false;
    bool cleaned = false;
    bool readerClosedBeforeConsole = false;
    unsigned outputError = 0;
    unsigned exitCode = 0;
};

ConsoleChildResult runPrivateConsoleChild(ConsoleChild child, ConsoleOutputFault fault = ConsoleOutputFault::None);

} // namespace motedeck::device::test

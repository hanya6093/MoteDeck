#include "console_input.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <Windows.h>

namespace motedeck::device::manual {
namespace {

constexpr std::uint32_t processedInput = ENABLE_PROCESSED_INPUT;
ConsoleInterrupt processInterrupt;

BOOL WINAPI onConsoleControl(DWORD event) noexcept
{
    return processInterrupt.signal(event) ? TRUE : FALSE;
}

ConsoleStatus status(BOOL ok) noexcept
{
    return ok ? ConsoleStatus{} : ConsoleStatus{false, GetLastError()};
}

} // namespace

bool ConsoleInterrupt::signal(std::uint32_t event) noexcept
{
    if (event != CTRL_C_EVENT && event != CTRL_BREAK_EVENT) {
        return false;
    }
    request();
    return true;
}

ConsoleInterrupt& windowsInterrupt() noexcept { return processInterrupt; }

ConsoleStatus WindowsConsoleAccess::installHandler() noexcept
{
    return status(SetConsoleCtrlHandler(onConsoleControl, TRUE));
}

ConsoleStatus WindowsConsoleAccess::enableHandler() noexcept
{
    return status(SetConsoleCtrlHandler(nullptr, FALSE));
}

ConsoleStatus WindowsConsoleAccess::duplicateInput() noexcept
{
    const auto process = GetCurrentProcess();
    return status(DuplicateHandle(process, GetStdHandle(STD_INPUT_HANDLE), process,
                                  &m_input, 0, FALSE, DUPLICATE_SAME_ACCESS));
}

ConsoleStatus WindowsConsoleAccess::validateInput() noexcept
{
    DWORD events = 0;
    return status(GetNumberOfConsoleInputEvents(m_input, &events));
}

ConsoleStatus WindowsConsoleAccess::readMode(std::uint32_t& mode) noexcept
{
    DWORD value = 0;
    const auto result = status(GetConsoleMode(m_input, &value));
    mode = value;
    return result;
}

ConsoleStatus WindowsConsoleAccess::writeMode(std::uint32_t mode) noexcept
{
    return status(SetConsoleMode(m_input, mode));
}

ConsoleKey WindowsConsoleAccess::readKey() noexcept
{
    const auto input = GetStdHandle(STD_INPUT_HANDLE);
    const auto ready = WaitForSingleObject(input, 25);
    if (ready == WAIT_TIMEOUT) {
        return {KeyKind::Waiting};
    }
    INPUT_RECORD record{};
    DWORD count = 0;
    if (ready != WAIT_OBJECT_0 || processInterrupt.requested()
        || !ReadConsoleInputW(input, &record, 1, &count) || count != 1) {
        return {KeyKind::End};
    }
    if (record.EventType != KEY_EVENT || !record.Event.KeyEvent.bKeyDown) {
        return {KeyKind::Waiting};
    }
    const auto& key = record.Event.KeyEvent;
    switch (key.wVirtualKeyCode) {
    case VK_RETURN: return {KeyKind::Return};
    case VK_BACK: return {KeyKind::Backspace};
    case VK_ESCAPE: return {KeyKind::Escape};
    default: return {KeyKind::Character, key.uChar.UnicodeChar, key.wRepeatCount};
    }
}

ConsoleStatus WindowsConsoleAccess::releaseInput() noexcept
{
    const auto result = status(CloseHandle(m_input));
    m_input = nullptr;
    return result;
}

ConsoleStatus WindowsConsoleAccess::removeHandler() noexcept
{
    return status(SetConsoleCtrlHandler(onConsoleControl, FALSE));
}

ConsoleInput::ConsoleInput(ConsoleAccess& access, ConsoleInterrupt& interrupt) noexcept
    : m_access(access), m_interrupt(interrupt)
{
}

ConsoleInput::~ConsoleInput() { finish(); }

bool ConsoleInput::prepare() noexcept
{
    if (m_started) {
        return false;
    }
    m_started = true;
    m_cleanup.state = CleanupState::Pending;
    m_handler = m_access.installHandler().ok;
    if (!m_handler || !m_access.enableHandler().ok) {
        return false;
    }
    m_input = m_access.duplicateInput().ok;
    return m_input && m_access.validateInput().ok && configureMode();
}

bool ConsoleInput::configureMode() noexcept
{
    std::uint32_t initial = 0;
    if (!m_access.readMode(initial).ok) {
        return false;
    }
    if ((initial & processedInput) != 0) {
        return true;
    }
    m_modeAttempted = true;
    std::uint32_t verified = 0;
    return m_access.writeMode(initial | processedInput).ok && m_access.readMode(verified).ok
        && (verified & processedInput) != 0;
}

std::optional<std::wstring_view> ConsoleInput::readLine() noexcept
{
    std::size_t size = 0;
    bool tooLong = false;
    while (!interrupted()) {
        const auto key = m_access.readKey();
        if (key.kind == KeyKind::End || key.kind == KeyKind::Escape || key.character == L'\x1a') {
            return std::nullopt;
        }
        if (key.character == L'\x03') {
            m_interrupt.request();
            return std::nullopt;
        }
        if (key.kind == KeyKind::Return) {
            return tooLong ? std::wstring_view{} : std::wstring_view(m_buffer.data(), size);
        }
        if (key.kind == KeyKind::Backspace && size != 0) {
            --size;
        } else if (key.kind == KeyKind::Character && key.character != 0) {
            if (key.repeats > m_buffer.size() - size) {
                tooLong = true;
            } else {
                for (std::size_t index = 0; index < key.repeats; ++index) {
                    m_buffer[size++] = key.character;
                }
            }
        }
    }
    return std::nullopt;
}

void ConsoleInput::recordCleanup(ConsoleStatus status) noexcept
{
    if (status.ok || m_cleanup.cleanupFailed) {
        return;
    }
    m_cleanup.cleanupFailed = true;
    Failure failure{Step::Cleanup, Reason::CleanupFailed};
    if (status.error != 0) {
        failure.system = SystemError{ErrorDomain::Win32, status.error};
    }
    m_cleanup.error = failure;
}

void ConsoleInput::restoreMode() noexcept
{
    std::uint32_t current = 0;
    const auto read = m_access.readMode(current);
    recordCleanup(read);
    if (!read.ok || (current & processedInput) == 0) {
        return;
    }

    recordCleanup(m_access.writeMode(current & ~processedInput));
    std::uint32_t verified = 0;
    const auto verify = m_access.readMode(verified);
    recordCleanup(verify);
    if (verify.ok && (verified & processedInput) != 0) {
        recordCleanup({false});
    }
}

Cleanup ConsoleInput::finish() noexcept
{
    if (m_cleanup.state != CleanupState::Pending) {
        return m_cleanup;
    }
    if (m_modeAttempted) {
        restoreMode();
    }
    if (m_input) {
        recordCleanup(m_access.releaseInput());
    }
    if (m_handler) {
        recordCleanup(m_access.removeHandler());
    }
    m_cleanup.state = m_cleanup.cleanupFailed ? CleanupState::Unconfirmed : CleanupState::Confirmed;
    return m_cleanup;
}

} // namespace motedeck::device::manual

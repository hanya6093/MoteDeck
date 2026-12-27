#pragma once

#include "device/discovery/failure.h"

#include <array>
#include <atomic>
#include <string_view>

namespace motedeck::device::manual {

struct ConsoleStatus {
    bool ok = true;
    std::uint32_t error = 0;
};

enum class KeyKind { Waiting, End, Character, Return, Backspace, Escape };

struct ConsoleKey {
    KeyKind kind;
    wchar_t character = 0;
    std::size_t repeats = 1;
};

class ConsoleInterrupt {
public:
    bool signal(std::uint32_t event) noexcept;
    void request() noexcept { m_requested.store(true); }
    bool requested() const noexcept { return m_requested.load(); }

private:
    static_assert(std::atomic_bool::is_always_lock_free);
    std::atomic_bool m_requested = false;
};

class ConsoleAccess {
public:
    virtual ~ConsoleAccess() = default;
    virtual ConsoleStatus installHandler() noexcept = 0;
    virtual ConsoleStatus enableHandler() noexcept = 0;
    virtual ConsoleStatus duplicateInput() noexcept = 0;
    virtual ConsoleStatus validateInput() noexcept = 0;
    virtual ConsoleStatus readMode(std::uint32_t& mode) noexcept = 0;
    virtual ConsoleStatus writeMode(std::uint32_t mode) noexcept = 0;
    virtual ConsoleKey readKey() noexcept = 0;
    virtual ConsoleStatus releaseInput() noexcept = 0;
    virtual ConsoleStatus removeHandler() noexcept = 0;
};

ConsoleInterrupt& windowsInterrupt() noexcept;

class WindowsConsoleAccess final : public ConsoleAccess {
public:
    ConsoleStatus installHandler() noexcept override;
    ConsoleStatus enableHandler() noexcept override;
    ConsoleStatus duplicateInput() noexcept override;
    ConsoleStatus validateInput() noexcept override;
    ConsoleStatus readMode(std::uint32_t& mode) noexcept override;
    ConsoleStatus writeMode(std::uint32_t mode) noexcept override;
    ConsoleKey readKey() noexcept override;
    ConsoleStatus releaseInput() noexcept override;
    ConsoleStatus removeHandler() noexcept override;

private:
    void* m_input = nullptr;
};

class ConsoleInput {
public:
    ConsoleInput(ConsoleAccess& access, ConsoleInterrupt& interrupt) noexcept;
    ~ConsoleInput();

    ConsoleInput(const ConsoleInput&) = delete;
    ConsoleInput& operator=(const ConsoleInput&) = delete;

    bool prepare() noexcept;
    bool interrupted() const noexcept { return m_interrupt.requested(); }
    std::optional<std::wstring_view> readLine() noexcept;
    Cleanup finish() noexcept;

private:
    bool configureMode() noexcept;
    void restoreMode() noexcept;
    void recordCleanup(ConsoleStatus status) noexcept;

    ConsoleAccess& m_access;
    ConsoleInterrupt& m_interrupt;
    std::array<wchar_t, 32> m_buffer{};
    Cleanup m_cleanup;
    bool m_started = false;
    bool m_handler = false;
    bool m_input = false;
    bool m_modeAttempted = false;
};

} // namespace motedeck::device::manual

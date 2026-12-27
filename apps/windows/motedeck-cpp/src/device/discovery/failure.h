#pragma once

#include <cstdint>
#include <optional>

namespace motedeck::device {

enum class Step {
    Request, Apartment, EnumeratePaired, ReadPaired, Match, EnumerateHid,
    Interface, Container, Hardware, Node, Cleanup
};

enum class Reason {
    Closed, Busy, InvalidProfile, InvalidKey, Stale, Timeout, Cancelled, StartFailed,
    NotFound, NoInterface, ProfileConflict, IdentityConflict, Capacity, Unconfirmed,
    Access, System, Malformed, Interrupted, CleanupFailed, Unexpected
};

enum class ErrorDomain { HResult, Win32, ConfigRet };

struct SystemError {
    ErrorDomain domain;
    std::uint32_t code;
};

struct Failure {
    Step step;
    Reason reason;
    std::optional<SystemError> system{};
};

enum class CleanupState { None, Pending, Confirmed, Unconfirmed };

struct Cleanup {
    CleanupState state = CleanupState::None;
    bool cleanupFailed = false;
    std::optional<Failure> error;
};

} // namespace motedeck::device

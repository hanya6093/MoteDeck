#pragma once

#include "core/input_time.h"

#include <array>
#include <cstdint>

namespace motedeck {

using ReceiverSessionId = std::uint64_t;

inline constexpr std::uint16_t kConsumerUsagePage = 0x000C;
inline constexpr std::array<std::uint16_t, 14> kRemoteConsumerUsages{
    0x0041, 0x0042, 0x0043, 0x0044, 0x0045, 0x0077, 0x0078,
    0x00E2, 0x00E9, 0x00EA, 0x0189, 0x019E, 0x0223, 0x0224,
};

enum class UsageResult {
    Unconfirmed,
    NoConflict,
    NativeAllowed,
    Intercepted,
};

struct UsageEntry {
    std::uint16_t usage{};
    UsageResult result{};
    std::uint64_t pressPolicyVersion{};
};

struct UsageSnapshot {
    ReceiverSessionId receiverSessionId{};
    std::uint64_t sequence{};
    CaptureTicks capturedAt{};
    std::uint64_t policyVersion{};
    std::uint16_t usagePage{kConsumerUsagePage};
    std::uint16_t count{};
    std::array<UsageEntry, kRemoteConsumerUsages.size()> entries{};
};

enum class InputInvalidation : std::uint8_t {
    Stopped = 1,
    Disconnected,
    Malformed,
    QueueFull,
    Clock,
    Consumer,
    Decode,
    Closed,
};

class InputLease {
public:
    virtual ~InputLease() = default;
    virtual ReceiverSessionId receiverSessionId() const noexcept = 0;
    virtual std::uint64_t connectionGeneration() const noexcept = 0;
    virtual bool permitsInput() const noexcept = 0;
    virtual bool invalidate(InputInvalidation reason) const noexcept = 0;
};

} // namespace motedeck

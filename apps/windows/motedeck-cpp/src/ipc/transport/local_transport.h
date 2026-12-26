#pragma once

#include "ipc/protocol/messages.h"

#include <chrono>
#include <memory>

namespace motedeck::ipc {

using ConnectionGeneration = std::uint64_t;

struct OperationTicket {
    ConnectionGeneration generation{};
    std::uint64_t operation{};
};

enum class IoKind { Open, Read, Write };
enum class IoStatus { Complete, Pending, Retry, Disconnected, Oversize, Failed };
struct IoCompletion {
    OperationTicket ticket;
    IoKind kind{};
    IoStatus status{};
    std::size_t bytes{};
    std::uint32_t systemError{};
};

class TransportSignal {
public:
    virtual ~TransportSignal() = default;
    virtual void wake() noexcept = 0;
};

class PeerProof {
public:
    virtual ~PeerProof() = default;
    virtual ProcessInstance instance() const noexcept = 0;
    virtual bool alive() const noexcept = 0;
};

class LocalTransport {
public:
    virtual ~LocalTransport() = default;
    virtual std::shared_ptr<TransportSignal> signal() const noexcept = 0;
    virtual ProcessInstance localInstance() const noexcept = 0;
    virtual IoCompletion open(OperationTicket ticket) noexcept = 0;
    virtual std::shared_ptr<const PeerProof> identify(std::optional<ProcessInstance> expected) = 0;
    virtual bool revalidate(const PeerProof& proof) noexcept = 0;
    virtual std::shared_ptr<const PeerProof> verifyProcess(ProcessRole role, ProcessInstance expected) = 0;
    virtual IoCompletion read(OperationTicket ticket, std::uint8_t* buffer, std::size_t capacity) noexcept = 0;
    virtual IoCompletion write(OperationTicket ticket, const std::uint8_t* buffer, std::size_t size) noexcept = 0;
    virtual IoCompletion poll(IoKind kind) noexcept = 0;
    virtual void wait(std::chrono::milliseconds timeout) noexcept = 0;
    // Returns the first system cleanup failure after collecting all submitted operations.
    virtual std::uint32_t cancelAndDrain() noexcept = 0;
};

struct InputClockSample {
    CaptureTicks now{};
    CaptureTicks oneSecond{};
};

class IpcClock {
public:
    virtual ~IpcClock() = default;
    virtual std::chrono::steady_clock::time_point monotonic() const noexcept = 0;
    virtual std::optional<InputClockSample> sample() const noexcept = 0;
};

class IpcIdSource {
public:
    virtual ~IpcIdSource() = default;
    virtual std::optional<std::uint64_t> next() noexcept = 0;
    virtual std::optional<TraceId> nextTrace() noexcept = 0;
};

} // namespace motedeck::ipc

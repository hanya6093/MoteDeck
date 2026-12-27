#pragma once

#include "ipc/protocol/messages.h"

namespace motedeck::ipc::codec {

struct Bytes {
    const std::uint8_t* data{};
    std::size_t size{};
};

struct Frame {
    std::array<std::uint8_t, kMaxFrameSize> bytes{};
    std::size_t size{};
    Bytes view() const noexcept { return {bytes.data(), size}; }
};

enum class Error {
    None,
    Boundary,
    Version,
    Direction,
    Header,
    Payload,
};

struct DecodeResult {
    Error error{Error::None};
    Header header{};
    std::optional<Message> message;
};

Error readHeader(Bytes bytes, Header& header) noexcept;
Error encode(Header header, Channel channel, EndpointSide sender, const Message& message, Frame& frame) noexcept;
DecodeResult decode(Bytes bytes, Channel channel, EndpointSide sender) noexcept;
bool validTarget(const Message& message, ReceiverSessionId session) noexcept;
bool validSnapshot(const UsageSnapshot& snapshot) noexcept;
bool validProgress(const Progress& progress, bool receiver) noexcept;

} // namespace motedeck::ipc::codec

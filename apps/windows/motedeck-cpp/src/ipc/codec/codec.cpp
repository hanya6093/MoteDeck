#include "ipc/codec/codec.h"

#include "core/remote_profile.h"

#include <algorithm>
#include <charconv>
#include <limits>
#include <type_traits>

namespace motedeck::ipc::codec {
namespace {

class Writer {
public:
    Writer(std::uint8_t* output, std::size_t capacity) noexcept
        : output_(output), capacity_(capacity) {}

    template<typename UInt>
    void integer(UInt value) noexcept
    {
        static_assert(std::is_unsigned_v<UInt>);
        for (std::size_t i = 0; i < sizeof(UInt); ++i) {
            byte(static_cast<std::uint8_t>(value & 0xff));
            value = static_cast<UInt>(value >> 8);
        }
    }

    void byte(std::uint8_t value) noexcept
    {
        if (size_ == capacity_) {
            overflow_ = true;
            return;
        }
        output_[size_++] = value;
    }

    void text(std::string_view value) noexcept
    {
        for (const auto character : value) {
            byte(static_cast<std::uint8_t>(character));
        }
    }

    void number(std::uint64_t value, bool quoted) noexcept
    {
        char buffer[20];
        const auto result = std::to_chars(buffer, buffer + sizeof(buffer), value);
        if (quoted) { text("\""); }
        text({buffer, static_cast<std::size_t>(result.ptr - buffer)});
        if (quoted) { text("\""); }
    }

    void boolean(bool value) noexcept { text(value ? "true" : "false"); }

    std::size_t size() const noexcept { return size_; }
    bool valid() const noexcept { return !overflow_; }

private:
    std::uint8_t* output_;
    std::size_t capacity_;
    std::size_t size_{};
    bool overflow_{};
};

class Reader {
public:
    explicit Reader(Bytes bytes) noexcept
        : current_(bytes.data), remaining_(bytes.size) {}

    template<typename UInt>
    UInt integer() noexcept
    {
        static_assert(std::is_unsigned_v<UInt>);
        std::uint64_t value{};
        for (std::size_t i = 0; i < sizeof(UInt); ++i) {
            value |= static_cast<std::uint64_t>(byte()) << (8 * i);
        }
        return static_cast<UInt>(value);
    }

    std::uint8_t byte() noexcept
    {
        if (remaining_ == 0) {
            invalid_ = true;
            return 0;
        }
        --remaining_;
        return *current_++;
    }

    void zeroes(std::size_t count) noexcept
    {
        for (std::size_t i = 0; i < count; ++i) {
            if (byte() != 0) { invalid_ = true; }
        }
    }

    void text(std::string_view expected) noexcept
    {
        if (!consume(expected)) { invalid_ = true; }
    }

    bool boolean() noexcept
    {
        if (consume("true")) { return true; }
        text("false");
        return false;
    }

    template<typename UInt>
    UInt number(bool quoted) noexcept
    {
        if (quoted) { text("\""); }
        const auto first = reinterpret_cast<const char*>(current_);
        auto length = std::size_t{};
        while (length < remaining_ && length <= 20
               && current_[length] >= '0' && current_[length] <= '9') {
            ++length;
        }
        UInt value{};
        if (length == 0 || length > 20 || *first == '0'
            || std::from_chars(first, first + length, value).ec != std::errc{}) {
            invalid_ = true;
            return 0;
        }
        current_ += length;
        remaining_ -= length;
        if (quoted) { text("\""); }
        return value;
    }

    bool done() const noexcept { return !invalid_ && remaining_ == 0; }
    std::size_t remaining() const noexcept { return remaining_; }

private:
    bool consume(std::string_view expected) noexcept
    {
        if (remaining_ < expected.size()
            || std::string_view(reinterpret_cast<const char*>(current_), expected.size()) != expected) {
            return false;
        }
        remaining_ -= expected.size();
        current_ += expected.size();
        return true;
    }

    const std::uint8_t* current_;
    std::size_t remaining_;
    bool invalid_{};
};

constexpr auto maxQpc = static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max());
constexpr auto maxId = std::numeric_limits<std::uint64_t>::max();

bool validPhase(WorkPhase phase) noexcept
{
    return phase >= WorkPhase::Startup && phase <= WorkPhase::Cleanup;
}

bool activeSlot(std::size_t index, bool receiver) noexcept
{
    return receiver ? index >= 3 : index < 3;
}

bool validSlot(const WorkProgress& slot, bool active, CaptureTicks sentAt) noexcept
{
    if (!active) {
        return slot.phase == WorkPhase{} && !slot.completedProbe && !slot.oldestPendingAt && !slot.deadline;
    }
    if (!validPhase(slot.phase) || slot.completedProbe == maxId) {
        return false;
    }
    if (slot.oldestPendingAt == 0) {
        return slot.deadline == 0;
    }
    return slot.oldestPendingAt <= sentAt && slot.deadline >= slot.oldestPendingAt && slot.deadline <= maxQpc;
}

std::uint8_t resultCode(UsageResult result) noexcept
{
    switch (result) {
    case UsageResult::Unconfirmed: return 0;
    case UsageResult::NoConflict: return 1;
    case UsageResult::NativeAllowed: return 2;
    case UsageResult::Intercepted: return 3;
    }
    return 255;
}

UsageResult usageResult(std::uint8_t code) noexcept
{
    switch (code) {
    case 0: return UsageResult::Unconfirmed;
    case 1: return UsageResult::NoConflict;
    case 2: return UsageResult::NativeAllowed;
    case 3: return UsageResult::Intercepted;
    }
    return static_cast<UsageResult>(255);
}

void writeHandshake(Writer& writer, Channel channel, std::uint64_t readyId) noexcept
{
    const auto endpoints = *channelEndpoints(channel);
    writer.text("{\"channel\":\"");
    writer.text(channelName(channel));
    writer.text("\",\"creator\":\"");
    writer.text(processRoleName(endpoints.creator));
    writer.text("\",\"connector\":\"");
    writer.text(processRoleName(endpoints.connector));
    writer.text("\"");
    if (readyId) {
        writer.text(",\"readyId\":");
        writer.number(readyId, true);
    }
    writer.text("}");
}

std::uint64_t readHandshake(Reader& reader, Channel channel, bool withReadyId) noexcept
{
    const auto endpoints = *channelEndpoints(channel);
    reader.text("{\"channel\":\"");
    reader.text(channelName(channel));
    reader.text("\",\"creator\":\"");
    reader.text(processRoleName(endpoints.creator));
    reader.text("\",\"connector\":\"");
    reader.text(processRoleName(endpoints.connector));
    reader.text("\"");
    std::uint64_t readyId{};
    if (withReadyId) {
        reader.text(",\"readyId\":");
        readyId = reader.number<std::uint64_t>(true);
    }
    reader.text("}");
    return readyId;
}

void writeSession(Writer& writer, ReceiverSessionId id) noexcept
{
    writer.text("{\"receiverSessionId\":");
    writer.number(id, true);
}

ReceiverSessionId readSession(Reader& reader) noexcept
{
    reader.text("{\"receiverSessionId\":");
    return reader.number<ReceiverSessionId>(true);
}

void writeBooleanField(Writer& writer, std::string_view field, bool value) noexcept
{
    writer.text(field);
    writer.boolean(value);
    writer.text("}");
}

bool readBooleanField(Reader& reader, std::string_view field) noexcept
{
    reader.text(field);
    const auto value = reader.boolean();
    reader.text("}");
    return value;
}

void writeProgress(Writer& writer, const Progress& value) noexcept
{
    writer.integer(value.instance.pid);
    writer.byte(static_cast<std::uint8_t>(value.phase));
    writer.integer<std::uint16_t>(0);
    writer.byte(0);
    writer.integer(value.instance.createdAt);
    writer.integer(value.receiverSessionId);
    writer.integer(value.sentAt);
    for (const auto& slot : value.slots) {
        writer.integer(slot.completedProbe);
        writer.integer(slot.oldestPendingAt);
        writer.integer(slot.deadline);
        writer.byte(static_cast<std::uint8_t>(slot.phase));
        for (int i = 0; i < 7; ++i) { writer.byte(0); }
    }
}

Progress readProgress(Reader& reader) noexcept
{
    Progress value;
    value.instance.pid = reader.integer<std::uint32_t>();
    value.phase = static_cast<WorkPhase>(reader.byte());
    reader.zeroes(3);
    value.instance.createdAt = reader.integer<std::uint64_t>();
    value.receiverSessionId = reader.integer<ReceiverSessionId>();
    value.sentAt = reader.integer<CaptureTicks>();
    for (auto& slot : value.slots) {
        slot.completedProbe = reader.integer<std::uint64_t>();
        slot.oldestPendingAt = reader.integer<CaptureTicks>();
        slot.deadline = reader.integer<CaptureTicks>();
        slot.phase = static_cast<WorkPhase>(reader.byte());
        reader.zeroes(7);
    }
    return value;
}

void writeSnapshot(Writer& writer, const UsageSnapshot& value) noexcept
{
    writer.integer(value.capturedAt);
    writer.integer(value.policyVersion);
    writer.integer(value.usagePage);
    writer.integer(value.count);
    for (std::size_t i = 0; i < value.count; ++i) {
        const auto& entry = value.entries[i];
        writer.integer(entry.usage);
        writer.byte(resultCode(entry.result));
        writer.byte(0);
        writer.integer(entry.pressPolicyVersion);
    }
}

std::optional<Message> readSnapshot(Reader& reader, const Header& header) noexcept
{
    UsageSnapshot value;
    value.receiverSessionId = header.sessionId;
    value.sequence = header.sequence;
    value.capturedAt = reader.integer<CaptureTicks>();
    value.policyVersion = reader.integer<std::uint64_t>();
    value.usagePage = reader.integer<std::uint16_t>();
    value.count = reader.integer<std::uint16_t>();
    if (value.count > value.entries.size() || reader.remaining() != 12u * value.count) {
        return std::nullopt;
    }
    for (std::size_t i = 0; i < value.count; ++i) {
        auto& entry = value.entries[i];
        entry.usage = reader.integer<std::uint16_t>();
        entry.result = usageResult(reader.byte());
        reader.zeroes(1);
        entry.pressPolicyVersion = reader.integer<std::uint64_t>();
    }
    return validSnapshot(value) ? std::optional<Message>{value} : std::nullopt;
}

class EncodePayload {
public:
    EncodePayload(Writer& writer, const Header& header, Channel channel) noexcept
        : writer_(writer), header_(header), channel_(channel) {}

    bool operator()(Offer v) const noexcept { return handshake(v.channel, 0); }
    bool operator()(Accept v) const noexcept { return handshake(v.channel, 0); }
    bool operator()(Ready v) const noexcept { return v.readyId && handshake(v.channel, v.readyId); }
    bool operator()(Confirm v) const noexcept { return v.readyId && handshake(v.channel, v.readyId); }
    bool operator()(GetStatus) const noexcept { writer_.text("{}"); return true; }
    bool operator()(QueryService) const noexcept { writer_.text("{}"); return true; }
    bool operator()(Status v) const noexcept { return boolean("{\"receiving\":", v.receiving); }
    bool operator()(ServiceState v) const noexcept { return boolean("{\"servicePresent\":", v.servicePresent); }

    bool operator()(RegisterReceiver v) const noexcept
    {
        if (!v.receiverSessionId || !v.receiver.valid()) { return false; }
        writeSession(writer_, v.receiverSessionId);
        writer_.text(",\"pid\":");
        writer_.number(v.receiver.pid, false);
        writer_.text(",\"createdAt\":");
        writer_.number(v.receiver.createdAt, true);
        writer_.text("}");
        return true;
    }

    bool operator()(Registered v) const noexcept { return sessionBoolean(v.receiverSessionId, ",\"accepted\":", v.accepted); }
    bool operator()(Unregistered v) const noexcept { return sessionBoolean(v.receiverSessionId, ",\"accepted\":", v.accepted); }
    bool operator()(UnregisterReceiver v) const noexcept { return session(v.receiverSessionId); }
    bool operator()(StopStream v) const noexcept { return target(v.receiverSessionId) && session(v.receiverSessionId); }
    bool operator()(Bound v) const noexcept
    {
        return target(v.receiverSessionId) && sessionBoolean(v.receiverSessionId, ",\"accepted\":", v.accepted);
    }

    bool operator()(Stopped v) const noexcept
    {
        return target(v.receiverSessionId) && sessionBoolean(v.receiverSessionId, ",\"clean\":", v.clean);
    }

    bool operator()(const BindStream& v) const noexcept
    {
        if (!target(v.receiverSessionId) || !validEntity(v.entity)) { return false; }
        writer_.text("{\"profile\":\"");
        writer_.text(kRemoteProfileId);
        writer_.text("\",\"entity\":\"");
        writer_.text({v.entity.data(), v.entity.size()});
        writer_.text("\",\"receiverSessionId\":");
        writer_.number(v.receiverSessionId, true);
        writer_.text("}");
        return true;
    }

    bool operator()(const ServiceProgress& v) const noexcept { return progress(v.progress, false); }
    bool operator()(const ReceiverProgress& v) const noexcept { return progress(v.progress, true); }
    bool operator()(const UsageSnapshot& v) const noexcept
    {
        if (!target(v.receiverSessionId) || !validSnapshot(v)) { return false; }
        writeSnapshot(writer_, v);
        return true;
    }
private:
    bool target(ReceiverSessionId id) const noexcept { return id == header_.sessionId; }

    bool handshake(Channel channel, std::uint64_t readyId) const noexcept
    {
        if (channel != channel_) { return false; }
        writeHandshake(writer_, channel, readyId);
        return true;
    }

    bool session(ReceiverSessionId id) const noexcept
    {
        if (!id) { return false; }
        writeSession(writer_, id);
        writer_.text("}");
        return true;
    }

    bool sessionBoolean(ReceiverSessionId id, std::string_view field, bool value) const noexcept
    {
        if (!id) { return false; }
        writeSession(writer_, id);
        return boolean(field, value);
    }

    bool boolean(std::string_view field, bool value) const noexcept
    {
        writeBooleanField(writer_, field, value);
        return true;
    }

    bool progress(const Progress& value, bool receiver) const noexcept
    {
        if (!validProgress(value, receiver)) { return false; }
        writeProgress(writer_, value);
        return true;
    }

    Writer& writer_;
    const Header& header_;
    Channel channel_;
};

template<typename T>
Message readSessionReply(Reader& reader, std::string_view field) noexcept
{
    const auto id = readSession(reader);
    return T{id, readBooleanField(reader, field)};
}

std::optional<Message> readPayload(Reader& reader, const Header& header, Channel channel) noexcept
{
    switch (header.type) {
    case MessageType::Offer: readHandshake(reader, channel, false); return Offer{channel};
    case MessageType::Accept: readHandshake(reader, channel, false); return Accept{channel};
    case MessageType::Ready: return Ready{channel, readHandshake(reader, channel, true)};
    case MessageType::Confirm: return Confirm{channel, readHandshake(reader, channel, true)};
    case MessageType::GetStatus: reader.text("{}"); return GetStatus{};
    case MessageType::Status: return Status{readBooleanField(reader, "{\"receiving\":")};
    case MessageType::QueryService: reader.text("{}"); return QueryService{};
    case MessageType::ServiceState: return ServiceState{readBooleanField(reader, "{\"servicePresent\":")};
    case MessageType::RegisterReceiver: {
        const auto session = readSession(reader);
        reader.text(",\"pid\":");
        const auto pid = reader.number<std::uint32_t>(false);
        reader.text(",\"createdAt\":");
        const auto createdAt = reader.number<std::uint64_t>(true);
        reader.text("}");
        return RegisterReceiver{session, {pid, createdAt}};
    }
    case MessageType::Registered: return readSessionReply<Registered>(reader, ",\"accepted\":");
    case MessageType::UnregisterReceiver: {
        const auto id = readSession(reader);
        reader.text("}");
        return UnregisterReceiver{id};
    }
    case MessageType::Unregistered: return readSessionReply<Unregistered>(reader, ",\"accepted\":");
    case MessageType::ServiceProgress: {
        const auto value = readProgress(reader);
        return validProgress(value, false) ? std::optional<Message>{ServiceProgress{value}} : std::nullopt;
    }
    case MessageType::ReceiverProgress: {
        const auto value = readProgress(reader);
        return validProgress(value, true) ? std::optional<Message>{ReceiverProgress{value}} : std::nullopt;
    }
    case MessageType::BindStream: {
        BindStream value{};
        reader.text("{\"profile\":\"");
        reader.text(kRemoteProfileId);
        reader.text("\",\"entity\":\"");
        for (auto& letter : value.entity) { letter = static_cast<char>(reader.byte()); }
        reader.text("\",\"receiverSessionId\":");
        value.receiverSessionId = reader.number<ReceiverSessionId>(true);
        reader.text("}");
        return validEntity(value.entity) ? std::optional<Message>{value} : std::nullopt;
    }
    case MessageType::Bound: return readSessionReply<Bound>(reader, ",\"accepted\":");
    case MessageType::Snapshot: return readSnapshot(reader, header);
    case MessageType::StopStream: {
        const auto id = readSession(reader);
        reader.text("}");
        return StopStream{id};
    }
    case MessageType::Stopped: return readSessionReply<Stopped>(reader, ",\"clean\":");
    }
    return std::nullopt;
}

bool validHeader(const Header& header, const MessageRule& rule) noexcept
{
    return header.sessionId && header.connectionId && header.sequence
        && ((header.requestId == 0) == (rule.kind == MessageKind::Event))
        && (header.traceId.has_value() == rule.hasTrace());
}

} // namespace

bool validTarget(const Message& message, ReceiverSessionId session) noexcept
{
    if (const auto* bind = std::get_if<BindStream>(&message)) { return bind->receiverSessionId == session; }
    if (const auto* bound = std::get_if<Bound>(&message)) { return bound->receiverSessionId == session; }
    if (const auto* stop = std::get_if<StopStream>(&message)) { return stop->receiverSessionId == session; }
    if (const auto* stopped = std::get_if<Stopped>(&message)) { return stopped->receiverSessionId == session; }
    return true;
}

bool validSnapshot(const UsageSnapshot& value) noexcept
{
    if (value.usagePage != kConsumerUsagePage || value.count > value.entries.size() || value.capturedAt > maxQpc) {
        return false;
    }
    std::uint16_t previous{};
    for (std::size_t i = 0; i < value.count; ++i) {
        const auto& entry = value.entries[i];
        if (entry.usage <= previous
            || !std::binary_search(kRemoteConsumerUsages.begin(), kRemoteConsumerUsages.end(), entry.usage)
            || resultCode(entry.result) > 3 || entry.pressPolicyVersion > value.policyVersion
            || (entry.result == UsageResult::Intercepted && !entry.pressPolicyVersion)) {
            return false;
        }
        previous = entry.usage;
    }
    return true;
}

bool validProgress(const Progress& value, bool receiver) noexcept
{
    if (!value.instance.valid() || !validPhase(value.phase) || !value.sentAt || value.sentAt > maxQpc
        || (receiver && !value.receiverSessionId)) {
        return false;
    }
    for (std::size_t i = 0; i < value.slots.size(); ++i) {
        if (!validSlot(value.slots[i], activeSlot(i, receiver), value.sentAt)) {
            return false;
        }
    }
    return true;
}

Error readHeader(Bytes bytes, Header& header) noexcept
{
    if (!bytes.data || bytes.size < kHeaderSize || bytes.size > kMaxFrameSize) {
        return Error::Boundary;
    }
    Reader reader({bytes.data, kHeaderSize});
    header.version = reader.integer<std::uint16_t>();
    header.type = static_cast<MessageType>(reader.integer<std::uint16_t>());
    header.payloadSize = reader.integer<std::uint32_t>();
    header.requestId = reader.integer<std::uint64_t>();
    header.sessionId = reader.integer<std::uint64_t>();
    header.sequence = reader.integer<std::uint64_t>();
    header.connectionId = reader.integer<std::uint64_t>();
    header.traceId.reset();
    if (header.version != kWireVersion) { return Error::Version; }
    const auto* rule = messageRule(header.type);
    if (!rule) { return Error::Direction; }
    const auto headerSize = rule->headerSize();
    if (bytes.size < headerSize || header.payloadSize != bytes.size - headerSize
        || header.payloadSize > rule->maximumPayload || header.payloadSize > kMaxFrameSize - headerSize) {
        return Error::Boundary;
    }
    if (rule->hasTrace()) {
        auto& trace = header.traceId.emplace();
        std::copy_n(bytes.data + kHeaderSize, trace.size(), trace.begin());
    }
    return Error::None;
}

Error encode(Header header, Channel channel, EndpointSide sender, const Message& message, Frame& frame) noexcept
{
    frame.size = 0;
    if (header.version != kWireVersion) { return Error::Version; }
    const auto* rule = messageRule(header.type);
    if (!rule || !permitsMessage(*rule, channel, sender) || messageType(message) != header.type) {
        return Error::Direction;
    }
    if (!validHeader(header, *rule)) { return Error::Header; }
    const auto headerSize = rule->headerSize();
    Writer payload(frame.bytes.data() + headerSize, std::min(rule->maximumPayload, kMaxFrameSize - headerSize));
    if (!std::visit(EncodePayload(payload, header, channel), message) || !payload.valid()) {
        return Error::Payload;
    }
    Writer writer(frame.bytes.data(), headerSize);
    writer.integer(header.version);
    writer.integer(static_cast<std::uint16_t>(header.type));
    writer.integer(static_cast<std::uint32_t>(payload.size()));
    writer.integer(header.requestId);
    writer.integer(header.sessionId);
    writer.integer(header.sequence);
    writer.integer(header.connectionId);
    if (header.traceId) {
        for (const auto byte : *header.traceId) { writer.byte(byte); }
    }
    frame.size = headerSize + payload.size();
    return Error::None;
}

DecodeResult decode(Bytes bytes, Channel channel, EndpointSide sender) noexcept
{
    DecodeResult result;
    result.error = readHeader(bytes, result.header);
    if (result.error != Error::None) { return result; }
    const auto& header = result.header;
    if (header.version != kWireVersion) {
        result.error = Error::Version;
        return result;
    }
    const auto* rule = messageRule(header.type);
    if (!rule || !permitsMessage(*rule, channel, sender)) {
        result.error = Error::Direction;
        return result;
    }
    if (!validHeader(header, *rule)) {
        result.error = Error::Header;
        return result;
    }
    Reader payload({bytes.data + rule->headerSize(), header.payloadSize});
    if (header.payloadSize <= rule->maximumPayload) {
        result.message = readPayload(payload, header, channel);
    }
    if (!result.message || !payload.done()) {
        result.message.reset();
        result.error = Error::Payload;
    }
    return result;
}

} // namespace motedeck::ipc::codec

#include "ipc/codec/codec.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstring>

namespace motedeck::ipc {
namespace {

constexpr std::uint64_t requestId = 0x0020000000000023;
constexpr ReceiverSessionId receiverSession = 91;
constexpr std::uint64_t connectionId = 71;

void fixtureInteger(codec::Frame& frame, std::size_t at, std::uint64_t number, std::size_t width)
{
    for (std::size_t i = 0; i < width; ++i) {
        frame.bytes[at + i] = static_cast<std::uint8_t>((number >> (i * 8)) & 0xff);
    }
}

codec::Frame fixtureHeader(MessageType type, std::uint32_t payload, std::uint64_t request,
                           std::uint64_t sequence, std::uint64_t session, std::uint64_t connection)
{
    codec::Frame frame;
    frame.size = 40 + payload;
    fixtureInteger(frame, 0, 2, 2);
    std::uint16_t wireType{};
    switch (type) {
    case MessageType::Offer: wireType = 0x0001; break;
    case MessageType::Accept: wireType = 0x0002; break;
    case MessageType::Ready: wireType = 0x0003; break;
    case MessageType::Confirm: wireType = 0x0004; break;
    case MessageType::GetStatus: wireType = 0x0101; break;
    case MessageType::Status: wireType = 0x0102; break;
    case MessageType::QueryService: wireType = 0x0201; break;
    case MessageType::ServiceState: wireType = 0x0202; break;
    case MessageType::RegisterReceiver: wireType = 0x0301; break;
    case MessageType::Registered: wireType = 0x0302; break;
    case MessageType::ServiceProgress: wireType = 0x0303; break;
    case MessageType::UnregisterReceiver: wireType = 0x0304; break;
    case MessageType::Unregistered: wireType = 0x0305; break;
    case MessageType::ReceiverProgress: wireType = 0x0401; break;
    case MessageType::BindStream: wireType = 0x0501; break;
    case MessageType::Bound: wireType = 0x0502; break;
    case MessageType::Snapshot: wireType = 0x0503; break;
    case MessageType::StopStream: wireType = 0x0504; break;
    case MessageType::Stopped: wireType = 0x0505; break;
    }
    fixtureInteger(frame, 2, wireType, 2);
    fixtureInteger(frame, 4, payload, 4);
    fixtureInteger(frame, 8, request, 8);
    fixtureInteger(frame, 16, session, 8);
    fixtureInteger(frame, 24, sequence, 8);
    fixtureInteger(frame, 32, connection, 8);
    return frame;
}

void expectSameFrame(const codec::Frame& actual, const codec::Frame& expected)
{
    ASSERT_EQ(actual.size, expected.size);
    const bool sameBytes = std::memcmp(actual.bytes.data(), expected.bytes.data(), expected.size) == 0;
    EXPECT_TRUE(sameBytes);
}

void expectControl(Message message, MessageType type, Channel channel, EndpointSide sender,
                   std::string_view json, std::uint64_t sequence,
                   ReceiverSessionId session = receiverSession)
{
    auto expected = fixtureHeader(type, static_cast<std::uint32_t>(json.size()), requestId, sequence, session, connectionId);
    const auto extended = type != MessageType::Offer && type != MessageType::Accept
        && type != MessageType::Ready && type != MessageType::Confirm;
    std::optional<TraceId> trace;
    if (extended) {
        trace.emplace();
        for (std::size_t i = 0; i < 16; ++i) {
            const auto byte = static_cast<std::uint8_t>(i);
            expected.bytes[40 + i] = byte;
            (*trace)[i] = byte;
        }
        expected.size += 16;
    }
    const auto body = extended ? 56u : 40u;
    std::copy(json.begin(), json.end(), expected.bytes.begin() + body);
    if (type == MessageType::GetStatus || type == MessageType::QueryService) {
        EXPECT_EQ(expected.size, 58u);
        const bool queryBodyBoundaryMatches = expected.bytes[4] == 2 && expected.bytes[56] == '{';
        EXPECT_TRUE(queryBodyBoundaryMatches);
    }
    const Header header{2, type, 0, requestId, session, sequence, connectionId, trace};
    codec::Frame actual;
    ASSERT_EQ(codec::encode(header, channel, sender, message, actual), codec::Error::None);
    expectSameFrame(actual, expected);
    const auto decoded = codec::decode(expected.view(), channel, sender);
    ASSERT_EQ(decoded.error, codec::Error::None);
    ASSERT_TRUE(decoded.message.has_value());
    const bool sameRequestId = decoded.header.requestId == requestId;
    const bool sameTrace = decoded.header.traceId == trace;
    EXPECT_TRUE(sameRequestId);
    EXPECT_TRUE(sameTrace);
    const bool sameSequence = decoded.header.sequence == sequence;
    EXPECT_TRUE(sameSequence);
    EXPECT_EQ(messageType(*decoded.message), type);
    ASSERT_EQ(codec::encode(decoded.header, channel, sender, *decoded.message, actual), codec::Error::None);
    expectSameFrame(actual, expected);
}

TEST(PipeCodec, HeaderAndControls)
{
    constexpr auto creator = EndpointSide::Creator;
    constexpr auto connector = EndpointSide::Connector;
    constexpr auto control = Channel::ReceiverControl;
    constexpr auto settings = Channel::Settings;
    constexpr auto management = Channel::Management;
    constexpr auto health = Channel::ServiceHealth;
    expectControl(Offer{control}, MessageType::Offer, control, creator,
        R"({"channel":"ReceiverControl","creator":"Service","connector":"Receiver"})", 1);
    expectControl(Accept{control}, MessageType::Accept, control, connector,
        R"({"channel":"ReceiverControl","creator":"Service","connector":"Receiver"})", 1);
    expectControl(Ready{control, 92}, MessageType::Ready, control, creator,
        R"({"channel":"ReceiverControl","creator":"Service","connector":"Receiver","readyId":"92"})", 2);
    expectControl(Confirm{control, 92}, MessageType::Confirm, control, connector,
        R"({"channel":"ReceiverControl","creator":"Service","connector":"Receiver","readyId":"92"})", 2);
    expectControl(GetStatus{}, MessageType::GetStatus, settings, connector, "{}", 3, connectionId);
    expectControl(Status{false}, MessageType::Status, settings, creator, R"({"receiving":false})", 3, connectionId);
    expectControl(QueryService{}, MessageType::QueryService, management, connector, "{}", 3, connectionId);
    expectControl(ServiceState{true}, MessageType::ServiceState, management, creator, R"({"servicePresent":true})", 3, connectionId);
    expectControl(RegisterReceiver{91, {1337, 9007199254741027}}, MessageType::RegisterReceiver, health, connector,
        R"({"receiverSessionId":"91","pid":1337,"createdAt":"9007199254741027"})", 3, connectionId);
    expectControl(Registered{91, true}, MessageType::Registered, health, creator,
        R"({"receiverSessionId":"91","accepted":true})", 3, connectionId);
    expectControl(UnregisterReceiver{91}, MessageType::UnregisterReceiver, health, connector,
        R"({"receiverSessionId":"91"})", 4, connectionId);
    expectControl(Unregistered{91, false}, MessageType::Unregistered, health, creator,
        R"({"receiverSessionId":"91","accepted":false})", 4, connectionId);

    EntityKey entity;
    entity.fill('b');
    expectControl(BindStream{entity, 91}, MessageType::BindStream, control, creator,
        R"({"profile":"chromecast-remote","entity":"bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb","receiverSessionId":"91"})", 3);
    expectControl(Bound{91, true}, MessageType::Bound, control, connector,
        R"({"receiverSessionId":"91","accepted":true})", 3);
    expectControl(StopStream{91}, MessageType::StopStream, control, creator, R"({"receiverSessionId":"91"})", 4);
    expectControl(Stopped{91, true}, MessageType::Stopped, control, connector,
        R"({"receiverSessionId":"91","clean":true})", 7);
    codec::Frame frame;
    Header query{2, MessageType::GetStatus, 0, requestId, connectionId, 3, connectionId};
    EXPECT_EQ(codec::encode(query, settings, connector, GetStatus{}, frame), codec::Error::Header);
    query.traceId = TraceId{};
    ASSERT_EQ(codec::encode(query, settings, connector, GetStatus{}, frame), codec::Error::None);
    const auto zero = codec::decode(frame.view(), settings, connector);
    ASSERT_TRUE(zero.message.has_value());
    const bool hasZeroTrace = zero.header.traceId.has_value() && *zero.header.traceId == TraceId{};
    EXPECT_TRUE(hasZeroTrace);
    frame.bytes[0] = 1;
    EXPECT_EQ(codec::decode(frame.view(), settings, connector).error, codec::Error::Version);
}

void proveProgress(bool receiver)
{
    const auto type = receiver ? MessageType::ReceiverProgress : MessageType::ServiceProgress;
    const auto channel = receiver ? Channel::ReceiverHealth : Channel::ServiceHealth;
    const auto session = receiver ? receiverSession : connectionId;
    auto expected = fixtureHeader(type, 192, 0, 4, session, connectionId);
    Progress value{{73, 81}, WorkPhase::Running, receiverSession, 1000};
    const std::array<std::uint64_t, 5> serviceProbes{2, 3, 5, 0, 0};
    const std::array<std::uint64_t, 5> receiverProbes{0, 0, 0, 7, 11};
    const auto& probes = receiver ? receiverProbes : serviceProbes;
    for (std::size_t i = 0; i < probes.size(); ++i) {
        if (!probes[i]) { continue; }
        const auto offset = 40 + 32 + 32 * i;
        const auto start = i == 0 ? 0u : 900u;
        const auto deadline = i == 0 ? 0u : (i == 1 || i == 3 ? 950u : 1100u);
        value.slots[i] = {probes[i], start, deadline, WorkPhase::Idle};
        fixtureInteger(expected, offset, probes[i], 8);
        fixtureInteger(expected, offset + 8, start, 8);
        fixtureInteger(expected, offset + 16, deadline, 8);
        fixtureInteger(expected, offset + 24, 2, 1);
    }
    fixtureInteger(expected, 40, 73, 4);
    fixtureInteger(expected, 44, 3, 1);
    fixtureInteger(expected, 48, 81, 8);
    fixtureInteger(expected, 56, 91, 8);
    fixtureInteger(expected, 64, 1000, 8);
    const Message message = receiver ? Message{ReceiverProgress{value}} : Message{ServiceProgress{value}};
    const Header header{2, type, 0, 0, session, 4, connectionId};
    codec::Frame actual;
    ASSERT_EQ(codec::encode(header, channel, EndpointSide::Connector, message, actual), codec::Error::None);
    expectSameFrame(actual, expected);
    const auto decoded = codec::decode(expected.view(), channel, EndpointSide::Connector);
    ASSERT_TRUE(decoded.message.has_value());
    const auto decodedValue = receiver ? std::get<ReceiverProgress>(*decoded.message).progress
                                       : std::get<ServiceProgress>(*decoded.message).progress;
    const bool sameSampleTime = decodedValue.sentAt == 1000u;
    EXPECT_TRUE(sameSampleTime);
    for (std::size_t i = 0; i < probes.size(); ++i) {
        const bool sameProbe = decodedValue.slots[i].completedProbe == probes[i];
        const bool samePendingAt = decodedValue.slots[i].oldestPendingAt == value.slots[i].oldestPendingAt;
        const bool sameDeadline = decodedValue.slots[i].deadline == value.slots[i].deadline;
        EXPECT_TRUE(sameProbe);
        EXPECT_TRUE(samePendingAt);
        EXPECT_TRUE(sameDeadline);
        EXPECT_EQ(decodedValue.slots[i].phase, value.slots[i].phase);
    }
}

TEST(PipeCodec, Progress)
{
    proveProgress(false);
    proveProgress(true);
}

void expectSnapshot(UsageSnapshot value, std::uint32_t payload, std::uint64_t sequence)
{
    auto expected = fixtureHeader(MessageType::Snapshot, payload, 0, sequence, receiverSession, connectionId);
    fixtureInteger(expected, 40, 10000, 8);
    fixtureInteger(expected, 48, sequence == 4 ? 7 : 8, 8);
    fixtureInteger(expected, 56, 0x000C, 2);
    fixtureInteger(expected, 58, sequence == 6 ? 0 : sequence - 3, 2);
    if (sequence == 5) {
        fixtureInteger(expected, 60, 0x0041, 2);
        fixtureInteger(expected, 62, 1, 1);
        fixtureInteger(expected, 64, 8, 8);
    }
    if (sequence != 6) {
        const auto offset = sequence == 4 ? 60 : 72;
        fixtureInteger(expected, offset, 0x0224, 2);
        fixtureInteger(expected, offset + 2, 3, 1);
        fixtureInteger(expected, offset + 4, 7, 8);
    }
    const Header header{2, MessageType::Snapshot, 0, 0, receiverSession, sequence, connectionId};
    codec::Frame actual;
    ASSERT_EQ(codec::encode(header, Channel::ReceiverControl, EndpointSide::Connector, value, actual), codec::Error::None);
    expectSameFrame(actual, expected);
    const auto decoded = codec::decode(expected.view(), Channel::ReceiverControl, EndpointSide::Connector);
    ASSERT_TRUE(decoded.message.has_value());
    const auto& snapshot = std::get<UsageSnapshot>(*decoded.message);
    const bool sameSequence = snapshot.sequence == sequence;
    EXPECT_TRUE(sameSequence);
    EXPECT_EQ(snapshot.count, value.count);
    const bool sameCapture = snapshot.capturedAt == 10000u;
    EXPECT_TRUE(sameCapture);
    for (std::size_t i = 0; i < snapshot.count; ++i) {
        const bool sameUsage = snapshot.entries[i].usage == value.entries[i].usage;
        EXPECT_TRUE(sameUsage);
        EXPECT_EQ(snapshot.entries[i].result, value.entries[i].result);
        const bool samePressPolicy = snapshot.entries[i].pressPolicyVersion == value.entries[i].pressPolicyVersion;
        EXPECT_TRUE(samePressPolicy);
    }
}

TEST(PipeCodec, CompleteSnapshot)
{
    UsageSnapshot value{receiverSession, 4, 10000, 7, kConsumerUsagePage, 1};
    value.entries[0] = {0x0224, UsageResult::Intercepted, 7};
    expectSnapshot(value, 32, 4);
    value.count = 2;
    value.policyVersion = 8;
    value.entries[1] = value.entries[0];
    value.entries[0] = {0x0041, UsageResult::NoConflict, 8};
    expectSnapshot(value, 44, 5);
    value.count = 0;
    expectSnapshot(value, 20, 6);
}

} // namespace
} // namespace motedeck::ipc

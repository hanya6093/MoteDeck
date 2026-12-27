#include "pipe_fixtures.h"
#include "windows_pipe_factory.h"
#include "platform/windows/ipc/windows_pipe_policy.h"

#include <gtest/gtest.h>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <tlhelp32.h>

#include <algorithm>
#include <chrono>
#include <thread>

namespace motedeck::ipc::test {
namespace {

using namespace std::chrono_literals;

std::optional<unsigned> processThreadCount()
{
    const auto snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    if (snapshot == INVALID_HANDLE_VALUE) { return {}; }
    unsigned count{};
    THREADENTRY32 entry{sizeof(THREADENTRY32)};
    const auto pid = GetCurrentProcessId();
    for (auto ok = Thread32First(snapshot, &entry); ok; ok = Thread32Next(snapshot, &entry)) {
        if (entry.th32OwnerProcessID == pid) { ++count; }
    }
    CloseHandle(snapshot);
    return count ? std::optional<unsigned>{count} : std::nullopt;
}

IoCompletion await(LocalTransport& transport, IoCompletion completion)
{
    const auto deadline = std::chrono::steady_clock::now() + 1s;
    while (completion.status == IoStatus::Pending && std::chrono::steady_clock::now() < deadline) {
        transport.wait(10ms);
        completion = transport.poll(completion.kind);
    }
    return completion;
}

void verifyRaw(LocalTransport& a, LocalTransport& b)
{
    const auto opening = a.open({1, 1});
    ASSERT_TRUE(opening.status == IoStatus::Pending || opening.status == IoStatus::Complete);
    ASSERT_EQ(await(b, b.open({2, 1})).status, IoStatus::Complete);
    ASSERT_EQ(await(a, opening).status, IoStatus::Complete);
    ASSERT_TRUE(a.localInstance().valid() && a.localInstance() == b.localInstance());
    const auto aPeer = a.identify(b.localInstance());
    const auto bPeer = b.identify(a.localInstance());
    ASSERT_TRUE(aPeer && bPeer);
    EXPECT_TRUE(aPeer->instance() == b.localInstance());
    EXPECT_TRUE(bPeer->instance() == a.localInstance());
    EXPECT_TRUE(a.revalidate(*aPeer) && b.revalidate(*bPeer));

    const std::array<std::uint8_t, 2> first{1, 2};
    const std::array<std::uint8_t, 7> second{3, 4, 5, 6, 7, 8, 9};
    struct Drain {
        LocalTransport& left;
        LocalTransport& right;
        ~Drain() { left.cancelAndDrain(); right.cancelAndDrain(); }
    };
    std::array<std::uint8_t, 24> bytes{};
    Drain drain{a, b};
    for (const auto outbound : {&a, &b}) {
        auto* inbound = outbound == &a ? &b : &a;
        const auto sender = outbound == &a ? 1u : 2u;
        const auto receiver = outbound == &a ? 2u : 1u;
        ASSERT_EQ(await(*outbound, outbound->write({sender, 2}, first.data(), first.size())).bytes, first.size());
        ASSERT_EQ(await(*outbound, outbound->write({sender, 3}, second.data(), second.size())).bytes, second.size());

        const auto one = await(*inbound, inbound->read({receiver, 4}, bytes.data(), bytes.size()));
        ASSERT_EQ(one.status, IoStatus::Complete);
        ASSERT_EQ(one.bytes, first.size());
        EXPECT_EQ(one.ticket.operation, 4u);
        EXPECT_TRUE(std::equal(first.begin(), first.end(), bytes.begin()));
        const auto two = await(*inbound, inbound->read({receiver, 5}, bytes.data(), bytes.size()));
        ASSERT_EQ(two.status, IoStatus::Complete);
        ASSERT_EQ(two.bytes, second.size());
        EXPECT_EQ(two.ticket.operation, 5u);
        EXPECT_TRUE(std::equal(second.begin(), second.end(), bytes.begin()));
    }
    const auto pending = b.read({2, 6}, bytes.data(), bytes.size());
    EXPECT_EQ(pending.status, IoStatus::Pending);
}

TEST(PipeValidation, LocalWindowsPairs)
{
    using windows_detail::roleImage;
    EXPECT_TRUE(roleImage(ProcessRole::Widget) == L"MoteDeckWidget.exe");
    EXPECT_TRUE(roleImage(ProcessRole::Service) == L"MoteDeckService.exe");
    EXPECT_TRUE(roleImage(ProcessRole::Receiver) == L"MoteDeckReceiver.exe");
    EXPECT_TRUE(roleImage(ProcessRole::Watchdog) == L"MoteDeckWatchdog.exe");
    EXPECT_TRUE(roleImage(static_cast<ProcessRole>(255)).empty());
    DWORD handlesBefore{}, handlesAfter{};
    ASSERT_TRUE(GetProcessHandleCount(GetCurrentProcess(), &handlesBefore));
    const auto threadsBefore = processThreadCount();
    ASSERT_TRUE(threadsBefore.has_value());
    const auto names = randomTestPipeNamespace();
    ASSERT_TRUE(names.has_value());
    for (const auto& pair : pairs) {
        auto endpoints = makeWindowsTestPair(*names, pair.channel);
        ASSERT_TRUE(endpoints.creator && endpoints.connector);
        verifyRaw(*endpoints.creator, *endpoints.connector);
        // A first-instance creator must be able to reuse this test name after drain.
        const auto reopened = endpoints.creator->open({3, 1});
        EXPECT_EQ(reopened.status, IoStatus::Pending);
        endpoints.creator->cancelAndDrain();
    }
    std::vector<std::shared_ptr<const BindingView>> oldPermits;
    const auto checkDrained = [&] {
        ASSERT_FALSE(oldPermits.empty());
        for (const auto& permit : oldPermits) { EXPECT_FALSE(permit->valid()); }
        DWORD drainedHandles{};
        ASSERT_TRUE(GetProcessHandleCount(GetCurrentProcess(), &drainedHandles));
        EXPECT_EQ(handlesBefore, drainedHandles);
        EXPECT_EQ(threadsBefore, processThreadCount());
    };
    runFiveChannels([&](Channel channel) { return makeWindowsTestPair(*names, channel); }, true, &oldPermits, checkDrained);
    ASSERT_FALSE(oldPermits.empty());
    for (const auto& permit : oldPermits) { EXPECT_FALSE(permit->valid()); }
    ASSERT_TRUE(GetProcessHandleCount(GetCurrentProcess(), &handlesAfter));
    EXPECT_EQ(handlesBefore, handlesAfter);
    EXPECT_EQ(threadsBefore, processThreadCount());
}

} // namespace
} // namespace motedeck::ipc::test

#include "inventory_fixture.h"

#include "platform/windows/device/hid/association_p.h"

#include <gtest/gtest.h>

namespace motedeck::device::test {
namespace {

using hid_detail::LocalInterfaceAccess;

bool summaryIs(const PollResult<LocalInterfaces>& result, Link link, std::uint16_t revision,
               std::size_t before = 1, std::size_t after = 1) noexcept
{
    if (result.status != PollStatus::Success || !result.value) {
        return false;
    }
    const auto& s = result.value->summary();
    return s.link == link && s.vid == 0x18d1 && s.pid == 0x9450 && s.revision == revision
        && s.nodesStarted && s.rawCount == before && s.interfaceCount == after;
}

TEST(InterfaceJoin, SelectedContainer)
{
    InventoryHarness harness;
    EXPECT_TRUE(isFailure(harness.query.startSelected("not-the-profile", config::EntityKey{keyA}).failure,
                          Step::Request, Reason::InvalidProfile));
    EXPECT_TRUE(isFailure(harness.query.startSelected(profile, config::EntityKey{"wrong"}).failure,
                          Step::Request, Reason::InvalidKey));
    EXPECT_EQ(harness.source->reads, 0U);
    EXPECT_EQ(harness.api->classCalls, 0);

    const InventoryEntry other{L"HID#VID_18D1&PID_9450&REV_0110", 2, hidContainerB};
    const InventoryEntry target{L"selected-any-path"};
    harness.source->setRows({record(), record(containerB, chromecast, 2)});
    harness.api->entries = {other, target};
    auto result = harness.inspect();
    ASSERT_TRUE(summaryIs(result, Link::Connected, 0x0110));
    EXPECT_TRUE(LocalInterfaceAccess::pathAt(*result.value, 0, 0) == target.path);
    EXPECT_EQ(harness.api->modelReads, 1);
    std::reverse(harness.api->entries.begin(), harness.api->entries.end());
    harness.source->setRows({record(), record(containerB, chromecast, 2)});
    EXPECT_TRUE(summaryIs(harness.inspect(), Link::Connected, 0x0110));

    harness.api->entries = {other};
    harness.source->setRows({record(), record(containerB, chromecast, 2)});
    EXPECT_TRUE(isFailure(harness.inspect().failure, Step::EnumerateHid, Reason::NoInterface));
    harness.source->setRows({record(containerB, chromecast, 2)});
    EXPECT_TRUE(isFailure(harness.inspect().failure, Step::Match, Reason::NotFound));
    EXPECT_EQ(harness.api->created, 3);
    EXPECT_EQ(harness.api->created, harness.api->destroyed);
}

TEST(InterfaceJoin, DuplicatesAndCollections)
{
    InventoryHarness harness;
    harness.source->setRows({record()});
    harness.api->entries = {{L"first"}, {L"FiRsT"}, {L"second"}, {L"inactive", 3, hidContainerA, {}, SPINT_REMOVED}};
    const auto result = harness.inspect();
    ASSERT_TRUE(summaryIs(result, Link::Connected, 0x0110, 3, 2));
    EXPECT_TRUE(LocalInterfaceAccess::pathAt(*result.value, 0, 1) == L"second");
    EXPECT_FALSE(LocalInterfaceAccess::pathAt(*result.value, 0, 2).has_value());
    EXPECT_EQ(harness.api->modelReads, 1);
    EXPECT_EQ(harness.api->statusReads, 1);
    harness.source->setRows({record()});
    harness.api->entries = {{L"second", 2, hidContainerB}};
    EXPECT_TRUE(isFailure(harness.inspect().failure, Step::EnumerateHid, Reason::NoInterface));
}

TEST(InterfaceJoin, ConflictsBeforeHardwareInspection)
{
    for (const auto& pair : {std::pair{hidContainerA, hidContainerB}, std::pair{hidContainerA, hidRoot},
                             std::pair{hidContainerB, hidRoot}}) {
        for (const bool reversed : {false, true}) {
            for (const bool samePath : {false, true}) {
                InventoryHarness harness;
                harness.source->setRows({record()});
                harness.api->entries = {{L"first", 1, pair.first}, {samePath ? L"FIRST" : L"second", 1, pair.second}};
                if (reversed) {
                    std::reverse(harness.api->entries.begin(), harness.api->entries.end());
                }
                EXPECT_TRUE(isFailure(harness.inspect().failure, Step::Container, Reason::IdentityConflict));
                EXPECT_EQ(harness.api->modelReads, 0);
                EXPECT_EQ(harness.api->statusReads, 0);
            }
        }
    }
    InventoryHarness harness;
    harness.source->setRows({record()});
    harness.api->entries = {{L"first", 1}, {L"FIRST", 2}};
    EXPECT_TRUE(isFailure(harness.inspect().failure, Step::Interface, Reason::IdentityConflict));
    harness.source->setRows({record()});
    harness.api->entries.push_back({L"third", 3});
    harness.api->compareError = ERROR_INVALID_PARAMETER;
    const auto before = harness.api->comparisons;
    EXPECT_TRUE(isFailure(harness.inspect().failure, Step::Interface, Reason::System,
                          SystemError{ErrorDomain::Win32, ERROR_INVALID_PARAMETER}));
    EXPECT_EQ(harness.api->comparisons - before, 1);
    EXPECT_EQ(harness.api->modelReads, 0);
    harness.source->setRows({record()});
    harness.api->entries = {{L"first", 1}, {L"unknown", 1, GUID{}}};
    EXPECT_TRUE(isFailure(harness.inspect().failure, Step::Container, Reason::Unconfirmed));
    EXPECT_EQ(harness.api->comparisons - before, 1);
}

TEST(InterfaceJoin, FamilyAndRevision)
{
    InventoryHarness harness;
    harness.source->setRows({record()});
    harness.api->entries = {{L"unsupported", 1, hidContainerA, {idsOther, std::size(idsOther)}}, {L"valid", 2}};
    EXPECT_TRUE(summaryIs(harness.inspect(), Link::Connected, 0x0110));
    EXPECT_EQ(harness.api->modelReads, 2);
    EXPECT_EQ(harness.api->statusReads, 1);
    harness.source->setRows({record()});
    harness.api->entries[0].ids = {ids011b, std::size(ids011b)};
    EXPECT_TRUE(isFailure(harness.inspect().failure, Step::Hardware, Reason::IdentityConflict));
}

TEST(HidInventory, FreshObservation)
{
    InventoryHarness harness;
    harness.source->setRows({record(containerA, chromecast, 1, Link::Unknown)});
    harness.source->setRows({record(containerA, chromecast, 4, Link::Disconnected)});
    harness.api->releasedBatch = std::get<std::shared_ptr<const PairedBatch>>(harness.source->rounds[0]);
    auto first = harness.inspect();
    ASSERT_TRUE(summaryIs(first, Link::Unknown, 0x0110));
    EXPECT_TRUE(harness.api->batchReleasedBeforeHid);
    EXPECT_EQ(harness.query.poll().status, PollStatus::Idle);

    harness.api->entries = {{L"fresh", 12, hidContainerA, {ids011b, std::size(ids011b)}}};
    auto second = harness.inspect();
    ASSERT_TRUE(summaryIs(second, Link::Disconnected, 0x011b));
    EXPECT_EQ(harness.source->reads, 2U);
    EXPECT_EQ(harness.api->created, 2);
    EXPECT_EQ(harness.api->destroyed, 2);
    EXPECT_TRUE(LocalInterfaceAccess::pathAt(*second.value, 0, 0) == L"fresh");
}

void cancelOnHook(void* value) noexcept
{
    static_cast<SelectedInterfaces*>(value)->cancel();
}

void timeoutOnHook(void* value) noexcept
{
    static_cast<ManualClock*>(value)->set(std::chrono::seconds(10));
}

TEST(HidInventory, CancellationAndCleanup)
{
    InventoryHarness harness;
    harness.source->setRows({record()});
    ASSERT_FALSE(harness.query.startSelected(profile, config::EntityKey{keyA}).failure);
    const auto cancelled = harness.query.cancel();
    EXPECT_TRUE(isFailure(cancelled.failure, Step::Request, Reason::Cancelled));
    harness.worker.complete();
    EXPECT_EQ(harness.api->classCalls, 0);

    harness.source->setRows({record()});
    harness.api->onContainer = {cancelOnHook, &harness.query};
    EXPECT_EQ(harness.inspect().status, PollStatus::Idle);
    EXPECT_EQ(harness.api->created, 1);
    EXPECT_EQ(harness.api->destroyed, 1);
    EXPECT_EQ(harness.api->modelReads, 0);

    harness.source->setRows({record()});
    harness.api->onContainer = {};
    harness.api->onDestroy = {timeoutOnHook, &harness.clock};
    harness.api->destroyError = ERROR_INVALID_HANDLE;
    const auto result = harness.inspect();
    EXPECT_TRUE(isFailure(result.failure, Step::Request, Reason::Timeout));
    EXPECT_TRUE(isFailure(result.cleanup.error, Step::Cleanup, Reason::CleanupFailed,
                          SystemError{ErrorDomain::Win32, ERROR_INVALID_HANDLE}));
    EXPECT_EQ(harness.query.poll().status, PollStatus::Sealed);
    harness.query.close();
    EXPECT_EQ(harness.query.waitClosed().status, WaitStatus::ClosedUnconfirmed);
}

} // namespace
} // namespace motedeck::device::test

#include "ble_fixture.h"
#include "../discovery/allocation.h"

#include "platform/windows/device/paired/property_names.h"

#include <gtest/gtest.h>

namespace motedeck::device::test {
namespace {

TEST(BleEnumeration, Allocations)
{
    RawQuery query;
    Row second;
    second.container.text = wideB;
    second.id = L"BluetoothLE#synthetic-second";
    query.script->rows.push_back(second);
    ASSERT_EQ(query.run().status, PollStatus::Success);

    std::size_t allocations = 0;
    ASSERT_FALSE(query.start().failure);
    {
        AllocationProbe count;
        query.worker.complete();
        allocations = count.count();
    }
    const auto expected = query.slot.poll();
    ASSERT_EQ(expected.status, PollStatus::Success);
    ASSERT_EQ(expected.value->size(), 2U);
    ASSERT_GT(allocations, 0U);

    std::size_t readFailures = 0;
    std::size_t conversionFailures = 0;
    std::size_t laterRowFailures = 0;
    for (std::size_t index = 0; index < allocations; ++index) {
        SCOPED_TRACE(index);
        query.script->resetHistory();
        ASSERT_FALSE(query.start().failure);
        std::size_t observed = 0;
        {
            AllocationProbe fault(static_cast<std::ptrdiff_t>(index));
            query.worker.complete();
            observed = fault.count();
        }
        EXPECT_GT(observed, index);
        const auto result = query.slot.poll();
        ASSERT_EQ(result.status, PollStatus::Failure);
        ASSERT_TRUE(result.failure);
        const auto& script = *query.script;
        // The existing 007 conversion has its own Match/Capacity contract.
        const bool converting = script.calls(Call::Text) > script.calls(Call::Name);
        const auto step = converting ? Step::Match : script.calls(Call::Size) != 0 ? Step::ReadPaired
            : script.calls(Call::Selector) != 0 ? Step::EnumeratePaired : Step::Apartment;
        EXPECT_TRUE(isFailure(result.failure, step, Reason::Capacity));
        EXPECT_FALSE(result.value);
        EXPECT_EQ(result.cleanup.state, CleanupState::Confirmed);
        EXPECT_FALSE(result.cleanup.cleanupFailed);
        EXPECT_EQ(script.calls(Call::Cancel), 0U);
        if (script.calls(Call::Status) != 0) {
            EXPECT_EQ(script.calls(Call::Close), 1U);
            EXPECT_TRUE(script.ends({Call::Close, Call::ReleaseOperation, Call::Uninit}));
        } else {
            EXPECT_EQ(script.calls(Call::Close), 0U);
            EXPECT_EQ(script.calls(Call::Uninit), step == Step::Apartment ? 0U : 1U);
        }
        if (step == Step::ReadPaired) {
            ++readFailures;
            EXPECT_EQ(script.calls(Call::ReleaseResults), 1U);
            if (script.calls(Call::Boolean) != 0) {
                ++laterRowFailures;
            }
        }
        if (converting) {
            ++conversionFailures;
            EXPECT_EQ(script.calls(Call::ReleaseResults), 1U);
        }
        EXPECT_EQ(query.slot.poll().status, PollStatus::Idle);
        const auto retry = query.run();
        ASSERT_EQ(retry.status, PollStatus::Success);
        ASSERT_EQ(retry.value->size(), 2U);
        EXPECT_TRUE((*retry.value)[0].container == containerA && (*retry.value)[1].container == containerB);
    }
    EXPECT_GT(readFailures, 0U);
    EXPECT_GT(conversionFailures, 0U);
    EXPECT_GT(laterRowFailures, 0U);
    RecordProperty("allocation_points", static_cast<int>(allocations));
    RecordProperty("read_allocation_points", static_cast<int>(readFailures));
    RecordProperty("conversion_allocation_points", static_cast<int>(conversionFailures));
    RecordProperty("allocation_points_after_row_read", static_cast<int>(laterRowFailures));
}

void verifyPropertyNames(const ble::PropertyNames& properties)
{
    const auto names = ble::makePropertyNames(properties);
    const auto sequential = names.First();
    if (!sequential.HasCurrent() || sequential.Current() != L"System.Devices.Aep.ContainerId"
        || !sequential.MoveNext() || sequential.Current() != L"System.Devices.Aep.IsConnected"
        || sequential.MoveNext() || sequential.HasCurrent()) {
        throw Failure{Step::EnumeratePaired, Reason::Malformed};
    }
    std::array<winrt::hstring, 3> bulkEntries{};
    const auto bulk = names.First();
    if (bulk.GetMany(bulkEntries) != 2 || bulk.HasCurrent()
        || bulkEntries[0] != L"System.Devices.Aep.ContainerId" || bulkEntries[1] != L"System.Devices.Aep.IsConnected") {
        throw Failure{Step::EnumeratePaired, Reason::Malformed};
    }
}

TEST(BleEnumeration, PropertyNameAllocations)
{
    RawQuery query;
    auto& script = *query.script;
    std::size_t allocations = 0;
    script.prepareProperties = [&allocations](const ble::PropertyNames& names) {
        const AllocationProbe probe;
        verifyPropertyNames(names);
        allocations = probe.count();
    };
    ASSERT_EQ(query.run().status, PollStatus::Success);
    ASSERT_GT(allocations, 0U);
    EXPECT_TRUE(script.expectedProperties);

    for (std::size_t index = 0; index < allocations; ++index) {
        SCOPED_TRACE(index);
        script.resetHistory();
        script.prepareProperties = [index](const ble::PropertyNames& names) {
            const AllocationProbe fault(static_cast<std::ptrdiff_t>(index));
            verifyPropertyNames(names);
        };
        const auto result = query.run();
        EXPECT_EQ(result.status, PollStatus::Failure);
        EXPECT_TRUE(isFailure(result.failure, Step::EnumeratePaired, Reason::Capacity));
        EXPECT_FALSE(result.value);
        EXPECT_EQ(result.cleanup.state, CleanupState::Confirmed);
        EXPECT_FALSE(result.cleanup.cleanupFailed);
        EXPECT_TRUE(script.order({Call::Init, Call::Selector, Call::ReleaseSelector, Call::Uninit}));

        script.prepareProperties = verifyPropertyNames;
        EXPECT_EQ(query.run().status, PollStatus::Success);
    }
    RecordProperty("property_allocation_points", static_cast<int>(allocations));
}

} // namespace
} // namespace motedeck::device::test

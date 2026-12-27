#include "inventory_fixture.h"

#include "../discovery/allocation.h"
#include "platform/windows/device/hid/association_p.h"
#include "platform/windows/device/paired/paired_work_p.h"
#include "platform/windows/device/paired/selected_query.h"

#include <cstdio>
#include <gtest/gtest.h>

namespace motedeck::device::test {
namespace {

constexpr detail::ContainerBytes a{0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x41, 0x11,
                                   0x81, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11};
constexpr detail::ContainerBytes b{0x22, 0x22, 0x22, 0x22, 0x22, 0x22, 0x42, 0x22,
                                   0x82, 0x22, 0x22, 0x22, 0x22, 0x22, 0x22, 0x22};

TEST(SelectedMatch, SameBatch)
{
    constexpr paired_detail::GuidFields fields{0x00112233, 0x4455, 0x6677,
                                               {0x88, 0x99, 0xaa, 0xbb, 0xcc, 0xdd, 0xee, 0xff}};
    constexpr detail::ContainerBytes expected{0x00, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77,
                                              0x88, 0x99, 0xaa, 0xbb, 0xcc, 0xdd, 0xee, 0xff};
    const auto projected = paired_detail::projectGuid(fields);
    EXPECT_TRUE(projected.bytes == expected);
    EXPECT_TRUE(std::string_view(projected.text.data(), projected.text.size()) == containerVector);
    for (const auto text : {containerVector, "00112233445566778899AABBCCDDEEFF",
                            "{00112233-4455-6677-8899-AABBCCDDEEFF}"}) {
        InventoryHarness harness;
        harness.source->setRows({record(text)});
        harness.source->setRows({record(containerB)});
        harness.api->entries = {{L"vector", 1, hidVector}, {L"other", 2, hidContainerB}};
        harness.api->releasedBatch = std::get<std::shared_ptr<const PairedBatch>>(harness.source->rounds[0]);
        EXPECT_EQ(harness.inspect(keyVector, NameClass::Chromecast).status, PollStatus::Success);
        EXPECT_EQ(harness.source->reads, 1U);
        EXPECT_EQ(harness.api->created, 1);
        EXPECT_TRUE(harness.api->batchReleasedBeforeHid);
        EXPECT_TRUE(isFailure(harness.inspect(keyVector, NameClass::Chromecast).failure, Step::Match, Reason::NotFound));
        EXPECT_EQ(harness.source->reads, 2U);
        EXPECT_EQ(harness.api->created, 1);
    }
}

PairedBatch numberedRows(std::size_t count)
{
    PairedBatch rows{record()};
    for (std::size_t index = 1; index < count; ++index) {
        char container[37]{};
        std::snprintf(container, sizeof(container), "%08x-3333-4333-8333-333333333333",
                      static_cast<unsigned>(index + 0x5555));
        rows.push_back(record(container, u"Unrelated", static_cast<std::uint32_t>(index + 1)));
    }
    return rows;
}

PollResult<SelectedObservation> pairedObservation(const PairedBatch& batch, std::optional<NameClass> name)
{
    auto source = std::make_shared<InventorySource>();
    source->setRows(batch);
    auto worker = std::make_unique<ManualWorker>();
    auto& pending = *worker;
    SelectedQuery query(source, {}, std::move(worker));
    EXPECT_FALSE(query.startSelected(profile, config::EntityKey{keyA}, name).failure);
    pending.complete();
    return query.poll();
}

TEST(SelectedMatch, ObservationParity)
{
    const std::vector<PairedBatch> batches{
        {record(), record(containerA, googleTV, 2, Link::Disconnected)},
        {record(containerA, u"")},
        {record(containerA, chromecast), record(containerA, googleTV, 2, Link::Disconnected, false)},
        {record(), record(containerB, chromecast, 2), record(containerB, u"Other", 3)},
        numberedRows(129)
    };
    for (std::size_t index = 0; index < batches.size(); ++index) {
        SCOPED_TRACE(index);
        const auto& rows = batches[index];
        const auto publicMatch = matchSelected(rows, profile, config::EntityKey{keyA});
        const auto* observed = std::get_if<std::shared_ptr<const SelectedObservation>>(&publicMatch);
        ASSERT_NE(observed, nullptr);
        const auto paired = pairedObservation(rows, {});
        ASSERT_EQ(paired.status, PollStatus::Success);
        EXPECT_TRUE(paired.value->key == (*observed)->key && paired.value->nameMask == (*observed)->nameMask
                    && paired.value->link == (*observed)->link && paired.value->endpointCount == (*observed)->endpointCount);
        InventoryHarness harness;
        harness.source->setRows(rows);
        const auto interfaces = harness.inspect();
        ASSERT_EQ(interfaces.status, PollStatus::Success);
        EXPECT_EQ(interfaces.value->summary().names, (*observed)->nameMask);
        EXPECT_EQ(interfaces.value->summary().link, (*observed)->link);
        const auto internal = detail::matchSelectedImpl(rows, profile, config::EntityKey{keyA}, nullptr,
                                                        detail::SelectionScope::ObservationOnly);
        ASSERT_TRUE(std::holds_alternative<detail::SelectedMatch>(internal));
        EXPECT_FALSE(std::get<detail::SelectedMatch>(internal).owners);
    }
    const std::vector<std::pair<PairedBatch, Reason>> rejected{
        {{record(), record(containerB, chromecast, 2)}, Reason::Unconfirmed},
        {{record(containerA, googleTV)}, Reason::Unconfirmed},
        {{record(containerA, u"")}, Reason::Unconfirmed},
        {batches[3], Reason::ProfileConflict},
        {batches[4], Reason::Capacity}
    };
    for (std::size_t index = 0; index < rejected.size(); ++index) {
        SCOPED_TRACE(index);
        const auto& entry = rejected[index];
        EXPECT_TRUE(isFailure(pairedObservation(entry.first, NameClass::Chromecast).failure, Step::Match, entry.second));
        InventoryHarness harness;
        harness.source->setRows(entry.first);
        EXPECT_TRUE(isFailure(harness.inspect(keyA, NameClass::Chromecast).failure, Step::Match, entry.second));
        EXPECT_EQ(harness.api->classCalls, 0);
    }
}

TEST(SelectedMatch, OwnerConsistency)
{
    for (const auto reverse : {false, true}) {
        const auto& first = reverse ? b : a;
        const auto& second = reverse ? a : b;
        const auto key = reverse ? keyB : keyA;
        const auto other = reverse ? keyA : keyB;
        detail::ContainerOwners owners;
        owners.byKey.emplace(key, first);
        owners.byContainer.emplace(first, key);
        EXPECT_FALSE(hid_detail::checkOwner(owners, key, first));
        EXPECT_FALSE(hid_detail::checkOwner(owners, other, second));
        EXPECT_TRUE(isFailure(hid_detail::checkOwner(owners, key, second), Step::Container, Reason::IdentityConflict));
        EXPECT_TRUE(isFailure(hid_detail::checkOwner(owners, other, first), Step::Container, Reason::IdentityConflict));
    }
}

void cancel(void* value) noexcept
{
    static_cast<SelectedInterfaces*>(value)->cancel();
}

void expire(void* value) noexcept
{
    static_cast<ManualClock*>(value)->set(std::chrono::seconds(10));
}

struct OnBatchRelease {
    InventoryHook hook;

    void operator()(const PairedBatch* rows) const noexcept
    {
        delete rows;
        hook.run();
    }
};

TEST(SelectedMatch, StopBeforeHid)
{
    InventoryHarness harness;
    EXPECT_TRUE(isFailure(harness.inspect(keyA, NameClass::Other).failure, Step::Match, Reason::Unconfirmed));
    EXPECT_EQ(harness.source->reads, 0U);
    harness.source->rounds.push_back(std::shared_ptr<const PairedBatch>{});
    EXPECT_TRUE(isFailure(harness.inspect().failure, Step::ReadPaired, Reason::Malformed));
    harness.source->throwsUnexpected = true;
    EXPECT_TRUE(isFailure(harness.inspect().failure, Step::ReadPaired, Reason::Unexpected));
    harness.source->throwsUnexpected = false;
    harness.source->rounds.emplace_back(ownBatch({record()}));
    harness.source->setRows(conflicts());
    EXPECT_TRUE(isFailure(harness.inspect().failure, Step::Match, Reason::IdentityConflict));

    harness.source->setRows({record()});
    harness.source->onRead = {cancel, &harness.query};
    EXPECT_EQ(harness.inspect().status, PollStatus::Idle);
    harness.source->setRows({record()});
    harness.source->onRead = {expire, &harness.clock};
    EXPECT_TRUE(isFailure(harness.inspect().failure, Step::Request, Reason::Timeout));
    harness.source->onRead = {};

    const SystemError lost{ErrorDomain::HResult, 0x80004005u};
    const SystemError sourceError{ErrorDomain::HResult, 0x80070005u};
    harness.source->rounds.emplace_back(Failure{Step::ReadPaired, Reason::Access, sourceError});
    harness.source->cleanupError = lost;
    auto outcome = harness.inspect();
    EXPECT_TRUE(isFailure(outcome.failure, Step::ReadPaired, Reason::Access, sourceError));
    EXPECT_TRUE(isFailure(outcome.cleanup.error, Step::Cleanup, Reason::CleanupFailed, lost));
    EXPECT_EQ(harness.api->classCalls, 0);
    EXPECT_EQ(harness.query.poll().status, PollStatus::Sealed);

    InventoryHarness failedCleanup;
    failedCleanup.source->cleanupError = lost;
    failedCleanup.source->rounds.emplace_back(Failure{Step::Cleanup, Reason::CleanupFailed, lost});
    EXPECT_TRUE(isFailure(failedCleanup.inspect().failure, Step::Cleanup, Reason::CleanupFailed, lost));
    EXPECT_EQ(failedCleanup.api->classCalls, 0);

    auto worker = std::make_unique<ManualWorker>();
    auto& pending = *worker;
    SelectedInterfaces noSource({}, harness.api, {}, std::move(worker));
    EXPECT_FALSE(noSource.startSelected(profile, config::EntityKey{keyA}).failure);
    pending.complete();
    EXPECT_TRUE(isFailure(noSource.poll().failure, Step::ReadPaired, Reason::Unexpected));
    EXPECT_EQ(harness.api->classCalls, 0);
    noSource.close();
    EXPECT_EQ(noSource.waitClosed().status, WaitStatus::ClosedConfirmed);
}

TEST(SelectedMatch, StopAtBatchRelease)
{
    for (bool cancelled : {false, true}) {
        InventoryHarness harness;
        const auto hook = cancelled ? InventoryHook{cancel, &harness.query} : InventoryHook{expire, &harness.clock};
        const PairedBatch rows{record()};
        harness.source->rounds.emplace_back(std::shared_ptr<const PairedBatch>(
            new PairedBatch(rows), OnBatchRelease{hook}));
        const auto outcome = harness.inspect(keyA, NameClass::Chromecast);
        if (cancelled) {
            EXPECT_EQ(outcome.status, PollStatus::Idle);
        } else {
            EXPECT_TRUE(isFailure(outcome.failure, Step::Request, Reason::Timeout));
        }
        EXPECT_FALSE(outcome.value);
        EXPECT_EQ(harness.api->classCalls, 0);
        harness.source->setRows({record()});
        EXPECT_EQ(harness.inspect().status, PollStatus::Success);
    }
}

TEST(SelectedMatch, OwnerStorage)
{
    InventoryHarness harness;
    harness.source->setRows(numberedRows(4096));
    EXPECT_EQ(harness.inspect().status, PollStatus::Success);
    harness.source->setRows(numberedRows(4097));
    EXPECT_TRUE(isFailure(harness.inspect().failure, Step::ReadPaired, Reason::Capacity));
    EXPECT_EQ(harness.api->created, 1);
    harness.source->setRows({record()});
    harness.api->entries.assign(4096, InventoryEntry{});
    EXPECT_EQ(harness.inspect().status, PollStatus::Success);
    harness.source->setRows({record()});
    harness.api->entries.push_back({});
    EXPECT_TRUE(isFailure(harness.inspect().failure, Step::EnumerateHid, Reason::Capacity));
    EXPECT_EQ(harness.api->created, harness.api->destroyed);
}

TEST(SelectedMatch, OwnershipAllocationFailure)
{
    std::size_t allocations = 0;
    std::size_t matchFailures = 0;
    std::size_t containerFailures = 0;
    const auto failedAt = [&allocations, &matchFailures, &containerFailures](std::ptrdiff_t index) {
        InventoryHarness harness;
        harness.source->setRows({record(), record(containerB, googleTV, 2)});
        ASSERT_FALSE(harness.query.startSelected(profile, config::EntityKey{keyA}).failure);
        {
            AllocationProbe probe(index);
            harness.worker.complete();
            if (index < 0) {
                allocations = probe.count();
            }
        }
        const auto result = harness.query.poll();
        if (index < 0) {
            EXPECT_EQ(result.status, PollStatus::Success);
            return;
        }
        ASSERT_EQ(result.status, PollStatus::Failure);
        ASSERT_TRUE(result.failure);
        EXPECT_EQ(result.failure->reason, Reason::Capacity);
        EXPECT_FALSE(result.value);
        if (result.failure->step == Step::Match) {
            ++matchFailures;
            EXPECT_EQ(harness.api->classCalls, 0);
        }
        if (result.failure->step == Step::Container) {
            ++containerFailures;
            EXPECT_EQ(harness.api->created, 1);
        }
        EXPECT_EQ(harness.api->created, harness.api->destroyed);
        harness.source->setRows({record()});
        EXPECT_EQ(harness.inspect().status, PollStatus::Success);
    };
    failedAt(-1);
    for (std::size_t index = 0; index < allocations; ++index) {
        SCOPED_TRACE(index);
        failedAt(static_cast<std::ptrdiff_t>(index));
    }
    EXPECT_GT(matchFailures, 0U);
    EXPECT_GT(containerFailures, 0U);
}

} // namespace
} // namespace motedeck::device::test

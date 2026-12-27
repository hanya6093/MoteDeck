#include "ble_fixture.h"

#include "platform/windows/device/paired/selected_query.h"

#include <gtest/gtest.h>

namespace motedeck::device::test {
namespace {

using namespace std::chrono_literals;
using ble::AsyncStatus;
using ble::PropertyType;

Row rowFor(const wchar_t* container, const wchar_t* id, const wchar_t* name = L"Chromecast Remote")
{
    Row row;
    row.container.text = container;
    row.name = name;
    row.id = id;
    return row;
}

TEST(BleEnumeration, RequestAndGuid)
{
    RawQuery query;
    auto& script = *query.script;
    Row guid;
    guid.container.type = PropertyType::Guid;
    guid.container.guid = guidVector;
    const auto upper = rowFor(L"{00112233-4455-6677-8899-AABBCCDDEEFF}", L"BluetoothLE#synthetic-first");
    const auto flat = rowFor(L"00112233445566778899AABBCCDDEEFF", L"BluetoothLE#synthetic-first");
    auto bracesFlat = flat;
    bracesFlat.container.text = L"{00112233445566778899AABBCCDDEEFF}";
    auto wrongType = guid;
    wrongType.container.type = PropertyType::Boolean;
    auto missing = guid;
    missing.container.present = false;
    auto reservedGuid = guid;
    reservedGuid.container.guid = {};
    auto tooLong = upper;
    tooLong.container.declaredSize = 39;
    auto absurdLength = upper;
    absurdLength.container.declaredSize = (std::numeric_limits<std::size_t>::max)();
    auto embeddedZero = upper;
    embeddedZero.container.text[7] = L'\0';
    auto notAscii = upper;
    notAscii.container.text[7] = L'\uFF10';
    auto unmatchedBraces = upper;
    unmatchedBraces.container.text.back() = L']';
    auto notPaired = upper;
    notPaired.paired = false;
    script.rows = {guid, upper, flat, bracesFlat, wrongType, missing, reservedGuid, tooLong, absurdLength,
        embeddedZero, notAscii, unmatchedBraces, notPaired,
        rowFor(L"00000000-0000-0000-0000-000000000001", L"BluetoothLE#synthetic-reserved")};

    const auto result = query.run();
    ASSERT_EQ(result.status, PollStatus::Success);
    ASSERT_EQ(result.value->size(), 4U);
    EXPECT_TRUE(script.selectorPaired);
    EXPECT_TRUE(script.expectedProperties);
    EXPECT_TRUE(script.expectedPropertyLookups);
    EXPECT_EQ(script.calls(Call::Init), 1U);
    EXPECT_EQ(script.calls(Call::FindAll), 1U);
    EXPECT_EQ(script.calls(Call::Paired), script.rows.size());
    EXPECT_EQ(script.calls(Call::Container), script.rows.size() - 1);
    EXPECT_EQ(script.calls(Call::Id), 4U);
    EXPECT_EQ(script.calls(Call::Boolean), 4U);
    EXPECT_EQ(script.calls(Call::Cancel), 0U);
    EXPECT_TRUE(script.ends({Call::ReleaseProperty, Call::ReleaseItem, Call::ReleaseResults,
                             Call::Close, Call::ReleaseOperation, Call::Uninit}));
    for (const auto& row : *result.value) {
        ASSERT_TRUE(row.container.has_value());
        const auto key = config::entityKeyFromContainer(*row.container);
        ASSERT_TRUE(std::holds_alternative<config::EntityKey>(key));
        EXPECT_TRUE(std::get<config::EntityKey>(key).text == keyVector);
        EXPECT_TRUE(row.paired && row.ble);
        EXPECT_EQ(row.endpoint, 1U);
    }
    EXPECT_TRUE(result.value->front().container == containerVector);
}

TEST(BleEnumeration, RecordProjection)
{
    RawQuery query;
    auto& script = *query.script;
    auto a = rowFor(wideA, L"bLuEtOoThLe#Group");
    auto alias = rowFor(wideA, L"bLuEtOoThLe#Group", L"Google TV Remote");
    alias.connected.boolean = false;
    auto caseChanged = rowFor(wideA, L"BluetoothLE#group");
    caseChanged.connected.present = false;
    auto embedded = rowFor(wideA, L"BluetoothLE#embedded");
    embedded.id[12] = L'\0';
    embedded.connected.type = PropertyType::Empty;
    auto b = rowFor(wideB, L"");
    b.connected.type = PropertyType::Text;
    auto missingA = rowFor(wideA, L"");
    script.rows = {b, a, alias, caseChanged, embedded, missingA};

    const auto projected = query.run();
    ASSERT_EQ(projected.status, PollStatus::Success);
    ASSERT_EQ(projected.value->size(), 6U);
    const auto& rows = *projected.value;
    EXPECT_EQ(script.calls(Call::Boolean), 3U);
    for (const auto index : {0U, 4U, 5U}) {
        EXPECT_EQ(rows[index].endpoint, 0U);
        EXPECT_FALSE(rows[index].ble);
    }
    EXPECT_TRUE(rows[1].ble && rows[2].ble && rows[3].ble);
    EXPECT_EQ(rows[1].endpoint, 1U);
    EXPECT_EQ(rows[2].endpoint, 1U);
    EXPECT_EQ(rows[3].endpoint, 2U);
    EXPECT_EQ(rows[0].link, Link::Unknown);
    EXPECT_EQ(rows[1].link, Link::Connected);
    EXPECT_EQ(rows[2].link, Link::Disconnected);
    EXPECT_EQ(rows[3].link, Link::Unknown);
    EXPECT_EQ(rows[4].link, Link::Unknown);
    EXPECT_EQ(rows[5].link, Link::Connected);
    EXPECT_EQ(rows[2].name.candidate, NameClass::GoogleTV);
    EXPECT_EQ(rows[2].name.selected, NameClass::GoogleTV);

    auto catalogWorker = std::make_unique<ManualWorker>();
    auto& refreshWorker = *catalogWorker;
    Catalog catalog(query.source, {}, std::move(catalogWorker));
    ASSERT_FALSE(catalog.startRefresh(profile).failure);
    refreshWorker.complete();
    ASSERT_EQ(catalog.poll().status, PollStatus::Success);
    ASSERT_EQ(catalog.view().rows().size(), 2U);
    const auto both = static_cast<NameMask>(nameBit(NameClass::Chromecast) | nameBit(NameClass::GoogleTV));
    EXPECT_TRUE(matchesRow(catalog.view().rows()[0], keyA, both, Link::Unknown));
    EXPECT_TRUE(matchesRow(catalog.view().rows()[1], keyB, nameBit(NameClass::Chromecast), Link::Unknown));
    const auto oldRound = *catalog.view().round();

    auto selectedWorker = std::make_unique<ManualWorker>();
    auto& recheckWorker = *selectedWorker;
    SelectedQuery selected(query.source, {}, std::move(selectedWorker));
    ASSERT_TRUE(isFailure(selected.startSelected("other-profile", {keyA}).failure,
                          Step::Request, Reason::InvalidProfile));
    ASSERT_TRUE(isFailure(selected.startSelected(profile, {"invalid"}).failure,
                          Step::Request, Reason::InvalidKey));
    EXPECT_EQ(script.calls(Call::FindAll), 2U);
    script.rows = {b, a, alias};
    ASSERT_FALSE(selected.startSelected(profile, {keyA}).failure);
    EXPECT_TRUE(isFailure(selected.startSelected(profile, {keyA}).failure, Step::Request, Reason::Busy));
    recheckWorker.complete();
    const auto observation = selected.poll();
    ASSERT_EQ(observation.status, PollStatus::Success);
    EXPECT_TRUE(observation.value->key.text == keyA);
    EXPECT_EQ(observation.value->nameMask, both);
    EXPECT_EQ(observation.value->endpointCount, 1U);
    EXPECT_EQ(observation.value->link, Link::Unknown);
    EXPECT_EQ(script.calls(Call::FindAll), 3U);
    EXPECT_EQ(selected.poll().status, PollStatus::Idle);

    script.rows = {b};
    ASSERT_FALSE(selected.startSelected(profile, {keyA}).failure);
    recheckWorker.complete();
    EXPECT_TRUE(isFailure(selected.poll().failure, Step::Match, Reason::NotFound));
    EXPECT_EQ(script.calls(Call::FindAll), 4U);

    b.id = a.id;
    script.rows = {a, b};
    for (unsigned order = 0; order < 2; ++order) {
        SCOPED_TRACE(order);
        ASSERT_FALSE(catalog.startRefresh(profile).failure);
        EXPECT_TRUE(isFailure(catalog.checkChoice(oldRound, profile, {keyA}), Step::Request, Reason::Stale));
        refreshWorker.complete();
        EXPECT_TRUE(isFailure(catalog.poll().failure, Step::Match, Reason::IdentityConflict));
        EXPECT_FALSE(catalog.view().round());
        ASSERT_EQ(catalog.view().rows().size(), 2U);
        EXPECT_TRUE(matchesRow(catalog.view().rows()[0], keyA, both, Link::Unknown));
        ASSERT_FALSE(selected.startSelected(profile, {keyA}).failure);
        recheckWorker.complete();
        EXPECT_TRUE(isFailure(selected.poll().failure, Step::Match, Reason::IdentityConflict));
        std::reverse(script.rows.begin(), script.rows.end());
    }
    EXPECT_EQ(script.calls(Call::FindAll), 8U);
}

TEST(BleEnumeration, ErrorsAndLifetime)
{
    constexpr std::array injected{Call::Init, Call::Selector, Call::FindAll, Call::Paired, Call::Boolean,
                                  Call::ErrorCode, Call::Results};
    for (std::size_t index = 0; index < injected.size(); ++index) {
        SCOPED_TRACE(index);
        const auto fault = injected[index];
        RawQuery query;
        auto& script = *query.script;
        const auto code = index < 5 ? denied : failed;
        script.error(fault, code);
        if (fault == Call::ErrorCode) {
            script.statuses = {AsyncStatus::Error};
        }
        if (fault == Call::Boolean) {
            script.rows.push_back(Row{});
            script.error(fault, code, 2);
        }
        const auto result = query.run();
        const auto step = fault == Call::Init ? Step::Apartment
            : (fault == Call::Paired || fault == Call::Boolean) ? Step::ReadPaired : Step::EnumeratePaired;
        EXPECT_TRUE(isFailure(result.failure, step, index < 5 ? Reason::Access : Reason::System, hresult(code)));
        EXPECT_FALSE(result.value);
        EXPECT_EQ(result.cleanup.state, CleanupState::Confirmed);
        EXPECT_EQ(script.calls(Call::Cancel), 0U);
        EXPECT_EQ(script.calls(Call::Close), index >= 3 ? 1U : 0U);
        EXPECT_EQ(script.calls(Call::ReleaseOperation), index >= 3 ? 1U : 0U);
        EXPECT_EQ(script.calls(Call::Uninit), index >= 1 ? 1U : 0U);
        if (index >= 3) {
            EXPECT_TRUE(script.ends({Call::Close, Call::ReleaseOperation, Call::Uninit}));
        }
        if (fault == Call::Boolean) {
            EXPECT_TRUE(script.ends({Call::Boolean, Call::ReleaseProperty, Call::ReleaseItem, Call::ReleaseResults,
                                     Call::Close, Call::ReleaseOperation, Call::Uninit}));
            EXPECT_EQ(script.calls(Call::ReleaseItem), 2U);
            EXPECT_EQ(script.calls(Call::ReleaseProperty), 4U);
        }
        script.resetHistory();
        script.error(fault, 0);
        script.statuses = {AsyncStatus::Completed};
        EXPECT_EQ(query.run().status, PollStatus::Success);
    }

    RawQuery query;
    auto& script = *query.script;
    script.rows.front().paired = std::nullopt;
    EXPECT_TRUE(isFailure(query.run().failure, Step::ReadPaired, Reason::Malformed));
    EXPECT_EQ(script.calls(Call::Container), 0U);

    script.resetHistory();
    script.statuses = {AsyncStatus::Canceled};
    EXPECT_TRUE(isFailure(query.run().failure, Step::EnumeratePaired, Reason::Interrupted));
    EXPECT_TRUE(script.order({Call::Init, Call::Selector, Call::FindAll, Call::ReleaseSelector, Call::Status,
                              Call::Close, Call::ReleaseOperation, Call::Uninit}));

    script.resetHistory();
    script.statuses = {AsyncStatus::Error};
    script.operationError = denied;
    EXPECT_TRUE(isFailure(query.run().failure, Step::EnumeratePaired, Reason::Access, hresult(denied)));
    EXPECT_EQ(script.calls(Call::ErrorCode), 1U);
    EXPECT_EQ(script.calls(Call::Results), 0U);
    script.operationError = 1;
    EXPECT_TRUE(isFailure(query.run().failure, Step::EnumeratePaired, Reason::Malformed));
}

TEST(BleEnumeration, UnconfirmedClose)
{
    for (const bool badStatus : {true, false}) {
        for (const bool priorError : {true, false}) {
            SCOPED_TRACE(static_cast<unsigned>(badStatus) * 2 + static_cast<unsigned>(priorError));
            RawQuery query;
            auto& script = *query.script;
            std::optional<SystemError> cleanupCode;
            if (badStatus) {
                script.error(Call::Cancel, denied);
                if (priorError) {
                    script.error(Call::Status, failed);
                    cleanupCode = hresult(failed);
                } else {
                    script.statuses = {AsyncStatus::Unknown};
                }
            } else {
                script.error(Call::Close, wrongThread);
                cleanupCode = hresult(wrongThread);
                if (priorError) {
                    script.error(Call::Boolean, denied);
                }
            }
            const auto result = query.run();
            if (badStatus) {
                EXPECT_TRUE(isFailure(result.failure, Step::EnumeratePaired,
                                      priorError ? Reason::System : Reason::Malformed, cleanupCode));
            } else if (priorError) {
                EXPECT_TRUE(isFailure(result.failure, Step::ReadPaired, Reason::Access, hresult(denied)));
            } else {
                EXPECT_TRUE(isFailure(result.failure, Step::Cleanup, Reason::CleanupFailed, cleanupCode));
            }
            EXPECT_FALSE(result.value);
            EXPECT_EQ(result.cleanup.state, CleanupState::Unconfirmed);
            EXPECT_TRUE(result.cleanup.cleanupFailed);
            EXPECT_TRUE(isFailure(result.cleanup.error, Step::Cleanup, Reason::CleanupFailed, cleanupCode));
            EXPECT_EQ(script.calls(Call::Close), badStatus ? 0U : 1U);
            EXPECT_EQ(script.calls(Call::Cancel), badStatus ? 1U : 0U);
            EXPECT_EQ(script.calls(Call::Results), badStatus ? 0U : 1U);
            EXPECT_TRUE(script.ends({Call::ReleaseOperation, Call::Uninit}));
            if (badStatus) {
                EXPECT_TRUE(script.ends({Call::Status, Call::Cancel, Call::ReleaseOperation, Call::Uninit}));
            }
            EXPECT_TRUE(isFailure(query.start().failure, Step::Cleanup, Reason::CleanupFailed, cleanupCode));
            EXPECT_EQ(query.slot.poll().status, PollStatus::Sealed);
            EXPECT_EQ(query.slot.close().status, CloseStatus::Closing);
            EXPECT_EQ(query.slot.waitClosed().status, WaitStatus::ClosedUnconfirmed);
            EXPECT_EQ(query.slot.waitClosed().status, WaitStatus::ClosedUnconfirmed);
        }
    }
}

class WaitGate {
public:
    void hold() noexcept
    {
        std::unique_lock lock(m_mutex);
        const auto count = ++m_arrivals;
        m_changed.notify_all();
        m_changed.wait(lock, [this, count] { return m_releases >= count; });
    }

    bool reached(unsigned arrivals) noexcept
    {
        std::unique_lock lock(m_mutex);
        return m_changed.wait_for(lock, 2s, [this, arrivals] { return m_arrivals >= arrivals; });
    }

    void release(unsigned count) noexcept
    {
        std::lock_guard lock(m_mutex);
        m_releases = count;
        m_changed.notify_all();
    }

private:
    std::mutex m_mutex;
    std::condition_variable m_changed;
    unsigned m_arrivals = 0;
    unsigned m_releases = 0;
};

struct ReleaseWaits {
    WaitGate& gate;
    ~ReleaseWaits() { gate.release((std::numeric_limits<unsigned>::max)()); }
};

struct ReadWork {
    std::shared_ptr<PairedSource> source;
    PairedRead operator()(const QueryControl& control) { return source->read(control); }
};

void checkActiveCancellation(bool cancelFails, bool statusFails)
{
    WaitGate gate;
    const auto script = std::make_shared<Script>();
    script->statuses = {AsyncStatus::Started, AsyncStatus::Started, AsyncStatus::Completed};
    if (cancelFails) {
        script->error(Call::Cancel, denied);
    }
    if (statusFails) {
        script->error(Call::Status, failed, 2);
    }
    script->onWait = [&gate](MonotonicDuration, bool) { gate.hold(); };
    const auto source = fakePairedSource(script);
    QuerySlot<PairedBatch> slot({}, {});
    const ReleaseWaits release{gate};
    ASSERT_FALSE(slot.start(profile, nullptr, {}, [&source] { return ReadWork{source}; }, [] {}).failure);
    ASSERT_TRUE(gate.reached(1));
    const auto canceled = slot.cancel();
    ASSERT_EQ(canceled.status, CancelStatus::Retired);
    EXPECT_TRUE(isFailure(canceled.failure, Step::Request, Reason::Cancelled));
    EXPECT_EQ(slot.poll().status, PollStatus::Draining);
    gate.release(1);
    ASSERT_TRUE(gate.reached(2));
    const auto draining = slot.poll();
    EXPECT_EQ(draining.status, PollStatus::Draining);
    EXPECT_EQ(draining.cleanup.state, CleanupState::Pending);
    EXPECT_EQ(draining.cleanup.cleanupFailed, cancelFails);
    EXPECT_EQ(slot.waitClosed().status, WaitStatus::NotClosing);
    gate.release(2);
    if (!statusFails) {
        ASSERT_TRUE(gate.reached(3));
        EXPECT_EQ(slot.poll().cleanup.state, CleanupState::Pending);
    }
    ASSERT_EQ(slot.close().status, CloseStatus::Closing);
    gate.release(3);
    const auto closed = slot.waitClosed();
    EXPECT_EQ(closed.status, cancelFails || statusFails ? WaitStatus::ClosedUnconfirmed : WaitStatus::ClosedConfirmed);
    if (cancelFails) {
        EXPECT_TRUE(isFailure(closed.cleanup.error, Step::Cleanup, Reason::CleanupFailed, hresult(denied)));
    }
    EXPECT_EQ(script->calls(Call::Wait), 1U);
    EXPECT_EQ(script->calls(Call::DrainWait), statusFails ? 1U : 2U);
    EXPECT_EQ(script->calls(Call::Cancel), 1U);
    EXPECT_EQ(script->calls(Call::Close), statusFails ? 0U : 1U);
    EXPECT_EQ(script->calls(Call::Results), 0U);
    EXPECT_EQ(script->calls(Call::ErrorCode), 0U);
    EXPECT_TRUE(script->waits25ms);
}

TEST(BleEnumeration, TimeoutAndBounds)
{
    for (const auto terminal : {AsyncStatus::Completed, AsyncStatus::Error, AsyncStatus::Canceled}) {
        SCOPED_TRACE(static_cast<unsigned>(terminal));
        RawQuery query;
        auto& script = *query.script;
        script.statuses = {AsyncStatus::Started, AsyncStatus::Started, terminal};
        MonotonicDuration ticks{};
        script.onWait = [&query, &ticks](MonotonicDuration interval, bool) {
            ticks += interval;
            query.clock.set(ticks);
        };
        ASSERT_FALSE(query.start(MonotonicTime(20ms)).failure);
        query.worker.complete();
        const auto result = query.slot.poll();
        EXPECT_TRUE(isFailure(result.failure, Step::Request, Reason::Timeout));
        EXPECT_EQ(result.cleanup.state, CleanupState::Confirmed);
        EXPECT_EQ(ticks, 75ms);
        EXPECT_TRUE(script.order({Call::Init, Call::Selector, Call::FindAll, Call::ReleaseSelector, Call::Status,
                                  Call::Wait, Call::Cancel, Call::DrainWait, Call::Status, Call::DrainWait,
                                  Call::Status, Call::Close, Call::ReleaseOperation, Call::Uninit}));
        EXPECT_TRUE(script.waits25ms);
        script.statuses = {AsyncStatus::Completed};
        EXPECT_EQ(query.run().status, PollStatus::Success);
    }
    checkActiveCancellation(false, false);
    checkActiveCancellation(true, false);
    checkActiveCancellation(true, true);
}

TEST(BleEnumeration, StorageLimits)
{
    RawQuery query;
    auto& script = *query.script;
    script.rowCount = 4096;
    const auto atRows = query.run();
    ASSERT_EQ(atRows.status, PollStatus::Success);
    ASSERT_EQ(atRows.value->size(), 4096U);
    EXPECT_TRUE(std::all_of(atRows.value->begin(), atRows.value->end(), [](const auto& row) {
        return row.endpoint == 1 && row.container == containerA && row.link == Link::Connected;
    }));
    script.rowCount = 4097;
    script.resetHistory();
    const auto overRows = query.run();
    EXPECT_TRUE(isFailure(overRows.failure, Step::ReadPaired, Reason::Capacity));
    EXPECT_FALSE(overRows.value);
    EXPECT_EQ(script.calls(Call::Item), 0U);
    script.rowCount.reset();

    script.rows[0].id.assign(32768, L'a');
    script.rows[0].name.assign(32768, L' ');
    const auto atFields = query.run();
    ASSERT_EQ(atFields.status, PollStatus::Success);
    ASSERT_EQ(atFields.value->size(), 1U);
    EXPECT_EQ(atFields.value->front().name.candidate, NameClass::Blank);
    EXPECT_EQ(atFields.value->front().endpoint, 1U);
    script.rows[0].name.push_back(L' ');
    EXPECT_TRUE(isFailure(query.run().failure, Step::ReadPaired, Reason::Capacity));
    script.rows[0].name.pop_back();
    script.rows[0].id.push_back(L'a');
    EXPECT_TRUE(isFailure(query.run().failure, Step::ReadPaired, Reason::Capacity));

    script.rows.assign(128, Row{});
    for (std::size_t index = 0; index < script.rows.size(); ++index) {
        script.rows[index].id.assign(32768, L'a');
        script.rows[index].id.front() = static_cast<wchar_t>(index + 1);
    }
    script.rows.push_back(script.rows.front());
    const auto atIndex = query.run();
    ASSERT_EQ(atIndex.status, PollStatus::Success);
    ASSERT_EQ(atIndex.value->size(), 129U);
    for (std::size_t index = 0; index < 128; ++index) {
        EXPECT_EQ((*atIndex.value)[index].endpoint, index + 1);
    }
    EXPECT_EQ(atIndex.value->back().endpoint, 1U);
    script.rows.back().id = L"b";
    const auto overIndex = query.run();
    EXPECT_TRUE(isFailure(overIndex.failure, Step::ReadPaired, Reason::Capacity));
    EXPECT_FALSE(overIndex.value);
    EXPECT_EQ(overIndex.cleanup.state, CleanupState::Confirmed);
}

} // namespace
} // namespace motedeck::device::test

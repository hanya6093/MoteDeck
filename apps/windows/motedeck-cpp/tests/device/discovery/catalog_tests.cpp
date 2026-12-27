#include "fixtures.h"

#include "config/changes.h"

#include <gtest/gtest.h>

namespace motedeck::device::test {
namespace {

constexpr auto chromecastBit = nameBit(NameClass::Chromecast);
constexpr auto googleBit = nameBit(NameClass::GoogleTV);
constexpr auto bothNames = static_cast<NameMask>(chromecastBit | googleBit);

std::string containerNumber(unsigned number)
{
    std::string uuid = "00000000-0000-0000-0000-000000000000";
    constexpr std::string_view digits = "0123456789abcdef";
    for (std::size_t offset = 0; number != 0; ++offset, number >>= 4) {
        uuid[uuid.size() - 1 - offset] = digits[number & 15];
    }
    return uuid;
}

TEST(PairedCatalog, NamesAndEligibility)
{
    Harness harness;
    EXPECT_EQ(harness.catalog.view().phase(), CatalogPhase::Never);
    EXPECT_TRUE(isFailure(harness.catalog.startRefresh("Chromecast Remote").failure,
                          Step::Request, Reason::InvalidProfile));
    EXPECT_EQ(harness.worker.starts, 0);
    EXPECT_EQ(harness.source->reads, 0);

    constexpr auto whitespace = u"\x09\x0a\x0b\x0c\x0d\x1c\x1d\x1e\x1f\x20\x85\xa0"
                                u"\x1680\x2000\x2001\x2002\x2003\x2004\x2005\x2006\x2007"
                                u"\x2008\x2009\x200a\x2028\x2029\x202f\x205f\x3000";
    unsigned caseNumber = 0;
    for (auto name : {chromecast, u"ChRoMeCaSt ReMoTe", googleTV, u"gOoGlE TV reMOTE"}) {
        const NameMask mask = caseNumber++ < 2 ? chromecastBit : googleBit;
        for (const auto space : std::u16string_view(whitespace)) {
            auto padded = std::u16string(1, space) + name + space;
            for (const auto link : {Link::Connected, Link::Disconnected, Link::Unknown}) {
                for (const auto endpoint : {0U, 1U}) {
                    const auto result = harness.refresh(PairedBatch{record(containerA, padded, endpoint, link)});
                    ASSERT_EQ(result.status, PollStatus::Success) << "A1 " << caseNumber;
                    const auto& rows = harness.catalog.view().rows();
                    ASSERT_EQ(rows.size(), 1U);
                    EXPECT_TRUE(matchesRow(rows.front(), keyA, mask, link)) << "A1 " << caseNumber;
                }
            }
        }
    }
    const auto zero = record(containerA, std::u16string_view(u"Chromecast Remote\0hidden", 24));
    const auto surrogate = record(containerA, std::u16string(1, static_cast<char16_t>(0xd800)));
    for (const auto& row : {
             record(containerA, u""), record(containerA, u"\x2005"), record(containerA, u"Chromecaſt Remote"),
             record(containerA, u"Chromecaﬅ Remote"), record(containerA, u"Chromecaﬆ Remote"),
             record(containerA, u"Ｃhromecast Remote"), record(containerA, u"Chromecast  Remote"),
             record(containerA, u"Chromecast\x0001 Remote"), record(containerA, u"Chromecast Remote X"),
             record(containerA, u"DJI Mic 2"), zero, surrogate, record(nullptr), record("bad"),
             record("00000000-0000-0000-0000-000000000000"),
             record("00000000-0000-0000-0000-000000000001")}) {
        ASSERT_EQ(harness.refresh(PairedBatch{row}).status, PollStatus::Success);
        EXPECT_TRUE(harness.catalog.view().rows().empty()) << "A1 rejected row";
    }
    auto unpaired = record();
    unpaired.paired = false;
    ASSERT_EQ(harness.refresh(PairedBatch{unpaired}).status, PollStatus::Success);
    EXPECT_TRUE(harness.catalog.view().rows().empty());

    ASSERT_EQ(harness.refresh(PairedBatch{record(containerVector)}).status, PollStatus::Success);
    ASSERT_EQ(harness.catalog.view().rows().size(), 1U);
    EXPECT_TRUE(matchesRow(harness.catalog.view().rows().front(), keyVector, chromecastBit, Link::Connected));
}

TEST(PairedCatalog, DeduplicateAndLimit)
{
    Harness harness;
    const auto a = record();
    PairedBatch merged{
        a, a, record("{11111111111141118111111111111111}", googleTV, 2, Link::Disconnected),
        record(containerB, chromecast, 3, Link::Unknown), record(containerVector, u"other", 4)};
    for (int order = 0; order != 2; ++order) {
        ASSERT_EQ(harness.refresh(merged).status, PollStatus::Success);
        const auto& rows = harness.catalog.view().rows();
        ASSERT_EQ(rows.size(), 2U);
        EXPECT_TRUE(matchesRow(rows[0], keyA, bothNames, Link::Unknown));
        EXPECT_TRUE(matchesRow(rows[1], keyB, chromecastBit, Link::Unknown));
        std::reverse(merged.begin(), merged.end());
    }

    ASSERT_EQ(harness.refresh(PairedBatch{a, record(containerA, googleTV)}).status, PollStatus::Success);
    ASSERT_EQ(harness.catalog.view().rows().size(), 1U);
    EXPECT_TRUE(matchesRow(harness.catalog.view().rows()[0], keyA, bothNames, Link::Connected));

    ASSERT_EQ(harness.refresh(PairedBatch{record(containerA, chromecast, 0),
                                         record(containerB, chromecast, 0)}).status, PollStatus::Success);
    ASSERT_EQ(harness.catalog.view().rows().size(), 2U);
    EXPECT_TRUE(matchesRow(harness.catalog.view().rows()[0], keyA, chromecastBit, Link::Connected));
    EXPECT_TRUE(matchesRow(harness.catalog.view().rows()[1], keyB, chromecastBit, Link::Connected));

    for (const auto name : {u"", u"unsupported"}) {
        EXPECT_TRUE(isFailure(buildCandidates({a, record(containerA, name, 2)}, profile),
                              Step::Match, Reason::ProfileConflict));
    }
    for (auto input : {conflicts(), PairedBatch{a, record(containerB, u"other")},
                       PairedBatch{a, record(containerA, u"")}, PairedBatch{a, record(containerA, u"other")},
                       PairedBatch{a, record(containerA, chromecast, 1, Link::Connected, false)}}) {
        for (int order = 0; order != 2; ++order) {
            EXPECT_TRUE(isFailure(buildCandidates(input, profile), Step::Match, Reason::IdentityConflict));
            std::reverse(input.begin(), input.end());
        }
    }

    PairedBatch limit{a, a};
    for (unsigned index = 2; index < 129; ++index) {
        limit.push_back(record(containerNumber(index).c_str(), u"other", index));
    }
    Harness boundary;
    ASSERT_EQ(boundary.refresh(limit).status, PollStatus::Success);
    ASSERT_EQ(boundary.catalog.view().rows().size(), 1U);
    EXPECT_TRUE(matchesRow(boundary.catalog.view().rows()[0], keyA, chromecastBit, Link::Connected));
    limit.push_back(record(containerNumber(129).c_str(), u"other", 129));
    const auto tooMany = buildCandidates(limit, profile);
    EXPECT_TRUE(isFailure(tooMany, Step::Match, Reason::Capacity));
    EXPECT_TRUE(isFailure(boundary.refresh(limit).failure, Step::Match, Reason::Capacity));
    EXPECT_FALSE(boundary.catalog.view().round().has_value());
    EXPECT_EQ(boundary.catalog.view().rows().size(), 1U);

    ASSERT_EQ(harness.refresh(PairedBatch{record(nullptr)}).status, PollStatus::Success);
    EXPECT_TRUE(harness.catalog.view().rows().empty());
    EXPECT_EQ(harness.catalog.view().phase(), CatalogPhase::Ready);
    const SystemError error{ErrorDomain::HResult, 0x80004005U};
    EXPECT_TRUE(isFailure(harness.refresh(Failure{Step::EnumeratePaired, Reason::System, error}).failure,
                          Step::EnumeratePaired, Reason::System, error));
    EXPECT_EQ(harness.catalog.view().phase(), CatalogPhase::Failed);
}

TEST(Choice, CurrentRoundOnly)
{
    Harness harness;
    Harness other;
    const PairedBatch rows{record(), record(containerB, chromecast, 2)};
    ASSERT_EQ(harness.refresh(rows).status, PollStatus::Success);
    ASSERT_EQ(other.refresh(rows).status, PollStatus::Success);
    const auto round = *harness.catalog.view().round();
    const auto otherRound = *other.catalog.view().round();
    for (const auto key : {keyA, keyB}) {
        EXPECT_TRUE(std::holds_alternative<Eligible>(harness.catalog.checkChoice(round, profile, {key})));
    }
    EXPECT_TRUE(isFailure(harness.catalog.checkChoice(otherRound, profile, {keyA}), Step::Request, Reason::Stale));
    EXPECT_TRUE(isFailure(harness.catalog.checkChoice(round, profile, {keyVector}), Step::Match, Reason::NotFound));
    auto uppercase = std::string(keyA);
    uppercase[1] = 'C';
    for (const auto& invalid : {std::string(keyA).substr(0, 6), uppercase, std::string(simulationKey)}) {
        EXPECT_TRUE(isFailure(harness.catalog.checkChoice(round, profile, {invalid}),
                              Step::Request, Reason::InvalidKey));
    }
    EXPECT_TRUE(isFailure(harness.catalog.checkChoice(round, "Google TV Remote", {keyA}),
                          Step::Request, Reason::InvalidProfile));

    auto collision = conflicts();
    for (int order = 0; order != 2; ++order) {
        ASSERT_EQ(harness.refresh(rows).status, PollStatus::Success);
        const auto previous = *harness.catalog.view().round();
        EXPECT_TRUE(isFailure(harness.refresh(collision).failure, Step::Match, Reason::IdentityConflict));
        EXPECT_EQ(harness.catalog.view().phase(), CatalogPhase::Failed);
        EXPECT_EQ(harness.catalog.view().rows().size(), 2U);
        EXPECT_FALSE(harness.catalog.view().round().has_value());
        EXPECT_TRUE(isFailure(harness.catalog.checkChoice(round, profile, {keyA}), Step::Request, Reason::Stale));
        EXPECT_TRUE(isFailure(harness.catalog.checkChoice(previous, profile, {keyA}), Step::Request, Reason::Stale));
        std::reverse(collision.begin(), collision.end());
    }

    config::DocumentSet documents;
    documents[config::FileKind::Settings] = config::Present{
        std::string(R"({"remote_selection":{"schema":1,"active":")") + keyB
        + R"(","devices":[{"key":")" + keyB + R"(","profile":"chromecast-remote"},{"key":")"
        + keyA + R"(","profile":"xiaomi-remote-rc001"}]}})"};
    const auto loaded = config::decode(documents, profile);
    ASSERT_TRUE(std::holds_alternative<config::Snapshot>(loaded));
    const auto& snapshot = std::get<config::Snapshot>(loaded);
    const auto& before = snapshot.view();
    ASSERT_TRUE(before.active && before.active->text == keyB);
    ASSERT_TRUE(before.available.size() == 1 && before.available[0].text == keyB);
    const auto prepared = config::prepare(snapshot, {profile, before.active,
        config::SelectionChange{config::Select{{keyA}, profile}}});
    const auto* issue = std::get_if<config::Issue>(&prepared);
    ASSERT_TRUE(issue != nullptr);
    EXPECT_TRUE(issue->file == config::FileKind::Settings && issue->stage == config::Stage::Merge
                && issue->reason == config::Reason::ProfileMismatch);
    EXPECT_TRUE(snapshot.view().active && snapshot.view().active->text == keyB);
    EXPECT_TRUE(snapshot.view().available.size() == 1 && snapshot.view().available[0].text == keyB);
}

TEST(Choice, RefreshAndRetry)
{
    Harness harness;
    const auto a = record();
    const auto b = record(containerB, chromecast, 2);
    ASSERT_EQ(harness.refresh(PairedBatch{a, b}).status, PollStatus::Success);
    const auto first = *harness.catalog.view().round();

    const Failure expected{Step::EnumeratePaired, Reason::System};
    harness.source->next = expected;
    ASSERT_FALSE(harness.catalog.startRefresh(profile).failure.has_value());
    EXPECT_EQ(harness.catalog.view().phase(), CatalogPhase::Refreshing);
    EXPECT_TRUE(isFailure(harness.catalog.checkChoice(first, profile, {keyA}), Step::Request, Reason::Stale));
    EXPECT_EQ(harness.catalog.view().rows().size(), 2U);
    EXPECT_TRUE(isFailure(harness.catalog.startRefresh(profile).failure, Step::Request, Reason::Busy));
    harness.worker.complete();
    EXPECT_TRUE(isFailure(harness.catalog.poll().failure, expected.step, expected.reason));
    EXPECT_EQ(harness.catalog.view().rows().size(), 2U);
    EXPECT_TRUE(isFailure(harness.catalog.checkChoice(first, profile, {keyA}), Step::Request, Reason::Stale));

    ASSERT_EQ(harness.refresh(PairedBatch{a}).status, PollStatus::Success);
    const auto third = *harness.catalog.view().round();
    EXPECT_TRUE(isFailure(harness.catalog.checkChoice(third, profile, {keyB}), Step::Match, Reason::NotFound));
    ASSERT_EQ(harness.refresh(PairedBatch{}).status, PollStatus::Success);
    EXPECT_TRUE(harness.catalog.view().rows().empty());
    ASSERT_EQ(harness.refresh(PairedBatch{b}).status, PollStatus::Success);
    const auto current = *harness.catalog.view().round();
    EXPECT_TRUE(std::holds_alternative<Eligible>(harness.catalog.checkChoice(current, profile, {keyB})));
    EXPECT_TRUE(isFailure(harness.catalog.checkChoice(first, profile, {keyB}), Step::Request, Reason::Stale));

    ASSERT_FALSE(harness.catalog.startRefresh(profile).failure.has_value());
    EXPECT_EQ(harness.catalog.cancel().status, CancelStatus::Retired);
    EXPECT_EQ(harness.catalog.close().status, CloseStatus::Closing);
    harness.worker.complete();
    EXPECT_EQ(harness.catalog.waitClosed().status, WaitStatus::ClosedConfirmed);
    EXPECT_EQ(harness.catalog.view().phase(), CatalogPhase::Closed);
    EXPECT_TRUE(harness.catalog.view().rows().empty());
    EXPECT_FALSE(harness.catalog.view().round().has_value());
    Harness replacement;
    ASSERT_EQ(replacement.refresh(PairedBatch{a}).status, PollStatus::Success);
    EXPECT_TRUE(isFailure(replacement.catalog.checkChoice(current, profile, {keyB}),
                          Step::Request, Reason::Stale));
    EXPECT_TRUE(matchesRow(replacement.catalog.view().rows().front(), keyA, chromecastBit, Link::Connected));
}

bool observed(const SelectedResult& result, NameMask names, Link link, std::size_t count)
{
    const auto* observation = std::get_if<std::shared_ptr<const SelectedObservation>>(&result);
    return observation && *observation && (*observation)->key.text == keyA && (*observation)->nameMask == names
        && (*observation)->link == link && (*observation)->endpointCount == count;
}

TEST(SelectedRecords, OnlyWithinBoundEntity)
{
    const config::EntityKey target{keyA};
    const auto a = record();
    const auto b = record(containerB, chromecast, 3);
    const auto classic = record(containerA, chromecast, 2, Link::Connected, false);
    EXPECT_TRUE(observed(matchSelected({a, a, record(containerA, googleTV, 2, Link::Disconnected), b},
                                       profile, target), bothNames, Link::Unknown, 2));
    EXPECT_TRUE(observed(matchSelected({classic, a, b}, profile, target), chromecastBit, Link::Connected, 1));
    const auto wrong = record(containerA, u"incorrect");
    const auto blank = record(containerA, u"", 4, Link::Unknown);
    EXPECT_TRUE(observed(matchSelected({classic, wrong, blank}, profile, target), 0, Link::Unknown, 1));
    EXPECT_TRUE(isFailure(matchSelected({classic, wrong}, profile, target), Step::Match, Reason::Unconfirmed));
    EXPECT_TRUE(observed(matchSelected({classic, b}, profile, target), chromecastBit, Link::Connected, 1));
    EXPECT_TRUE(observed(matchSelected({blank}, profile, target), 0, Link::Unknown, 1));
    const auto candidate = buildCandidates({blank}, profile);
    ASSERT_TRUE(std::holds_alternative<std::shared_ptr<const CandidateRows>>(candidate));
    EXPECT_TRUE(std::get<std::shared_ptr<const CandidateRows>>(candidate)->empty());
    EXPECT_TRUE(observed(matchSelected({a, record(containerA, googleTV)}, profile, target),
                         bothNames, Link::Connected, 1));
    for (const auto name : {u"Chromecaſt Remote", u"Chromecaﬅ Remote", u"Chromecaﬆ Remote"}) {
        EXPECT_TRUE(observed(matchSelected({record(containerA, name)}, profile, target),
                             chromecastBit, Link::Connected, 1));
    }
    EXPECT_TRUE(isFailure(matchSelected({record(containerA, chromecast, 0)}, profile, target),
                          Step::Match, Reason::Unconfirmed));
    EXPECT_TRUE(isFailure(matchSelected({b}, profile, target), Step::Match, Reason::NotFound));
    EXPECT_TRUE(isFailure(matchSelected(conflicts(), profile, target), Step::Match, Reason::IdentityConflict));
    EXPECT_TRUE(isFailure(matchSelected({a, record(containerA, u"")}, profile, target),
                          Step::Match, Reason::IdentityConflict));
    EXPECT_TRUE(observed(matchSelected({a, b, record(containerVector, u"other", 3)}, profile, target),
                         chromecastBit, Link::Connected, 1));
}

} // namespace
} // namespace motedeck::device::test

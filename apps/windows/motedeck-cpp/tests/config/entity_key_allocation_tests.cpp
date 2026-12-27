#include "config/entity_key.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <new>
#include <optional>
#include <string>
#include <string_view>
#include <variant>

namespace {

struct AllocationCounts {
    std::size_t allocations = 0;
    std::size_t hits = 0;
};

struct AllocationState {
    bool armed = false;
    bool faultPending = false;
    std::size_t failAt = 0;
    AllocationCounts counts;
};

thread_local AllocationState allocation;

void* allocate(std::size_t size)
{
    if (allocation.armed) {
        const auto index = allocation.counts.allocations++;
        if (allocation.faultPending && index == allocation.failAt) {
            allocation.faultPending = false;
            ++allocation.counts.hits;
            throw std::bad_alloc{};
        }
    }
    if (auto* pointer = std::malloc(size == 0 ? 1 : size)) {
        return pointer;
    }
    throw std::bad_alloc{};
}

class AllocationWindow {
public:
    explicit AllocationWindow(std::optional<std::size_t> failAt = std::nullopt) noexcept
    {
        allocation = {true, failAt.has_value(), failAt.value_or(0), {}};
    }

    AllocationWindow(const AllocationWindow&) = delete;
    AllocationWindow& operator=(const AllocationWindow&) = delete;

    ~AllocationWindow() { allocation.armed = false; }

    AllocationCounts disarm() noexcept
    {
        allocation.armed = false;
        return allocation.counts;
    }
};

void exitOnTermination() noexcept
{
    std::_Exit(14);
}

class ScopedTerminateHandler {
public:
    ScopedTerminateHandler() noexcept : previous_(std::set_terminate(exitOnTermination)) {}

    ScopedTerminateHandler(const ScopedTerminateHandler&) = delete;
    ScopedTerminateHandler& operator=(const ScopedTerminateHandler&) = delete;

    ~ScopedTerminateHandler() { std::set_terminate(previous_); }

private:
    std::terminate_handler previous_;
};

} // namespace

void* operator new(std::size_t size) { return allocate(size); }
void* operator new[](std::size_t size) { return allocate(size); }
void operator delete(void* pointer) noexcept { std::free(pointer); }
void operator delete[](void* pointer) noexcept { std::free(pointer); }
void operator delete(void* pointer, std::size_t) noexcept { std::free(pointer); }
void operator delete[](void* pointer, std::size_t) noexcept { std::free(pointer); }

namespace motedeck::config::test {
namespace {

// Synthetic container A and its independent expected key from Spec 007 B2.
constexpr std::string_view kContainer = "11111111-1111-4111-8111-111111111111";
constexpr std::string_view kKey = "5c9c4cb92e474060c466c423cc41f0c38d97ce4d391bcadcdd4f06e252887dad";

struct Entry {
    const char* name;
    EntityKeyResult (*call)(std::string_view);
    std::string_view validInput;
};

constexpr Entry kParse{"parse", parseEntityKey, kKey};
constexpr Entry kProject{"container", entityKeyFromContainer, kContainer};

bool hasExpectedKey(const EntityKeyResult& result) noexcept
{
    const auto* key = std::get_if<EntityKey>(&result);
    return key && std::string_view(key->text) == kKey;
}

void expectIssue(const EntityKeyResult& result, Reason reason)
{
    const auto* issue = std::get_if<Issue>(&result);
    ASSERT_TRUE(issue != nullptr);
    EXPECT_FALSE(issue->file.has_value());
    EXPECT_EQ(issue->stage, Stage::Validate);
    EXPECT_EQ(issue->reason, reason);
}

void reportCounts(const Entry& entry, const char* scenario, std::optional<std::size_t> index,
                  AllocationCounts counts)
{
    if (index) {
        std::printf("%s %s index=%zu allocations=%zu hits=%zu\n",
                    entry.name, scenario, *index, counts.allocations, counts.hits);
    } else {
        std::printf("%s %s allocations=%zu hits=%zu\n",
                    entry.name, scenario, counts.allocations, counts.hits);
    }
}

void expectOriginalPoint(const Entry& entry, std::size_t failAt)
{
    const std::string input(entry.validInput);
    const std::string_view inputView(input);
    const EntityKeyResult& original = entry.call(inputView);
    ASSERT_TRUE(hasExpectedKey(original));

    AllocationWindow window(failAt);
    const EntityKeyResult& observed = entry.call(inputView);
    const auto counts = window.disarm();

    reportCounts(entry, "original point", failAt, counts);
    if (counts.hits == 0) {
        EXPECT_LE(counts.allocations, failAt);
        EXPECT_TRUE(hasExpectedKey(observed));
    } else {
        EXPECT_EQ(counts.hits, 1u);
        EXPECT_EQ(counts.allocations, failAt + 1);
        expectIssue(observed, Reason::Capacity);
    }
    EXPECT_TRUE(input == entry.validInput);
    EXPECT_TRUE(hasExpectedKey(original));
    EXPECT_TRUE(hasExpectedKey(entry.call(input)));
}

void sweep(const Entry& entry)
{
    std::string countedInput(entry.validInput);
    const std::string_view countedView(countedInput);
    AllocationWindow countWindow;
    const EntityKeyResult& original = entry.call(countedView);
    const auto baseline = countWindow.disarm();

    reportCounts(entry, "baseline", std::nullopt, baseline);
    ASSERT_TRUE(hasExpectedKey(original));
    ASSERT_GE(baseline.allocations, 1u);
    EXPECT_EQ(baseline.hits, 0u);
    EXPECT_TRUE(countedInput == entry.validInput);
    std::fill(countedInput.begin(), countedInput.end(), 'x');
    EXPECT_TRUE(hasExpectedKey(original));

    for (std::size_t index = 0; index < baseline.allocations; ++index) {
        SCOPED_TRACE(index);
        const std::string input(entry.validInput);
        const std::string_view inputView(input);
        AllocationWindow window(index);
        const EntityKeyResult& observed = entry.call(inputView);
        const auto counts = window.disarm();

        reportCounts(entry, "sweep", index, counts);
        EXPECT_EQ(counts.hits, 1u);
        EXPECT_EQ(counts.allocations, index + 1);
        expectIssue(observed, Reason::Capacity);
        EXPECT_TRUE(input == entry.validInput);
        EXPECT_TRUE(hasExpectedKey(original));
        EXPECT_TRUE(hasExpectedKey(entry.call(input)));
    }

    const std::string boundaryInput(entry.validInput);
    const std::string_view boundaryView(boundaryInput);
    AllocationWindow boundary(baseline.allocations);
    const EntityKeyResult& observed = entry.call(boundaryView);
    const auto counts = boundary.disarm();

    reportCounts(entry, "boundary", baseline.allocations, counts);
    EXPECT_EQ(counts.allocations, baseline.allocations);
    EXPECT_EQ(counts.hits, 0u);
    EXPECT_TRUE(hasExpectedKey(observed));
    EXPECT_TRUE(boundaryInput == entry.validInput);
    EXPECT_TRUE(hasExpectedKey(original));
}

void expectInvalidWithoutAllocation(const Entry& entry, const std::string& input,
                                    Reason reason, const EntityKeyResult& original)
{
    const std::string saved(input);
    const std::string_view inputView(input);
    AllocationWindow window(0);
    const EntityKeyResult& observed = entry.call(inputView);
    const auto counts = window.disarm();

    reportCounts(entry, "invalid input", 0, counts);
    EXPECT_EQ(counts.allocations, 0u);
    EXPECT_EQ(counts.hits, 0u);
    expectIssue(observed, reason);
    EXPECT_TRUE(input == saved);
    EXPECT_TRUE(hasExpectedKey(original));
    EXPECT_TRUE(hasExpectedKey(entry.call(entry.validInput)));
}

TEST(EntityKeyAllocation, ParseOriginalPoint)
{
    const ScopedTerminateHandler terminate;
    expectOriginalPoint(kParse, 2);
}

TEST(EntityKeyAllocation, ContainerOriginalPoint)
{
    const ScopedTerminateHandler terminate;
    expectOriginalPoint(kProject, 0);
}

TEST(EntityKeyAllocation, SweepAndRecover)
{
    const ScopedTerminateHandler terminate;
    sweep(kParse);
    sweep(kProject);
}

TEST(EntityKeyAllocation, InvalidInputs)
{
    const ScopedTerminateHandler terminate;
    const EntityKeyResult& parsed = kParse.call(kKey);
    const EntityKeyResult& projected = kProject.call(kContainer);
    ASSERT_TRUE(hasExpectedKey(parsed));
    ASSERT_TRUE(hasExpectedKey(projected));

    const std::array<std::string, 3> invalidKeys{
        std::string(kKey.substr(0, 63)), std::string(kKey) + 'a', "5C" + std::string(kKey.substr(2))};
    for (const auto& input : invalidKeys) {
        expectInvalidWithoutAllocation(kParse, input, Reason::InvalidSelection, parsed);
    }

    const std::array<std::string, 3> invalidContainers{
        "11111111:1111-4111-8111-111111111111",
        "00000000-0000-0000-0000-000000000000",
        "00000000-0000-0000-0000-000000000001"};
    for (const auto& input : invalidContainers) {
        expectInvalidWithoutAllocation(kProject, input, Reason::InvalidContainer, projected);
    }
}

} // namespace
} // namespace motedeck::config::test

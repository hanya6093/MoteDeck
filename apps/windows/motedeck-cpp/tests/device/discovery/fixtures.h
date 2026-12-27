#pragma once

#include "device/discovery/catalog.h"

#include <algorithm>
#include <atomic>
#include <stdexcept>
#include <utility>

namespace motedeck::device::test {

inline constexpr auto profile = "chromecast-remote";
inline constexpr auto containerA = "11111111-1111-4111-8111-111111111111";
inline constexpr auto containerB = "22222222-2222-4222-8222-222222222222";
inline constexpr auto containerVector = "00112233-4455-6677-8899-aabbccddeeff";
inline constexpr auto keyA = "5c9c4cb92e474060c466c423cc41f0c38d97ce4d391bcadcdd4f06e252887dad";
inline constexpr auto keyB = "7f08b04d0fae680a96c1392a3c95e652587516d72485b4b3c84ccb13ed7866d7";
inline constexpr auto keyVector = "c45dd6a354d1df4361ddd7e54f457a18f0d00b5e71d56b281f3de7852496f0ce";
inline constexpr auto simulationKey = "c3deaf3a900eb588360bffa1f485ca8d980bb7e84931615a2cbd3dc163767fce";
inline constexpr auto chromecast = u"Chromecast Remote";
inline constexpr auto googleTV = u"Google TV Remote";

inline PairedRecord record(const char* uuid = containerA, std::u16string_view name = chromecast,
                           std::uint32_t endpoint = 1, Link link = Link::Connected, bool ble = true)
{
    auto container = uuid ? std::optional<std::string>(uuid) : std::nullopt;
    return {true, std::move(container), classifyName(name), link, endpoint, ble};
}

inline PairedBatch conflicts()
{
    return {record(containerA), record(containerB)};
}

inline std::shared_ptr<const PairedBatch> ownBatch(const PairedBatch& rows)
{
    return std::make_shared<const PairedBatch>(rows);
}

inline bool isFailure(const std::optional<Failure>& failure, Step step, Reason reason,
                      std::optional<SystemError> system = {}) noexcept
{
    return failure && failure->step == step && failure->reason == reason
        && failure->system.has_value() == system.has_value()
        && (!system || (failure->system->domain == system->domain
                        && failure->system->code == system->code));
}

template<class T>
bool isFailure(const std::variant<T, Failure>& result, Step step, Reason reason) noexcept
{
    const auto* failure = std::get_if<Failure>(&result);
    return failure && isFailure(*failure, step, reason);
}

inline bool matchesRow(const Candidate& row, std::string_view key, NameMask names, Link link) noexcept
{
    return row.key.text == key && row.profileId == profile && row.nameMask == names && row.link == link;
}

class ManualClock final : public Clock {
public:
    MonotonicTime now() const noexcept override
    {
        return MonotonicTime(MonotonicDuration(m_ticks.load()));
    }

    void set(MonotonicDuration value) noexcept { m_ticks.store(value.count()); }

private:
    std::atomic<MonotonicDuration::rep> m_ticks{};
};

class ManualWorker final : public Worker {
public:
    enum class StartBehavior { Accept, Reject, Allocate };

    bool start(Task task) override
    {
        ++starts;
        if (behavior == StartBehavior::Allocate) {
            throw std::bad_alloc{};
        }
        if (behavior == StartBehavior::Reject) {
            return false;
        }
        m_task = std::move(task);
        return true;
    }

    void requestStop() noexcept override { ++stops; }

    void join() noexcept override
    {
        ++joins;
        complete();
    }

    void complete() noexcept
    {
        auto task = std::move(m_task);
        if (task) {
            task();
        }
    }

    StartBehavior behavior = StartBehavior::Accept;
    int starts = 0;
    int stops = 0;
    int joins = 0;

private:
    Task m_task;
};

class ScriptedSource final : public PairedSource {
public:
    static constexpr auto unexpectedError = R"(Synthetic error <012> with "&")";

    PairedRead read(const QueryControl&) override
    {
        ++reads;
        if (throwsUnexpected) {
            throw std::runtime_error(unexpectedError);
        }
        if (throwsCapacity) {
            throw std::bad_alloc{};
        }
        return std::move(next);
    }

    PairedRead next = ownBatch({});
    int reads = 0;
    bool throwsUnexpected = false;
    bool throwsCapacity = false;
};

class Harness {
public:
    Harness() : Harness(std::make_unique<ManualClock>(), std::make_unique<ManualWorker>()) {}

    CatalogPoll refresh(const PairedBatch& next) { return refresh(ownBatch(next)); }

    CatalogPoll refresh(PairedRead next)
    {
        source->next = std::move(next);
        const auto start = catalog.startRefresh(profile);
        if (start.failure) {
            return {PollStatus::Failure, start.failure, start.cleanup};
        }
        worker.complete();
        return catalog.poll();
    }

    std::shared_ptr<ScriptedSource> source;
    ManualClock& clock;
    ManualWorker& worker;
    Catalog catalog;

private:
    Harness(std::unique_ptr<ManualClock> clockIn, std::unique_ptr<ManualWorker> workerIn)
        : source(std::make_shared<ScriptedSource>()), clock(*clockIn), worker(*workerIn),
          catalog(source, std::move(clockIn), std::move(workerIn))
    {
    }
};

} // namespace motedeck::device::test

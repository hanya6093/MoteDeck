#pragma once

#include "device/discovery/paired.h"
#include "device/discovery/query_slot.h"

namespace motedeck::device {

enum class CatalogPhase { Never, Refreshing, Ready, Failed, Cancelled, Closed };

class Round {
public:
    Round(const Round&) noexcept = default;
    Round(Round&&) noexcept = default;
    Round& operator=(const Round&) noexcept = default;
    Round& operator=(Round&&) noexcept = default;

private:
    friend class Catalog;

    struct Owner {};
    struct Token {
        std::shared_ptr<const Owner> owner;
    };

    explicit Round(std::shared_ptr<const Token> token) noexcept : m_token(std::move(token)) {}

    std::shared_ptr<const Token> m_token;
};

class CatalogView {
public:
    CatalogPhase phase() const noexcept { return m_phase; }
    const std::optional<Failure>& failure() const noexcept { return m_failure; }
    const CandidateRows& rows() const noexcept;
    const std::optional<Round>& round() const noexcept { return m_round; }

private:
    friend class Catalog;

    CatalogView();

    CatalogPhase m_phase = CatalogPhase::Never;
    std::optional<Failure> m_failure;
    std::shared_ptr<const CandidateRows> m_rows;
    std::optional<Round> m_round;
};

struct Eligible {};
using ChoiceResult = std::variant<Eligible, Failure>;

struct CatalogPoll {
    PollStatus status;
    std::optional<Failure> failure;
    Cleanup cleanup;
};

class Catalog {
public:
    explicit Catalog(std::shared_ptr<PairedSource> source,
                     std::unique_ptr<Clock> clock = {}, std::unique_ptr<Worker> worker = {});

    StartResult startRefresh(std::string_view profileId,
                             std::optional<MonotonicTime> deadline = std::nullopt);
    CatalogPoll poll() noexcept;
    CancelResult cancel() noexcept;
    CloseResult close() noexcept;
    WaitResult waitClosed() noexcept;

    const CatalogView& view() const noexcept { return m_view; }
    ChoiceResult checkChoice(const Round& round, std::string_view profileId,
                             const config::EntityKey& key) const noexcept;

private:
    struct Result {
        std::shared_ptr<const CandidateRows> rows;
        Round round;
    };

    struct Refresh {
        std::shared_ptr<PairedSource> source;
        Round round;

        QuerySlot<Result>::Outcome operator()(const QueryControl& control);
    };

    QuerySlot<Result>::Work prepareRefresh();
    void beginRefresh() noexcept;
    void fail(Failure failure) noexcept;

    std::shared_ptr<PairedSource> m_source;
    std::shared_ptr<const Round::Owner> m_owner;
    CatalogView m_view;
    QuerySlot<Result> m_slot;
};

} // namespace motedeck::device

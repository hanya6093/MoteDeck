#pragma once

#include "device/discovery/catalog.h"
#include "platform/windows/device/hid/selected_interfaces.h"
#include "platform/windows/device/paired/selected_query.h"

namespace motedeck::device::manual {

enum class EventKind { ChooseName, AllowFirstRead, CandidateCount, FirstObservation, AllowRecheck,
                       RecheckObservation, Failure, Cleanup, InputCleanup };

struct ProbeEvent {
    EventKind kind;
    NameClass name = NameClass::Blank;
    std::size_t count = 0;
    Link link = Link::Unknown;
    std::optional<Failure> failure{};
    Cleanup cleanup{};
    std::optional<InterfaceSummary> interfaces{};
};

struct ProbePermission {
    bool known = false;
    bool elevated = false;
    bool interactiveSession = false;
    bool ordinaryUser = false;
};

struct ProbeConsole {
    bool input;
    bool output;
    bool error;

    bool ready() const noexcept { return input && output && error; }
};

class ProbeInteraction {
public:
    virtual ~ProbeInteraction() = default;
    virtual ProbePermission permission() noexcept = 0;
    virtual ProbeConsole console() noexcept = 0;
    virtual bool prepareInput() noexcept = 0;
    virtual Cleanup finishInput() noexcept = 0;
    virtual bool interrupted() noexcept = 0;
    virtual std::optional<std::wstring_view> readLine() noexcept = 0;
    virtual void write(const ProbeEvent& event) noexcept = 0;
};

class InterfaceProbeQuery {
public:
    virtual ~InterfaceProbeQuery() = default;
    virtual StartResult startSelected(std::string_view profile, const config::EntityKey& key, NameClass name) = 0;
    virtual PollResult<InterfaceSummary> poll() noexcept = 0;
    virtual CancelResult cancel() noexcept = 0;
    virtual CloseResult close() noexcept = 0;
    virtual WaitResult waitClosed() noexcept = 0;
};

class ProbeOperations {
public:
    virtual ~ProbeOperations() = default;
    virtual std::shared_ptr<PairedSource> openSource() = 0;
    virtual ChoiceResult checkChoice(Catalog& catalog, const Round& round,
                                     const config::EntityKey& key) noexcept;
    virtual std::unique_ptr<SelectedQuery> createRecheck(std::shared_ptr<PairedSource> source);
    virtual bool supportsInterfaces() const noexcept { return false; }
    virtual std::unique_ptr<InterfaceProbeQuery> createInterfaceRecheck(std::shared_ptr<PairedSource>) { return {}; }
};

int runProbe(int argumentCount, const wchar_t* argument, ProbeInteraction& interaction,
             ProbeOperations& operations) noexcept;

} // namespace motedeck::device::manual

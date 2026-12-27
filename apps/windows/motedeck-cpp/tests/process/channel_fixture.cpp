#include "process/channel_fixture.h"

#include <algorithm>
#include <utility>

#include "diagnostics/fixtures.h"
#include "ipc/windows_pipe_factory.h"
#include "ipc/windows_resource_observation.h"
#include "process/launch.h"

namespace motedeck::process::test {
namespace log = diagnostics;
namespace {

constexpr std::string_view kReplacement = "injectedx";
constexpr std::uint64_t kFixedQueryId = 0x418945;
constexpr std::uint16_t kGetStatus = 0x0101;
constexpr std::uint16_t kStatus = 0x0102;
constexpr std::uint16_t kQueryService = 0x0201;
constexpr std::uint16_t kServiceState = 0x0202;

std::size_t channelIndex(ipc::Channel channel) noexcept
{
    switch (channel) {
    case ipc::Channel::Management: return 0;
    case ipc::Channel::ServiceHealth: return 1;
    case ipc::Channel::Settings: return 2;
    default: return 3;
    }
}

HANDLE asHandle(std::uint64_t value) noexcept
{
    return reinterpret_cast<HANDLE>(static_cast<std::uintptr_t>(value));
}

bool signaled(HANDLE gate) noexcept
{
    return gate && ::WaitForSingleObject(gate, 0) == WAIT_OBJECT_0;
}

bool validPrefix(const std::wstring& prefix) noexcept
{
    constexpr std::wstring_view stem = L"\\\\.\\pipe\\MoteDeck.Cpp.Tests.";
    if (prefix.size() < stem.size() + 2 || prefix.size() > stem.size() + 21
        || prefix.compare(0, stem.size(), stem) || prefix.back() != L'.') {
        return false;
    }
    return std::all_of(prefix.begin() + stem.size(), prefix.end() - 1,
                       [](wchar_t c) { return c >= L'0' && c <= L'9'; });
}

class TraceIds final : public ipc::IpcIdSource {
public:
    TraceIds(std::shared_ptr<ipc::IpcIdSource> source, ChannelScenario scenario) noexcept
        : source_(std::move(source)), scenario_(scenario) {}

    std::optional<std::uint64_t> next() noexcept override
    {
        return calls_++ == 0 ? std::optional<std::uint64_t>{kFixedQueryId} : source_->next();
    }

    std::optional<ipc::TraceId> nextTrace() noexcept override
    {
        ipc::TraceId id{};
        const auto base = scenario_ == ChannelScenario::TraceFirst ? 0x21 : 0xb1;
        for (std::size_t index = 0; index < id.size(); ++index) {
            id[index] = static_cast<std::uint8_t>(base + index);
        }
        return id;
    }

private:
    std::shared_ptr<ipc::IpcIdSource> source_;
    ChannelScenario scenario_;
    unsigned calls_ = 0;
};

std::uint64_t littleEndian(const std::uint8_t* bytes, unsigned size) noexcept
{
    std::uint64_t result = 0;
    for (unsigned index = 0; index < size; ++index) {
        result |= std::uint64_t{bytes[index]} << (8 * index);
    }
    return result;
}

struct WireEntry {
    ipc::TraceId trace{};
    std::uint64_t id{};
    std::uint16_t type{};
    std::uint64_t sequence{};
    bool matched = false;
};

class WireWitness {
public:
    bool observe(const std::uint8_t* bytes, std::size_t size, std::uint16_t expected) noexcept
    {
        if (size < 40) {
            invalid_.store(true);
            return false;
        }
        const auto type = littleEndian(bytes + 2, 2);
        if (type >= 1 && type <= 4) {
            return false;
        }
        if (type != expected || littleEndian(bytes, 2) != 2 || size < 56
            || littleEndian(bytes + 4, 4) != size - 56) {
            invalid_.store(true);
            return false;
        }
        WireEntry entry;
        entry.type = expected;
        entry.id = littleEndian(bytes + 8, 8);
        entry.sequence = littleEndian(bytes + 24, 8);
        std::copy_n(bytes + 40, entry.trace.size(), entry.trace.begin());
        const std::lock_guard lock(mutex_);
        if (!entry.id || !entry.sequence || !littleEndian(bytes + 16, 8) || !littleEndian(bytes + 32, 8)
            || entry.trace == ipc::TraceId{} || count_ == values_.size()) {
            invalid_.store(true);
            return false;
        }
        values_[count_++] = entry;
        return true;
    }

    bool compare(ProcessRole role, ChannelScenario scenario) noexcept
    {
        try {
            auto platform = log::test::platformForFixture(QString::fromWCharArray(description().root.data()),
                                                           QString::fromWCharArray(description().prefix.data()));
            if (!platform) {
                return false;
            }
            unsigned parsed = 0;
            const auto current = platform->readSlot(role, log::LogSlot::Current);
            const auto backup = platform->readSlot(role, log::LogSlot::Backup);
            if (current.stamp.status != log::SlotStatus::Ready || backup.stamp.status == log::SlotStatus::Unreadable
                || !compareSlot(role, backup.bytes, parsed) || !compareSlot(role, current.bytes, parsed)) {
                return false;
            }
            const auto missing = scenario == ChannelScenario::Rejected && role == ProcessRole::Widget ? 1u : 0u;
            const auto records = count_;
            const auto expected = expectedCount(role, scenario);
            const auto unmatched = std::count_if(values_.begin(), values_.begin() + count_, [](const WireEntry& row) {
                return !row.matched && row.type == kStatus;
            });
            values_ = {};
            count_ = 0;
            evidence().channels.wireRecords = static_cast<unsigned>(records);
            return !invalid_.load() && records == expected && parsed + missing == records && unmatched == missing;
        } catch (...) {
            return false;
        }
    }

    void invalid() noexcept { invalid_.store(true); }

private:
    static unsigned expectedCount(ProcessRole role, ChannelScenario scenario) noexcept
    {
        if (scenario == ChannelScenario::Absent) {
            return 2;
        }
        const auto rounds = scenario == ChannelScenario::Business ? 3u : 1u;
        return (role == ProcessRole::Widget ? 4u : 2u) * rounds;
    }

    bool compareSlot(ProcessRole role, std::string_view contents, unsigned& parsed)
    {
        while (!contents.empty()) {
            const auto end = contents.find('\n');
            if (end == std::string_view::npos) {
                return false;
            }
            const auto row = log::detail::decodeRecord(contents.substr(0, end + 1), role);
            contents.remove_prefix(end + 1);
            if (!row) {
                return false;
            }
            if (!row->event.request) {
                continue;
            }
            const auto& ref = *row->event.request;
            if (ref.initiator != ProcessRole::Widget || (ref.channel != log::ChannelTag::Settings
                                                       && ref.channel != log::ChannelTag::Management)) {
                return false;
            }
            const bool request = row->event.kind == log::EventKind::IpcRequest;
            const auto type = ref.channel == log::ChannelTag::Settings ? (request ? kGetStatus : kStatus)
                : (request ? kQueryService : kServiceState);
            const auto match = std::find_if(values_.begin(), values_.begin() + count_, [&](const WireEntry& entry) {
                return !entry.matched && entry.type == type && entry.id == ref.requestId && entry.trace == ref.traceId;
            });
            if (match == values_.begin() + count_) {
                return false;
            }
            if (!request) {
                const auto expected = type == kStatus ? kGetStatus : kQueryService;
                const auto original = std::find_if(values_.begin(), match, [&](const WireEntry& entry) {
                    return entry.matched && entry.type == expected && entry.id == ref.requestId && entry.trace == ref.traceId;
                });
                if (original == match) {
                    return false;
                }
            }
            match->matched = true;
            ++parsed;
        }
        return true;
    }

    std::mutex mutex_;
    std::array<WireEntry, 32> values_{};
    std::size_t count_ = 0;
    std::atomic<bool> invalid_{false};
};

class ObservedTransport : public ipc::LocalTransport {
public:
    ObservedTransport(std::unique_ptr<LocalTransport> transport, WireWitness& witness, ipc::Channel channel,
                      ipc::EndpointSide side, ChannelScenario scenario, HANDLE pulse, HANDLE pulseDone) noexcept
        : transport_(std::move(transport)), witness_(witness), channel_(channel), side_(side), scenario_(scenario),
          pulse_(pulse), pulseDone_(pulseDone) {}

    std::shared_ptr<ipc::TransportSignal> signal() const noexcept override { return transport_->signal(); }
    ipc::ProcessInstance localInstance() const noexcept override { return transport_->localInstance(); }
    ipc::IoCompletion open(ipc::OperationTicket ticket) noexcept override { return transport_->open(ticket); }
    std::shared_ptr<const ipc::PeerProof> identify(std::optional<ipc::ProcessInstance> value) override
    {
        return transport_->identify(value);
    }
    bool revalidate(const ipc::PeerProof& value) noexcept override { return transport_->revalidate(value); }
    std::shared_ptr<const ipc::PeerProof> verifyProcess(ProcessRole role, ipc::ProcessInstance value) override
    {
        return transport_->verifyProcess(role, value);
    }
    ipc::IoCompletion read(ipc::OperationTicket ticket, std::uint8_t* buffer, std::size_t capacity) noexcept override
    {
        input_ = buffer;
        return readResult(transport_->read(ticket, buffer, capacity));
    }
    ipc::IoCompletion write(ipc::OperationTicket ticket, const std::uint8_t* bytes, std::size_t size) noexcept override
    {
        if (channel_ == ipc::Channel::ServiceHealth) {
            return transport_->write(ticket, bytes, size);
        }
        const auto type = messageType(side_);
        if (witness_.observe(bytes, size, type) && type == kStatus && !sentStatus_) {
            sentStatus_ = true;
            if (!::SetEvent(pulse_) || ::WaitForSingleObject(pulseDone_, 3000) != WAIT_OBJECT_0) {
                witness_.invalid();
            }
            if (scenario_ == ChannelScenario::Rejected) {
                if (!replaceStatusField(bytes, size)) {
                    witness_.invalid();
                } else {
                    evidence().channels.rejectedFrame = true;
                    return transport_->write(ticket, changed_.data(), size);
                }
            }
        }
        return transport_->write(ticket, bytes, size);
    }
    ipc::IoCompletion poll(ipc::IoKind kind) noexcept override
    {
        const auto result = transport_->poll(kind);
        return kind == ipc::IoKind::Read ? readResult(result) : result;
    }
    void wait(std::chrono::milliseconds timeout) noexcept override { transport_->wait(timeout); }
    std::uint32_t cancelAndDrain() noexcept override { return transport_->cancelAndDrain(); }

private:
    std::uint16_t messageType(ipc::EndpointSide sender) const noexcept
    {
        if (channel_ == ipc::Channel::Settings) {
            return sender == ipc::EndpointSide::Creator ? kStatus : kGetStatus;
        }
        return sender == ipc::EndpointSide::Creator ? kServiceState : kQueryService;
    }

    ipc::IoCompletion readResult(ipc::IoCompletion result) noexcept
    {
        if (input_ && result.status == ipc::IoStatus::Complete && channel_ != ipc::Channel::ServiceHealth) {
            const auto peer = side_ == ipc::EndpointSide::Creator ? ipc::EndpointSide::Connector : ipc::EndpointSide::Creator;
            witness_.observe(input_, result.bytes, messageType(peer));
        }
        return result;
    }

    bool replaceStatusField(const std::uint8_t* bytes, std::size_t size) noexcept
    {
        if (size != 75 || littleEndian(bytes + 4, 4) != 19) {
            return false;
        }
        const std::string_view payload(reinterpret_cast<const char*>(bytes + 56), size - 56);
        constexpr auto field = "\"receiving\"";
        const auto first = payload.find(field);
        if (first == std::string_view::npos || payload.find(field, first + 1) != std::string_view::npos) {
            return false;
        }
        std::copy_n(bytes, size, changed_.begin());
        std::copy(kReplacement.begin(), kReplacement.end(), changed_.begin() + 56 + first + 1);
        return true;
    }

    std::unique_ptr<LocalTransport> transport_;
    WireWitness& witness_;
    ipc::Channel channel_;
    ipc::EndpointSide side_;
    ChannelScenario scenario_;
    HANDLE pulse_;
    HANDLE pulseDone_;
    std::uint8_t* input_ = nullptr;
    std::array<std::uint8_t, ipc::kMaxFrameSize> changed_{};
    bool sentStatus_ = false;
};

class StopCheckpoint {
public:
    bool valid() const noexcept { return reached_ && release_; }

    bool reach() noexcept
    {
        return ::SetEvent(reached_.get()) && ::WaitForSingleObject(release_.get(), 9000) == WAIT_OBJECT_0;
    }

    bool wait() const noexcept { return ::WaitForSingleObject(reached_.get(), 7500) == WAIT_OBJECT_0; }
    bool release() noexcept { return ::SetEvent(release_.get()) != FALSE; }

private:
    Handle reached_{::CreateEventW(nullptr, TRUE, FALSE, nullptr)};
    Handle release_{::CreateEventW(nullptr, TRUE, FALSE, nullptr)};
};

class StopProof final : public ipc::PeerProof {
public:
    StopProof(std::shared_ptr<const ipc::PeerProof> actual, StopCheckpoint* checkpoint, unsigned& checks) noexcept
        : actual_(std::move(actual)), checkpoint_(checkpoint), checks_(checks) {}

    ipc::ProcessInstance instance() const noexcept override { return actual_->instance(); }
    bool alive() const noexcept override
    {
        if (!actual_->alive()) {
            return false;
        }
        ++checks_;
        return !checkpoint_ || checkpoint_->reach();
    }

private:
    std::shared_ptr<const ipc::PeerProof> actual_;
    StopCheckpoint* checkpoint_;
    unsigned& checks_;
};

class StopTransport final : public ObservedTransport {
public:
    StopTransport(std::unique_ptr<LocalTransport> actual, WireWitness& wire, ipc::EndpointSide side,
                  StopCheckpoint* checkpoint, StopOpenEvidence& observed, std::atomic<unsigned>& opens) noexcept
        : ObservedTransport(std::move(actual), wire, ipc::Channel::Management, side, ChannelScenario::Normal, nullptr, nullptr),
          checkpoint_(checkpoint), observed_(observed), opens_(opens) {}

    std::shared_ptr<const ipc::PeerProof> verifyProcess(ProcessRole role, ipc::ProcessInstance instance) override
    {
        auto actual = ObservedTransport::verifyProcess(role, instance);
        return actual ? std::make_shared<StopProof>(std::move(actual), checkpoint_, observed_.identityChecks) : nullptr;
    }

    ipc::IoCompletion open(ipc::OperationTicket ticket) noexcept override
    {
        opens_.fetch_add(1, std::memory_order_relaxed);
        return ObservedTransport::open(ticket);
    }

private:
    StopCheckpoint* checkpoint_;
    StopOpenEvidence& observed_;
    std::atomic<unsigned>& opens_;
};

class StopOpenBehavior final : public app::RoleBehavior {
public:
    StopOpenBehavior(bool withHealth, StopOpenEvidence& observed) noexcept
        : withHealth_(withHealth), observed_(observed) {}

    bool attach(app::RoleRuntime& runtime, app::AttachEvidence evidence) override
    {
        if (withHealth_) {
            return runtime.open(ipc::Channel::ServiceHealth, std::move(evidence.service)) == ipc::SubmitResult::Queued;
        }
        return openManagement(runtime) == ipc::SubmitResult::Queued;
    }

    void ready(app::RoleRuntime& runtime, app::EndpointOwner& endpoint) noexcept override
    {
        if (withHealth_ && endpoint.channel() == ipc::Channel::ServiceHealth) {
            openManagement(runtime);
        }
    }

private:
    ipc::SubmitResult openManagement(app::RoleRuntime& runtime) noexcept
    {
        const auto result = runtime.open(ipc::Channel::Management);
        observed_.submitResult = static_cast<unsigned>(result);
        return result;
    }

    bool withHealth_;
    StopOpenEvidence& observed_;
};

class StopOpenProbe final : public app::RuntimeOwner {
public:
    StopOpenProbe(const std::wstring& prefix, ChannelScenario scenario, app::AttachEvidence evidence,
                  StopOpenEvidence& observed) noexcept
        : prefix_(prefix), scenario_(scenario), evidence_(std::move(evidence)), observed_(observed) {}

    void run()
    {
        std::atomic<bool> processStop{false};
        windows::EntrySignal managerWake;
        auto behavior = std::make_unique<StopOpenBehavior>(stopProbeHasHealth(scenario_), observed_);
        app::RoleRuntime runtime(ProcessRole::Watchdog, *this, std::move(behavior), {}, processStop, managerWake);
        if (!managerWake.valid() || !checkpoint_.valid() || !runtime.start()) {
            return;
        }
        const bool reached = checkpoint_.wait();
        if (reached && scenario_ != ChannelScenario::RuntimeStopFirst && scenario_ != ChannelScenario::RuntimeStopAfterHealth) {
            processStop.store(true, std::memory_order_release);
            observed_.processStopOnly = true;
        } else {
            runtime.stop();
            observed_.runtimeStopOnly = reached && !processStop.load(std::memory_order_relaxed);
        }
        const auto released = checkpoint_.release();
        const auto deadline = Clock::now() + std::chrono::seconds{7};
        bool managerStopped = !observed_.processStopOnly;
        while (!runtime.done()) {
            runtime.reclaim();
            if (!managerStopped && Clock::now() >= deadline) {
                // A broken process-only path fails the test; the manager still owns cleanup.
                runtime.stop();
                managerStopped = true;
                observed_.processStopOnly = false;
            }
            if (!runtime.done()) {
                managerWake.wait();
            }
        }
        runtime.join();
        observed_.nativeOpens = opens_.load(std::memory_order_relaxed);
        observed_.completed = reached && released && checkpointPassed_ && !runtime.failed();
    }

    app::AttachEvidence attachEvidence() override { return evidence_; }

    std::optional<ipc::WindowsIpc> makeEndpoint(ProcessRole role, ipc::Channel channel, ipc::EndpointSide side) override
    {
        auto endpoint = ipc::test::makeWindowsIntegrationEndpoint(prefix_, role, channel, side);
        if (endpoint && channel == ipc::Channel::Management) {
            auto* proofCheckpoint = scenario_ == ChannelScenario::StopAfterAdmission ? nullptr : &checkpoint_;
            endpoint->transport = std::make_unique<StopTransport>(
                std::move(endpoint->transport), wire_, side, proofCheckpoint, observed_, opens_);
        }
        return endpoint;
    }

    void runtimeAvailable(app::RoleRuntime&) noexcept override { ++observed_.availability; }

    void endpointChanged(ipc::Channel channel, app::EndpointPhase phase) noexcept override
    {
        auto& counts = channel == ipc::Channel::Management ? observed_.management : observed_.health;
        ++counts[static_cast<std::size_t>(phase)];
        if (channel == ipc::Channel::Management && phase == app::EndpointPhase::Opened
            && scenario_ == ChannelScenario::StopAfterAdmission) {
            checkpointPassed_ = checkpoint_.reach();
        }
    }

    void requestCompleted(ipc::Channel, ipc::RequestOutcome) noexcept override { ++observed_.queries; }
    void queryCompleted(app::QueryView) noexcept override { ++observed_.queries; }

private:
    const std::wstring& prefix_;
    ChannelScenario scenario_;
    app::AttachEvidence evidence_;
    StopOpenEvidence& observed_;
    StopCheckpoint checkpoint_;
    WireWitness wire_;
    std::atomic<unsigned> opens_{0};
    bool checkpointPassed_ = true;
};

class IsolatedChannels final : public ChannelFixture {
public:
    explicit IsolatedChannels(ProcessRole role);
    ~IsolatedChannels() override;

    bool valid() const noexcept override;
    void configureLog(diagnostics::ProcessLog& log) noexcept override;
    void poll() noexcept override;
    void closeEvidence() noexcept override;
    std::optional<ipc::WindowsIpc> makeEndpoint(ProcessRole role, ipc::Channel channel, ipc::EndpointSide side) override;
    app::AttachEvidence attachEvidence() override;
    app::ServicePresence servicePresence() noexcept override;
    app::ReceptionState receptionState() noexcept override;
    void runtimeAvailable(app::RoleRuntime& runtime) noexcept override;
    void endpointChanged(ipc::Channel channel, app::EndpointPhase phase) noexcept override;
    void requestCompleted(ipc::Channel channel, ipc::RequestOutcome outcome) noexcept override;
    void queryCompleted(app::QueryView query) noexcept override;

private:
    struct State;
    std::unique_ptr<State> state_;
};

struct IsolatedChannels::State {
    explicit State(ProcessRole processRole) : role(processRole), scenario(description().channel.scenario)
    {
        const auto& fields = description().channel;
        const auto end = std::find(fields.pipePrefix.begin(), fields.pipePrefix.end(), L'\0');
        prefix.assign(fields.pipePrefix.begin(), end);
        validLaunch = validPrefix(prefix) && scenario > ChannelScenario::None && scenario < ChannelScenario::Count
            && role != ProcessRole::Receiver;
        std::array<std::uint64_t, static_cast<std::size_t>(ChannelGate::Count) + 2> values{};
        std::copy(fields.gates.begin(), fields.gates.end(), values.begin());
        values[values.size() - 2] = fields.serviceResult;
        values.back() = fields.watchdogPeer;
        for (std::size_t index = 0; index < values.size(); ++index) {
            if (values[index]) {
                DWORD flags{};
                const auto handle = asHandle(values[index]);
                const auto first = values.begin() + index;
                if (!::GetHandleInformation(handle, &flags) || std::find(values.begin(), first, values[index]) != first
                    || values[index] == description().stopEvent || values[index] == description().sandboxRoot
                    || values[index] == description().resultMapping) {
                    validLaunch = false;
                    continue;
                }
                if (index < gates.size()) {
                    gates[index].reset(handle);
                } else if (index + 1 == values.size()) {
                    inheritedPeer.reset(handle);
                } else {
                    serviceResult.reset(handle);
                }
            }
        }
        validLaunch &= static_cast<bool>(inheritedPeer) == (role != ProcessRole::Watchdog);
        const auto hasService = stopOpenProbe(scenario) ? stopProbeHasHealth(scenario) : scenario != ChannelScenario::Absent;
        validLaunch &= static_cast<bool>(serviceResult) == (role == ProcessRole::Watchdog && hasService);
    }

    HANDLE gate(ChannelGate slot) const noexcept { return gates[static_cast<std::size_t>(slot)].get(); }

    void notify(ChannelGate slot) noexcept
    {
        if (!::SetEvent(gate(slot))) { invalid.store(true); }
    }

    bool consume(ChannelGate slot) noexcept
    {
        const auto event = gate(slot);
        return signaled(event) && ::ResetEvent(event);
    }

    ProcessRole role;
    ChannelScenario scenario;
    std::wstring prefix;
    std::array<Handle, static_cast<std::size_t>(ChannelGate::Count)> gates;
    Handle serviceResult;
    Handle inheritedPeer;
    std::unique_ptr<ChannelChild> serviceChild;
    std::shared_ptr<const windows::KnownPeer> servicePeer;
    std::atomic<app::RoleRuntime*> runtime{nullptr};
    std::atomic<unsigned> stateVersion{1};
    std::atomic<bool> invalid{false};
    ipc::test::ResourceObservation resources;
    WireWitness wire;
    bool validLaunch = false;
    bool serviceExitSignaled = false;
};

IsolatedChannels::IsolatedChannels(ProcessRole role) : state_(std::make_unique<State>(role)) {}
IsolatedChannels::~IsolatedChannels() = default;

bool IsolatedChannels::valid() const noexcept { return state_->validLaunch; }

app::AttachEvidence IsolatedChannels::attachEvidence()
{
    if (state_->role != ProcessRole::Watchdog) {
        auto watchdog = windows::KnownPeer::pin(state_->inheritedPeer.get(), ProcessRole::Watchdog);
        state_->inheritedPeer.reset();
        if (!watchdog) {
            state_->invalid.store(true);
        }
        return {std::move(watchdog)};
    }
    if (state_->scenario == ChannelScenario::Absent) {
        return {{}, {}, true};
    }
    auto child = std::make_unique<ChannelChild>();
    auto fields = description();
    fields.role = ProcessRole::Service;
    fields.channel.serviceResult = 0;
    if (stopOpenProbe(state_->scenario)) {
        fields.channel.scenario = ChannelScenario::Normal;
    }
    fields.channel.watchdogPeer = reinterpret_cast<std::uintptr_t>(::GetCurrentProcess());
    const auto started = child->start(fields, state_->serviceResult.get(), state_->gate(ChannelGate::ServiceStop));
    state_->serviceResult.reset();
    if (!started) {
        state_->invalid.store(true);
        return {};
    }
    ++evidence().channels.serviceStarts;
    state_->servicePeer = windows::KnownPeer::pin(child->process(), ProcessRole::Service);
    state_->serviceChild = std::move(child);
    return {{}, state_->servicePeer};
}

app::ServicePresence IsolatedChannels::servicePresence() noexcept
{
    if (state_->scenario == ChannelScenario::Absent) {
        return {1, app::Presence::Absent};
    }
    return {1, state_->servicePeer ? app::Presence::Present : app::Presence::Unknown, state_->servicePeer};
}

app::ReceptionState IsolatedChannels::receptionState() noexcept
{
    const auto version = state_->stateVersion.load(std::memory_order_acquire);
    return {version, version == 2 ? app::Reception::Receiving : app::Reception::Stopped};
}

void IsolatedChannels::configureLog(log::ProcessLog& log) noexcept
{
    if (state_->scenario != ChannelScenario::Detailed) {
        return;
    }
    log::Event probe{log::EventKind::QtInfo, log::Result::Ok};
    probe.count = 1;
    const auto sink = log.sink();
    evidence().channels.detailProbes += sink.trySubmit(probe) == log::SubmitResult::Suppressed;
    log.setDetailed(true);
    evidence().channels.detailProbes += sink.trySubmit(probe) == log::SubmitResult::Accepted;
}

std::optional<ipc::WindowsIpc> IsolatedChannels::makeEndpoint(ProcessRole role, ipc::Channel channel, ipc::EndpointSide side)
{
    auto endpoint = ipc::test::makeWindowsIntegrationEndpoint(state_->prefix, role, channel, side);
    if (!endpoint) {
        return {};
    }
    if (channel == ipc::Channel::Settings && role == ProcessRole::Widget
        && (state_->scenario == ChannelScenario::TraceFirst || state_->scenario == ChannelScenario::TraceSecond)) {
        endpoint->ids = std::make_shared<TraceIds>(std::move(endpoint->ids), state_->scenario);
    }
    endpoint->transport = std::make_unique<ObservedTransport>(
        std::move(endpoint->transport), state_->wire, channel, side, state_->scenario,
        state_->gate(ChannelGate::Pulse), state_->gate(ChannelGate::PulseDone));
    return endpoint;
}

void IsolatedChannels::runtimeAvailable(app::RoleRuntime& runtime) noexcept
{
    state_->runtime.store(&runtime, std::memory_order_release);
}

void IsolatedChannels::endpointChanged(ipc::Channel channel, app::EndpointPhase phase) noexcept
{
    const auto index = channelIndex(channel);
    auto& counts = evidence().channels.endpoints;
    if (index >= counts.size()) {
        state_->invalid.store(true);
        return;
    }
    ++counts[index][static_cast<std::size_t>(phase)];
    if (channel == ipc::Channel::ServiceHealth && phase == app::EndpointPhase::Ready) {
        state_->notify(state_->role == ProcessRole::Watchdog ? ChannelGate::WatchdogReady : ChannelGate::ServiceReady);
    }
    if (channel == ipc::Channel::Management && phase == app::EndpointPhase::Opened
        && state_->role == ProcessRole::Watchdog && state_->scenario == ChannelScenario::Absent) {
        state_->notify(ChannelGate::WatchdogReady);
    }
}

void IsolatedChannels::requestCompleted(ipc::Channel channel, ipc::RequestOutcome outcome) noexcept
{
    const auto index = channelIndex(channel);
    auto& counts = evidence().channels.requests;
    if (index >= counts.size()) {
        state_->invalid.store(true);
        return;
    }
    ++counts[index][static_cast<std::size_t>(outcome)];
}

void IsolatedChannels::queryCompleted(app::QueryView query) noexcept
{
    auto& channels = evidence().channels;
    if (channels.completedQueries >= channels.rounds.size() || !query.finished) {
        state_->invalid.store(true);
        return;
    }
    channels.rounds[channels.completedQueries++] = {
        query.round, static_cast<unsigned>(query.step), query.servicePresent ? *query.servicePresent : -1,
        query.receiving ? *query.receiving : -1};
    state_->notify(ChannelGate::QueryDone);
}

void IsolatedChannels::poll() noexcept
{
    if (state_->role == ProcessRole::Widget) {
        if (state_->consume(ChannelGate::Pulse)) {
            ++evidence().channels.pulses;
            evidence().channels.pulseOnMain = ::GetCurrentThreadId() == evidence().mainThread;
            state_->notify(ChannelGate::PulseDone);
        }
        auto* runtime = state_->runtime.load(std::memory_order_acquire);
        if (runtime && signaled(state_->gate(ChannelGate::Query))) {
            const auto result = runtime->query();
            if (result == app::RuntimeAdmission::Queued) {
                ++evidence().channels.submittedQueries;
                state_->consume(ChannelGate::Query);
            } else if (result == app::RuntimeAdmission::Invalid) {
                state_->invalid.store(true);
            }
        }
    } else if (state_->role == ProcessRole::Service && state_->consume(ChannelGate::StateChange)) {
        state_->stateVersion.fetch_add(1, std::memory_order_release);
        ++evidence().channels.stateChanges;
        state_->notify(ChannelGate::StateChanged);
    } else if (state_->role == ProcessRole::Watchdog && !state_->serviceExitSignaled
               && state_->runtime.load(std::memory_order_acquire) && state_->serviceChild
               && signaled(state_->serviceChild->process())) {
        state_->serviceExitSignaled = true;
        state_->notify(ChannelGate::ServiceExited);
    }
}

void IsolatedChannels::closeEvidence() noexcept
{
    auto& observed = evidence().channels;
    const bool probe = stopOpenProbe(state_->scenario);
    if (probe) {
        try {
            const auto attached = stopProbeHasHealth(state_->scenario) ? attachEvidence() : app::AttachEvidence{};
            StopOpenProbe test(state_->prefix, state_->scenario, attached, observed.stopOpen);
            test.run();
        } catch (...) {
            state_->invalid.store(true);
        }
        if (state_->serviceChild) {
            state_->notify(ChannelGate::ServiceStop);
        }
    }
    if (state_->serviceChild) {
        std::array<StreamEvidence, 2> streams{};
        observed.serviceStreamsExact = state_->serviceChild->finish(ProcessRole::Service, Clock::now() + std::chrono::seconds{2}, streams)
            && streams[0].exact && streams[1].exact && !streams[0].containsSynthetic && !streams[1].containsSynthetic;
        ::GetExitCodeProcess(state_->serviceChild->process(), &observed.serviceExitCode);
        state_->serviceChild->releaseProcess();
        state_->servicePeer.reset();
    }
    state_->resources.collectWorkers();
    const auto resources = state_->resources.snapshot();
    unsigned expectedWorkers = 0;
    for (const auto& endpoint : observed.endpoints) {
        expectedWorkers += endpoint[0];
    }
    observed.resourcesReturned = (probe || (expectedWorkers != 0 && resources.workerStarts == expectedWorkers))
        && resources.workerExits == resources.workerStarts && resources.observationFailures == 0
        && std::all_of(resources.handles.begin(), resources.handles.end(), [](const ipc::test::ResourceCounts& handles) {
            return handles.acquired == handles.closed && !handles.outstanding && !handles.closeFailures && !handles.duplicateCloses;
        });
    observed.localWitness = state_->wire.compare(state_->role, state_->scenario);
    observed.invalid = state_->invalid.load();
}

} // namespace

std::unique_ptr<ChannelFixture> makeChannelFixture(ProcessRole role)
{
    return std::make_unique<IsolatedChannels>(role);
}

} // namespace motedeck::process::test

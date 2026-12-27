#include "ipc/codec/codec.h"
#include "pipe_fixtures.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <sstream>
#include <thread>
#include <type_traits>
#include <utility>

namespace motedeck::ipc::test {
namespace {

using namespace std::chrono_literals;

template<class T, class = void> struct ExposesRegistrationResult : std::false_type {};
template<class T> struct ExposesRegistrationResult<T, std::void_t<decltype(&T::completeRegistration)>> : std::true_type {};
template<class T, class = void> struct ExposesRemoteCleanup : std::false_type {};
template<class T> struct ExposesRemoteCleanup<T, std::void_t<decltype(&T::confirmRemoteCleanup)>> : std::true_type {};
template<class T, class = void> struct ExposesRecovery : std::false_type {};
template<class T> struct ExposesRecovery<T, std::void_t<decltype(&T::authorizeRecovery)>> : std::true_type {};
static_assert(!ExposesRegistrationResult<ReceiverBindings>::value);
static_assert(!ExposesRemoteCleanup<ReceiverBindings>::value);
static_assert(!ExposesRecovery<ReceiverBindings>::value);
static_assert(!std::is_constructible_v<QueryConnection, Channel, ConnectionGeneration>);
static_assert(!std::is_copy_constructible_v<QueryConnection>);
static_assert(!std::is_copy_assignable_v<QueryConnection>);
static_assert(!std::is_move_constructible_v<QueryConnection>);
static_assert(std::is_same_v<decltype(std::declval<const ChannelSession&>().queryConnection()),
                            std::shared_ptr<const QueryConnection>>);
static_assert(noexcept(std::declval<const QueryConnection&>().active()));

ProcessInstance fakeInstance(ProcessRole role) noexcept
{
    switch (role) {
    case ProcessRole::Widget: return {101, 1001};
    case ProcessRole::Service: return {102, 1002};
    case ProcessRole::Receiver: return {103, 1003};
    case ProcessRole::Watchdog: return {104, 1004};
    }
    return {};
}

class FakeClock final : public IpcClock {
public:
    std::chrono::steady_clock::time_point monotonic() const noexcept override
    {
        return std::chrono::steady_clock::now();
    }

    std::optional<InputClockSample> sample() const noexcept override
    {
        ++samples;
        const auto sampleTime = step.load() ? now.fetch_add(10) : now.load();
        return InputClockSample{sampleTime, 1000};
    }

    mutable std::atomic<unsigned> samples{};
    std::atomic<bool> step{};
    mutable std::atomic<CaptureTicks> now{10020};
};

class FakeIds final : public IpcIdSource {
public:
    explicit FakeIds(std::optional<std::uint64_t> first = {}, std::shared_ptr<std::atomic<bool>> unavailable = {}) noexcept
        : unavailable_(std::move(unavailable)), first_(first) {}

    std::optional<std::uint64_t> next() noexcept override
    {
        if (first_) { return std::exchange(first_, std::nullopt); }
        return ++next_;
    }

    std::optional<TraceId> nextTrace() noexcept override
    {
        if (unavailable_ && unavailable_->load()) { return std::nullopt; }
        const auto fresh = ++traceCounter_;
        TraceId value{};
        value[0] = 0x5a;
        for (std::size_t i = 0; i < sizeof(fresh); ++i) {
            value[i + 1] = static_cast<std::uint8_t>(fresh >> (8 * i));
        }
        return value;
    }

private:
    std::shared_ptr<std::atomic<bool>> unavailable_;
    std::optional<std::uint64_t> first_;
    static inline std::atomic<std::uint64_t> next_{0x0020000000000040};
    static inline std::atomic<std::uint64_t> traceCounter_{};
};

class FakeSignal final : public TransportSignal {
public:
    void wake() noexcept override
    {
        {
            const std::lock_guard lock(mutex_);
            ready_ = true;
        }
        changed_.notify_one();
    }

    void wait(std::chrono::milliseconds delay) noexcept
    {
        std::unique_lock lock(mutex_);
        waiting_ = true;
        changed_.notify_all();
        if (delay == std::chrono::milliseconds::max()) {
            changed_.wait(lock, [this] { return ready_ && !held_; });
        } else {
            changed_.wait_for(lock, delay, [this] { return ready_ && !held_; });
        }
        waiting_ = false;
        if (!held_) { ready_ = false; }
    }

    bool holdIdle()
    {
        std::unique_lock lock(mutex_);
        if (!changed_.wait_for(lock, 1s, [this] { return waiting_; })) { return false; }
        held_ = true;
        return true;
    }

    void releaseIdle() noexcept
    {
        const std::lock_guard lock(mutex_);
        held_ = false;
        changed_.notify_all();
    }

private:
    std::mutex mutex_;
    std::condition_variable changed_;
    bool ready_{}, waiting_{}, held_{};
};

class FakeProof final : public PeerProof {
public:
    explicit FakeProof(ProcessInstance value) : value_(value) {}
    ProcessInstance instance() const noexcept override { return value_; }
    bool alive() const noexcept override { return true; }
private:
    ProcessInstance value_;
};

struct Wire {
    struct Recorded { EndpointSide sender; codec::Frame frame; };

    bool waitForOpen(std::size_t side)
    {
        std::unique_lock lock(mutex);
        return changed.wait_for(lock, 2s, [&] { return opened[side]; });
    }

    bool waitForReads(std::size_t side, unsigned count)
    {
        std::unique_lock lock(mutex);
        return changed.wait_for(lock, 2s, [&] { return readStarts[side] >= count; });
    }

    bool waitForDrain(std::size_t side)
    {
        std::unique_lock lock(mutex);
        return changed.wait_for(lock, 2s, [&] { return closed[side]; });
    }

    void setReadHold(std::size_t side, bool hold)
    {
        const std::lock_guard lock(mutex);
        holdReads[side] = hold;
        if (!hold) { signal[side]->wake(); }
    }

    std::mutex mutex;
    std::condition_variable changed;
    std::array<std::deque<codec::Frame>, 2> incoming;
    std::array<std::shared_ptr<FakeSignal>, 2> signal{
        std::make_shared<FakeSignal>(), std::make_shared<FakeSignal>()};
    std::array<bool, 2> opened{}, closed{}, holdReads{};
    std::array<unsigned, 2> readStarts{};
    std::array<bool, 2> deferWrites{};
    ProcessInstance receiverInstance;
    bool rewriteAnswerTrace{};
    std::vector<Recorded> frames;
};

class FakeTransport final : public LocalTransport {
public:
    FakeTransport(std::shared_ptr<Wire> wire, PairDefinition pair, EndpointSide side)
        : wire_(std::move(wire)), pair_(pair), index_(side == EndpointSide::Creator ? 0 : 1),
          opposite_(1 - index_)
    {}

    std::shared_ptr<TransportSignal> signal() const noexcept override { return wire_->signal[index_]; }

    ProcessInstance localInstance() const noexcept override
    {
        return instanceFor(index_ ? pair_.connector : pair_.creator);
    }

    IoCompletion open(OperationTicket ticket) noexcept override
    {
        const std::lock_guard lock(wire_->mutex);
        openTicket_ = ticket;
        if (index_ && !wire_->opened[0]) { return {ticket, IoKind::Open, IoStatus::Retry}; }
        wire_->opened[index_] = true;
        wire_->changed.notify_all();
        wire_->signal[opposite_]->wake();
        return openResultLocked();
    }

    std::shared_ptr<const PeerProof> identify(std::optional<ProcessInstance> expected) override
    {
        const auto instance = instanceFor(index_ ? pair_.creator : pair_.connector);
        return !expected || *expected == instance ? std::make_shared<FakeProof>(instance) : nullptr;
    }

    bool revalidate(const PeerProof& proof) noexcept override
    {
        const std::lock_guard lock(wire_->mutex);
        return !wire_->closed[opposite_] && proof.instance() == instanceFor(index_ ? pair_.creator : pair_.connector);
    }

    std::shared_ptr<const PeerProof> verifyProcess(ProcessRole role, ProcessInstance expected) override
    {
        return instanceFor(role) == expected ? std::make_shared<FakeProof>(expected) : nullptr;
    }

    IoCompletion read(OperationTicket ticket, std::uint8_t* destination, std::size_t capacity) noexcept override
    {
        const std::lock_guard lock(wire_->mutex);
        readTicket_ = ticket;
        destination_ = destination;
        capacity_ = capacity;
        ++wire_->readStarts[index_];
        wire_->changed.notify_all();
        return readResultLocked();
    }

    IoCompletion write(OperationTicket ticket, const std::uint8_t* input, std::size_t size) noexcept override
    {
        const std::lock_guard lock(wire_->mutex);
        if (wire_->closed[opposite_]) { return {ticket, IoKind::Write, IoStatus::Disconnected}; }
        codec::Frame frame;
        if (size > frame.bytes.size()) { return {ticket, IoKind::Write, IoStatus::Oversize}; }
        std::copy_n(input, size, frame.bytes.begin());
        frame.size = size;
        wire_->frames.push_back({index_ ? EndpointSide::Connector : EndpointSide::Creator, frame});
        if (!index_ && wire_->rewriteAnswerTrace && size >= 56) {
            frame.bytes[40] ^= 0xff;
            wire_->rewriteAnswerTrace = false;
        }
        wire_->incoming[opposite_].push_back(frame);
        wire_->signal[opposite_]->wake();
        writeCompletion_ = {ticket, IoKind::Write, IoStatus::Complete, size};
        if (wire_->deferWrites[index_]) { return {ticket, IoKind::Write, IoStatus::Pending}; }
        return writeCompletion_;
    }

    IoCompletion poll(IoKind kind) noexcept override
    {
        const std::lock_guard lock(wire_->mutex);
        if (kind == IoKind::Open) { return openResultLocked(); }
        if (kind == IoKind::Read) { return readResultLocked(); }
        if (kind == IoKind::Write) {
            if (wire_->deferWrites[index_]) { return {writeCompletion_.ticket, kind, IoStatus::Pending}; }
            return writeCompletion_;
        }
        return {{}, kind, IoStatus::Failed};
    }

    void wait(std::chrono::milliseconds delay) noexcept override { wire_->signal[index_]->wait(delay); }

    std::uint32_t cancelAndDrain() noexcept override
    {
        const std::lock_guard lock(wire_->mutex);
        wire_->closed[index_] = true;
        wire_->changed.notify_all();
        wire_->signal[opposite_]->wake();
        return 0;
    }
private:
    ProcessInstance instanceFor(ProcessRole role) const noexcept
    {
        return role == ProcessRole::Receiver ? wire_->receiverInstance : fakeInstance(role);
    }

    IoCompletion openResultLocked() noexcept
    {
        return {openTicket_, IoKind::Open, wire_->opened[opposite_] ? IoStatus::Complete : IoStatus::Pending};
    }

    IoCompletion readResultLocked() noexcept
    {
        auto& incoming = wire_->incoming[index_];
        if (wire_->holdReads[index_]) { return {readTicket_, IoKind::Read, IoStatus::Pending}; }
        if (incoming.empty()) {
            return {readTicket_, IoKind::Read, wire_->closed[opposite_] ? IoStatus::Disconnected : IoStatus::Pending};
        }
        const auto source = incoming.front();
        incoming.pop_front();
        if (source.size > capacity_) { return {readTicket_, IoKind::Read, IoStatus::Oversize}; }
        std::copy_n(source.bytes.begin(), source.size, destination_);
        return {readTicket_, IoKind::Read, IoStatus::Complete, source.size};
    }

    std::shared_ptr<Wire> wire_;
    PairDefinition pair_;
    std::size_t index_, opposite_;
    OperationTicket openTicket_{}, readTicket_{};
    IoCompletion writeCompletion_;
    std::uint8_t* destination_{};
    std::size_t capacity_{};
};

class FakeNetwork {
public:
    TransportPair create(Channel channel)
    {
        for (const auto& pair : pairs) {
            if (pair.channel != channel) { continue; }
            auto wire = std::make_shared<Wire>();
            wire->receiverInstance = receiverInstance;
            wires.push_back({channel, wire});
            return {std::make_unique<FakeTransport>(wire, pair, EndpointSide::Creator),
                    std::make_unique<FakeTransport>(wire, pair, EndpointSide::Connector),
                    clock, std::make_shared<FakeIds>(), std::make_shared<FakeIds>(firstConnectorRequest, traceUnavailable)};
        }
        return {};
    }

    std::vector<std::pair<Channel, std::shared_ptr<Wire>>> wires;
    std::shared_ptr<FakeClock> clock{std::make_shared<FakeClock>()};
    std::optional<std::uint64_t> firstConnectorRequest;
    std::shared_ptr<std::atomic<bool>> traceUnavailable{std::make_shared<std::atomic<bool>>(false)};
    ProcessInstance receiverInstance{fakeInstance(ProcessRole::Receiver)};
};

class TestWake final : public DispatchWake {
public:
    void scheduleDispatch() noexcept override { pending_.store(true); }
    bool quiescent() const noexcept override { return !pending_.load(); }
    bool take() noexcept { return pending_.exchange(false); }
private:
    std::atomic<bool> pending_{};
};

struct FinishedItem {
    RequestHandle handle;
    RequestOutcome outcome;
    std::optional<Message> reply;
};

struct Probe : ChannelEvents {
    void onReady(ConnectionGeneration connection, std::shared_ptr<const InputLease> value) noexcept override
    {
        ++ready;
        readyGeneration = connection;
        lease = std::move(value);
    }
    void onMessage(ReceivedMessage value) noexcept override
    {
        value.capacity.release();
        messages.push_back(std::move(value));
    }
    void onRequestFinished(RequestHandle handle, RequestOutcome outcome, std::optional<Message> reply) noexcept override
    {
        if (beforeFinished) { beforeFinished(); }
        finished.push_back({handle, outcome, std::move(reply)});
    }
    void onInputInvalidated(ConnectionGeneration, std::shared_ptr<const InputLease>, InputInvalidation) noexcept override
    {
        ++invalidated;
    }
    void onClosed(ConnectionGeneration connection) noexcept override
    {
        ++closed;
        if (closed != 1) {
            ADD_FAILURE();
            return;
        }
        closedGeneration = connection;
        completionsAtClose = finished.size();
        diagnosticsAtClose = diagnostics.size();
    }
    void onDiagnostic(ConnectionGeneration, Diagnostic diagnostic) noexcept override
    {
        if (closed != 0) {
            ++diagnosticsAfterClose;
            ADD_FAILURE();
        }
        diagnostics.push_back(std::move(diagnostic));
    }

    unsigned ready{}, invalidated{}, closed{};
    ConnectionGeneration readyGeneration{}, closedGeneration{};
    std::size_t completionsAtClose{};
    std::size_t diagnosticsAtClose{}, diagnosticsAfterClose{};
    std::shared_ptr<const InputLease> lease;
    std::function<void()> beforeFinished;
    std::vector<ReceivedMessage> messages;
    std::vector<FinishedItem> finished;
    std::vector<Diagnostic> diagnostics;
};

class CloseBarrier final {
public:
    bool arm()
    {
        const std::lock_guard lock(mutex_);
        if (arrived_) { return false; }
        armed_ = true;
        return true;
    }

    void arrive() noexcept
    {
        std::unique_lock lock(mutex_);
        ++arrived_;
        changed_.notify_all();
        if (armed_ && !changed_.wait_for(lock, 1s, [this] { return arrived_ == 2; })) {
            timedOut_ = true;
        }
    }

    bool completed() const
    {
        const std::lock_guard lock(mutex_);
        return armed_ && arrived_ == 2 && !timedOut_;
    }
private:
    mutable std::mutex mutex_;
    std::condition_variable changed_;
    unsigned arrived_{};
    bool armed_{}, timedOut_{};
};

class ObservedTransport final : public LocalTransport {
public:
    ObservedTransport(std::unique_ptr<LocalTransport> transport, std::shared_ptr<CloseBarrier> barrier,
                      std::shared_ptr<std::atomic<unsigned>> writes)
        : transport_(std::move(transport)), barrier_(std::move(barrier)), writes_(std::move(writes)) {}

    ProcessInstance localInstance() const noexcept override { return transport_->localInstance(); }
    std::shared_ptr<TransportSignal> signal() const noexcept override { return transport_->signal(); }
    IoCompletion open(OperationTicket ticket) noexcept override { return transport_->open(ticket); }
    std::shared_ptr<const PeerProof> identify(std::optional<ProcessInstance> expected) override
    { return transport_->identify(expected); }
    bool revalidate(const PeerProof& proof) noexcept override { return transport_->revalidate(proof); }
    std::shared_ptr<const PeerProof> verifyProcess(ProcessRole role, ProcessInstance expected) override
    { return transport_->verifyProcess(role, expected); }
    IoCompletion read(OperationTicket ticket, std::uint8_t* data, std::size_t size) noexcept override
    { return transport_->read(ticket, data, size); }
    IoCompletion write(OperationTicket ticket, const std::uint8_t* data, std::size_t size) noexcept override
    {
        writeSize_ = size;
        return observe(transport_->write(ticket, data, size));
    }
    IoCompletion poll(IoKind kind) noexcept override { return observe(transport_->poll(kind)); }
    void wait(std::chrono::milliseconds timeout) noexcept override { transport_->wait(timeout); }
    std::uint32_t cancelAndDrain() noexcept override
    {
        barrier_->arrive();
        return transport_->cancelAndDrain();
    }
private:
    IoCompletion observe(IoCompletion completion) noexcept
    {
        if (completion.kind == IoKind::Write && completion.status == IoStatus::Complete
            && completion.bytes == writeSize_ && completion.ticket.operation != lastWrite_) {
            lastWrite_ = completion.ticket.operation;
            ++*writes_;
        }
        return completion;
    }
    std::unique_ptr<LocalTransport> transport_;
    std::shared_ptr<CloseBarrier> barrier_;
    std::shared_ptr<std::atomic<unsigned>> writes_;
    std::size_t writeSize_{};
    std::uint64_t lastWrite_{};
};

struct TestEndpoint {
    TestEndpoint(EndpointSpec spec, std::unique_ptr<LocalTransport> transport,
                 const TransportPair& pair, std::shared_ptr<CloseBarrier> barrier, bool connector = false)
        : session(std::move(spec), std::make_unique<ObservedTransport>(std::move(transport), std::move(barrier), writes),
                  pair.clock, connector && pair.connectorIds ? pair.connectorIds : pair.ids, wake, probe)
    {}

    void pump() { if (!dispatchPaused && wake->take()) { session.dispatchPending(); } }

    Probe probe;
    std::shared_ptr<std::atomic<unsigned>> writes{std::make_shared<std::atomic<unsigned>>(0)};
    std::shared_ptr<TestWake> wake{std::make_shared<TestWake>()};
    ChannelSession session;
    bool dispatchPaused{};
};

class Scenario {
public:
    explicit Scenario(const PairFactory& factory) : factory_(factory) {}

    ~Scenario() { if (!drained_) { EXPECT_TRUE(closeAll()); } }

    bool closeAll()
    {
        for (const auto& endpoint : endpoints_) {
            endpoint->dispatchPaused = false;
            endpoint->session.close();
        }
        drained_ = until([this] {
            for (const auto& endpoint : endpoints_) {
                if (endpoint->session.waitClosed(0ms) != ClosedResult::Complete) { return false; }
            }
            return true;
        }, 5500ms);
        return drained_;
    }

    template<typename Predicate>
    bool until(Predicate condition, std::chrono::milliseconds budget = 2500ms)
    {
        const auto deadline = std::chrono::steady_clock::now() + budget;
        do {
            for (const auto& endpoint : endpoints_) { endpoint->pump(); }
            if (condition()) { return true; }
            std::this_thread::sleep_for(1ms);
        } while (std::chrono::steady_clock::now() < deadline);
        return false;
    }

    bool closePair(TestEndpoint& creator, TestEndpoint& connector, unsigned creatorWrites,
                   unsigned connectorWrites, unsigned groups, unsigned extraDiagnostics = 0)
    {
        const auto found = std::find_if(opened.begin(), opened.end(), [&](const Opened& pair) {
            return pair.creator == &creator && pair.connector == &connector;
        });
        if (found == opened.end()) { return false; }
        if (!until([&] { return creator.writes->load() == creatorWrites + 2 && connector.writes->load() == connectorWrites + 2
            && creator.probe.diagnostics.size() == 1u + groups * 2u + extraDiagnostics
            && connector.probe.diagnostics.size() == 1u + groups * 2u + extraDiagnostics; })) { return false; }
        if (!found->barrier->arm()) { return false; }
        if (creator.session.close() != SubmitResult::Queued || connector.session.close() != SubmitResult::Queued) {
            return false;
        }
        return until([&] { return creator.probe.closed == 1 && connector.probe.closed == 1; })
            && found->barrier->completed();
    }

    bool prepareControl()
    {
        nextControl_ = factory_(Channel::ReceiverControl);
        if (!nextControl_.connector || !nextControl_.creator) { return false; }
        receiver = nextControl_.connector->localInstance();
        return receiver.valid();
    }

    std::pair<TestEndpoint*, TestEndpoint*> prepare(PairDefinition roles,
                                                    std::optional<ProcessInstance> connectorExpected = {})
    {
        auto pair = roles.channel == Channel::ReceiverControl ? std::move(nextControl_) : factory_(roles.channel);
        if (!pair.creator || !pair.connector) { return {}; }
        const auto creator = pair.creator->localInstance();
        const auto connector = pair.connector->localInstance();
        if (roles.channel == Channel::ServiceHealth) {
            ids = pair.ids;
            clock = pair.clock;
            service = connector;
        }
        if (roles.channel == Channel::ReceiverControl) { receiver = connector; }
        EndpointSpec left{roles.creator, roles.channel, EndpointSide::Creator, connector, binding(roles.creator)};
        EndpointSpec right{roles.connector, roles.channel, EndpointSide::Connector,
                           connectorExpected.value_or(creator), binding(roles.connector)};
        auto barrier = std::make_shared<CloseBarrier>();
        auto a = std::make_unique<TestEndpoint>(std::move(left), std::move(pair.creator), pair, barrier);
        auto b = std::make_unique<TestEndpoint>(std::move(right), std::move(pair.connector), pair, barrier, true);
        auto* resultA = a.get();
        auto* resultB = b.get();
        endpoints_.push_back(std::move(a));
        endpoints_.push_back(std::move(b));
        opened.push_back({roles.channel, resultA, resultB, std::move(barrier)});
        return {resultA, resultB};
    }

    std::pair<TestEndpoint*, TestEndpoint*> start(PairDefinition roles, bool startConnector = true)
    {
        const auto [a, b] = prepare(roles);
        if (!a || !b) { return {}; }
        EXPECT_EQ(a->session.open(), SubmitResult::Queued);
        if (startConnector) { EXPECT_EQ(b->session.open(), SubmitResult::Queued); }
        return {a, b};
    }

    std::pair<TestEndpoint*, TestEndpoint*> open(PairDefinition roles)
    {
        const auto [a, b] = start(roles);
        if (!a || !b || !until([a, b] { return a->probe.ready == 1 && b->probe.ready == 1; })) { return {}; }
        return {a, b};
    }

    std::shared_ptr<ReceiverBindings> binding(ProcessRole role) const
    {
        switch (role) {
        case ProcessRole::Service: return serviceBindings;
        case ProcessRole::Receiver: return receiverBindings;
        case ProcessRole::Watchdog: return watchdogBindings;
        case ProcessRole::Widget: return {};
        }
        return {};
    }

    const std::shared_ptr<ReceiverBindings> serviceBindings{std::make_shared<ReceiverBindings>(ProcessRole::Service)};
    const std::shared_ptr<ReceiverBindings> receiverBindings{std::make_shared<ReceiverBindings>(ProcessRole::Receiver)};
    const std::shared_ptr<ReceiverBindings> watchdogBindings{std::make_shared<ReceiverBindings>(ProcessRole::Watchdog)};
    std::shared_ptr<IpcIdSource> ids;
    std::shared_ptr<const IpcClock> clock;
    ProcessInstance service{}, receiver{};
    struct Opened { Channel channel; TestEndpoint* creator; TestEndpoint* connector; std::shared_ptr<CloseBarrier> barrier; };
    std::vector<Opened> opened;

private:
    PairFactory factory_;
    TransportPair nextControl_;
    std::vector<std::unique_ptr<TestEndpoint>> endpoints_;
    bool drained_{};
};

void verifyOrdinary(Scenario& scenario, TestEndpoint* server, TestEndpoint* client, Message query, Message answer)
{
    const bool hasServer = server != nullptr;
    ASSERT_TRUE(hasServer);
    const bool hasClient = client != nullptr;
    ASSERT_TRUE(hasClient);
    const auto messages = server->probe.messages.size();
    const auto completions = client->probe.finished.size();
    const auto submitted = client->session.request(query);
    ASSERT_EQ(submitted.result, SubmitResult::Queued);
    ASSERT_TRUE(scenario.until([&] { return server->probe.messages.size() == messages + 1; }));
    const auto& received = server->probe.messages.back();
    ASSERT_TRUE(received.request.has_value());
    EXPECT_EQ(messageType(received.value), messageType(query));
    ASSERT_EQ(server->session.reply(*received.request, answer), SubmitResult::Queued);
    ASSERT_TRUE(scenario.until([&] { return client->probe.finished.size() == completions + 1; }));
    const auto& completed = client->probe.finished.back();
    const bool matchesRequestHandle = completed.handle.serial == submitted.handle.serial;
    EXPECT_TRUE(matchesRequestHandle);
    EXPECT_EQ(completed.outcome, RequestOutcome::Replied);
    ASSERT_TRUE(completed.reply.has_value());
    EXPECT_EQ(messageType(*completed.reply), messageType(answer));
    if (const auto* status = std::get_if<Status>(&answer)) {
        EXPECT_TRUE(std::get<Status>(*completed.reply).receiving == status->receiving);
    } else {
        EXPECT_TRUE(std::get<ServiceState>(*completed.reply).servicePresent == std::get<ServiceState>(answer).servicePresent);
    }
}

Progress progress(ProcessInstance instance, ReceiverSessionId session, CaptureTicks now, bool receiver)
{
    Progress value{instance, WorkPhase::Running, session, now};
    auto first = receiver ? 3u : 0u;
    const auto last = receiver ? 5u : 3u;
    for (; first < last; ++first) { value.slots[first] = {first + 1, 0, 0, WorkPhase::Running}; }
    return value;
}

void checkSnapshots(Scenario& scenario, TestEndpoint& service, TestEndpoint& receiver, ReceiverSessionId session)
{
    const auto timestamp = scenario.clock->sample();
    ASSERT_TRUE(timestamp.has_value());
    UsageSnapshot value{session, 0, timestamp->now, 7, kConsumerUsagePage, 1};
    value.entries[0] = {0x0224, UsageResult::Intercepted, 7};
    ASSERT_EQ(receiver.session.publish(value), SubmitResult::Queued);
    value.policyVersion = 8;
    value.count = 2;
    value.entries[1] = value.entries[0];
    value.entries[0] = {0x0041, UsageResult::NoConflict, 8};
    ASSERT_EQ(receiver.session.publish(value), SubmitResult::Queued);
    value.count = 0;
    ASSERT_EQ(receiver.session.publish(value), SubmitResult::Queued);
    ASSERT_TRUE(scenario.until([&] { return service.probe.messages.size() == 3; }));
    for (std::size_t i = 0; i < 3; ++i) {
        const auto& item = service.probe.messages[i];
        ASSERT_TRUE(std::holds_alternative<UsageSnapshot>(item.value));
        ASSERT_TRUE(item.inputLease && item.inputLease->permitsInput());
        const auto& snapshot = std::get<UsageSnapshot>(item.value);
        const bool inSequence = snapshot.sequence == 4 + i;
        EXPECT_TRUE(inSequence);
        const bool sameCaptureTime = snapshot.capturedAt == value.capturedAt;
        EXPECT_TRUE(sameCaptureTime);
        EXPECT_EQ(snapshot.count, i == 2 ? 0u : i + 1);
        if (i == 1) {
            const bool leftUsageMatches = snapshot.entries[0].usage == 0x0041;
            EXPECT_TRUE(leftUsageMatches);
            EXPECT_EQ(snapshot.entries[0].result, UsageResult::NoConflict);
            const bool newPressPolicyMatches = snapshot.entries[0].pressPolicyVersion == 8u;
            EXPECT_TRUE(newPressPolicyMatches);
        }
        if (i < 2) {
            const bool rightUsageMatches = snapshot.entries[i].usage == 0x0224;
            EXPECT_TRUE(rightUsageMatches);
            EXPECT_EQ(snapshot.entries[i].result, UsageResult::Intercepted);
            const bool retainedPressPolicyMatches = snapshot.entries[i].pressPolicyVersion == 7u;
            EXPECT_TRUE(retainedPressPolicyMatches);
        }
    }
}

void checkStop(Scenario& scenario, TestEndpoint& service, TestEndpoint& receiver)
{
    const auto stop = service.session.requestStop();
    ASSERT_EQ(stop.result, SubmitResult::Queued);
    EXPECT_EQ(service.session.requestStop().result, SubmitResult::Busy);
    ASSERT_TRUE(scenario.until([&] { return receiver.probe.invalidated == 1 && service.probe.invalidated == 1; }));
    ASSERT_TRUE(receiver.probe.lease && !receiver.probe.lease->permitsInput());
    ASSERT_TRUE(service.probe.lease && !service.probe.lease->permitsInput());
    ASSERT_EQ(receiver.session.reportCleanup(*receiver.probe.lease, true), SubmitResult::Queued);
    ASSERT_TRUE(scenario.until([&] { return service.probe.finished.size() == 2; }));
    const bool matchesStopHandle = service.probe.finished.back().handle.serial == stop.handle.serial;
    EXPECT_TRUE(matchesStopHandle);
    ASSERT_EQ(service.probe.finished.back().outcome, RequestOutcome::Replied);
    const auto& completion = service.probe.finished.back().reply;
    ASSERT_TRUE(completion && std::holds_alternative<Stopped>(*completion));
    EXPECT_TRUE(std::get<Stopped>(*completion).clean);
    EXPECT_EQ(service.session.requestStop().result, SubmitResult::AlreadyConfirmed);
}

bool sameCorrelation(const ValidatedRequest& left, const ValidatedRequest& right) noexcept
{
    return left.channel == right.channel && left.initiator == right.initiator
        && left.requestId == right.requestId && left.traceId == right.traceId;
}

void verifyEndpointDiagnostics(const Probe& probe, Channel channel, ProcessRole initiator, std::size_t groups,
                               std::uint64_t sent, std::uint64_t received, std::vector<ValidatedRequest>& requests)
{
    ASSERT_FALSE(probe.diagnostics.empty());
    const auto& connect = probe.diagnostics.front();
    EXPECT_EQ(connect.event, DiagnosticEvent::Connect);
    EXPECT_EQ(connect.result, DiagnosticResult::Succeeded);
    EXPECT_EQ(connect.reason, DiagnosticReason::None);
    const bool connectHasNoError = connect.systemError == 0;
    EXPECT_TRUE(connectHasNoError);
    EXPECT_FALSE(connect.correlation.has_value());
    EXPECT_EQ(probe.diagnostics.back().event, DiagnosticEvent::Disconnect);
    EXPECT_EQ(probe.diagnostics.back().result, DiagnosticResult::Succeeded);
    EXPECT_EQ(probe.diagnostics.back().reason, DiagnosticReason::None);
    EXPECT_EQ(probe.closed, 1u);
    EXPECT_EQ(probe.diagnosticsAtClose, probe.diagnostics.size());
    EXPECT_EQ(probe.diagnosticsAfterClose, 0u);
    EXPECT_EQ(probe.diagnostics.back().writtenFrames, sent);
    EXPECT_EQ(probe.diagnostics.back().acceptedFrames, received);
    std::ostringstream projection;
    std::vector<ValidatedRequest> replied;
    unsigned connects{}, disconnects{};
    for (const auto& diagnostic : probe.diagnostics) {
        projection << static_cast<unsigned>(diagnostic.event) << '|'
                   << static_cast<unsigned>(diagnostic.result) << '|'
                   << static_cast<unsigned>(diagnostic.reason) << '|'
                   << diagnostic.systemError << '|' << diagnostic.writtenFrames << '|'
                   << diagnostic.acceptedFrames << '|';
        if (!diagnostic.correlation) {
            EXPECT_TRUE(diagnostic.event == DiagnosticEvent::Connect || diagnostic.event == DiagnosticEvent::Disconnect);
            if (diagnostic.event == DiagnosticEvent::Connect) { ++connects; }
            if (diagnostic.event == DiagnosticEvent::Disconnect) { ++disconnects; }
            continue;
        }
        const auto& reference = *diagnostic.correlation;
        projection << static_cast<unsigned>(reference.channel) << '|' << static_cast<unsigned>(reference.initiator)
                   << '|' << reference.requestId << '|';
        for (const auto byte : reference.traceId) { projection << static_cast<unsigned>(byte) << '|'; }
        EXPECT_EQ(diagnostic.result, DiagnosticResult::Succeeded);
        EXPECT_EQ(diagnostic.reason, DiagnosticReason::None);
        const bool diagnosticHasNoError = diagnostic.systemError == 0;
        EXPECT_TRUE(diagnosticHasNoError);
        EXPECT_EQ(reference.channel, channel);
        EXPECT_EQ(reference.initiator, initiator);
        const bool hasWireCorrelation = reference.requestId != 0 && reference.traceId != TraceId{};
        EXPECT_TRUE(hasWireCorrelation);
        if (diagnostic.event == DiagnosticEvent::Request) {
            EXPECT_TRUE(std::none_of(requests.begin(), requests.end(),
                [&](const auto& entry) { return sameCorrelation(reference, entry); }));
            requests.push_back(reference);
        } else {
            ASSERT_EQ(diagnostic.event, DiagnosticEvent::Reply);
            EXPECT_TRUE(std::any_of(requests.begin(), requests.end(),
                [&](const auto& entry) { return sameCorrelation(reference, entry); }));
            EXPECT_TRUE(std::none_of(replied.begin(), replied.end(),
                [&](const auto& entry) { return sameCorrelation(reference, entry); }));
            replied.push_back(reference);
        }
    }
    EXPECT_EQ(connects, 1u);
    EXPECT_EQ(disconnects, 1u);
    EXPECT_EQ(requests.size(), groups);
    EXPECT_EQ(replied.size(), groups);
    const auto exported = projection.str();
    const bool firstMarkerAbsent = exported.find(std::string(64, 'a')) == std::string::npos;
    const bool secondMarkerAbsent = exported.find(std::string(64, 'b')) == std::string::npos;
    EXPECT_TRUE(firstMarkerAbsent);
    EXPECT_TRUE(secondMarkerAbsent);
}

void verifyScenarioDiagnostics(const Scenario& scenario, int rounds)
{
    const auto iterations = static_cast<std::uint64_t>(rounds);
    std::vector<TraceId> traces;
    for (const auto& pair : scenario.opened) {
        std::uint64_t groups{}, creatorWrites{}, connectorWrites{};
        auto initiator = ProcessRole::Widget;
        switch (pair.channel) {
        case Channel::Settings:
        case Channel::Management: groups = creatorWrites = connectorWrites = iterations; break;
        case Channel::ServiceHealth:
            initiator = ProcessRole::Service;
            groups = creatorWrites = 2 * iterations;
            connectorWrites = 4 * iterations;
            break;
        case Channel::ReceiverControl:
            initiator = ProcessRole::Service;
            groups = creatorWrites = 2;
            connectorWrites = 5;
            break;
        case Channel::ReceiverHealth:
            connectorWrites = 1;
            break;
        }
        std::vector<ValidatedRequest> a, b;
        verifyEndpointDiagnostics(pair.creator->probe, pair.channel, initiator, groups, creatorWrites, connectorWrites, a);
        verifyEndpointDiagnostics(pair.connector->probe, pair.channel, initiator, groups, connectorWrites, creatorWrites, b);
        ASSERT_EQ(a.size(), b.size());
        for (std::size_t i = 0; i < a.size(); ++i) {
            EXPECT_TRUE(sameCorrelation(a[i], b[i]));
            const bool traceIsUnique = std::find(traces.begin(), traces.end(), a[i].traceId) == traces.end();
            EXPECT_TRUE(traceIsUnique);
            traces.push_back(a[i].traceId);
        }
    }
}

void verifyWire(FakeNetwork& network)
{
    for (const auto& entry : network.wires) {
        const auto channel = entry.first;
        const std::lock_guard lock(entry.second->mutex);
        const auto& frames = entry.second->frames;
        if (frames.empty()) { continue; }
        ASSERT_GE(frames.size(), 4u);
        const MessageType order[]{MessageType::Offer, MessageType::Accept, MessageType::Ready, MessageType::Confirm};
        std::uint64_t readyId{};
        std::uint64_t handId{};
        std::array<std::uint64_t, 2> sequences{1, 1};
        for (std::size_t i = 0; i < frames.size(); ++i) {
            const auto& frame = frames[i];
            const auto direction = frame.sender == EndpointSide::Creator ? 0u : 1u;
            const auto decoded = codec::decode(frame.frame.view(), channel, frame.sender);
            ASSERT_TRUE(decoded.message.has_value());
            const bool inSequence = decoded.header.sequence == sequences[direction]++;
            EXPECT_TRUE(inSequence);
            if (i < 4) {
                if (i == 0) { handId = decoded.header.requestId; }
                EXPECT_EQ(decoded.header.type, order[i]);
                const bool handshakeRequestMatches = decoded.header.requestId == handId;
                EXPECT_TRUE(handshakeRequestMatches);
            }
            if (i == 2) { readyId = std::get<Ready>(*decoded.message).readyId; }
            if (i == 3) {
                const bool independentIdentity = readyId != 0 && readyId != handId;
                const bool confirmsIdentity = std::get<Confirm>(*decoded.message).readyId == readyId;
                EXPECT_TRUE(independentIdentity);
                EXPECT_TRUE(confirmsIdentity);
            }
            if (decoded.header.type == MessageType::Snapshot) {
                const std::size_t snapshotLengths[]{72, 84, 60};
                const bool followsBindReply = decoded.header.sequence >= 4u;
                ASSERT_TRUE(followsBindReply);
                const bool precedesStopReply = decoded.header.sequence <= 6u;
                ASSERT_TRUE(precedesStopReply);
                EXPECT_EQ(frame.frame.size, snapshotLengths[decoded.header.sequence - 4]);
            }
            if (decoded.header.type == MessageType::StopStream) {
                const bool followsBind = decoded.header.sequence == 4u;
                EXPECT_TRUE(followsBind);
            }
            if (decoded.header.type == MessageType::Stopped) {
                const bool followsSnapshots = decoded.header.sequence == 7u;
                EXPECT_TRUE(followsSnapshots);
            }
        }
    }
}

void runReceiverRound(Scenario& scenario, TestEndpoint& watchdog, TestEndpoint& serviceHealth, EntityKey entity,
                      std::vector<std::shared_ptr<const BindingView>>* retainedPermits = nullptr,
                      const BindingView* oldReservation = nullptr,
                      const ActiveChannelsObserver& whileActive = {})
{
    ASSERT_TRUE(scenario.prepareControl());
    const auto receiverInstance = scenario.receiver;
    ASSERT_TRUE(scenario.serviceBindings->reserve(*scenario.ids, entity, scenario.service, receiverInstance));
    const auto reservation = scenario.serviceBindings->reserved();
    ASSERT_TRUE(reservation);
    if (oldReservation) { EXPECT_EQ(scenario.serviceBindings->releaseUnregistered(*oldReservation), ReservationRelease::Invalid); }
    const auto session = reservation->session();
    const auto completedCount = serviceHealth.probe.finished.size();
    ASSERT_EQ(serviceHealth.session.registerReceiver().result, SubmitResult::Queued);
    ASSERT_TRUE(scenario.until([&] { return serviceHealth.probe.finished.size() == completedCount + 1; }));
    ASSERT_TRUE(scenario.serviceBindings->registered());
    ASSERT_TRUE(scenario.watchdogBindings->registered());
    EXPECT_EQ(scenario.serviceBindings->releaseUnregistered(*reservation), ReservationRelease::NotPermitted);

    auto [service, receiver] = scenario.open(pairs[4]);
    const bool hasService = service != nullptr;
    ASSERT_TRUE(hasService);
    ASSERT_EQ(service->session.bindStream().result, SubmitResult::Queued);
    ASSERT_TRUE(scenario.until([&] {
        return service->probe.finished.size() == 1 && receiver->probe.lease && service->probe.lease
            && receiver->probe.lease->permitsInput() && service->probe.lease->permitsInput();
    }));
    checkSnapshots(scenario, *service, *receiver, session);

    std::shared_ptr<const BindingView> previousPermit;
    for (int health = 0; health < 2; ++health) {
        auto [watchdogReceiver, receiverHealth] = scenario.open(pairs[3]);
        const bool hasWatchdogReceiver = watchdogReceiver != nullptr;
        ASSERT_TRUE(hasWatchdogReceiver);
        if (whileActive) {
            whileActive(health == 0 ? ActiveChannels::FirstHealthConnection : ActiveChannels::ReconnectedHealth);
        }
        const auto serviceProgressCount = watchdog.probe.messages.size();
        const auto now = scenario.clock->sample();
        ASSERT_TRUE(now.has_value());
        ASSERT_EQ(serviceHealth.session.publish(ServiceProgress{progress(scenario.service, session, now->now, false)}),
                  SubmitResult::Queued);
        ASSERT_EQ(receiverHealth->session.publish(ReceiverProgress{progress(receiverInstance, session, now->now, true)}),
                  SubmitResult::Queued);
        ASSERT_TRUE(scenario.until([&] {
            return watchdogReceiver->probe.messages.size() == 1 && watchdog.probe.messages.size() == serviceProgressCount + 1;
        }));
        const auto& message = watchdogReceiver->probe.messages.front();
        ASSERT_TRUE(message.progressPermit && message.progressPermit->valid());
        const bool progressMatchesSession = message.progressPermit->session() == session;
        EXPECT_TRUE(progressMatchesSession);
        if (previousPermit) { EXPECT_FALSE(previousPermit->valid()); }
        previousPermit = message.progressPermit;
        if (retainedPermits) { retainedPermits->push_back(previousPermit); }

        ASSERT_TRUE(scenario.closePair(*watchdogReceiver, *receiverHealth, 0, 1, 0));
        EXPECT_FALSE(previousPermit->valid());
        EXPECT_EQ(service->probe.invalidated, 0u);
        EXPECT_EQ(receiver->probe.invalidated, 0u);
    }
    checkStop(scenario, *service, *receiver);
    scenario.serviceBindings->confirmLocalCleanup(session);
    ASSERT_EQ(serviceHealth.session.unregisterReceiver().result, SubmitResult::Queued);
    ASSERT_TRUE(scenario.until([&] { return serviceHealth.probe.finished.size() == completedCount + 2; }));
    EXPECT_FALSE(scenario.watchdogBindings->registered());
    ASSERT_TRUE(scenario.closePair(*service, *receiver, 2, 5, 2));
    EXPECT_EQ(service->probe.invalidated, 1u);
    EXPECT_EQ(receiver->probe.invalidated, 1u);
    EXPECT_FALSE(scenario.serviceBindings->registered());
}

} // namespace

void runFiveChannels(const PairFactory& factory, bool exerciseRestart,
                     std::vector<std::shared_ptr<const BindingView>>* retainedPermits,
                     const std::function<void()>& afterDrain, const ActiveChannelsObserver& whileActive,
                     RetainedQueryConnections* retainedQueries)
{
    Scenario scenario(factory);
    const auto [settings, settingsClient] = scenario.open(pairs[0]);
    const auto [management, managementClient] = scenario.open(pairs[1]);
    const bool hasSettings = settings != nullptr;
    ASSERT_TRUE(hasSettings);
    const bool hasManagement = management != nullptr;
    ASSERT_TRUE(hasManagement);
    if (retainedQueries) {
        const std::array endpoints{settings, settingsClient, management, managementClient};
        for (std::size_t i = 0; i < endpoints.size(); ++i) {
            const auto* endpoint = endpoints[i];
            const auto expectedChannel = i < 2 ? Channel::Settings : Channel::Management;
            const auto view = endpoint->session.queryConnection();
            const auto generation = endpoint->probe.readyGeneration;
            const bool activeAtReady = view && view->active() && generation != 0
                && view->generation() == generation && view->channel() == expectedChannel;
            EXPECT_TRUE(activeAtReady);
            (*retainedQueries)[i] = {view, generation};
        }
    }
    auto [watchdog, serviceHealth] = scenario.open(pairs[2]);
    const bool hasWatchdog = watchdog != nullptr;
    ASSERT_TRUE(hasWatchdog);

    EntityKey entity;
    entity.fill('a');
    const int rounds = exerciseRestart ? 2 : 1;
    for (int round = 0; round < rounds; ++round) {
        entity[0] = round ? 'b' : 'a';
        verifyOrdinary(scenario, settings, settingsClient, GetStatus{}, Status{false});
        verifyOrdinary(scenario, management, managementClient, QueryService{}, ServiceState{true});
        runReceiverRound(scenario, *watchdog, *serviceHealth, entity, retainedPermits, nullptr, whileActive);
    }
    const auto completedRounds = static_cast<unsigned>(rounds);
    ASSERT_TRUE(scenario.closePair(*settings, *settingsClient, completedRounds, completedRounds, completedRounds));
    ASSERT_TRUE(scenario.closePair(*management, *managementClient, completedRounds, completedRounds, completedRounds));
    ASSERT_TRUE(scenario.closePair(*watchdog, *serviceHealth, 2 * completedRounds, 4 * completedRounds, 2 * completedRounds));
    verifyScenarioDiagnostics(scenario, rounds);
    ASSERT_TRUE(scenario.closeAll());
    if (retainedQueries) {
        const std::array endpoints{settings, settingsClient, management, managementClient};
        for (std::size_t i = 0; i < endpoints.size(); ++i) {
            const auto& retained = (*retainedQueries)[i];
            const bool retiredOnDrain = retained.view && retained.view == endpoints[i]->session.queryConnection()
                && retained.generation == endpoints[i]->probe.closedGeneration
                && retained.view->state() == QueryConnectionState::Retired;
            EXPECT_TRUE(retiredOnDrain);
        }
    }
    if (afterDrain) { afterDrain(); }
}

namespace {

constexpr PairDefinition queryPairs[]{pairs[0], pairs[1]};
constexpr unsigned firstApplicationRead = 3; // Each side reads two handshake frames.
constexpr std::size_t creatorSide = 0;
constexpr std::size_t connectorSide = 1;

struct QueryExchange {
    Message request;
    Message answer;
};

QueryExchange queryExchange(Channel channel)
{
    if (channel == Channel::Settings) { return {GetStatus{}, Status{false}}; }
    return {QueryService{}, ServiceState{true}};
}

bool queryAnswerMatches(const Message& actual, const Message& expected)
{
    if (const auto* status = std::get_if<Status>(&expected)) {
        const auto* received = std::get_if<Status>(&actual);
        return received && received->receiving == status->receiving;
    }
    const auto* state = std::get_if<ServiceState>(&expected);
    const auto* received = std::get_if<ServiceState>(&actual);
    return state && received && received->servicePresent == state->servicePresent;
}

void verifyQueryGeneration(const TestEndpoint& endpoint, Channel channel,
                           const std::shared_ptr<const QueryConnection>& view)
{
    const bool matches = view && view->channel() == channel && view->generation() != 0
        && view->generation() == endpoint.probe.readyGeneration && view == endpoint.session.queryConnection();
    EXPECT_TRUE(matches);
}

void verifyQueryCandidate(PairDefinition roles)
{
    FakeNetwork network;
    Scenario scenario([&network](Channel channel) { return network.create(channel); });
    const auto [creator, connector] = scenario.prepare(roles);
    const bool bothEndpoints = creator && connector;
    ASSERT_TRUE(bothEndpoints);
    const bool absentBeforeOpen = !creator->session.queryConnection() && !connector->session.queryConnection();
    EXPECT_TRUE(absentBeforeOpen);

    const auto wire = network.wires.back().second;
    wire->setReadHold(creatorSide, true);
    ASSERT_EQ(creator->session.open(), SubmitResult::Queued);
    ASSERT_TRUE(wire->waitForOpen(creatorSide));
    ASSERT_EQ(connector->session.open(), SubmitResult::Queued);
    ASSERT_TRUE(wire->waitForOpen(connectorSide));
    const auto left = creator->session.queryConnection();
    const auto right = connector->session.queryConnection();
    const bool separateGenerations = left && right && left != right && left->generation() != right->generation();
    ASSERT_TRUE(separateGenerations);
    const std::array endpoints{creator, connector};
    for (const auto* endpoint : endpoints) {
        const auto view = endpoint->session.queryConnection();
        const bool opening = view && view->channel() == roles.channel && view->generation() != 0
            && view->state() == QueryConnectionState::Opening && !view->active();
        EXPECT_TRUE(opening);
    }
    EXPECT_EQ(creator->session.open(), SubmitResult::Busy);
    EXPECT_EQ(connector->session.open(), SubmitResult::Busy);
    const bool sameAfterRepeat = left == creator->session.queryConnection() && right == connector->session.queryConnection();
    EXPECT_TRUE(sameAfterRepeat);

    wire->setReadHold(creatorSide, false);
    ASSERT_TRUE(wire->waitForReads(creatorSide, firstApplicationRead));
    ASSERT_TRUE(wire->waitForReads(connectorSide, firstApplicationRead));
    EXPECT_EQ(creator->probe.ready, 0u);
    EXPECT_EQ(connector->probe.ready, 0u);
    const bool activeBeforeDispatch = left->active() && right->active();
    EXPECT_TRUE(activeBeforeDispatch);
    ASSERT_TRUE(scenario.until([&] { return creator->probe.ready == 1 && connector->probe.ready == 1; }));
    verifyQueryGeneration(*creator, roles.channel, left);
    verifyQueryGeneration(*connector, roles.channel, right);

    const auto exchange = queryExchange(roles.channel);
    const auto submission = connector->session.request(exchange.request);
    ASSERT_EQ(submission.result, SubmitResult::Queued);
    ASSERT_TRUE(scenario.until([&] { return creator->probe.messages.size() == 1; }));
    const auto& message = creator->probe.messages.front();
    const bool sameRequestGenerations = message.request && message.request->incoming && !submission.handle.incoming
        && message.connection == left->generation() && message.request->connection == left->generation()
        && submission.handle.connection == right->generation();
    EXPECT_TRUE(sameRequestGenerations);
}

void verifyUnadmittedQueries(PairDefinition roles)
{
    FakeNetwork network;
    auto pair = network.create(roles.channel);
    TestEndpoint invalid({ProcessRole::Receiver, roles.channel, EndpointSide::Connector, {}, {}},
                         std::move(pair.connector), pair, std::make_shared<CloseBarrier>(), true);
    EXPECT_EQ(invalid.session.open(), SubmitResult::Invalid);
    const bool staysEmptyAfterRejection = !invalid.session.queryConnection();
    EXPECT_TRUE(staysEmptyAfterRejection);
    EXPECT_EQ(invalid.probe.ready, 0u);
    EXPECT_EQ(invalid.probe.closed, 0u);

    Scenario scenario([&network](Channel channel) { return network.create(channel); });
    const auto [creator, connector] = scenario.prepare(roles);
    const bool bothEndpoints = creator && connector;
    ASSERT_TRUE(bothEndpoints);
    EXPECT_EQ(creator->session.close(), SubmitResult::Queued);
    EXPECT_EQ(connector->session.close(), SubmitResult::Queued);
    ASSERT_TRUE(scenario.closeAll());
    const bool staysEmptyAfterIdleClose = !creator->session.queryConnection() && !connector->session.queryConnection();
    EXPECT_TRUE(staysEmptyAfterIdleClose);
}

void verifyQueryCandidateRetirement(PairDefinition roles)
{
    FakeNetwork network;
    Scenario scenario([&network](Channel channel) { return network.create(channel); });
    const auto [pending, unused] = scenario.start(roles, false);
    const bool pendingEndpoints = pending && unused;
    ASSERT_TRUE(pendingEndpoints);
    ASSERT_TRUE(network.wires.back().second->waitForOpen(creatorSide));
    const auto cancelled = pending->session.queryConnection();
    const bool openingBeforeClose = cancelled && cancelled->state() == QueryConnectionState::Opening;
    ASSERT_TRUE(openingBeforeClose);
    ASSERT_EQ(pending->session.close(), SubmitResult::Queued);
    const bool retiredBeforeCloseDispatch = cancelled->state() == QueryConnectionState::Retired && !cancelled->active();
    EXPECT_TRUE(retiredBeforeCloseDispatch);
    EXPECT_EQ(pending->probe.closed, 0u);
    ASSERT_TRUE(scenario.until([&] { return pending->probe.closed == 1; }));
    EXPECT_EQ(pending->probe.ready, 0u);

    const auto [creator, connector] = scenario.prepare(roles, fakeInstance(ProcessRole::Receiver));
    const bool bothEndpoints = creator && connector;
    ASSERT_TRUE(bothEndpoints);
    ASSERT_EQ(creator->session.open(), SubmitResult::Queued);
    ASSERT_EQ(connector->session.open(), SubmitResult::Queued);
    ASSERT_TRUE(network.wires.back().second->waitForDrain(connectorSide));
    const auto rejected = connector->session.queryConnection();
    const bool retiredOnIdentityFailure = rejected && rejected->state() == QueryConnectionState::Retired
        && !rejected->active() && rejected->generation() != 0;
    EXPECT_TRUE(retiredOnIdentityFailure);
    EXPECT_EQ(connector->probe.closed, 0u);
    ASSERT_TRUE(scenario.until([&] { return creator->probe.closed == 1 && connector->probe.closed == 1; }));
    EXPECT_EQ(creator->probe.ready, 0u);
    EXPECT_EQ(connector->probe.ready, 0u);
    ASSERT_EQ(connector->probe.diagnostics.size(), 1u);
    const auto& failure = connector->probe.diagnostics.front();
    EXPECT_EQ(failure.event, DiagnosticEvent::Connect);
    EXPECT_EQ(failure.result, DiagnosticResult::Failed);
    EXPECT_EQ(failure.reason, DiagnosticReason::Identity);
}

enum class QueryReplyCase { StayOpen, CloseClient, Disconnect };

void verifyQueryReply(PairDefinition roles, QueryReplyCase testCase)
{
    FakeNetwork network;
    Scenario scenario([&network](Channel channel) { return network.create(channel); });
    const auto [server, client] = scenario.open(roles);
    const bool bothEndpoints = server && client;
    ASSERT_TRUE(bothEndpoints);
    const auto view = client->session.queryConnection();
    const bool activeAtStart = view && view->active();
    ASSERT_TRUE(activeAtStart);
    client->dispatchPaused = true;
    const auto wire = network.wires.back().second;
    ASSERT_TRUE(wire->waitForReads(connectorSide, firstApplicationRead));

    const auto exchange = queryExchange(roles.channel);
    const auto submitted = client->session.request(exchange.request);
    ASSERT_EQ(submitted.result, SubmitResult::Queued);
    ASSERT_TRUE(scenario.until([&] { return server->probe.messages.size() == 1; }));
    const auto& received = server->probe.messages.front();
    ASSERT_TRUE(received.request.has_value());
    ASSERT_EQ(server->session.reply(*received.request, exchange.answer), SubmitResult::Queued);
    // The next read can only start once this worker has processed the reply from its prior read.
    ASSERT_TRUE(wire->waitForReads(connectorSide, firstApplicationRead + 1));
    EXPECT_TRUE(client->probe.finished.empty());
    EXPECT_TRUE(view->active());

    const bool closing = testCase != QueryReplyCase::StayOpen;
    if (testCase == QueryReplyCase::CloseClient) {
        ASSERT_EQ(client->session.close(), SubmitResult::Queued);
        const bool retiredOnCloseReturn = view->state() == QueryConnectionState::Retired;
        EXPECT_TRUE(retiredOnCloseReturn);
    }
    if (testCase == QueryReplyCase::Disconnect) {
        ASSERT_EQ(server->session.close(), SubmitResult::Queued);
    }
    if (closing) {
        ASSERT_TRUE(wire->waitForDrain(connectorSide));
        EXPECT_EQ(client->probe.closed, 0u);
        const bool retiredBeforeDispatch = view->state() == QueryConnectionState::Retired && !view->active();
        EXPECT_TRUE(retiredBeforeDispatch);
    }

    std::optional<bool> activeAtCompletion;
    client->probe.beforeFinished = [view, &activeAtCompletion] { activeAtCompletion = view->active(); };
    client->dispatchPaused = false;
    const auto completed = scenario.until([&] { return !client->probe.finished.empty(); });
    client->probe.beforeFinished = {};
    ASSERT_TRUE(completed);
    const bool activityMatches = activeAtCompletion && *activeAtCompletion == !closing;
    EXPECT_TRUE(activityMatches);
    ASSERT_EQ(client->probe.finished.size(), 1u);
    const auto& completion = client->probe.finished.front();
    const bool sameHandle = completion.handle.connection == submitted.handle.connection
        && completion.handle.connection == view->generation() && completion.handle.serial == submitted.handle.serial
        && completion.handle.incoming == submitted.handle.incoming && completion.handle.internal == submitted.handle.internal;
    EXPECT_TRUE(sameHandle);
    EXPECT_EQ(completion.outcome, RequestOutcome::Replied);
    const bool sameAnswer = completion.reply && queryAnswerMatches(*completion.reply, exchange.answer);
    EXPECT_TRUE(sameAnswer);
    if (!closing) { EXPECT_EQ(client->probe.closed, 0u); }
    ASSERT_TRUE(scenario.closeAll());
    EXPECT_EQ(client->probe.closed, 1u);
    EXPECT_EQ(client->probe.completionsAtClose, 1u);
    EXPECT_EQ(client->probe.finished.size(), 1u);
    const bool sameClosedGeneration = view->generation() == client->probe.closedGeneration;
    EXPECT_TRUE(sameClosedGeneration);
    if (testCase == QueryReplyCase::Disconnect) {
        const auto& diagnostics = client->probe.diagnostics;
        const bool transportDisconnect = std::any_of(diagnostics.begin(), diagnostics.end(), [](const Diagnostic& item) {
            return item.event == DiagnosticEvent::Disconnect && item.result == DiagnosticResult::Failed
                && item.reason == DiagnosticReason::Transport;
        });
        EXPECT_TRUE(transportDisconnect);
    }
}

void verifyReadyAfterQueryRetirement(PairDefinition roles)
{
    FakeNetwork network;
    Scenario scenario([&network](Channel channel) { return network.create(channel); });
    const auto [server, client] = scenario.start(roles);
    const bool bothEndpoints = server && client;
    ASSERT_TRUE(bothEndpoints);
    ASSERT_TRUE(network.wires.back().second->waitForReads(connectorSide, firstApplicationRead));
    const auto view = client->session.queryConnection();
    const bool activeBeforeReadyDispatch = view && view->active();
    ASSERT_TRUE(activeBeforeReadyDispatch);
    EXPECT_EQ(client->probe.ready, 0u);
    ASSERT_EQ(client->session.close(), SubmitResult::Queued);
    EXPECT_TRUE(view->state() == QueryConnectionState::Retired);
    EXPECT_EQ(client->probe.closed, 0u);
    ASSERT_TRUE(scenario.closeAll());
    EXPECT_EQ(client->probe.ready, 1u);
    EXPECT_EQ(client->probe.closed, 1u);
    verifyQueryGeneration(*client, roles.channel, view);
    EXPECT_TRUE(view->state() == QueryConnectionState::Retired);
    EXPECT_FALSE(view->active());
}

struct PublishedQuery {
    std::shared_ptr<const QueryConnection> connection;
    std::optional<Message> answer;
};

void retainQueryResult(Scenario& scenario, TestEndpoint& server, TestEndpoint& client, Channel channel,
                       PublishedQuery& result)
{
    const auto exchange = queryExchange(channel);
    verifyOrdinary(scenario, &server, &client, exchange.request, exchange.answer);
    ASSERT_EQ(client.probe.finished.size(), 1u);
    const auto& completion = client.probe.finished.front();
    const auto view = client.session.queryConnection();
    const bool publishable = view && view->active() && view->channel() == channel
        && view->generation() == completion.handle.connection && completion.outcome == RequestOutcome::Replied
        && completion.reply && queryAnswerMatches(*completion.reply, exchange.answer);
    ASSERT_TRUE(publishable);
    result = {view, completion.reply};
}

void expectRetainedResult(const PublishedQuery& result, QueryConnectionState state)
{
    const bool available = result.connection && result.answer;
    ASSERT_TRUE(available);
    const bool originalAnswer = queryAnswerMatches(*result.answer, queryExchange(result.connection->channel()).answer);
    EXPECT_TRUE(originalAnswer);
    EXPECT_EQ(result.connection->state(), state);
    EXPECT_EQ(result.connection->active(), state == QueryConnectionState::Active);
}

} // namespace

TEST(PipeSession, QueryConnectionLifecycle)
{
    for (const auto& roles : queryPairs) {
        SCOPED_TRACE(static_cast<unsigned>(roles.channel));
        verifyUnadmittedQueries(roles);
        verifyQueryCandidate(roles);
        verifyQueryCandidateRetirement(roles);
    }

    FakeNetwork network;
    Scenario scenario([&network](Channel channel) { return network.create(channel); });
    for (const auto& roles : {pairs[2], pairs[3], pairs[4]}) {
        if (roles.channel == Channel::ReceiverControl) { ASSERT_TRUE(scenario.prepareControl()); }
        const auto [creator, connector] = scenario.prepare(roles);
        const bool bothEndpoints = creator && connector;
        ASSERT_TRUE(bothEndpoints);
        const bool absentBeforeOpen = !creator->session.queryConnection() && !connector->session.queryConnection();
        EXPECT_TRUE(absentBeforeOpen);
        ASSERT_EQ(creator->session.open(), SubmitResult::Queued);
        ASSERT_EQ(connector->session.open(), SubmitResult::Queued);
        const bool absentAfterAdmission = !creator->session.queryConnection() && !connector->session.queryConnection();
        EXPECT_TRUE(absentAfterAdmission);
    }
    ASSERT_TRUE(scenario.closeAll());
    for (const auto& pair : scenario.opened) {
        const bool absentAfterClose = !pair.creator->session.queryConnection() && !pair.connector->session.queryConnection();
        EXPECT_TRUE(absentAfterClose);
    }
}

TEST(PipeSession, QueryReplyAfterRetirement)
{
    for (const auto& roles : queryPairs) {
        SCOPED_TRACE(static_cast<unsigned>(roles.channel));
        verifyQueryReply(roles, QueryReplyCase::StayOpen);
        verifyQueryReply(roles, QueryReplyCase::CloseClient);
        verifyQueryReply(roles, QueryReplyCase::Disconnect);
        verifyReadyAfterQueryRetirement(roles);
    }
}

TEST(PipeLifetime, QueryConnectionRetention)
{
    FakeNetwork network;
    std::array<PublishedQuery, 2> published;
    {
        Scenario scenario([&network](Channel channel) { return network.create(channel); });
        const auto [settings, settingsClient] = scenario.open(pairs[0]);
        const auto [management, managementClient] = scenario.open(pairs[1]);
        const auto [watchdog, serviceHealth] = scenario.open(pairs[2]);
        const bool opened = settings && settingsClient && management && managementClient && watchdog && serviceHealth;
        ASSERT_TRUE(opened);
        retainQueryResult(scenario, *settings, *settingsClient, Channel::Settings, published[0]);
        retainQueryResult(scenario, *management, *managementClient, Channel::Management, published[1]);

        ASSERT_TRUE(scenario.prepareControl());
        EntityKey entity;
        entity.fill('a');
        ASSERT_TRUE(scenario.serviceBindings->reserve(*scenario.ids, entity, scenario.service, scenario.receiver));
        const auto registration = scenario.serviceBindings->reserved();
        ASSERT_TRUE(registration);
        const auto session = registration->session();
        ASSERT_EQ(serviceHealth->session.registerReceiver().result, SubmitResult::Queued);
        ASSERT_TRUE(scenario.until([&] { return serviceHealth->probe.finished.size() == 1; }));
        const auto [service, receiver] = scenario.open(pairs[4]);
        const bool controlOpened = service && receiver;
        ASSERT_TRUE(controlOpened);
        ASSERT_EQ(service->session.bindStream().result, SubmitResult::Queued);
        ASSERT_TRUE(scenario.until([&] {
            return service->probe.finished.size() == 1 && service->probe.lease && receiver->probe.lease
                && service->probe.lease->permitsInput() && receiver->probe.lease->permitsInput();
        }));

        ASSERT_TRUE(scenario.closePair(*settings, *settingsClient, 1, 1, 1));
        expectRetainedResult(published[0], QueryConnectionState::Retired);
        expectRetainedResult(published[1], QueryConnectionState::Active);

        const auto [newSettings, newSettingsClient] = scenario.open(pairs[0]);
        const bool settingsReopened = newSettings && newSettingsClient;
        ASSERT_TRUE(settingsReopened);
        PublishedQuery newResult;
        retainQueryResult(scenario, *newSettings, *newSettingsClient, Channel::Settings, newResult);

        ASSERT_TRUE(scenario.closePair(*management, *managementClient, 1, 1, 1));
        expectRetainedResult(published[0], QueryConnectionState::Retired);
        expectRetainedResult(published[1], QueryConnectionState::Retired);
        expectRetainedResult(newResult, QueryConnectionState::Active);
        checkSnapshots(scenario, *service, *receiver, session);
        ASSERT_TRUE(scenario.closeAll());
    }

    Scenario replacement([&network](Channel channel) { return network.create(channel); });
    for (std::size_t i = 0; i < published.size(); ++i) {
        const auto& roles = queryPairs[i];
        const auto [creator, connector] = replacement.open(roles);
        const bool reopened = creator && connector;
        ASSERT_TRUE(reopened);
        const auto fresh = connector->session.queryConnection();
        const auto& old = published[i];
        const bool freshGeneration = fresh && old.connection && fresh->active()
            && fresh != old.connection && fresh->generation() != 0 && fresh->generation() != old.connection->generation();
        EXPECT_TRUE(freshGeneration);
        expectRetainedResult(old, QueryConnectionState::Retired);
    }
}

TEST(PipeValidation, AllowedPairs)
{
    FakeNetwork network;
    const auto factory = [&network](Channel channel) { return network.create(channel); };
    runFiveChannels(factory, false);
    verifyWire(network);
    for (const auto& pair : pairs) {
        auto value = channelEndpoints(pair.channel);
        ASSERT_TRUE(value.has_value());
        EXPECT_EQ(value->creator, pair.creator);
        EXPECT_EQ(value->connector, pair.connector);
    }
}

TEST(VoiceDeferred, FiveChannels)
{
    FakeNetwork network;
    runFiveChannels([&network](Channel channel) { return network.create(channel); }, false);
    verifyWire(network);
    const std::array<Channel, 5> channels{Channel::Settings, Channel::Management, Channel::ServiceHealth,
                                         Channel::ReceiverHealth, Channel::ReceiverControl};
    unsigned count{};
    for (unsigned number = 0; number <= 255; ++number) {
        const auto channel = static_cast<Channel>(number);
        if (!channelEndpoints(channel)) { continue; }
        const bool allowedChannel = std::find(channels.begin(), channels.end(), channel) != channels.end();
        EXPECT_TRUE(allowedChannel);
        ++count;
    }
    EXPECT_EQ(count, channels.size());
    for (const auto channel : channels) {
        unsigned opens{};
        for (const auto& [actual, wire] : network.wires) {
            const bool allowedChannel = std::find(channels.begin(), channels.end(), actual) != channels.end();
            EXPECT_TRUE(allowedChannel);
            if (channel != actual) { continue; }
            EXPECT_TRUE(wire->opened[0] && wire->opened[1]);
            ++opens;
        }
        EXPECT_EQ(opens, channel == Channel::ReceiverHealth ? 2u : 1u);
    }
    const bool voiceRuleIsAbsent = messageRule(static_cast<MessageType>(0x0601)) == nullptr;
    EXPECT_TRUE(voiceRuleIsAbsent);
}

TEST(PipeSession, BindAndDeliver)
{
    FakeNetwork network;
    runFiveChannels([&network](Channel channel) { return network.create(channel); }, false);
}

TEST(PipeLifetime, OrderlyStop)
{
    FakeNetwork network;
    runFiveChannels([&network](Channel channel) { return network.create(channel); }, true);
    verifyWire(network);
}

TEST(PipeValidation, SafeDiagnostics)
{
    FakeNetwork network;
    const auto factory = [&network](Channel channel) { return network.create(channel); };
    runFiveChannels(factory, true);
    Scenario scenario(factory);
    auto [server, client] = scenario.open(pairs[0]);
    const bool hasServer = server != nullptr;
    ASSERT_TRUE(hasServer);
    const auto wire = network.wires.back().second;
    {
        const std::lock_guard lock(wire->mutex);
        wire->deferWrites[1] = true;
    }
    ASSERT_EQ(client->session.request(GetStatus{}).result, SubmitResult::Queued);
    ASSERT_TRUE(scenario.until([&] { return server->probe.messages.size() == 1; }));
    ASSERT_EQ(server->session.reply(*server->probe.messages.front().request, Status{true}), SubmitResult::Queued);
    ASSERT_TRUE(scenario.until([&] { return client->probe.finished.size() == 1; }));
    ASSERT_EQ(client->probe.finished.front().outcome, RequestOutcome::Replied);
    EXPECT_TRUE(std::none_of(client->probe.diagnostics.begin(), client->probe.diagnostics.end(),
        [](const auto& event) { return event.correlation.has_value(); }));
    {
        const std::lock_guard lock(wire->mutex);
        wire->deferWrites[1] = false;
    }
    wire->signal[1]->wake();
    ASSERT_TRUE(scenario.until([&] {
        return client->probe.diagnostics.size() == 3 && server->probe.diagnostics.size() == 3;
    }));
    EXPECT_EQ(client->probe.diagnostics[1].event, DiagnosticEvent::Request);
    EXPECT_EQ(client->probe.diagnostics[2].event, DiagnosticEvent::Reply);
    unsigned correlated{};
    std::optional<ValidatedRequest> reference;
    for (const auto* endpoint : {server, client}) {
        for (const auto& event : endpoint->probe.diagnostics) {
            if (!event.correlation) {
                EXPECT_TRUE(event.event == DiagnosticEvent::Connect);
                continue;
            }
            EXPECT_TRUE(event.event == DiagnosticEvent::Request || event.event == DiagnosticEvent::Reply);
            EXPECT_EQ(event.reason, DiagnosticReason::None);
            EXPECT_EQ(event.correlation->channel, Channel::Settings);
            EXPECT_EQ(event.correlation->initiator, ProcessRole::Widget);
            if (!reference) { reference = event.correlation; }
            EXPECT_TRUE(sameCorrelation(*event.correlation, *reference));
            const bool correlationIncludesWireValues = event.correlation->requestId != 0 && event.correlation->traceId != TraceId{};
            EXPECT_TRUE(correlationIncludesWireValues);
            ++correlated;
        }
    }
    EXPECT_EQ(correlated, 4u);
    ASSERT_TRUE(scenario.closePair(*server, *client, 1, 1, 1));
}

TEST(PipeValidation, UnavailableTraceOnQuery)
{
    FakeNetwork network;
    network.traceUnavailable->store(true);
    Scenario scenario([&network](Channel channel) { return network.create(channel); });
    const auto [server, client] = scenario.open(pairs[0]);
    const bool hasServer = server != nullptr;
    ASSERT_TRUE(hasServer);
    verifyOrdinary(scenario, server, client, GetStatus{}, Status{true});
    ASSERT_TRUE(scenario.until([&] {
        return server->probe.diagnostics.size() == 2 && client->probe.diagnostics.size() == 2;
    }));
    for (const auto* endpoint : {server, client}) {
        EXPECT_EQ(endpoint->probe.diagnostics[0].event, DiagnosticEvent::Connect);
        const auto& missing = endpoint->probe.diagnostics[1];
        EXPECT_EQ(missing.event, DiagnosticEvent::CorrelationUnavailable);
        EXPECT_EQ(missing.result, DiagnosticResult::Failed);
        EXPECT_EQ(missing.reason, DiagnosticReason::TraceUnavailable);
        EXPECT_FALSE(missing.correlation);
        const bool unavailableHasNoError = missing.systemError == 0;
        EXPECT_TRUE(unavailableHasNoError);
    }
    ASSERT_TRUE(scenario.closePair(*server, *client, 1, 1, 0, 1));
    const auto wire = network.wires.back().second;
    const std::lock_guard lock(wire->mutex);
    ASSERT_EQ(wire->frames.size(), 6u);
    for (std::size_t i = 4; i < 6; ++i) {
        Header header;
        ASSERT_EQ(codec::readHeader(wire->frames[i].frame.view(), header), codec::Error::None);
        const bool hasZeroTrace = header.traceId.has_value() && *header.traceId == TraceId{};
        EXPECT_TRUE(hasZeroTrace);
    }
}

TEST(PipeValidation, DiagnosticSequence)
{
    FakeNetwork network;
    Scenario scenario([&network](Channel channel) { return network.create(channel); });
    const auto [server, client] = scenario.open(pairs[0]);
    const bool hasServer = server != nullptr;
    ASSERT_TRUE(hasServer);
    for (unsigned i = 0; i < 4; ++i) {
        network.traceUnavailable->store(i == 1 || i == 2);
        verifyOrdinary(scenario, server, client, GetStatus{}, Status{(i % 2) != 0});
        const auto expected = 3u + i + static_cast<unsigned>(i == 3);
        ASSERT_TRUE(scenario.until([&] {
            return server->probe.diagnostics.size() == expected && client->probe.diagnostics.size() == expected;
        }));
    }
    ASSERT_TRUE(scenario.closePair(*server, *client, 4, 4, 2, 2));
    constexpr DiagnosticEvent order[]{DiagnosticEvent::Connect, DiagnosticEvent::Request, DiagnosticEvent::Reply,
        DiagnosticEvent::CorrelationUnavailable, DiagnosticEvent::CorrelationUnavailable,
        DiagnosticEvent::Request, DiagnosticEvent::Reply, DiagnosticEvent::Disconnect};
    for (const auto* endpoint : {server, client}) {
        ASSERT_EQ(endpoint->probe.diagnostics.size(), std::size(order));
        for (std::size_t i = 0; i < std::size(order); ++i) {
            const auto& value = endpoint->probe.diagnostics[i];
            EXPECT_EQ(value.event, order[i]);
            if (order[i] == DiagnosticEvent::CorrelationUnavailable) {
                EXPECT_EQ(value.result, DiagnosticResult::Failed);
                EXPECT_EQ(value.reason, DiagnosticReason::TraceUnavailable);
                EXPECT_FALSE(value.correlation);
                const bool unavailableHasNoError = value.systemError == 0;
                EXPECT_TRUE(unavailableHasNoError);
            }
        }
        EXPECT_EQ(endpoint->probe.diagnostics.back().result, DiagnosticResult::Succeeded);
        EXPECT_EQ(endpoint->probe.closed, 1u);
    }
    EXPECT_EQ(client->probe.finished.size(), 4u);
}

TEST(PipeValidation, UnassociatedProtocolRejection)
{
    FakeNetwork network;
    Scenario scenario([&network](Channel channel) { return network.create(channel); });
    const auto [server, client] = scenario.open(pairs[0]);
    const bool hasServer = server != nullptr;
    ASSERT_TRUE(hasServer);
    const auto wire = network.wires.back().second;
    {
        const std::lock_guard lock(wire->mutex);
        wire->rewriteAnswerTrace = true;
    }
    ASSERT_EQ(client->session.request(GetStatus{}).result, SubmitResult::Queued);
    ASSERT_TRUE(scenario.until([&] { return server->probe.messages.size() == 1; }));
    ASSERT_EQ(server->session.reply(*server->probe.messages.front().request, Status{true}), SubmitResult::Queued);
    ASSERT_TRUE(scenario.until([&] { return client->probe.diagnostics.size() == 3; }));
    const auto& rejected = client->probe.diagnostics.back();
    EXPECT_EQ(rejected.event, DiagnosticEvent::Reject);
    EXPECT_EQ(rejected.result, DiagnosticResult::Rejected);
    EXPECT_EQ(rejected.reason, DiagnosticReason::Protocol);
    EXPECT_FALSE(rejected.correlation);
    EXPECT_TRUE(client->probe.finished.empty());
    ASSERT_TRUE(scenario.closeAll());
    ASSERT_EQ(client->probe.finished.size(), 1u);
    EXPECT_EQ(client->probe.finished.front().outcome, RequestOutcome::Unknown);
    EXPECT_EQ(client->probe.diagnostics.back().acceptedFrames, 0u);
}

TEST(PipeValidation, TraceAcrossReconnect)
{
    FakeNetwork network;
    network.firstConnectorRequest = 0x002000000000F012;
    std::array<ValidatedRequest, 2> connectorRequests{}, creatorRequests{};
    for (std::size_t i = 0; i < connectorRequests.size(); ++i) {
        Scenario scenario([&network](Channel channel) { return network.create(channel); });
        const auto [server, client] = scenario.open(pairs[0]);
        const bool hasServer = server != nullptr;
        ASSERT_TRUE(hasServer);
        verifyOrdinary(scenario, server, client, GetStatus{}, Status{true});
        ASSERT_TRUE(scenario.until([&] {
            return server->probe.diagnostics.size() == 3 && client->probe.diagnostics.size() == 3;
        }));
        ASSERT_TRUE(scenario.closePair(*server, *client, 1, 1, 1));
        ASSERT_TRUE(scenario.closeAll());
        std::vector<ValidatedRequest> creator, connector;
        verifyEndpointDiagnostics(server->probe, Channel::Settings, ProcessRole::Widget, 1, 1, 1, creator);
        verifyEndpointDiagnostics(client->probe, Channel::Settings, ProcessRole::Widget, 1, 1, 1, connector);
        ASSERT_EQ(creator.size(), 1u);
        ASSERT_EQ(connector.size(), 1u);
        creatorRequests[i] = creator.front();
        connectorRequests[i] = connector.front();
        EXPECT_TRUE(sameCorrelation(creatorRequests[i], connectorRequests[i]));

        const auto wire = network.wires.back().second;
        const std::lock_guard lock(wire->mutex);
        ASSERT_EQ(wire->frames.size(), 6u);
        for (const auto& frame : {wire->frames[4], wire->frames[5]}) {
            Header header;
            ASSERT_EQ(codec::readHeader(frame.frame.view(), header), codec::Error::None);
            const bool matchesOnWire = header.requestId == creatorRequests[i].requestId && header.traceId.has_value()
                && *header.traceId == creatorRequests[i].traceId;
            EXPECT_TRUE(matchesOnWire);
        }
    }
    EXPECT_TRUE(connectorRequests[0].channel == creatorRequests[1].channel);
    EXPECT_TRUE(connectorRequests[0].initiator == creatorRequests[1].initiator);
    const bool requestNumberWasReused = connectorRequests[0].requestId == creatorRequests[1].requestId;
    const bool traceIsDifferent = connectorRequests[0].traceId != creatorRequests[1].traceId;
    EXPECT_TRUE(requestNumberWasReused);
    EXPECT_TRUE(traceIsDifferent);
}

TEST(InputFreshness, SourceTicks)
{
    FakeNetwork network;
    Scenario scenario([&network](Channel channel) { return network.create(channel); });
    auto [watchdog, health] = scenario.open(pairs[2]);
    const bool hasWatchdog = watchdog != nullptr;
    ASSERT_TRUE(hasWatchdog);
    ASSERT_TRUE(scenario.prepareControl());
    EntityKey entity{};
    entity.fill('c');
    ASSERT_TRUE(scenario.serviceBindings->reserve(*scenario.ids, entity, scenario.service, scenario.receiver));
    ASSERT_EQ(health->session.registerReceiver().result, SubmitResult::Queued);
    ASSERT_TRUE(scenario.until([&] { return scenario.serviceBindings->registered() != nullptr; }));
    auto [service, receiver] = scenario.open(pairs[4]);
    const bool hasService = service != nullptr;
    ASSERT_TRUE(hasService);
    ASSERT_EQ(service->session.bindStream().result, SubmitResult::Queued);
    ASSERT_TRUE(scenario.until([&] { return service->probe.lease->permitsInput() && receiver->probe.lease->permitsInput(); }));
    UsageSnapshot pressed{service->probe.lease->receiverSessionId(), 0, 10000, 7, kConsumerUsagePage, 1};
    pressed.entries[0] = {0x0224, UsageResult::Intercepted, 7};
    network.clock->samples = 0;
    network.clock->now = 10010;
    network.clock->step = true;
    ASSERT_EQ(receiver->session.publish(pressed), SubmitResult::Queued);
    ASSERT_TRUE(scenario.until([&] { return service->probe.messages.size() == 1; }));
    ASSERT_EQ(network.clock->samples.load(), 3u);
    const bool clockReachedExpectedTick = network.clock->now.load() == 10040;
    EXPECT_TRUE(clockReachedExpectedTick);
    const auto& observed = std::get<UsageSnapshot>(service->probe.messages.front().value);
    const bool captureWasPreserved = observed.capturedAt == 10000;
    EXPECT_TRUE(captureWasPreserved);
    EXPECT_EQ(checkInputTime(observed.capturedAt, std::nullopt, 10030, 1000), InputTime::Valid);
    network.clock->step = false;
    network.clock->now = 11020;
    EXPECT_TRUE(service->probe.lease->permitsInput());
    EXPECT_EQ(service->probe.invalidated, 0u);
    pressed.count = 0;
    pressed.capturedAt = 11020;
    ASSERT_EQ(receiver->session.publish(pressed), SubmitResult::Queued);
    ASSERT_TRUE(scenario.until([&] { return service->probe.messages.size() == 2; }));
    EXPECT_EQ(std::get<UsageSnapshot>(service->probe.messages.back().value).count, 0u);
}

TEST(PipeSession, ReleaseUnregistered)
{
    FakeNetwork network;
    Scenario scenario([&network](Channel channel) { return network.create(channel); });
    auto [watchdog, service] = scenario.open(pairs[2]);
    const bool hasWatchdog = watchdog != nullptr;
    ASSERT_TRUE(hasWatchdog);
    EntityKey entity{};
    entity.fill('c');
    auto replacement = entity;
    replacement[0] = 'd';
    ASSERT_TRUE(scenario.serviceBindings->reserve(*scenario.ids, entity, scenario.service, fakeInstance(ProcessRole::Receiver)));
    const auto first = scenario.serviceBindings->reserved();
    ASSERT_TRUE(first);
    EXPECT_EQ(scenario.serviceBindings->releaseUnregistered(*first), ReservationRelease::Released);
    runReceiverRound(scenario, *watchdog, *service, replacement, nullptr, first.get());
    const auto completed = service->probe.finished.size();
    ASSERT_TRUE(scenario.until([&] {
        return watchdog->probe.diagnostics.size() == 5 && service->probe.diagnostics.size() == 5;
    }));
    const auto watchdogBaseline = watchdog->probe.diagnostics.size();
    const auto serviceBaseline = service->probe.diagnostics.size();
    const auto wire = network.wires.front().second;
    std::size_t frameBaseline;
    {
        const std::lock_guard lock(wire->mutex);
        frameBaseline = wire->frames.size();
        wire->deferWrites[0] = true;
    }

    ASSERT_TRUE(scenario.serviceBindings->reserve(*scenario.ids, replacement, scenario.service, ProcessInstance{205, 1205}));
    const auto denied = scenario.serviceBindings->reserved();
    ASSERT_TRUE(denied);
    EXPECT_EQ(scenario.serviceBindings->releaseUnregistered(*first), ReservationRelease::Invalid);
    ReservationRelease during = ReservationRelease::Invalid;
    service->probe.beforeFinished = [&] { during = scenario.serviceBindings->releaseUnregistered(*denied); };
    ASSERT_EQ(service->session.registerReceiver().result, SubmitResult::Queued);
    ASSERT_TRUE(scenario.until([&] {
        return service->probe.finished.size() == completed + 1
            && watchdog->probe.diagnostics.size() == watchdogBaseline + 1;
    }));
    EXPECT_EQ(during, ReservationRelease::Busy);
    ASSERT_EQ(service->probe.finished.back().outcome, RequestOutcome::Replied);
    ASSERT_TRUE(service->probe.finished.back().reply.has_value());
    EXPECT_FALSE(std::get<Registered>(*service->probe.finished.back().reply).accepted);
    {
        const std::lock_guard lock(wire->mutex);
        wire->deferWrites[0] = false;
    }
    wire->signal[0]->wake();
    ASSERT_TRUE(scenario.until([&] {
        return watchdog->probe.diagnostics.size() == watchdogBaseline + 2
            && service->probe.diagnostics.size() == serviceBaseline + 2;
    }));
    const auto& watchdogRequest = watchdog->probe.diagnostics[watchdogBaseline];
    const auto& watchdogReply = watchdog->probe.diagnostics[watchdogBaseline + 1];
    const auto& serviceRequest = service->probe.diagnostics[serviceBaseline];
    const auto& serviceReply = service->probe.diagnostics[serviceBaseline + 1];
    for (const auto* request : {&watchdogRequest, &serviceRequest}) {
        EXPECT_EQ(request->event, DiagnosticEvent::Request);
        ASSERT_TRUE(request->correlation);
    }
    for (const auto* reply : {&watchdogReply, &serviceReply}) {
        EXPECT_EQ(reply->event, DiagnosticEvent::Reply);
        ASSERT_TRUE(reply->correlation);
    }
    const auto& reference = *serviceRequest.correlation;
    EXPECT_EQ(reference.channel, Channel::ServiceHealth);
    EXPECT_EQ(reference.initiator, ProcessRole::Service);
    const bool hasWireCorrelation = reference.requestId != 0 && reference.traceId != TraceId{};
    EXPECT_TRUE(hasWireCorrelation);
    for (const auto* event : {&watchdogRequest, &watchdogReply, &serviceReply}) {
        EXPECT_TRUE(sameCorrelation(reference, *event->correlation));
    }
    EXPECT_EQ(scenario.serviceBindings->releaseUnregistered(*denied), ReservationRelease::Released);
    EXPECT_EQ(scenario.serviceBindings->releaseUnregistered(*denied), ReservationRelease::Invalid);
    EXPECT_FALSE(scenario.watchdogBindings->registered());
    service->probe.beforeFinished = {};
    {
        const std::lock_guard lock(wire->mutex);
        ASSERT_EQ(wire->frames.size(), frameBaseline + 2);
        const auto& firstFrame = wire->frames[frameBaseline];
        const auto& secondFrame = wire->frames[frameBaseline + 1];
        EXPECT_EQ(firstFrame.sender, EndpointSide::Connector);
        EXPECT_EQ(secondFrame.sender, EndpointSide::Creator);
        const auto request = codec::decode(firstFrame.frame.view(), Channel::ServiceHealth, firstFrame.sender);
        const auto reply = codec::decode(secondFrame.frame.view(), Channel::ServiceHealth, secondFrame.sender);
        ASSERT_TRUE(request.message && std::holds_alternative<RegisterReceiver>(*request.message));
        ASSERT_TRUE(reply.message && std::holds_alternative<Registered>(*reply.message));
        EXPECT_FALSE(std::get<Registered>(*reply.message).accepted);
        for (const auto* header : {&request.header, &reply.header}) {
            const bool wireValuesMatch = header->requestId == reference.requestId && header->traceId == reference.traceId;
            EXPECT_TRUE(wireValuesMatch);
        }
    }
    runReceiverRound(scenario, *watchdog, *service, entity, nullptr, denied.get());
}

TEST(PipeSession, ReleaseBeforeRegistrationWrite)
{
    FakeNetwork network;
    Scenario scenario([&network](Channel channel) { return network.create(channel); });
    auto [watchdog, service] = scenario.start(pairs[2], false);
    const bool hasWatchdog = watchdog != nullptr;
    ASSERT_TRUE(hasWatchdog);
    EntityKey entity{};
    entity.fill('e');
    ASSERT_TRUE(scenario.serviceBindings->reserve(*scenario.ids, entity, scenario.service, fakeInstance(ProcessRole::Receiver)));
    const auto unsubmitted = scenario.serviceBindings->reserved();
    ASSERT_TRUE(unsubmitted);
    EXPECT_EQ(service->session.registerReceiver().result, SubmitResult::NotReady);
    EXPECT_EQ(scenario.serviceBindings->releaseUnregistered(*unsubmitted), ReservationRelease::Released);
    ASSERT_EQ(service->session.open(), SubmitResult::Queued);
    ASSERT_TRUE(scenario.until([&] { return watchdog->probe.ready == 1 && service->probe.ready == 1; }));
    entity[0] = 'a';
    runReceiverRound(scenario, *watchdog, *service, entity, nullptr, unsubmitted.get());

    entity[0] = 'e';
    ASSERT_TRUE(scenario.serviceBindings->reserve(*scenario.ids, entity, scenario.service, fakeInstance(ProcessRole::Receiver)));
    const auto accepted = scenario.serviceBindings->reserved();
    ASSERT_TRUE(accepted);
    const auto finishedCount = service->probe.finished.size();
    const auto wire = network.wires.front().second;
    std::size_t framesBefore;
    {
        const std::lock_guard lock(wire->mutex);
        framesBefore = wire->frames.size();
    }
    struct Resume {
        std::shared_ptr<FakeSignal> signal;
        ~Resume() { signal->releaseIdle(); }
    } resume{wire->signal[1]};
    ASSERT_TRUE(resume.signal->holdIdle());
    ReservationRelease during = ReservationRelease::Invalid;
    service->probe.beforeFinished = [&] { during = scenario.serviceBindings->releaseUnregistered(*accepted); };
    ASSERT_EQ(service->session.registerReceiver().result, SubmitResult::Queued);
    EXPECT_EQ(service->session.close(), SubmitResult::Queued);
    resume.signal->releaseIdle();
    ASSERT_TRUE(scenario.until([&] { return service->probe.closed == 1; }));
    ASSERT_EQ(service->probe.finished.size(), finishedCount + 1);
    EXPECT_EQ(service->probe.finished.back().outcome, RequestOutcome::NotSent);
    EXPECT_EQ(during, ReservationRelease::Busy);
    EXPECT_EQ(scenario.serviceBindings->releaseUnregistered(*accepted), ReservationRelease::Released);
    {
        const std::lock_guard lock(wire->mutex);
        EXPECT_EQ(wire->frames.size(), framesBefore);
    }
    ASSERT_TRUE(scenario.until([&] { return watchdog->probe.closed == 1; }));
    network.receiverInstance = ProcessInstance{301, 1301};
    const auto [nextWatchdog, nextService] = scenario.open(pairs[2]);
    const bool hasNextWatchdog = nextWatchdog != nullptr;
    ASSERT_TRUE(hasNextWatchdog);
    EXPECT_EQ(scenario.serviceBindings->releaseUnregistered(*unsubmitted), ReservationRelease::Invalid);
    entity[0] = 'b';
    runReceiverRound(scenario, *nextWatchdog, *nextService, entity, nullptr, accepted.get());
}

TEST(PipeLifetime, CancelOpening)
{
    FakeNetwork network;
    Scenario scenario([&network](Channel channel) { return network.create(channel); });
    auto [watchdog, health] = scenario.open(pairs[2]);
    const bool hasWatchdog = watchdog != nullptr;
    ASSERT_TRUE(hasWatchdog);
    ASSERT_TRUE(scenario.prepareControl());
    EntityKey entity{};
    entity.fill('c');
    ASSERT_TRUE(scenario.serviceBindings->reserve(*scenario.ids, entity, scenario.service, scenario.receiver));
    ASSERT_EQ(health->session.registerReceiver().result, SubmitResult::Queued);
    ASSERT_TRUE(scenario.until([&] { return scenario.serviceBindings->registered() != nullptr; }));
    const auto wire = network.wires.back().second;
    wire->holdReads[1] = true;
    auto [service, receiver] = scenario.start(pairs[4]);
    const bool hasReceiver = receiver != nullptr;
    ASSERT_TRUE(hasReceiver);
    const bool hasService = service != nullptr;
    ASSERT_TRUE(hasService);
    ASSERT_TRUE(scenario.until([&] { const std::lock_guard lock(wire->mutex); return wire->frames.size() == 1; }));
    const auto stop = service->session.requestStop();
    EXPECT_EQ(stop.result, SubmitResult::OpeningCancelled);
    const bool hasNoStopHandle = stop.handle.serial == 0;
    EXPECT_TRUE(hasNoStopHandle);
    ASSERT_TRUE(scenario.until([&] { return service->probe.closed == 1; }));
    EXPECT_EQ(service->probe.ready, 0u);
    EXPECT_EQ(service->probe.invalidated, 0u);
    EXPECT_TRUE(service->probe.finished.empty());
    ASSERT_EQ(service->probe.diagnostics.size(), 1u);
    EXPECT_EQ(service->probe.diagnostics.front().event, DiagnosticEvent::Connect);
    EXPECT_EQ(service->probe.diagnostics.front().result, DiagnosticResult::Failed);
    EXPECT_EQ(service->probe.diagnostics.front().reason, DiagnosticReason::Closed);
    std::lock_guard lock(wire->mutex);
    EXPECT_EQ(wire->frames.size(), 1u);
}

TEST(PipeLifetime, StopBeforeReadyDispatch)
{
    FakeNetwork network;
    Scenario scenario([&network](Channel channel) { return network.create(channel); });
    auto [watchdog, health] = scenario.open(pairs[2]);
    const bool hasWatchdog = watchdog != nullptr;
    ASSERT_TRUE(hasWatchdog);
    ASSERT_TRUE(scenario.prepareControl());
    EntityKey entity{};
    entity.fill('f');
    ASSERT_TRUE(scenario.serviceBindings->reserve(*scenario.ids, entity, scenario.service, scenario.receiver));
    ASSERT_EQ(health->session.registerReceiver().result, SubmitResult::Queued);
    ASSERT_TRUE(scenario.until([&] { return scenario.serviceBindings->registered() != nullptr; }));
    auto [service, receiver] = scenario.start(pairs[4]);
    const bool hasService = service != nullptr;
    ASSERT_TRUE(hasService);
    const auto deadline = std::chrono::steady_clock::now() + 1s;
    while (service->wake->quiescent() && std::chrono::steady_clock::now() < deadline) {
        std::this_thread::sleep_for(1ms);
    }
    ASSERT_FALSE(service->wake->quiescent());
    EXPECT_EQ(service->probe.ready, 0u);
    EXPECT_EQ(service->session.requestStop().result, SubmitResult::Queued);
    ASSERT_TRUE(scenario.until([&] { return service->probe.invalidated == 1 && receiver->probe.invalidated == 1; }));
    ASSERT_TRUE(receiver->probe.lease);
    ASSERT_EQ(receiver->session.reportCleanup(*receiver->probe.lease, true), SubmitResult::Queued);
    ASSERT_TRUE(scenario.until([&] { return service->probe.finished.size() == 1; }));
    EXPECT_EQ(service->probe.ready, 1u);
    EXPECT_EQ(service->probe.finished.front().outcome, RequestOutcome::Replied);
    ASSERT_TRUE(service->probe.finished.front().reply);
    EXPECT_TRUE(std::get<Stopped>(*service->probe.finished.front().reply).clean);
}

void stopOnHealthLoss(bool dispatchReady)
{
    FakeNetwork network;
    Scenario scenario([&network](Channel channel) { return network.create(channel); });
    auto [watchdog, health] = scenario.open(pairs[2]);
    const bool hasWatchdog = watchdog != nullptr;
    ASSERT_TRUE(hasWatchdog);
    const auto healthBarrier = scenario.opened.back().barrier;
    ASSERT_TRUE(scenario.prepareControl());
    EntityKey entity{};
    entity.fill('f');
    ASSERT_TRUE(scenario.serviceBindings->reserve(*scenario.ids, entity, scenario.service, scenario.receiver));
    ASSERT_EQ(health->session.registerReceiver().result, SubmitResult::Queued);
    ASSERT_TRUE(scenario.until([&] { return health->probe.finished.size() == 1; }));
    auto [service, receiver] = scenario.start(pairs[4]);
    const bool hasService = service != nullptr;
    ASSERT_TRUE(hasService);
    const auto wire = network.wires.back().second;
    if (dispatchReady) {
        ASSERT_TRUE(scenario.until([&] { return service->probe.ready == 1 && receiver->probe.ready == 1; }));
    } else {
        const auto deadline = std::chrono::steady_clock::now() + 1s;
        while (service->wake->quiescent() && std::chrono::steady_clock::now() < deadline) {
            std::this_thread::sleep_for(1ms);
        }
        ASSERT_FALSE(service->wake->quiescent());
        EXPECT_EQ(service->probe.ready, 0u);
    }
    ASSERT_TRUE(healthBarrier->arm());
    ASSERT_EQ(watchdog->session.close(), SubmitResult::Queued);
    ASSERT_EQ(health->session.close(), SubmitResult::Queued);
    ASSERT_TRUE(scenario.until([&] { return service->probe.invalidated == 1 && receiver->probe.invalidated == 1; }));
    ASSERT_TRUE(receiver->probe.lease);
    ASSERT_EQ(receiver->session.reportCleanup(*receiver->probe.lease, true), SubmitResult::Queued);
    ASSERT_TRUE(scenario.until([&] { return service->probe.finished.size() == 1; }));
    EXPECT_TRUE(service->probe.finished.front().handle.internal);
    EXPECT_EQ(service->probe.finished.front().outcome, RequestOutcome::Replied);
    ASSERT_TRUE(service->probe.finished.front().reply);
    EXPECT_TRUE(std::get<Stopped>(*service->probe.finished.front().reply).clean);
    EXPECT_FALSE(scenario.serviceBindings->reserve(*scenario.ids, entity, scenario.service, scenario.receiver));
    const std::lock_guard lock(wire->mutex);
    ASSERT_EQ(wire->frames.size(), 6u);
    Header stop;
    ASSERT_EQ(codec::readHeader(wire->frames[4].frame.view(), stop), codec::Error::None);
    EXPECT_EQ(stop.type, MessageType::StopStream);
    const bool firstControlBusinessFrame = stop.sequence == 3u;
    EXPECT_TRUE(firstControlBusinessFrame);
}

TEST(PipeLifetime, StopUnboundOnPermitLoss)
{
    stopOnHealthLoss(false);
    stopOnHealthLoss(true);

    FakeNetwork network;
    Scenario scenario([&network](Channel channel) { return network.create(channel); });
    auto [watchdog, health] = scenario.open(pairs[2]);
    const bool hasWatchdog = watchdog != nullptr;
    ASSERT_TRUE(hasWatchdog);
    ASSERT_TRUE(scenario.prepareControl());
    EntityKey entity{};
    entity.fill('f');
    ASSERT_TRUE(scenario.serviceBindings->reserve(*scenario.ids, entity, scenario.service, scenario.receiver));
    ASSERT_EQ(health->session.registerReceiver().result, SubmitResult::Queued);
    ASSERT_TRUE(scenario.until([&] { return health->probe.finished.size() == 1; }));
    auto [service, receiver] = scenario.open(pairs[4]);
    const bool hasService = service != nullptr;
    ASSERT_TRUE(hasService);
    ASSERT_EQ(service->session.bindStream().result, SubmitResult::Queued);
    ASSERT_TRUE(scenario.until([&] {
        return service->probe.lease->permitsInput() && receiver->probe.lease->permitsInput();
    }));
    ASSERT_TRUE(scenario.closePair(*watchdog, *health, 1, 1, 1));
    checkSnapshots(scenario, *service, *receiver, service->probe.lease->receiverSessionId());
    EXPECT_EQ(service->probe.invalidated, 0u);
    EXPECT_EQ(receiver->probe.invalidated, 0u);
    EXPECT_EQ(service->probe.finished.size(), 1u);
}

TEST(PipeSession, RegistrationLifecycle)
{
    FakeNetwork network;
    runFiveChannels([&network](Channel channel) { return network.create(channel); }, true);
}

} // namespace motedeck::ipc::test

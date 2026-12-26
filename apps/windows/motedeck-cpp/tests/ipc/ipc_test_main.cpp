#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <string_view>
#include <utility>

namespace motedeck::ipc::test {
void registerCountControl();
void registerRngControl();
}

namespace {

constexpr std::string_view outputProbeArgument = "--motedeck-ipc-output-probe";
constexpr std::string_view countControlArgument = "--motedeck-ipc-count-control";
constexpr std::string_view rngControlArgument = "--motedeck-ipc-rng-control";
constexpr std::string_view streamArgumentPrefix = "--gtest_stream_result_to=";

bool isolateStandaloneTest()
{
    // The test entry and GoogleTest use the same CRT environment. Avoid both
    // filtering the only test out and writing an inherited shard status file.
    constexpr const char* shardVariables[]{
        "GTEST_TOTAL_SHARDS", "GTEST_SHARD_INDEX", "GTEST_SHARD_STATUS_FILE",
    };
    for (const auto* name : shardVariables) {
        std::size_t length{};
        if (getenv_s(&length, nullptr, 0, name) != 0) { return false; }
        if (length != 0 && _putenv_s(name, "") != 0) { return false; }
    }
    return true;
}

enum class ProbeCheck { None, Pointer = 1, Iterator = 2, Number = 3, Content = 4 };
thread_local ProbeCheck activeProbeCheck = ProbeCheck::None;

class ProbeLocation final {
public:
    explicit ProbeLocation(ProbeCheck check) noexcept : previous_(std::exchange(activeProbeCheck, check)) {}
    ~ProbeLocation() { activeProbeCheck = previous_; }
    ProbeLocation(const ProbeLocation&) = delete;
    ProbeLocation& operator=(const ProbeLocation&) = delete;
private:
    ProbeCheck previous_;
};

class RestrictedListener final : public testing::EmptyTestEventListener {
public:
    void OnTestStart(const testing::TestInfo& info) override
    {
        const std::lock_guard lock(mutex_);
        current_ = &info;
        std::printf("[ RUN      ] %s.%s\n", info.test_suite_name(), info.name());
    }

    void OnTestPartResult(const testing::TestPartResult& result) override
    {
        if (!result.failed()) { return; }
        const std::lock_guard lock(mutex_);
        const auto* suite = current_ ? current_->test_suite_name() : "OutsideTest";
        const auto* name = current_ ? current_->name() : "Failure";
        const auto sourceLine = result.line_number();
        const auto check = activeProbeCheck == ProbeCheck::None
            ? (sourceLine > 0 ? sourceLine : 0) : static_cast<int>(activeProbeCheck);
        std::printf("[ CHECK FAILED ] %s.%s check=%d fatal=%d\n", suite, name, check,
                    result.fatally_failed() ? 1 : 0);
    }

    void OnTestEnd(const testing::TestInfo& info) override
    {
        const std::lock_guard lock(mutex_);
        const auto& result = *info.result();
        const auto* status = result.Failed() ? "[  FAILED  ]" : result.Skipped() ? "[  SKIPPED ]" : "[       OK ]";
        std::printf("%s %s.%s\n", status, info.test_suite_name(), info.name());
        current_ = nullptr;
    }

    void OnTestIterationEnd(const testing::UnitTest& tests, int iteration) override
    {
        const std::lock_guard lock(mutex_);
        std::printf("[ SUMMARY  ] iteration=%d passed=%d failed=%d skipped=%d\n", iteration + 1,
                    tests.successful_test_count(), tests.failed_test_count(), tests.skipped_test_count());
    }

private:
    std::mutex mutex_;
    const testing::TestInfo* current_{};
};

class RestrictedFailure final : public testing::Test {
private:
    void TestBody() override
    {
        const std::array<std::uint8_t, 2> fixture{0, 1};
        const auto* first = &fixture[0];
        const auto* second = &fixture[1];
        const bool samePointer = first == second;
        {
            const ProbeLocation location(ProbeCheck::Pointer);
            EXPECT_TRUE(samePointer);
        }

        const bool sameIterator = fixture.begin() == fixture.end();
        {
            const ProbeLocation location(ProbeCheck::Iterator);
            EXPECT_TRUE(sameIterator);
        }

        constexpr std::uint64_t originalNumber = 0x6caef24953ad21f3;
        const bool sameNumber = originalNumber == 0;
        {
            const ProbeLocation location(ProbeCheck::Number);
            EXPECT_TRUE(sameNumber);
        }

        constexpr std::string_view marker = "motedeck-ipc-output-probe-private-marker";
        constexpr std::string_view mismatchedMarker = "motedeck-ipc-output-probe-private-markex";
        static_assert(marker.size() == mismatchedMarker.size());
        const bool matchesContent = marker == mismatchedMarker;
        const ProbeLocation location(ProbeCheck::Content);
        ASSERT_TRUE(matchesContent);
    }
};

void registerOutputProbe()
{
    testing::RegisterTest("IpcOutputProbe", "RestrictedFailure", nullptr, nullptr, __FILE__, __LINE__,
        []() -> testing::Test* { return new RestrictedFailure; });
}

} // namespace

int main(int argc, char** argv)
{
    bool outputProbe = false;
    bool countControl = false;
    bool rngControl = false;
    bool streamsResults = !GTEST_FLAG_GET(stream_result_to).empty();
    for (int i = 1; i < argc; ++i) {
        const std::string_view argument = argv[i];
        outputProbe = outputProbe || argument == outputProbeArgument;
        countControl = countControl || argument == countControlArgument;
        rngControl = rngControl || argument == rngControlArgument;
        streamsResults = streamsResults || (argument.rfind(streamArgumentPrefix, 0) == 0
            && argument.size() > streamArgumentPrefix.size());
    }
    if (streamsResults) {
        std::puts("[ ARGUMENT FAILED ]");
        return 2;
    }
    const bool standalone = outputProbe || countControl || rngControl;
    if (standalone) {
        if (argc != 2 || !isolateStandaloneTest()) {
            std::puts("[ ARGUMENT FAILED ]");
            return 2;
        }
        argc = 1;
        argv[1] = nullptr;
    }
    testing::InitGoogleTest(&argc, argv);
    auto& listeners = testing::UnitTest::GetInstance()->listeners();
    delete listeners.Release(listeners.default_result_printer());
    if (auto* generator = listeners.default_xml_generator()) { delete listeners.Release(generator); }
    listeners.Append(new RestrictedListener);
    if (standalone) {
        GTEST_FLAG_SET(repeat, 1);
        GTEST_FLAG_SET(list_tests, false);
        GTEST_FLAG_SET(throw_on_failure, false);
        GTEST_FLAG_SET(break_on_failure, false);
    }
    if (outputProbe) {
        registerOutputProbe();
        GTEST_FLAG_SET(filter, "IpcOutputProbe.RestrictedFailure");
    } else if (countControl) {
        motedeck::ipc::test::registerCountControl();
        GTEST_FLAG_SET(filter, "IpcCountControl.StableSampling");
    } else if (rngControl) {
        motedeck::ipc::test::registerRngControl();
        GTEST_FLAG_SET(filter, "IpcRngControl.ProcessInitialization");
    }
    const auto result = RUN_ALL_TESTS();
    const auto& tests = *testing::UnitTest::GetInstance();
    if (standalone && (tests.test_to_run_count() != 1 || tests.skipped_test_count() != 0)) {
        std::puts("[ PROBE FAILED ]");
        return 2;
    }
    return result;
}

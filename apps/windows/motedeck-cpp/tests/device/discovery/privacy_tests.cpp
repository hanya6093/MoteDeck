#include "fixtures.h"
#include "privacy_process.h"

#include <gtest/gtest.h>
#include <QXmlStreamReader>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <Windows.h>

#include <array>
#include <cstdio>
#include <fstream>

namespace motedeck::device::test {
namespace {

constexpr std::string_view stdoutMark = "MD012-STDOUT-WITNESS";
constexpr std::string_view stderrMark = "MD012-STDERR-WITNESS";
constexpr std::string_view debugAnsiMark = "MD012-DEBUG-A-WITNESS";
constexpr std::string_view debugWideMark = "MD012-DEBUG-W-WITNESS";
constexpr std::string_view xmlMark = "MD012-XML-WITNESS";
constexpr std::string_view scenarioMark = "MD012-M3-SCENARIO-A";
constexpr std::string_view failureValue = "Value of: result.status == PollStatus::Success";

constexpr auto syntheticAddress = "00:07:09:12:21:32";
constexpr auto syntheticEndpoint = "Fixture<ENDPOINT>&012";
constexpr auto syntheticPath = R"(\\?\FixturePath012<opaque>&body)";
constexpr std::string_view syntheticName = "Fixture <NAME>&012";
constexpr auto syntheticLabel = "5c9c4c";
constexpr std::array<std::string_view, 10> sensitive{
    syntheticAddress, syntheticEndpoint, syntheticPath, syntheticName, ScriptedSource::unexpectedError, syntheticLabel,
    keyA, keyB, containerA, containerB
};

struct SyntheticInput {
    const char* container;
    const char* address;
    const char* endpoint;
    const char* path;
    const char* key;
    const char* label;
    std::string_view name;
};

PairedBatch projectPrivacyInput()
{
    constexpr SyntheticInput a{
        containerA, syntheticAddress, syntheticEndpoint, syntheticPath, keyA, syntheticLabel, {}
    };
    constexpr SyntheticInput b{
        containerB, syntheticAddress, syntheticEndpoint, syntheticPath, keyB, syntheticLabel, syntheticName
    };
    const auto secondEndpoint = std::string_view(a.endpoint) == b.endpoint ? 1U : 2U;
    return {record(a.container, chromecast, 1),
            record(b.container, std::u16string(b.name.begin(), b.name.end()), secondEndpoint)};
}


class PrivacyDirectory {
public:
    PrivacyDirectory()
    {
        std::error_code error;
        const auto base = std::filesystem::current_path(error);
        if (!error) {
            m_path = base / (L"discovery-privacy-" + std::to_wstring(GetCurrentProcessId())
                             + L"-" + std::to_wstring(GetTickCount64()));
            m_owned = std::filesystem::create_directory(m_path, error);
        }
    }

    ~PrivacyDirectory() { remove(); }

    const std::filesystem::path& path() const noexcept { return m_path; }
    bool created() const noexcept { return m_owned; }

    bool remove() noexcept
    {
        try {
            std::error_code error;
            if (m_owned) {
                std::filesystem::remove_all(m_path, error);
                if (!error) {
                    m_owned = false;
                }
            }
            return !error && !std::filesystem::exists(m_path, error) && !error;
        } catch (...) {
            return false;
        }
    }

private:
    std::filesystem::path m_path;
    bool m_owned = false;
};

std::string foldAscii(std::string_view value)
{
    std::string result(value);
    for (auto& character : result) {
        if (character >= 'A' && character <= 'Z') {
            character += 'a' - 'A';
        }
    }
    return result;
}

std::string escapeXml(std::string_view value)
{
    std::string result;
    for (const auto character : value) {
        switch (character) {
        case '&': result += "&amp;"; break;
        case '<': result += "&lt;"; break;
        case '>': result += "&gt;"; break;
        case '"': result += "&quot;"; break;
        case '\'': result += "&apos;"; break;
        default: result.push_back(character); break;
        }
    }
    return result;
}

std::string utf16(std::string_view value, bool bigEndian)
{
    std::string result;
    result.reserve(value.size() * 2);
    for (const auto character : value) {
        if (bigEndian) {
            result.push_back('\0');
        }
        result.push_back(character);
        if (!bigEndian) {
            result.push_back('\0');
        }
    }
    return result;
}

bool containsMarker(std::string_view folded, std::string_view marker)
{
    for (const auto& form : {foldAscii(marker), escapeXml(foldAscii(marker))}) {
        if (folded.find(form) != std::string_view::npos
            || folded.find(utf16(form, false)) != std::string_view::npos
            || folded.find(utf16(form, true)) != std::string_view::npos) {
            return true;
        }
    }
    return false;
}

void checkChannel(std::string_view bytes, std::size_t channel)
{
    SCOPED_TRACE(channel);
    const auto folded = foldAscii(bytes);
    std::size_t hits = 0;
    for (const auto marker : sensitive) {
        hits += containsMarker(folded, marker) ? 1U : 0U;
        auto escaped = escapeXml(marker);
        for (auto& character : escaped) {
            if (character >= 'a' && character <= 'z') {
                character -= 'a' - 'A';
            }
        }
        for (const auto& variant : {std::string(marker), escaped, utf16(escaped, false), utf16(escaped, true)}) {
            auto positive = folded;
            positive.append(variant);
            EXPECT_TRUE(containsMarker(foldAscii(positive), marker));
        }
    }
    EXPECT_EQ(hits, 0U);
}

std::size_t occurrences(std::string_view text, std::string_view needle) noexcept
{
    std::size_t count = 0;
    std::size_t position = 0;
    while ((position = text.find(needle, position)) != std::string_view::npos) {
        ++count;
        position += needle.size();
    }
    return count;
}

bool expectedXml(std::string_view report, std::string& decoded)
{
    QXmlStreamReader reader(QByteArray::fromRawData(report.data(), static_cast<int>(report.size())));
    unsigned roots = 0;
    unsigned suites = 0;
    unsigned cases = 0;
    unsigned failures = 0;
    unsigned mark = 0;
    unsigned depth = 0;
    while (!reader.atEnd()) {
        reader.readNext();
        if (reader.isEndElement()) {
            --depth;
        } else if (reader.isCharacters()) {
            decoded.append(reader.text().toString().toUtf8().constData());
        } else if (reader.isStartElement()) {
            ++depth;
            const auto name = reader.name();
            const auto attributes = reader.attributes();
            for (const auto& attribute : attributes) {
                decoded.append(attribute.value().toString().toUtf8().constData());
            }
            if (name == QStringLiteral("testsuites") && depth == 1
                && attributes.value(QStringLiteral("tests")) == QStringLiteral("1")
                && attributes.value(QStringLiteral("failures")) == QStringLiteral("1")) {
                ++roots;
            } else if (name == QStringLiteral("testsuite") && depth == 2
                       && attributes.value(QStringLiteral("name")) == QStringLiteral("OutputPrivacy")
                       && attributes.value(QStringLiteral("tests")) == QStringLiteral("1")
                       && attributes.value(QStringLiteral("failures")) == QStringLiteral("1")) {
                ++suites;
            } else if (name == QStringLiteral("testcase") && depth == 3
                       && attributes.value(QStringLiteral("name")) == QStringLiteral("SyntheticFailure")) {
                ++cases;
            } else if (name == QStringLiteral("failure") && depth == 4) {
                const auto message = attributes.value(QStringLiteral("message")).toString().toUtf8().toStdString();
                if (message.find(scenarioMark) == std::string::npos
                    || message.find(failureValue) == std::string::npos) {
                    return false;
                }
                ++failures;
            } else if (name == QStringLiteral("property") && depth == 5
                       && attributes.value(QStringLiteral("name")) == QStringLiteral("privacy_witness")
                       && attributes.value(QStringLiteral("value")) == QStringLiteral("MD012-XML-WITNESS")) {
                ++mark;
            } else if (name != QStringLiteral("properties") || depth != 4) {
                return false;
            }
        }
    }
    return !reader.hasError() && depth == 0 && roots == 1 && suites == 1 && cases == 1 && failures == 1 && mark == 1;
}

bool readPrivacyReport(const std::filesystem::path& directory, std::string& report)
{
    std::error_code error;
    std::filesystem::directory_iterator entry(directory, error);
    const std::filesystem::directory_iterator end;
    if (error || entry == end || entry->path().filename() != privacyReport
        || !entry->is_regular_file(error) || error) {
        return false;
    }
    const auto reportPath = entry->path();
    entry.increment(error);
    if (error || entry != end) {
        return false;
    }
    const auto bytes = std::filesystem::file_size(reportPath, error);
    if (error || bytes > captureLimit) {
        return false;
    }
    std::ifstream input(reportPath, std::ios::binary);
    if (!input) {
        return false;
    }
    report.resize(static_cast<std::size_t>(bytes));
    input.read(report.data(), static_cast<std::streamsize>(report.size()));
    return input.good() && input.peek() == std::ifstream::traits_type::eof() && !input.bad();
}

void checkPrivacyChild()
{
    PrivacyDirectory directory;
    ASSERT_TRUE(directory.created());
    const auto capture = capturePrivacyChild(directory.path(), PrivacyChild::Failure);
    ASSERT_TRUE(capture.cleanupConfirmed);
    ASSERT_EQ(capture.step, CaptureStep::Complete);
    ASSERT_EQ(capture.exitCode, 1U);
    ASSERT_EQ(capture.firstChanceCppExceptions, 1U);
    ::testing::Test::RecordProperty("privacy_cpp_first_chance", static_cast<int>(capture.firstChanceCppExceptions));
    EXPECT_EQ(occurrences(capture.output, stdoutMark), 1U);
    EXPECT_EQ(occurrences(capture.output, failureValue), 1U);
    EXPECT_EQ(occurrences(capture.output, scenarioMark), 1U);
    EXPECT_EQ(occurrences(capture.output, "[  FAILED  ] OutputPrivacy.SyntheticFailure"), 2U);
    EXPECT_EQ(occurrences(capture.error, stderrMark), 1U);
    EXPECT_EQ(occurrences(capture.debugAnsi, debugAnsiMark), 1U);
    auto wide = utf16(debugWideMark, false);
    wide.append(" \0\x2d\x4e", 4);
    EXPECT_EQ(occurrences(capture.debugWide, wide), 1U);

    std::string report;
    ASSERT_TRUE(readPrivacyReport(directory.path(), report)) << "Privacy report could not be read";
    std::string decoded;
    EXPECT_TRUE(expectedXml(report, decoded));
    EXPECT_EQ(occurrences(report, xmlMark), 1U);

    std::size_t channel = 0;
    for (const auto bytes : {std::string_view(capture.output), std::string_view(capture.error),
                             std::string_view(capture.debugAnsi), std::string_view(capture.debugWide),
                             std::string_view(report), std::string_view(decoded)}) {
        checkChannel(bytes, ++channel);
    }
    EXPECT_TRUE(directory.remove());
}

void writeOversizedOutput() noexcept
{
    std::array<char, 8192> chunk;
    chunk.fill('Z');
    std::fputs(stderrMark.data(), stderr);
    std::fflush(stderr);
    const auto output = GetStdHandle(STD_OUTPUT_HANDLE);
    std::size_t total = 0;
    while (total <= captureLimit) {
        DWORD written = 0;
        if (!WriteFile(output, chunk.data(), static_cast<DWORD>(chunk.size()), &written, nullptr) || written == 0) {
            return;
        }
        total += written;
    }
}

void checkOversizedCapture()
{
    PrivacyDirectory directory;
    ASSERT_TRUE(directory.created());
    std::string report;
    EXPECT_FALSE(readPrivacyReport(directory.path() / L"missing", report));
    EXPECT_FALSE(readPrivacyReport(directory.path(), report));
    const auto capture = capturePrivacyChild(directory.path(), PrivacyChild::OversizedOutput);
    EXPECT_EQ(capture.step, CaptureStep::Drain);
    EXPECT_TRUE(capture.outputTruncated);
    EXPECT_FALSE(capture.errorTruncated);
    EXPECT_EQ(capture.output.size(), captureLimit);
    EXPECT_EQ(occurrences(capture.error, stderrMark), 1U);
    EXPECT_TRUE(capture.cleanupConfirmed);
    ::testing::Test::RecordProperty("privacy_overflow_retained_bytes", static_cast<int>(capture.output.size()));
    EXPECT_TRUE(directory.remove());
}

TEST(OutputPrivacy, SyntheticFailure)
{
    const auto scenario = privacyChildScenario();
    if (scenario != PrivacyChild::None) {
        SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
    }
    if (scenario == PrivacyChild::OversizedOutput) {
        writeOversizedOutput();
        return;
    }
    if (scenario == PrivacyChild::Failure) {
        std::puts(stdoutMark.data());
        std::fputs(stderrMark.data(), stderr);
        std::fflush(stderr);
        OutputDebugStringA(debugAnsiMark.data());
        OutputDebugStringW(L"MD012-DEBUG-W-WITNESS 中");
        RecordProperty("privacy_witness", xmlMark.data());
    }

    Harness harness;
    ASSERT_EQ(harness.refresh(PairedBatch{record()}).status, PollStatus::Success);
    ASSERT_EQ(harness.catalog.view().rows().size(), 1U);
    EXPECT_TRUE(matchesRow(harness.catalog.view().rows()[0], keyA, nameBit(NameClass::Chromecast),
                           Link::Connected));
    const auto oldRound = *harness.catalog.view().round();
    const auto result = harness.refresh(projectPrivacyInput());
    ASSERT_EQ(result.status, PollStatus::Failure);
    ASSERT_TRUE(isFailure(result.failure, Step::Match, Reason::IdentityConflict));
    ASSERT_EQ(result.cleanup.state, CleanupState::Confirmed);
    ASSERT_FALSE(result.cleanup.cleanupFailed);
    ASSERT_EQ(harness.catalog.view().phase(), CatalogPhase::Failed);
    ASSERT_FALSE(harness.catalog.view().round().has_value());
    ASSERT_TRUE(isFailure(harness.catalog.checkChoice(oldRound, profile, {keyA}),
                          Step::Request, Reason::Stale));
    ASSERT_EQ(harness.source->reads, 2);
    ASSERT_EQ(harness.catalog.poll().status, PollStatus::Idle);
    ASSERT_EQ(harness.catalog.close().status, CloseStatus::Closing);
    ASSERT_EQ(harness.catalog.waitClosed().status, WaitStatus::ClosedConfirmed);

    if (scenario == PrivacyChild::Failure) {
        Harness throwing;
        throwing.source->throwsUnexpected = true;
        const auto converted = throwing.refresh(PairedBatch{});
        ASSERT_EQ(converted.status, PollStatus::Failure);
        ASSERT_TRUE(isFailure(converted.failure, Step::ReadPaired, Reason::Unexpected));
        ASSERT_EQ(converted.cleanup.state, CleanupState::Confirmed);
        ASSERT_EQ(throwing.source->reads, 1);
        ASSERT_EQ(throwing.catalog.close().status, CloseStatus::Closing);
        ASSERT_EQ(throwing.catalog.waitClosed().status, WaitStatus::ClosedConfirmed);
        EXPECT_TRUE(result.status == PollStatus::Success) << scenarioMark;
        return;
    }

    try {
        checkPrivacyChild();
        checkOversizedCapture();
    } catch (...) {
        FAIL() << "Privacy capture setup or file inspection failed";
    }
}

} // namespace
} // namespace motedeck::device::test

#include "inventory_fixture.h"

#include "../discovery/privacy_process.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QXmlStreamReader>
#include <gtest/gtest.h>

#include <cstdio>

namespace motedeck::device::test {
namespace {

constexpr auto stdoutMark = "MD012-C-STDOUT-WITNESS";
constexpr auto stderrMark = "MD012-C-STDERR-WITNESS";
constexpr auto ansiMark = "MD012-C-DEBUG-A-WITNESS";
constexpr auto wideMark = "MD012-C-DEBUG-W-WITNESS";
constexpr auto xmlMark = "MD012-C-XML-WITNESS";
constexpr auto scenarioMark = "MD012-M3-SCENARIO-C";
constexpr auto failureMark = "Value of: result.status == PollStatus::Success";
constexpr std::array<std::string_view, 11> secrets{
    keyA, keyB, containerA, containerB, "5c9c4c", "7f08b0", "00:07:09:12:21:33",
    "private<interface-A>&C", "private<interface-B>&C", "Synthetic endpoint 012C", "Offline synthetic paired exception"
};

std::string encodeWide(std::string_view input, bool bigEndian)
{
    std::string output;
    for (const auto value : input) {
        output.push_back(bigEndian ? '\0' : value);
        output.push_back(bigEndian ? value : '\0');
    }
    return output;
}

std::string asciiFold(std::string_view value)
{
    std::string folded(value);
    for (auto& unit : folded) {
        if (unit >= 'A' && unit <= 'Z') {
            unit += 'a' - 'A';
        }
    }
    return folded;
}

bool hasSecret(std::string_view content, std::string_view secret)
{
    const auto folded = asciiFold(content);
    const auto marker = asciiFold(secret);
    return folded.find(marker) != std::string::npos
        || folded.find(encodeWide(marker, false)) != std::string::npos
        || folded.find(encodeWide(marker, true)) != std::string::npos;
}

std::size_t occurrences(std::string_view text, std::string_view marker)
{
    std::size_t count = 0;
    for (auto pos = text.find(marker); pos != text.npos; pos = text.find(marker, pos + marker.size())) {
        ++count;
    }
    return count;
}

struct XmlWitness {
    int cases = 0;
    int failures = 0;
    int witnesses = 0;
    bool wellFormed = false;
    bool expectedCase = false;
    bool expectedAssertion = false;
    std::string decoded;
};

XmlWitness inspectXml(const QByteArray& report)
{
    XmlWitness result;
    QXmlStreamReader xml(report);
    while (!xml.atEnd()) {
        xml.readNext();
        if (xml.isStartElement()) {
            for (const auto& attribute : xml.attributes()) {
                result.decoded += attribute.value().toString().toUtf8().toStdString();
                result.decoded += '\n';
            }
            if (xml.name() == QStringLiteral("testcase")) {
                ++result.cases;
                result.expectedCase = xml.attributes().value(QStringLiteral("name")) == QStringLiteral("SyntheticFailure");
            } else if (xml.name() == QStringLiteral("failure")) {
                ++result.failures;
                const auto message = xml.attributes().value(QStringLiteral("message")).toString().toStdString();
                result.expectedAssertion = occurrences(message, scenarioMark) == 1
                    && occurrences(message, failureMark) == 1;
            } else if (xml.name() == QStringLiteral("property")
                       && xml.attributes().value(QStringLiteral("value")) == QString::fromLatin1(xmlMark)) {
                ++result.witnesses;
            }
        } else if (xml.isCharacters()) {
            result.decoded += xml.text().toString().toUtf8().toStdString();
        }
    }
    result.wellFormed = !xml.hasError();
    return result;
}

void checkCapture()
{
    QTemporaryDir root(QDir::currentPath() + QStringLiteral("/inventory-privacy-XXXXXX"));
    ASSERT_TRUE(root.isValid());
    const auto capture = capturePrivacyChild(std::filesystem::path(root.path().toStdWString()), PrivacyChild::Failure);
    ASSERT_TRUE(capture.cleanupConfirmed);
    ASSERT_EQ(capture.step, CaptureStep::Complete);
    ASSERT_EQ(capture.exitCode, 1U);
    EXPECT_FALSE(capture.outputTruncated || capture.errorTruncated);
    EXPECT_EQ(occurrences(capture.output, stdoutMark), 1U);
    EXPECT_EQ(occurrences(capture.output, scenarioMark), 1U);
    EXPECT_EQ(occurrences(capture.output, failureMark), 1U);
    EXPECT_EQ(occurrences(capture.output, "[  FAILED  ] OutputPrivacy.SyntheticFailure"), 2U);
    EXPECT_EQ(occurrences(capture.error, stderrMark), 1U);
    EXPECT_EQ(occurrences(capture.debugAnsi, ansiMark), 1U);
    auto wide = encodeWide(wideMark, false);
    wide.append(" \0\x2d\x4e", 4);
    EXPECT_EQ(occurrences(capture.debugWide, wide), 1U);

    QFile report(root.filePath(QStringLiteral("report.xml")));
    ASSERT_TRUE(report.open(QIODevice::ReadOnly));
    const auto bytes = report.read(static_cast<qint64>(captureLimit + 1));
    ASSERT_TRUE(report.atEnd() && bytes.size() > 0 && static_cast<std::size_t>(bytes.size()) <= captureLimit);
    report.close();
    const auto contents = QDir(root.path()).entryList(QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot);
    EXPECT_TRUE(contents.size() == 1 && contents.front() == QStringLiteral("report.xml"));
    const auto xml = inspectXml(bytes);
    EXPECT_TRUE(xml.wellFormed && xml.expectedCase && xml.expectedAssertion);
    EXPECT_EQ(xml.cases, 1);
    EXPECT_EQ(xml.failures, 1);
    EXPECT_EQ(xml.witnesses, 1);
    const std::string_view rawXml(bytes.constData(), static_cast<std::size_t>(bytes.size()));
    for (std::size_t marker = 0; marker < secrets.size(); ++marker) {
        SCOPED_TRACE(marker);
        const auto secret = secrets[marker];
        EXPECT_TRUE(hasSecret(secret, secret));
        EXPECT_TRUE(hasSecret(encodeWide(secret, false), secret));
        EXPECT_TRUE(hasSecret(encodeWide(secret, true), secret));
        const auto escaped = QString::fromLatin1(secret.data(), static_cast<int>(secret.size())).toHtmlEscaped().toUtf8();
        const auto witness = inspectXml(QByteArray("<witness value=\"") + escaped + "\"/>");
        EXPECT_TRUE(witness.wellFormed && hasSecret(witness.decoded, secret));
        std::size_t channel = 0;
        for (const auto stream : {std::string_view(capture.output), std::string_view(capture.error),
                                 std::string_view(capture.debugAnsi), std::string_view(capture.debugWide),
                                 rawXml, std::string_view(xml.decoded)}) {
            SCOPED_TRACE(++channel);
            EXPECT_FALSE(hasSecret(stream, secret));
        }
    }
    EXPECT_TRUE(root.remove());
}

TEST(OutputPrivacy, SyntheticFailure)
{
    const auto child = privacyChildScenario();
    if (child == PrivacyChild::Failure) {
        SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
        std::puts(stdoutMark);
        std::fputs(stderrMark, stderr);
        std::fflush(stderr);
        OutputDebugStringA(ansiMark);
        OutputDebugStringW(L"MD012-C-DEBUG-W-WITNESS 中");
        RecordProperty("privacy_witness", xmlMark);
    }
    InventoryHarness harness;
    harness.source->setRows({record(), record(containerB, googleTV, 2)});
    ASSERT_EQ(harness.inspect().status, PollStatus::Success);

    harness.source->throwsUnexpected = true;
    harness.source->setRows({});
    ASSERT_TRUE(isFailure(harness.inspect().failure, Step::ReadPaired, Reason::Unexpected));
    harness.source->throwsUnexpected = false;
    harness.source->setRows({record(), record(containerB, googleTV, 2)});
    harness.api->entries = {
        {L"private<interface-A>&C 00:07:09:12:21:33 Synthetic endpoint 012C", 1, hidContainerA},
        {L"private<interface-B>&C 5c9c4c 7f08b0", 1, hidContainerB}
    };
    const auto result = harness.inspect();
    ASSERT_TRUE(isFailure(result.failure, Step::Container, Reason::IdentityConflict));
    ASSERT_FALSE(result.value);
    ASSERT_EQ(result.cleanup.state, CleanupState::Confirmed);
    ASSERT_EQ(harness.api->modelReads, 1);
    ASSERT_EQ(harness.api->created, harness.api->destroyed);
    harness.query.close();
    ASSERT_EQ(harness.query.waitClosed().status, WaitStatus::ClosedConfirmed);
    if (child == PrivacyChild::Failure) {
        EXPECT_TRUE(result.status == PollStatus::Success) << scenarioMark;
        return;
    }
    ASSERT_EQ(child, PrivacyChild::None);
    checkCapture();
}

} // namespace
} // namespace motedeck::device::test

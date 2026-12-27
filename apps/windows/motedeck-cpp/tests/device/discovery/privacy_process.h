#pragma once

#include <cstddef>
#include <filesystem>
#include <string>

namespace motedeck::device::test {

inline constexpr auto childMarker = L"MOTEDECK_DISCOVERY_PRIVACY_CHILD";
inline constexpr auto privacyReport = L"report.xml";
inline constexpr std::size_t captureLimit = 1024 * 1024;

enum class CaptureStep { Setup, Create, Run, Drain, Complete };
enum class PrivacyChild { None, Failure, OversizedOutput };

struct ProcessCapture {
    CaptureStep step = CaptureStep::Setup;
    unsigned exitCode = 0;
    bool cleanupConfirmed = false;
    bool outputTruncated = false;
    bool errorTruncated = false;
    unsigned firstChanceCppExceptions = 0;
    std::string output;
    std::string error;
    std::string debugAnsi;
    std::string debugWide;
};

ProcessCapture capturePrivacyChild(const std::filesystem::path& directory, PrivacyChild scenario);
PrivacyChild privacyChildScenario() noexcept;

} // namespace motedeck::device::test

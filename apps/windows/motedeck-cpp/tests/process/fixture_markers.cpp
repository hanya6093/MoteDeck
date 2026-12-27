#include "process/fixture.h"

#include <QMessageLogger>

#include <atomic>

namespace motedeck::process::test {

void recordPhase(PhaseEvidence& phase) noexcept
{
    static std::atomic<unsigned> sequence{0};
    ++phase.count;
    phase.sequence = sequence.fetch_add(1, std::memory_order_relaxed) + 1;
    phase.thread = ::GetCurrentThreadId();
}

std::string streamMarker(ProcessRole role, Stream stream, WritePath path)
{
    std::string marker = "process-fixture.";
    marker += processRoleName(role);
    marker += stream == Stream::Output ? ".stdout" : ".stderr";
    marker += path == WritePath::System ? ".win32\n" : ".crt\n";
    return marker;
}

bool containsMarker(std::string_view bytes)
{
    for (const std::string_view marker : kSensitiveMarkers) {
        if (bytes.find(marker) != std::string_view::npos) {
            return true;
        }
        std::string wide;
        for (const char character : marker) {
            wide.push_back(character);
            wide.push_back('\0');
        }
        if (bytes.find(wide) != std::string_view::npos) {
            return true;
        }
    }
    return false;
}

void syntheticWarning()
{
    QMessageLogger(kSensitiveMarkers[2], 39, kSensitiveMarkers[3]).warning(
        "%s %s %s %s %s", kSensitiveMarkers[0], kSensitiveMarkers[1], kSensitiveMarkers[2],
        kSensitiveMarkers[3], kSensitiveMarkers[4]);
}

} // namespace motedeck::process::test

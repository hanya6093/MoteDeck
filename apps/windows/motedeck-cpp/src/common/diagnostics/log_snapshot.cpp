#include "common/diagnostics/log_snapshot.h"
#include "common/diagnostics/local_destination.h"

#include <algorithm>
#include <iterator>
#include <set>
#include <utility>

#include "common/diagnostics/snapshot_data.h"

namespace motedeck::diagnostics {

LogReader::LogReader(std::unique_ptr<LogPlatform> platform, std::shared_ptr<FlushCoordinator> coordinator)
    : platform_(std::move(platform)), coordinator_(std::move(coordinator))
{
    try {
        probe_ = std::make_unique<detail::SnapshotProbe>();
    } catch (...) {
        probe_.reset();
    }
}

LogReader::~LogReader() = default;

LogLocation LogReader::location()
{
    const std::lock_guard lock{calls_};
    try {
        if (platform_) {
            return platform_->location();
        }
    } catch (...) {
        return {};
    }
    return {};
}

FaultReport LogReader::faultReport(RoleSet roles, CancelFlag stop)
{
    const std::lock_guard lock{calls_};
    if (!roles.valid()) {
        return {ReadStatus::InvalidSelection};
    }
    if (!platform_) {
        return detail::cancelled(stop) ? FaultReport{ReadStatus::Cancelled} : FaultReport{ReadStatus::ReadFailed, true};
    }
    try {
        auto snapshot = detail::collectSnapshot(*platform_, coordinator_, probe_.get(), roles, stop);
        if (snapshot.cancelled) {
            return {ReadStatus::Cancelled};
        }
        if (!snapshot.hasRecords()) {
            return {snapshot.incomplete ? ReadStatus::ReadFailed : ReadStatus::NoLogs, snapshot.incomplete, snapshot.refresh};
        }
        FaultReport report{ReadStatus::Ready, snapshot.incomplete, snapshot.refresh};
        std::array<detail::FaultBook, kProcessRoles.size()> books;
        std::array<std::set<std::pair<std::uint64_t, std::uint64_t>>, kProcessRoles.size()> seen;
        for (auto& file : snapshot.files) {
            const auto index = static_cast<std::size_t>(file.role);
            auto& keys = seen[index];
            if (!file.retained.empty()) {
                for (const auto& incident : file.retained) {
                    for (const auto& record : incident.records) {
                        keys.emplace(record.position.runId, record.position.sequence);
                    }
                }
                books[index].replace(std::move(file.retained));
            }
            for (const auto& record : file.records) {
                if (record.retention || record.event.kind == EventKind::Retained) {
                    continue;
                }
                if (keys.emplace(record.position.runId, record.position.sequence).second) {
                    if (record.faultCount) {
                        report.incomplete |= !books[index].applyCounts(record);
                    } else {
                        books[index].observe(record);
                    }
                }
            }
            if (file.discarded != 0 || file.truncated) {
                books[index].reportKnownLoss();
            }
        }
        for (const auto& book : books) {
            auto groups = book.view();
            for (const auto& item : groups) {
                report.incomplete |= item.countIncomplete || item.omitted != 0;
            }
            report.groups.insert(report.groups.end(), std::make_move_iterator(groups.begin()), std::make_move_iterator(groups.end()));
        }
        detail::addCorrelations(snapshot, report);
        return report;
    } catch (...) {
        return {ReadStatus::ReadFailed, true};
    }
}

ExportResult LogReader::exportZip(const ExportRequest& request)
{
    const std::lock_guard lock{calls_};
    if (!request.roles.valid()) {
        return {ExportStatus::InvalidSelection};
    }
    if (!detail::hasZipDestinationSyntax(request.destination.native())) {
        return {ExportStatus::InvalidDestination};
    }
    if (!platform_) {
        return {ExportStatus::WriteFailed, 0, false, ExportPhase::Temporary};
    }
    ArchiveDestination destination;
    try {
        destination = platform_->prepareArchive(request.destination);
    } catch (...) {
        return {ExportStatus::WriteFailed, 0, false, ExportPhase::Temporary};
    }
    if (destination.status == DestinationStatus::Invalid) {
        return {ExportStatus::InvalidDestination};
    }
    if (destination.status != DestinationStatus::Ready || !destination.target) {
        return {ExportStatus::WriteFailed, 0, false, ExportPhase::Temporary};
    }
    detail::Snapshot snapshot;
    try {
        snapshot = detail::collectSnapshot(*platform_, coordinator_, probe_.get(), request.roles, request.cancelled);
    } catch (...) {
        return {ExportStatus::ReadFailed, 0, true};
    }
    if (snapshot.cancelled) {
        return {ExportStatus::Cancelled};
    }
    if (!snapshot.hasRecords()) {
        return {snapshot.incomplete ? ExportStatus::ReadFailed : ExportStatus::NoLogs, 0, snapshot.incomplete};
    }
    return detail::writeArchive(*destination.target, snapshot, request.cancelled);
}

} // namespace motedeck::diagnostics

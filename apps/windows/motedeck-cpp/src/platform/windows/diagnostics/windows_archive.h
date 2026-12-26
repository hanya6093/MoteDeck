#pragma once

#include "platform/windows/diagnostics/windows_session.h"

namespace motedeck::windows::diagnostics_detail {

diagnostics::ArchiveDestination prepareArchive(const LogEnvironment& environment,
                                                const std::filesystem::path& target);

} // namespace motedeck::windows::diagnostics_detail

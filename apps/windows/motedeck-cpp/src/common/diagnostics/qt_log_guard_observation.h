#pragma once

#ifdef MOTEDECK_TEST_QT_GUARD_OBSERVATION
#include <cstdint>

namespace motedeck::diagnostics::test {

std::uint64_t silentQtMessageCount() noexcept;

} // namespace motedeck::diagnostics::test
#endif

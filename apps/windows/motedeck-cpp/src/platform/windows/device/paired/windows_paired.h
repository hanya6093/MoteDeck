#pragma once

#include "device/discovery/paired.h"

namespace motedeck::device {

std::shared_ptr<PairedSource> makeWindowsPairedSource();

} // namespace motedeck::device

#pragma once

#include <memory>

namespace motedeck::app {

class RoleBehavior;
std::unique_ptr<RoleBehavior> makeWatchdogPresence();

} // namespace motedeck::app

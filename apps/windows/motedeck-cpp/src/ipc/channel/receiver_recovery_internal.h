#pragma once

#include "ipc/channel/receiver_bindings.h"

namespace motedeck::ipc {

// The trusted recovery owner supplies a freshly verified view after checking its external facts.
class ReceiverRecoveryOwner {
protected:
    static bool authorize(ReceiverBindings& bindings, const BindingView& verified)
    {
        return bindings.authorizeRecovery(verified);
    }

    static bool confirmCleanup(ReceiverBindings& bindings, const BindingView& verified)
    {
        return bindings.confirmRecoveredCleanup(verified);
    }
};

} // namespace motedeck::ipc

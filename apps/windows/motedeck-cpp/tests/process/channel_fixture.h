#pragma once

#include "app/process/role_runtime.h"
#include "process/fixture.h"

namespace motedeck::process::test {

class ChannelFixture : public app::RuntimeOwner {
public:
    virtual bool valid() const noexcept = 0;
    virtual void configureLog(diagnostics::ProcessLog& log) noexcept = 0;
    virtual void poll() noexcept = 0;
    virtual void closeEvidence() noexcept = 0;
};

std::unique_ptr<ChannelFixture> makeChannelFixture(ProcessRole role);

} // namespace motedeck::process::test

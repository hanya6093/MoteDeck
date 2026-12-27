#pragma once

#include "core/process_role.h"

namespace motedeck::ipc::windows_detail {

static constexpr std::wstring_view roleImage(ProcessRole role) noexcept
{
    switch (role) {
    case ProcessRole::Widget: return L"MoteDeckWidget.exe";
    case ProcessRole::Service: return L"MoteDeckService.exe";
    case ProcessRole::Receiver: return L"MoteDeckReceiver.exe";
    case ProcessRole::Watchdog: return L"MoteDeckWatchdog.exe";
    }
    return {};
}

} // namespace motedeck::ipc::windows_detail

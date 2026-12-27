#pragma once

#include "platform/windows/device/paired/ble_api.h"

#include <winrt/Windows.Foundation.Collections.h>

namespace motedeck::device::paired_detail {

winrt::Windows::Foundation::Collections::IIterable<winrt::hstring>
makePropertyNames(const PropertyNames& names);

} // namespace motedeck::device::paired_detail

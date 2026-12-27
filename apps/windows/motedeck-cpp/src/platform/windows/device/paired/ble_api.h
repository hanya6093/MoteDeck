#pragma once

#include "platform/windows/device/paired/windows_paired.h"

#include <array>

namespace motedeck::device::paired_detail {

struct GuidFields {
    std::uint32_t data1;
    std::uint16_t data2;
    std::uint16_t data3;
    std::array<std::uint8_t, 8> data4;
};

// The item owns the buffer until the next call on that item.
struct TextView {
    const wchar_t* data;
    std::size_t size;
};

using PropertyNames = std::array<std::wstring_view, 2>;
inline constexpr auto containerName = L"System.Devices.Aep.ContainerId";
inline constexpr auto connectedName = L"System.Devices.Aep.IsConnected";

enum class AsyncStatus { Started, Completed, Error, Canceled, Unknown };
enum class PropertyType { Empty, Other, Guid, Text, Boolean };

class BleProperty {
public:
    virtual ~BleProperty() = default;
    virtual PropertyType type() = 0;
    virtual GuidFields guid() = 0;
    virtual TextView text() = 0;
    virtual bool boolean() = 0;
};

class BleItem {
public:
    virtual ~BleItem() = default;
    virtual std::optional<bool> isPaired() = 0;
    virtual std::unique_ptr<BleProperty> property(std::wstring_view name) = 0;
    virtual TextView name() = 0;
    virtual TextView id() = 0;
};

class BleResults {
public:
    virtual ~BleResults() = default;
    virtual std::size_t size() = 0;
    virtual std::unique_ptr<BleItem> item(std::size_t index) = 0;
};

class BleOperation {
public:
    virtual ~BleOperation() = default;
    virtual AsyncStatus status() = 0;
    virtual std::uint32_t errorCode() = 0;
    virtual std::unique_ptr<BleResults> results() = 0;
    virtual void cancel() = 0;
    virtual void close() = 0;
};

class BleSelector {
public:
    virtual ~BleSelector() = default;
    virtual std::unique_ptr<BleOperation> findAll(const PropertyNames& properties) = 0;
};

class BleApartment {
public:
    virtual ~BleApartment() = default;
    virtual std::unique_ptr<BleSelector> pairingSelector(bool paired) = 0;
};

class BleApi {
public:
    virtual ~BleApi() = default;
    virtual std::unique_ptr<BleApartment> openMta() = 0;
    virtual void wait(const QueryControl& control, MonotonicDuration interval, bool draining) noexcept;
};

struct SdkError {
    std::uint32_t code;
};

std::shared_ptr<PairedSource> makePairedSource(std::unique_ptr<BleApi> api);

} // namespace motedeck::device::paired_detail

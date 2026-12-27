#include "platform/windows/device/paired/property_names.h"

#include <algorithm>
#include <iterator>

#include <unknwn.h>
#include <winrt/Windows.Devices.Bluetooth.h>
#include <winrt/Windows.Devices.Enumeration.h>
#include <winrt/Windows.Foundation.Collections.h>

namespace motedeck::device {
namespace paired_detail {
namespace {

namespace bluetooth = winrt::Windows::Devices::Bluetooth;
namespace enumeration = winrt::Windows::Devices::Enumeration;
namespace foundation = winrt::Windows::Foundation;
namespace collections = winrt::Windows::Foundation::Collections;

class WindowsProperty final : public BleProperty {
public:
    explicit WindowsProperty(foundation::IPropertyValue value) noexcept : m_value(std::move(value)) {}

    PropertyType type() override
    {
        switch (m_value.Type()) {
        case foundation::PropertyType::Empty: return PropertyType::Empty;
        case foundation::PropertyType::Guid: return PropertyType::Guid;
        case foundation::PropertyType::String: return PropertyType::Text;
        case foundation::PropertyType::Boolean: return PropertyType::Boolean;
        default: return PropertyType::Other;
        }
    }

    GuidFields guid() override
    {
        const auto guid = m_value.GetGuid();
        GuidFields fields{guid.Data1, guid.Data2, guid.Data3, {}};
        std::copy(std::begin(guid.Data4), std::end(guid.Data4), fields.data4.begin());
        return fields;
    }

    TextView text() override
    {
        m_text = m_value.GetString();
        return {m_text.data(), m_text.size()};
    }

    bool boolean() override { return m_value.GetBoolean(); }

private:
    foundation::IPropertyValue m_value;
    winrt::hstring m_text;
};

class WindowsItem final : public BleItem {
public:
    explicit WindowsItem(enumeration::DeviceInformation item) noexcept : m_item(std::move(item)) {}

    std::optional<bool> isPaired() override
    {
        const auto pairing = m_item.Pairing();
        return pairing ? std::optional<bool>(pairing.IsPaired()) : std::nullopt;
    }

    TextView name() override { return holdText(m_item.Name()); }
    TextView id() override { return holdText(m_item.Id()); }

    std::unique_ptr<BleProperty> property(std::wstring_view propertyName) override
    {
        if (!m_properties) {
            m_properties = m_item.Properties();
            if (!m_properties) {
                throw Failure{Step::ReadPaired, Reason::Malformed};
            }
        }
        const winrt::hstring name(propertyName);
        if (!m_properties.HasKey(name)) {
            return nullptr;
        }
        const auto entry = m_properties.Lookup(name);
        if (!entry) {
            return nullptr;
        }
        // A wrong type is an absent observation. Other interface access failures propagate.
        foundation::IPropertyValue value{nullptr};
        const auto result = winrt::get_unknown(entry)->QueryInterface(winrt::guid_of<foundation::IPropertyValue>(),
                                                                     winrt::put_abi(value));
        if (result == E_NOINTERFACE) {
            return nullptr;
        }
        winrt::check_hresult(result);
        return value ? std::make_unique<WindowsProperty>(std::move(value)) : nullptr;
    }

private:
    TextView holdText(winrt::hstring text) noexcept
    {
        m_text = std::move(text);
        return {m_text.data(), m_text.size()};
    }

    enumeration::DeviceInformation m_item;
    collections::IMapView<winrt::hstring, foundation::IInspectable> m_properties{nullptr};
    winrt::hstring m_text;
};

class WindowsResults final : public BleResults {
public:
    explicit WindowsResults(enumeration::DeviceInformationCollection rows) noexcept : m_rows(std::move(rows)) {}

    std::size_t size() override { return m_rows.Size(); }

    std::unique_ptr<BleItem> item(std::size_t index) override
    {
        auto row = m_rows.GetAt(static_cast<std::uint32_t>(index));
        return row ? std::make_unique<WindowsItem>(std::move(row)) : nullptr;
    }

private:
    enumeration::DeviceInformationCollection m_rows;
};

class WindowsOperation final : public BleOperation {
public:
    void start(const winrt::hstring& selector, const PropertyNames& properties)
    {
        const auto names = makePropertyNames(properties);
        m_async = enumeration::DeviceInformation::FindAllAsync(selector, names);
    }

    explicit operator bool() const noexcept { return static_cast<bool>(m_async); }

    AsyncStatus status() override
    {
        switch (m_async.Status()) {
        case foundation::AsyncStatus::Started: return AsyncStatus::Started;
        case foundation::AsyncStatus::Completed: return AsyncStatus::Completed;
        case foundation::AsyncStatus::Error: return AsyncStatus::Error;
        case foundation::AsyncStatus::Canceled: return AsyncStatus::Canceled;
        default: return AsyncStatus::Unknown;
        }
    }

    std::uint32_t errorCode() override { return static_cast<std::uint32_t>(m_async.ErrorCode().value); }

    std::unique_ptr<BleResults> results() override
    {
        auto rows = m_async.GetResults();
        return rows ? std::make_unique<WindowsResults>(std::move(rows)) : nullptr;
    }

    void cancel() override { m_async.Cancel(); }
    void close() override { m_async.Close(); }

private:
    foundation::IAsyncOperation<enumeration::DeviceInformationCollection> m_async{nullptr};
};

class WindowsSelector final : public BleSelector {
public:
    explicit WindowsSelector(bool paired)
        : m_selector(bluetooth::BluetoothLEDevice::GetDeviceSelectorFromPairingState(paired))
    {
        if (m_selector.empty()) {
            throw Failure{Step::EnumeratePaired, Reason::Malformed};
        }
    }

    std::unique_ptr<BleOperation> findAll(const PropertyNames& properties) override
    {
        auto operation = std::make_unique<WindowsOperation>();
        operation->start(m_selector, properties);
        if (!*operation) {
            return nullptr;
        }
        return operation;
    }

private:
    winrt::hstring m_selector;
};

class WindowsApartment final : public BleApartment {
public:
    WindowsApartment() { winrt::init_apartment(winrt::apartment_type::multi_threaded); }
    ~WindowsApartment() override { winrt::uninit_apartment(); }

    std::unique_ptr<BleSelector> pairingSelector(bool paired) override
    {
        return std::make_unique<WindowsSelector>(paired);
    }
};

class WindowsApi final : public BleApi {
public:
    std::unique_ptr<BleApartment> openMta() override { return std::make_unique<WindowsApartment>(); }
};

} // namespace
} // namespace paired_detail

std::shared_ptr<PairedSource> makeWindowsPairedSource()
{
    return paired_detail::makePairedSource(std::make_unique<paired_detail::WindowsApi>());
}

} // namespace motedeck::device

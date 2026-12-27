#pragma once

#include "../discovery/fixtures.h"
#include "platform/windows/device/hid/hid_api.h"
#include "platform/windows/device/hid/selected_interfaces.h"

#include <cfg.h>
#include <cstddef>
#include <cstring>

namespace motedeck::device::test {

inline constexpr GUID hidContainerA{0x11111111, 0x1111, 0x4111, {0x81, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11}};
inline constexpr GUID hidContainerB{0x22222222, 0x2222, 0x4222, {0x82, 0x22, 0x22, 0x22, 0x22, 0x22, 0x22, 0x22}};
inline constexpr GUID hidVector{0x00112233, 0x4455, 0x6677, {0x88, 0x99, 0xaa, 0xbb, 0xcc, 0xdd, 0xee, 0xff}};
inline constexpr GUID hidRoot{0, 0, 0, {0, 0, 0, 0, 0, 0, 0, 1}};
inline constexpr wchar_t ids0110[] = L"HID\\VID_18D1&PID_9450&REV_0110\0";
inline constexpr wchar_t ids011b[] = L"HID\\VID_18D1&PID_9450&REV_011B\0";
inline constexpr wchar_t idsOther[] = L"HID\\VID_18D1&PID_9452&REV_0110\0";

struct InventoryEntry {
    std::wstring_view path = L"offline-interface-A";
    DEVINST node = 1;
    GUID container = hidContainerA;
    std::wstring_view ids{ids0110, std::size(ids0110)};
    DWORD flags = SPINT_ACTIVE;
};

struct InventoryHook {
    void (*handler)(void*) noexcept = nullptr;
    void* state = nullptr;

    void run() const noexcept
    {
        if (handler) {
            handler(state);
        }
    }
};

class InventoryApi final : public hid_detail::HidInventoryApi {
public:
    GUID hidClass() noexcept override
    {
        ++classCalls;
        batchReleasedBeforeHid = releasedBatch.expired();
        return hidVector;
    }
    HDEVINFO createSet(const GUID&, DWORD, DWORD&) noexcept override
    {
        ++created;
        return this;
    }
    std::optional<DWORD> destroySet(HDEVINFO) noexcept override
    {
        ++destroyed;
        onDestroy.run();
        return destroyError;
    }
    std::optional<DWORD> enumerate(HDEVINFO, const GUID&, DWORD index,
                                   SP_DEVICE_INTERFACE_DATA& result) noexcept override
    {
        ++enumerations;
        if (index >= entries.size()) {
            return ERROR_NO_MORE_ITEMS;
        }
        result.Reserved = index;
        result.Flags = entries[index].flags;
        return std::nullopt;
    }
    std::optional<DWORD> detail(HDEVINFO, SP_DEVICE_INTERFACE_DATA& data,
                                SP_DEVICE_INTERFACE_DETAIL_DATA_W* output, DWORD capacity,
                                DWORD& required, SP_DEVINFO_DATA* node) noexcept override
    {
        const auto& entry = entries[data.Reserved];
        constexpr auto offset = offsetof(SP_DEVICE_INTERFACE_DETAIL_DATA_W, DevicePath);
        const auto bytes = entry.path.size() * sizeof(wchar_t);
        required = static_cast<DWORD>(offset + bytes + sizeof(wchar_t));
        if (!output || capacity < required) {
            return ERROR_INSUFFICIENT_BUFFER;
        }
        auto* path = reinterpret_cast<BYTE*>(output) + offset;
        std::memcpy(path, entry.path.data(), bytes);
        std::memset(path + bytes, 0, sizeof(wchar_t));
        node->DevInst = entry.node;
        node->Reserved = data.Reserved;
        return std::nullopt;
    }
    std::optional<DWORD> property(HDEVINFO, SP_DEVINFO_DATA& node, hid_detail::NodeProperty property,
                                  DEVPROPTYPE& type, BYTE* output, DWORD capacity,
                                  DWORD& required) noexcept override
    {
        const auto& entry = entries[node.Reserved];
        if (property == hid_detail::NodeProperty::Container) {
            type = DEVPROP_TYPE_GUID;
            required = sizeof(GUID);
            if (!output || capacity < required) {
                return ERROR_INSUFFICIENT_BUFFER;
            }
            std::memcpy(output, &entry.container, required);
            onContainer.run();
            return std::nullopt;
        }
        type = DEVPROP_TYPE_STRING_LIST;
        required = static_cast<DWORD>(entry.ids.size() * sizeof(wchar_t));
        if (!output || capacity < required) {
            return ERROR_INSUFFICIENT_BUFFER;
        }
        ++modelReads;
        std::memcpy(output, entry.ids.data(), required);
        return std::nullopt;
    }
    CONFIGRET nodeStatus(DEVINST, ULONG& status) noexcept override
    {
        ++statusReads;
        status = DN_STARTED;
        return CR_SUCCESS;
    }
    int comparePaths(std::wstring_view left, std::wstring_view right, DWORD& code) noexcept override
    {
        ++comparisons;
        if (compareError) {
            code = *compareError;
            return 0;
        }
        return ::CompareStringOrdinal(left.data(), static_cast<int>(left.size()),
                                      right.data(), static_cast<int>(right.size()), TRUE);
    }

    std::vector<InventoryEntry> entries{InventoryEntry{}};
    int classCalls = 0;
    int created = 0;
    int destroyed = 0;
    int enumerations = 0;
    int modelReads = 0;
    int statusReads = 0;
    int comparisons = 0;
    std::optional<DWORD> compareError;
    std::optional<DWORD> destroyError;
    std::weak_ptr<const PairedBatch> releasedBatch;
    bool batchReleasedBeforeHid = false;
    InventoryHook onContainer;
    InventoryHook onDestroy;
};

class InventorySource final : public PairedSource {
public:
    PairedRead read(const QueryControl& control) override
    {
        onRead.run();
        const auto index = reads++;
        if (throwsUnexpected) {
            throw std::runtime_error("Offline synthetic paired exception");
        }
        if (cleanupError) {
            control.reportCleanupFailure(cleanupError);
        }
        if (index >= rounds.size()) {
            return Failure{Step::ReadPaired, Reason::Unexpected};
        }
        return std::move(rounds[index]);
    }

    void setRows(const PairedBatch& rows)
    {
        rounds.push_back(ownBatch(rows));
    }

    std::vector<PairedRead> rounds;
    std::size_t reads = 0;
    bool throwsUnexpected = false;
    std::optional<SystemError> cleanupError;
    InventoryHook onRead;
};

struct InventoryHarness {
    InventoryHarness() : InventoryHarness(std::make_unique<ManualClock>(), std::make_unique<ManualWorker>()) {}

    PollResult<LocalInterfaces> inspect(std::string_view key = keyA, std::optional<NameClass> name = std::nullopt)
    {
        const auto start = query.startSelected(profile, config::EntityKey{std::string(key)}, name);
        if (start.failure) {
            return {PollStatus::Failure, {}, start.failure, start.cleanup};
        }
        worker.complete();
        return query.poll();
    }

    std::shared_ptr<InventorySource> source = std::make_shared<InventorySource>();
    std::shared_ptr<InventoryApi> api = std::make_shared<InventoryApi>();
    ManualClock& clock;
    ManualWorker& worker;
    SelectedInterfaces query;

private:
    InventoryHarness(std::unique_ptr<ManualClock> clockIn, std::unique_ptr<ManualWorker> workerIn)
        : clock(*clockIn), worker(*workerIn), query(source, api, std::move(clockIn), std::move(workerIn))
    {
    }
};

} // namespace motedeck::device::test

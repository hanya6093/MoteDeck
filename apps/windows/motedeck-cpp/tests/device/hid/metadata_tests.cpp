#include "../discovery/fixtures.h"
#include "platform/windows/device/hid/device_info_set.h"

#include <cfg.h>
#include <gtest/gtest.h>

#include <cstddef>
#include <cstring>

namespace motedeck::device::test {
namespace {

using namespace hid_detail;
using MetadataSlot = QuerySlot<bool>;

constexpr GUID sampleContainer{0x00112233, 0x4455, 0x6677, {0x88, 0x99, 0xaa, 0xbb, 0xcc, 0xdd, 0xee, 0xff}};
constexpr wchar_t samplePath[] = L"synthetic-interface";
constexpr wchar_t sampleIds[] = L"HID\\VID_18D1&PID_9450&REV_0110\0HID_DEVICE_UP:000C_U:0001\0";
constexpr DWORD pathOffset = offsetof(SP_DEVICE_INTERFACE_DETAIL_DATA_W, DevicePath);
constexpr DWORD detailBytes = pathOffset + sizeof(samplePath);

class MetadataApi final : public HidInventoryApi {
public:
    GUID hidClass() noexcept override { return sampleContainer; }

    HDEVINFO createSet(const GUID& deviceClass, DWORD flags, DWORD& error) noexcept override
    {
        ++createCalls;
        correctFlags = deviceClass == sampleContainer && flags == (DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
        if (createError) {
            error = *createError;
            return INVALID_HANDLE_VALUE;
        }
        return this;
    }

    std::optional<DWORD> destroySet(HDEVINFO set) noexcept override
    {
        ++destroyCalls;
        correctHandle = correctHandle && set == this;
        return destroyError;
    }

    std::optional<DWORD> enumerate(HDEVINFO set, const GUID& deviceClass, DWORD index,
                                   SP_DEVICE_INTERFACE_DATA& interfaceData) noexcept override
    {
        ++enumCalls;
        correctHandle = correctHandle && set == this && deviceClass == sampleContainer;
        enumSize = interfaceData.cbSize;
        interfaceData.Flags = interfaceFlags;
        interfaceData.Reserved = index;
        return index >= entries ? std::optional<DWORD>(endError) : std::nullopt;
    }

    std::optional<DWORD> detail(HDEVINFO set, SP_DEVICE_INTERFACE_DATA& interfaceData,
                                SP_DEVICE_INTERFACE_DETAIL_DATA_W* buffer, DWORD bytes,
                                DWORD& required, SP_DEVINFO_DATA* node) noexcept override
    {
        correctHandle = correctHandle && set == this;
        const auto text = lastPath.empty() || interfaceData.Reserved != 8 ? pathValue : lastPath;
        const DWORD length = lastPath.empty() ? detailLength
            : pathOffset + static_cast<DWORD>((text.size() + 1) * sizeof(wchar_t));
        if (!buffer) {
            ++detailProbes;
            probeOnly = probeOnly && bytes == 0 && !node;
            required = detailProbes <= growth ? length - sizeof(wchar_t) : length;
            return ERROR_INSUFFICIENT_BUFFER;
        }
        ++detailReads;
        detailSize = buffer->cbSize;
        nodeSize = node->cbSize;
        required = length;
        if (detailError) {
            return detailError;
        }
        if (bytes < required) {
            return ERROR_INSUFFICIENT_BUFFER;
        }
        auto* path = reinterpret_cast<BYTE*>(buffer) + pathOffset;
        const auto textBytes = text.size() * sizeof(wchar_t);
        if (required >= pathOffset + textBytes + sizeof(wchar_t)) {
            std::memset(path, 0, required - pathOffset);
            std::memcpy(path, text.data(), textBytes);
            if (unterminated || embeddedZero) {
                const wchar_t trailing = L'X';
                std::memcpy(path + textBytes, &trailing, sizeof(trailing));
            }
            if (embeddedZero) {
                std::memset(path + sizeof(wchar_t), 0, sizeof(wchar_t));
            }
        }
        node->DevInst = 9;
        return std::nullopt;
    }

    std::optional<DWORD> property(HDEVINFO set, SP_DEVINFO_DATA& node, NodeProperty property,
                                  DEVPROPTYPE& type, BYTE* buffer, DWORD bytes, DWORD& required) noexcept override
    {
        correctHandle = correctHandle && set == this;
        correctNode = correctNode && node.DevInst == 9 && node.cbSize == sizeof(node);
        if (missingProperty == property) {
            return ERROR_NOT_FOUND;
        }
        const bool isContainer = property == NodeProperty::Container;
        const auto* data = isContainer ? static_cast<const void*>(&sampleContainer)
                                       : static_cast<const void*>(sampleIds);
        const DWORD dataLength = isContainer ? sizeof(sampleContainer) : sizeof(sampleIds);
        required = isContainer ? containerLength : modelLength;
        type = isContainer ? containerType : modelType;
        if (!buffer || bytes < required) {
            return ERROR_INSUFFICIENT_BUFFER;
        }
        if (bytes > dataLength) {
            std::memset(buffer, 0, bytes);
        }
        std::memcpy(buffer, data, (std::min)(bytes, dataLength));
        return std::nullopt;
    }

    CONFIGRET nodeStatus(DEVINST node, ULONG& flags) noexcept override
    {
        correctNode = correctNode && node == 9;
        flags = nodeFlags;
        return nodeError;
    }

    int comparePaths(std::wstring_view, std::wstring_view, DWORD& error) noexcept override
    {
        error = ERROR_INVALID_PARAMETER;
        return comparison;
    }

    std::optional<DWORD> createError;
    std::optional<DWORD> destroyError;
    std::optional<DWORD> detailError;
    std::optional<NodeProperty> missingProperty;
    DWORD entries = 1;
    DWORD endError = ERROR_NO_MORE_ITEMS;
    DWORD interfaceFlags = SPINT_ACTIVE;
    DWORD detailLength = detailBytes;
    DWORD containerLength = sizeof(sampleContainer);
    DWORD modelLength = sizeof(sampleIds);
    DEVPROPTYPE containerType = DEVPROP_TYPE_GUID;
    DEVPROPTYPE modelType = DEVPROP_TYPE_STRING_LIST;
    CONFIGRET nodeError = CR_SUCCESS;
    ULONG nodeFlags = DN_STARTED;
    int comparison = CSTR_EQUAL;
    int growth = 0;
    bool unterminated = false;
    bool embeddedZero = false;
    std::wstring_view pathValue = samplePath;
    std::wstring_view lastPath;
    int createCalls = 0;
    int destroyCalls = 0;
    int enumCalls = 0;
    int detailProbes = 0;
    int detailReads = 0;
    DWORD enumSize = 0;
    DWORD detailSize = 0;
    DWORD nodeSize = 0;
    bool correctFlags = false;
    bool correctHandle = true;
    bool correctNode = true;
    bool probeOnly = true;
};

enum class Check { Read, EntryLimit, PathLimit, Compare };

std::optional<Failure> inspect(DeviceInfoSet& set, Check check)
{
    if (const auto failure = set.creationFailure()) {
        return failure;
    }
    if (check == Check::EntryLimit || check == Check::PathLimit) {
        for (DWORD index = 0; index <= 4096; ++index) {
            auto item = set.enumerate(index);
            if (const auto* failure = std::get_if<Failure>(&item)) {
                return *failure;
            }
            if (std::holds_alternative<std::monostate>(item)) {
                return std::nullopt;
            }
            if (check == Check::PathLimit) {
                const auto detail = set.readDetail(std::get<SP_DEVICE_INTERFACE_DATA>(item));
                if (const auto* failure = std::get_if<Failure>(&detail)) {
                    return *failure;
                }
            }
        }
        return Failure{Step::EnumerateHid, Reason::Unexpected};
    }
    if (check == Check::Compare) {
        const auto comparison = set.samePath(L"offline-A", L"offline-a");
        if (const auto* failure = std::get_if<Failure>(&comparison)) {
            return *failure;
        }
        EXPECT_TRUE(std::get<bool>(comparison));
        return std::nullopt;
    }
    auto entry = set.enumerate(0);
    if (const auto* failure = std::get_if<Failure>(&entry)) {
        return *failure;
    }
    auto* found = std::get_if<SP_DEVICE_INTERFACE_DATA>(&entry);
    if (!found || !isActive(*found)) {
        return Failure{Step::EnumerateHid, Reason::NoInterface};
    }
    auto detail = set.readDetail(*found);
    if (const auto* failure = std::get_if<Failure>(&detail)) {
        return *failure;
    }
    auto& data = std::get<InterfaceDetail>(detail);
    EXPECT_TRUE(*data.path == samplePath);
    const auto container = set.readContainer(data.node);
    if (const auto* failure = std::get_if<Failure>(&container)) {
        return *failure;
    }
    EXPECT_TRUE(std::get<GUID>(container) == sampleContainer);
    const auto hardware = set.readModel(data.node);
    if (const auto* failure = std::get_if<Failure>(&hardware)) {
        return *failure;
    }
    const auto model = std::get<std::optional<HardwareModel>>(hardware);
    EXPECT_TRUE(model && *model == (HardwareModel{0x18d1, 0x9450, 0x0110}));
    return set.requireStarted(data.node.DevInst);
}

struct MetadataWork {
    MetadataApi& api;
    Check check;

    MetadataSlot::Outcome operator()(const QueryControl& control) const
    {
        DeviceInfoSet set(api, control);
        const auto failure = inspect(set, check);
        const auto cleanup = set.close();
        if (failure) {
            return *failure;
        }
        if (cleanup) {
            return *cleanup;
        }
        return std::make_shared<const bool>(true);
    }
};

struct MetadataRun {
    PollResult<bool> result;
    WaitResult closed;
};

void noAcceptanceEffect() noexcept {}

MetadataRun run(MetadataApi& api, Check check = Check::Read)
{
    auto worker = std::make_unique<ManualWorker>();
    auto& pending = *worker;
    MetadataSlot slot({}, std::move(worker));
    const auto work = [&api, check] { return MetadataWork{api, check}; };
    EXPECT_FALSE(slot.start(profile, nullptr, std::nullopt, work, noAcceptanceEffect).failure.has_value());
    pending.complete();
    auto result = slot.poll();
    slot.close();
    return {std::move(result), slot.waitClosed()};
}

TEST(HidMetadata, ActiveInterfaceAndOneGrowth)
{
    MetadataApi api;
    api.growth = 1;
    auto outcome = run(api);
    EXPECT_EQ(outcome.result.status, PollStatus::Success);
    EXPECT_EQ(outcome.closed.status, WaitStatus::ClosedConfirmed);
    EXPECT_TRUE(api.correctFlags && api.correctNode && api.correctHandle && api.probeOnly);
    EXPECT_EQ(api.createCalls, 1);
    EXPECT_EQ(api.destroyCalls, 1);
    EXPECT_EQ(api.detailProbes, 2);
    EXPECT_EQ(api.detailReads, 2);
    EXPECT_EQ(api.enumSize, sizeof(SP_DEVICE_INTERFACE_DATA));
    EXPECT_EQ(api.detailSize, sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W));
    EXPECT_EQ(api.nodeSize, sizeof(SP_DEVINFO_DATA));
}

TEST(HidMetadata, ErrorsKeepTheirDomain)
{
    MetadataApi api;
    api.createError = ERROR_INVALID_HANDLE;
    auto outcome = run(api);
    EXPECT_TRUE(isFailure(outcome.result.failure, Step::EnumerateHid, Reason::System,
                          SystemError{ErrorDomain::Win32, ERROR_INVALID_HANDLE}));
    EXPECT_EQ(api.destroyCalls, 0);
    api.createError.reset();
    api.detailError = ERROR_INVALID_USER_BUFFER;
    outcome = run(api);
    EXPECT_TRUE(isFailure(outcome.result.failure, Step::Interface, Reason::System,
                          SystemError{ErrorDomain::Win32, ERROR_INVALID_USER_BUFFER}));
    EXPECT_EQ(api.destroyCalls, 1);
    api.detailError.reset();
    api.missingProperty = NodeProperty::Container;
    outcome = run(api);
    EXPECT_TRUE(isFailure(outcome.result.failure, Step::Container, Reason::Unconfirmed,
                          SystemError{ErrorDomain::Win32, ERROR_NOT_FOUND}));
    api.missingProperty.reset();
    api.nodeError = CR_NO_SUCH_DEVNODE;
    outcome = run(api);
    EXPECT_TRUE(isFailure(outcome.result.failure, Step::Node, Reason::System,
                          SystemError{ErrorDomain::ConfigRet, CR_NO_SUCH_DEVNODE}));
    api.nodeError = CR_SUCCESS;
    api.nodeFlags = DN_STARTED | DN_HAS_PROBLEM;
    outcome = run(api);
    EXPECT_TRUE(isFailure(outcome.result.failure, Step::Node, Reason::Unconfirmed));
    api.comparison = 0;
    outcome = run(api, Check::Compare);
    EXPECT_TRUE(isFailure(outcome.result.failure, Step::Interface, Reason::System,
                          SystemError{ErrorDomain::Win32, ERROR_INVALID_PARAMETER}));
}

TEST(HidMetadata, MalformedBuffers)
{
    MetadataApi api;
    api.unterminated = true;
    EXPECT_TRUE(isFailure(run(api).result.failure, Step::Interface, Reason::Malformed));
    api.unterminated = false;
    api.embeddedZero = true;
    EXPECT_TRUE(isFailure(run(api).result.failure, Step::Interface, Reason::Malformed));
    api.embeddedZero = false;
    api.containerType = DEVPROP_TYPE_STRING;
    EXPECT_TRUE(isFailure(run(api).result.failure, Step::Container, Reason::Malformed));
    api.containerType = DEVPROP_TYPE_GUID;
    api.containerLength = sizeof(GUID) - 1;
    EXPECT_TRUE(isFailure(run(api).result.failure, Step::Container, Reason::Malformed));
    api.containerLength = sizeof(GUID);
    api.modelLength = sizeof(sampleIds) - 1;
    EXPECT_TRUE(isFailure(run(api).result.failure, Step::Hardware, Reason::Malformed));
    api.modelLength = sizeof(sampleIds) - sizeof(wchar_t);
    EXPECT_TRUE(isFailure(run(api).result.failure, Step::Hardware, Reason::Malformed));
}

TEST(HidMetadata, EntryAndProbeBounds)
{
    MetadataApi api;
    api.entries = 4096;
    EXPECT_EQ(run(api, Check::EntryLimit).result.status, PollStatus::Success);
    EXPECT_EQ(api.enumCalls, 4097);
    api.entries = 4097;
    EXPECT_TRUE(isFailure(run(api, Check::EntryLimit).result.failure, Step::EnumerateHid, Reason::Capacity));
    api.entries = 4096;
    api.endError = ERROR_BAD_DEVICE;
    EXPECT_TRUE(isFailure(run(api, Check::EntryLimit).result.failure, Step::EnumerateHid, Reason::System,
                          SystemError{ErrorDomain::Win32, ERROR_BAD_DEVICE}));
    api.entries = 1;
    api.detailLength = 1048576;
    api.modelLength = 1048576;
    EXPECT_EQ(run(api).result.status, PollStatus::Success);
    api.detailLength = 1048577;
    EXPECT_TRUE(isFailure(run(api).result.failure, Step::Interface, Reason::Capacity));
    api.detailLength = detailBytes;
    api.modelLength = 1048577;
    EXPECT_TRUE(isFailure(run(api).result.failure, Step::Hardware, Reason::Capacity));
}

TEST(HidMetadata, RepeatedGrowthStopsAfterOneRetry)
{
    MetadataApi api;
    api.growth = 2;
    const auto outcome = run(api);
    EXPECT_TRUE(isFailure(outcome.result.failure, Step::Interface, Reason::System,
                          SystemError{ErrorDomain::Win32, ERROR_INSUFFICIENT_BUFFER}));
    EXPECT_EQ(api.detailProbes, 2);
    EXPECT_EQ(api.detailReads, 2);
    EXPECT_EQ(api.destroyCalls, 1);
}

TEST(HidMetadata, CumulativePathUnitsIncludeDuplicates)
{
    const std::wstring longPath(524285, L'X');
    const std::wstring lastPath(25, L'Y');
    MetadataApi api;
    api.entries = 9;
    api.pathValue = longPath;
    api.lastPath = std::wstring_view(lastPath).substr(0, 24);
    EXPECT_EQ(run(api, Check::PathLimit).result.status, PollStatus::Success);
    api.lastPath = lastPath;
    EXPECT_TRUE(isFailure(run(api, Check::PathLimit).result.failure, Step::Interface, Reason::Capacity));
    EXPECT_EQ(api.detailReads, 18);
}

TEST(HidMetadata, CleanupDoesNotReplaceReadFailure)
{
    MetadataApi api;
    api.destroyError = ERROR_INVALID_HANDLE;
    auto outcome = run(api);
    EXPECT_TRUE(isFailure(outcome.result.failure, Step::Cleanup, Reason::CleanupFailed,
                          SystemError{ErrorDomain::Win32, ERROR_INVALID_HANDLE}));
    EXPECT_EQ(outcome.closed.status, WaitStatus::ClosedUnconfirmed);
    EXPECT_EQ(api.destroyCalls, 1);
    api.detailError = ERROR_INVALID_USER_BUFFER;
    outcome = run(api);
    EXPECT_TRUE(isFailure(outcome.result.failure, Step::Interface, Reason::System,
                          SystemError{ErrorDomain::Win32, ERROR_INVALID_USER_BUFFER}));
    EXPECT_TRUE(isFailure(outcome.closed.cleanup.error, Step::Cleanup, Reason::CleanupFailed,
                          SystemError{ErrorDomain::Win32, ERROR_INVALID_HANDLE}));
    EXPECT_EQ(outcome.closed.status, WaitStatus::ClosedUnconfirmed);
    EXPECT_EQ(api.destroyCalls, 2);
}

} // namespace
} // namespace motedeck::device::test

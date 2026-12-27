#include "../discovery/fixtures.h"
#include "platform/windows/device/hid/hardware_ids.h"

#include <gtest/gtest.h>

#include <array>
#include <initializer_list>

namespace motedeck::device::test {
namespace {

using namespace hid_detail;
using ModelSlot = QuerySlot<std::optional<HardwareModel>>;

constexpr auto standard = L"HID\\VID_18D1&PID_9450&REV_0110&MI_00&Col01";
constexpr auto ble = L"BTHLEDEVICE\\{00001812-0000-1000-8000-00805f9b34fb}_DEV_VID&0118D1_PID&9451_REV&0105_C00000000";
constexpr auto shortened = L"HID\\VID_18D1&PID_9450";
constexpr auto category = L"HID_DEVICE_UP:000c_U:0001";

std::wstring stringList(std::initializer_list<std::wstring_view> items)
{
    std::wstring list;
    for (const auto item : items) {
        list.append(item);
        list.push_back(L'\0');
    }
    if (list.empty()) {
        list.push_back(L'\0');
    }
    list.push_back(L'\0');
    return list;
}

struct ParseIds {
    std::wstring_view ids;

    ModelSlot::Outcome operator()(const QueryControl& control) const
    {
        const auto result = inspectHardwareIds(ids, control);
        if (const auto* failure = std::get_if<Failure>(&result)) {
            return *failure;
        }
        return std::make_shared<const std::optional<HardwareModel>>(std::get<std::optional<HardwareModel>>(result));
    }
};

void noAcceptanceEffect() noexcept {}

PollResult<std::optional<HardwareModel>> parse(std::initializer_list<std::wstring_view> items)
{
    const auto ids = stringList(items);
    auto worker = std::make_unique<ManualWorker>();
    auto& pending = *worker;
    ModelSlot slot({}, std::move(worker));
    const auto work = [&ids] { return ParseIds{ids}; };
    EXPECT_FALSE(slot.start(profile, nullptr, std::nullopt, work, noAcceptanceEffect).failure.has_value());
    pending.complete();
    return slot.poll();
}

bool modelIs(const PollResult<std::optional<HardwareModel>>& result, HardwareModel model) noexcept
{
    return result.status == PollStatus::Success && result.value && *result.value && **result.value == model;
}

TEST(HidHardwareIds, CompleteFamiliesAndRevisions)
{
    EXPECT_TRUE(modelIs(parse({standard, shortened, category}), (HardwareModel{0x18d1, 0x9450, 0x0110})));
    EXPECT_TRUE(modelIs(parse({ble}), (HardwareModel{0x18d1, 0x9451, 0x0105})));
    EXPECT_TRUE(modelIs(parse({L"hId\\ViD_18d1&PiD_9450&ReV_011b&CoL01", L"HID_DEVICE_SYSTEM_CONSUMER"}),
                        (HardwareModel{0x18d1, 0x9450, 0x011b})));
    EXPECT_TRUE(modelIs(parse({L"hId\\{00001812-0000-1000-8000-00805F9B34FB}_DEV_VID&ab18d1_PID&9451_REV&0105&Col02"}),
                        (HardwareModel{0x18d1, 0x9451, 0x0105})));
    for (const auto item : {L"HID\\VID_1234&PID_9450", L"HID\\VID_18D1&PID_9452&REV_0110"}) {
        const auto other = parse({item});
        EXPECT_TRUE(other.status == PollStatus::Success && other.value && !*other.value);
    }
}

TEST(HidHardwareIds, UnconfirmedEntriesRejectTheNode)
{
    EXPECT_TRUE(isFailure(parse({}).failure, Step::Hardware, Reason::Unconfirmed));
    EXPECT_TRUE(isFailure(parse({category}).failure, Step::Hardware, Reason::Unconfirmed));
    EXPECT_TRUE(isFailure(parse({shortened}).failure, Step::Hardware, Reason::Unconfirmed));
    constexpr std::array<std::wstring_view, 10> invalid{
        L"VID_18D1&PID_9450&REV_0110",
        L"HID\\VID_018D1&PID_9450&REV_0110",
        L"HID\\VID_18D1&PID_94500&REV_0110",
        L"HID\\VID_18D1&PID_9450&REV_00110",
        L"HID\\VID_18D1&PID_9450&REV_0110&REV_0110",
        L"HID\\VID_18D1&PID_9450&Col01&MI_00",
        L"HID\\VID_18D1_PID&9450&REV_0110",
        L"UNKNOWN\\HID\\VID_18D1&PID_9450",
        L" HID\\VID_18D1&PID_9450",
        L"HID_DEVICE_SYSTEM_OTHER"
    };
    for (std::size_t index = 0; index < invalid.size(); ++index) {
        SCOPED_TRACE(index);
        EXPECT_TRUE(isFailure(parse({standard, invalid[index]}).failure, Step::Hardware, Reason::Unconfirmed));
    }
    EXPECT_TRUE(isFailure(parse({L"HID\\VID_18D1&PID_9450", L"&REV_0110"}).failure,
                          Step::Hardware, Reason::Unconfirmed));
}

TEST(HidHardwareIds, ContradictoryModelsRejectTheNode)
{
    EXPECT_TRUE(isFailure(parse({standard, L"HID\\VID_18D1&PID_9451"}).failure,
                          Step::Hardware, Reason::IdentityConflict));
    EXPECT_TRUE(isFailure(parse({L"HID\\VID_18D1&PID_9451", standard}).failure,
                          Step::Hardware, Reason::IdentityConflict));
    EXPECT_TRUE(isFailure(parse({standard, L"HID\\VID_18D1&PID_9450&REV_011B"}).failure,
                          Step::Hardware, Reason::IdentityConflict));
}

} // namespace
} // namespace motedeck::device::test

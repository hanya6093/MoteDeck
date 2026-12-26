#include <array>
#include <set>
#include <string_view>

#include <gtest/gtest.h>

#include "buttons/ordinary_buttons.h"

namespace {

TEST(OrdinaryButtons, ChromecastLayout)
{
    constexpr std::array<std::string_view, 14> expectedIds{
        "up",
        "left",
        "ok",
        "right",
        "down",
        "back",
        "home",
        "volume_mute",
        "youtube",
        "netflix",
        "power",
        "input_source",
        "volume_up",
        "volume_down",
    };

    const auto& actualIds = motedeck::buttons::ordinaryButtonIds();
    EXPECT_EQ(actualIds, expectedIds);

    const std::set<std::string_view> uniqueIds(actualIds.begin(), actualIds.end());
    EXPECT_EQ(uniqueIds.size(), expectedIds.size());
    EXPECT_EQ(uniqueIds.count("mic"), 0u);
}

} // namespace

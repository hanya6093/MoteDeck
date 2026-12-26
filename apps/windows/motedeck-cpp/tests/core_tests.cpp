#include <array>
#include <set>
#include <string_view>

#include <gtest/gtest.h>

#include "core/process_role.h"
#include "core/remote_profile.h"
#include "ipc/protocol/channel.h"
#include "services/profile_support.h"

namespace {

using motedeck::ProcessRole;
using motedeck::ipc::Channel;

TEST(ProcessRole, Names)
{
    struct ExpectedRole {
        ProcessRole role;
        std::string_view name;
    };

    constexpr std::array<ExpectedRole, 4> expectedRoles{{
        {ProcessRole::Widget, "Widget"},
        {ProcessRole::Service, "Service"},
        {ProcessRole::Receiver, "Receiver"},
        {ProcessRole::Watchdog, "Watchdog"},
    }};

    std::set<std::string_view> names;
    for (const auto& expected : expectedRoles) {
        SCOPED_TRACE(expected.name);
        const auto name = motedeck::processRoleName(expected.role);
        EXPECT_EQ(name, expected.name);
        EXPECT_TRUE(names.insert(name).second);
    }
    EXPECT_TRUE(motedeck::processRoleName(static_cast<ProcessRole>(255)).empty());
}

TEST(Channel, Endpoints)
{
    struct ExpectedChannel {
        Channel channel;
        ProcessRole creator;
        ProcessRole connector;
    };

    constexpr std::array<ExpectedChannel, 5> expectedChannels{{
        {Channel::Settings, ProcessRole::Service, ProcessRole::Widget},
        {Channel::Management, ProcessRole::Watchdog, ProcessRole::Widget},
        {Channel::ServiceHealth, ProcessRole::Watchdog, ProcessRole::Service},
        {Channel::ReceiverHealth, ProcessRole::Watchdog, ProcessRole::Receiver},
        {Channel::ReceiverControl, ProcessRole::Service, ProcessRole::Receiver},
    }};

    for (const auto& expected : expectedChannels) {
        SCOPED_TRACE(static_cast<int>(expected.channel));
        const auto endpoints = motedeck::ipc::channelEndpoints(expected.channel);
        ASSERT_TRUE(endpoints.has_value());
        EXPECT_EQ(endpoints->creator, expected.creator);
        EXPECT_EQ(endpoints->connector, expected.connector);
    }
    EXPECT_FALSE(motedeck::ipc::channelEndpoints(static_cast<Channel>(255)).has_value());
}

TEST(Profile, ExplicitTarget)
{
    using motedeck::services::supportsProfile;

    EXPECT_EQ(motedeck::kRemoteProfileId, "chromecast-remote");
    EXPECT_TRUE(supportsProfile("chromecast-remote"));
    EXPECT_FALSE(supportsProfile({}));
    EXPECT_FALSE(supportsProfile("xiaomi-rc001"));
    EXPECT_FALSE(supportsProfile("xiaomi-rc003"));
    EXPECT_FALSE(supportsProfile("dji-mic-2"));
    EXPECT_FALSE(supportsProfile("Chromecast Remote"));
    EXPECT_FALSE(supportsProfile("Google TV Remote"));
}

} // namespace

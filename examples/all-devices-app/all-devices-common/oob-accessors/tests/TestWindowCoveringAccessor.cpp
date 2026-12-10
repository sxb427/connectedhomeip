/*
 *    Copyright (c) 2026 Project CHIP Authors
 *    All rights reserved.
 *
 *    Licensed under the Apache License, Version 2.0 (the "License");
 *    you may not use this file except in compliance with the License.
 *    You may obtain a copy of the License at
 *
 *        http://www.apache.org/licenses/LICENSE-2.0
 *
 *    Unless required by applicable law or agreed to in writing, software
 *    distributed under the License is distributed on an "AS IS" BASIS,
 *    WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 *    See the License for the specific language governing permissions and
 *    limitations under the License.
 */

#include <app/server-cluster/testing/TestServerClusterContext.h>
#include <credentials/GroupDataProviderImpl.h>
#include <data-model-providers/codedriven/CodeDrivenDataModelProvider.h>
#include <device/types/window-covering/WindowCoveringAccessor.h>
#include <device/types/window-covering/WindowCoveringVariants.h>
#include <device/types/window-covering/impl/SimulatedWindowCovering.h>
#include <oob-accessors/InMemoryOOBAccessorRegistry.h>
#include <oob-accessors/OOBDataSerializer.h>
#include <platform/CHIPDeviceLayer.h>
#include <platform/DefaultTimerDelegate.h>
#include <pw_unit_test/framework.h>

using namespace chip;
using namespace chip::app;
using namespace chip::app::Clusters;

namespace {

class TestWindowCoveringAccessor : public ::testing::Test
{
public:
    static void SetUpTestSuite() { ASSERT_EQ(chip::Platform::MemoryInit(), CHIP_NO_ERROR); }
    static void TearDownTestSuite() { chip::Platform::MemoryShutdown(); }

protected:
    void SetUp() override
    {
        EXPECT_EQ(chip::DeviceLayer::PlatformMgr().InitChipStack(), CHIP_NO_ERROR);
        ASSERT_EQ(mDevice.Register(1, mProvider), CHIP_NO_ERROR);
        ASSERT_EQ(mDevice.WindowCoveringCluster().Startup(mClusterContext.Get()), CHIP_NO_ERROR);
        ASSERT_EQ(mRegistry.Register(std::make_unique<WindowCoveringAccessor>(mDevice)), CHIP_NO_ERROR);
    }

    void TearDown() override
    {
        mDevice.WindowCoveringCluster().Shutdown(ClusterShutdownType::kClusterShutdown);
        mDevice.Unregister(mProvider);
        chip::DeviceLayer::PlatformMgr().Shutdown();
    }

    DefaultTimerDelegate mTimerDelegate;
    Credentials::GroupDataProviderImpl mGroupDataProvider;
    Testing::TestServerClusterContext mClusterContext;
    CodeDrivenDataModelProvider mProvider{ mClusterContext.StorageDelegate(), mClusterContext.AttributePersistenceProvider() };
    SimulatedWindowCovering mDevice{ chip::app::WindowCovering::Context{ .timerDelegate = mTimerDelegate },
                                     SimulatedWindowCovering::Context{ .groupDataProvider = mGroupDataProvider },
                                     WindowCoveringVariants()[0].makeConfig() };
    InMemoryOOBAccessorRegistry mRegistry;
};

TEST_F(TestWindowCoveringAccessor, SetPositionsAndSafetyStatus)
{
    // CurrentPositionLiftPercent100ths -> 4500
    {
        auto req = OOBDataSerializer::BuildSetAttributeRequest(
            ConcreteAttributePath(1, WindowCovering::Id, WindowCovering::Attributes::CurrentPositionLiftPercent100ths::Id),
            static_cast<Percent100ths>(4500));
        ASSERT_FALSE(std::holds_alternative<CHIP_ERROR>(req));
        EXPECT_EQ(mRegistry.HandleAction(OOBDataSerializer::kSetAttributeAction, std::get<ReadOnlyBuffer<uint8_t>>(req)),
                  CHIP_NO_ERROR);
        EXPECT_EQ(mDevice.WindowCoveringCluster().GetCurrentPositionLiftPercent100ths().Value(), 4500u);
    }

    // TargetPositionTiltPercent100ths -> 6000
    {
        auto req = OOBDataSerializer::BuildSetAttributeRequest(
            ConcreteAttributePath(1, WindowCovering::Id, WindowCovering::Attributes::TargetPositionTiltPercent100ths::Id),
            static_cast<Percent100ths>(6000));
        ASSERT_FALSE(std::holds_alternative<CHIP_ERROR>(req));
        EXPECT_EQ(mRegistry.HandleAction(OOBDataSerializer::kSetAttributeAction, std::get<ReadOnlyBuffer<uint8_t>>(req)),
                  CHIP_NO_ERROR);
        EXPECT_EQ(mDevice.WindowCoveringCluster().GetTargetPositionTiltPercent100ths().Value(), 6000u);
    }

    // SafetyStatus -> ObstacleDetected (bit 5 = 0x20)
    {
        auto req = OOBDataSerializer::BuildSetAttributeRequest(
            ConcreteAttributePath(1, WindowCovering::Id, WindowCovering::Attributes::SafetyStatus::Id),
            static_cast<uint16_t>(WindowCovering::SafetyStatus::kObstacleDetected));
        ASSERT_FALSE(std::holds_alternative<CHIP_ERROR>(req));
        EXPECT_EQ(mRegistry.HandleAction(OOBDataSerializer::kSetAttributeAction, std::get<ReadOnlyBuffer<uint8_t>>(req)),
                  CHIP_NO_ERROR);
        EXPECT_EQ(mDevice.WindowCoveringCluster().GetSafetyStatus().Raw(),
                  static_cast<uint16_t>(WindowCovering::SafetyStatus::kObstacleDetected));
    }
}

TEST_F(TestWindowCoveringAccessor, RejectOutOfRangeAndUnhandled)
{
    // Lift > 10000 -> ConstraintError
    {
        auto req = OOBDataSerializer::BuildSetAttributeRequest(
            ConcreteAttributePath(1, WindowCovering::Id, WindowCovering::Attributes::CurrentPositionLiftPercent100ths::Id),
            static_cast<Percent100ths>(10001));
        ASSERT_FALSE(std::holds_alternative<CHIP_ERROR>(req));
        EXPECT_EQ(mRegistry.HandleAction(OOBDataSerializer::kSetAttributeAction, std::get<ReadOnlyBuffer<uint8_t>>(req)),
                  CHIP_IM_GLOBAL_STATUS(ConstraintError));
    }

    // SafetyStatus > 0x0FFF -> ConstraintError
    {
        auto req = OOBDataSerializer::BuildSetAttributeRequest(
            ConcreteAttributePath(1, WindowCovering::Id, WindowCovering::Attributes::SafetyStatus::Id),
            static_cast<uint16_t>(0x1000));
        ASSERT_FALSE(std::holds_alternative<CHIP_ERROR>(req));
        EXPECT_EQ(mRegistry.HandleAction(OOBDataSerializer::kSetAttributeAction, std::get<ReadOnlyBuffer<uint8_t>>(req)),
                  CHIP_IM_GLOBAL_STATUS(ConstraintError));
    }

    // Wrong endpoint -> NOT_FOUND
    {
        auto req = OOBDataSerializer::BuildSetAttributeRequest(
            ConcreteAttributePath(99, WindowCovering::Id, WindowCovering::Attributes::CurrentPositionLiftPercent100ths::Id),
            static_cast<Percent100ths>(5000));
        ASSERT_FALSE(std::holds_alternative<CHIP_ERROR>(req));
        EXPECT_EQ(mRegistry.HandleAction(OOBDataSerializer::kSetAttributeAction, std::get<ReadOnlyBuffer<uint8_t>>(req)),
                  CHIP_ERROR_NOT_FOUND);
    }

    // Unhandled cluster -> NOT_FOUND
    {
        auto req = OOBDataSerializer::BuildSetAttributeRequest(
            ConcreteAttributePath(1, static_cast<ClusterId>(0xFFFF), WindowCovering::Attributes::CurrentPositionLiftPercent100ths::Id),
            static_cast<Percent100ths>(5000));
        ASSERT_FALSE(std::holds_alternative<CHIP_ERROR>(req));
        EXPECT_EQ(mRegistry.HandleAction(OOBDataSerializer::kSetAttributeAction, std::get<ReadOnlyBuffer<uint8_t>>(req)),
                  CHIP_ERROR_NOT_FOUND);
    }
}

} // namespace

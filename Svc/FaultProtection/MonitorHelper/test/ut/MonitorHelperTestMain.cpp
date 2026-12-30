// ======================================================================
// \title  MonitorHelperTestMain.cpp
// \author mstarch
// \brief  Unit tests of Svc::FaultProtection::MonitorHelper
// ======================================================================

#include <gtest/gtest.h>
#include "Fw/Test/UnitTest.hpp"
#include "Svc/FaultProtection/MonitorHelper/MonitorHelper.hpp"

namespace Svc {
namespace FaultProtection {

static constexpr U32 LOCAL_THRESHOLD = 2;
static constexpr U32 SYSTEM_THRESHOLD = 4;

//! Raise the error count the given number of times
static void increase(MonitorHelper& helper, U32 times) {
    for (U32 i = 0; i < times; i++) {
        helper.increaseErrors();
    }
}

TEST(MonitorHelper, Initial) {
    REQUIREMENT("SVC_MONITORHELPER_001");
    MonitorHelper helper(LOCAL_THRESHOLD, SYSTEM_THRESHOLD);
    ASSERT_EQ(helper.getColor(), MonitorColor::GREEN);
    ASSERT_EQ(helper.getErrorCount(), 0U);
    ASSERT_FALSE(helper.isLocalThresholdReached());
    ASSERT_FALSE(helper.isSystemThresholdReached());
}

TEST(MonitorHelper, IncreaseSaturates) {
    REQUIREMENT("SVC_MONITORHELPER_002");
    MonitorHelper helper(LOCAL_THRESHOLD, SYSTEM_THRESHOLD);
    for (U32 expected = 1; expected <= SYSTEM_THRESHOLD; expected++) {
        helper.increaseErrors();
        ASSERT_EQ(helper.getErrorCount(), expected);
    }
    increase(helper, 3);
    ASSERT_EQ(helper.getErrorCount(), SYSTEM_THRESHOLD);
}

TEST(MonitorHelper, DecreaseFloors) {
    REQUIREMENT("SVC_MONITORHELPER_003");
    MonitorHelper helper(LOCAL_THRESHOLD, SYSTEM_THRESHOLD);
    increase(helper, 3);
    for (U32 expected = 3; expected > 0; expected--) {
        helper.decreaseErrors();
        ASSERT_EQ(helper.getErrorCount(), expected - 1);
    }
    helper.decreaseErrors();
    ASSERT_EQ(helper.getErrorCount(), 0U);
}

TEST(MonitorHelper, Thresholds) {
    REQUIREMENT("SVC_MONITORHELPER_004");
    REQUIREMENT("SVC_MONITORHELPER_005");
    MonitorHelper helper(LOCAL_THRESHOLD, SYSTEM_THRESHOLD);
    increase(helper, LOCAL_THRESHOLD - 1);
    ASSERT_FALSE(helper.isLocalThresholdReached());
    helper.increaseErrors();
    ASSERT_TRUE(helper.isLocalThresholdReached());
    ASSERT_FALSE(helper.isSystemThresholdReached());
    increase(helper, SYSTEM_THRESHOLD - LOCAL_THRESHOLD - 1);
    ASSERT_TRUE(helper.isLocalThresholdReached());
    ASSERT_FALSE(helper.isSystemThresholdReached());
    helper.increaseErrors();
    ASSERT_TRUE(helper.isLocalThresholdReached());
    ASSERT_TRUE(helper.isSystemThresholdReached());
    // Thresholds lowered beneath the count: clamped to the system threshold, above the local threshold
    helper.setThresholds(1, 2);
    ASSERT_TRUE(helper.isLocalThresholdReached());
    ASSERT_TRUE(helper.isSystemThresholdReached());
    // The decay crosses each threshold on the way down
    helper.decreaseErrors();
    ASSERT_TRUE(helper.isLocalThresholdReached());
    ASSERT_FALSE(helper.isSystemThresholdReached());
    helper.decreaseErrors();
    ASSERT_FALSE(helper.isLocalThresholdReached());
}

TEST(MonitorHelper, ZeroThresholds) {
    REQUIREMENT("SVC_MONITORHELPER_002");
    REQUIREMENT("SVC_MONITORHELPER_004");
    REQUIREMENT("SVC_MONITORHELPER_005");
    MonitorHelper helper(0, 0);
    ASSERT_TRUE(helper.isLocalThresholdReached());
    ASSERT_TRUE(helper.isSystemThresholdReached());
    helper.increaseErrors();
    ASSERT_EQ(helper.getErrorCount(), 0U);
}

TEST(MonitorHelper, LocalAboveSystem) {
    REQUIREMENT("SVC_MONITORHELPER_004");
    REQUIREMENT("SVC_MONITORHELPER_005");
    MonitorHelper helper(SYSTEM_THRESHOLD + 1, SYSTEM_THRESHOLD);
    increase(helper, SYSTEM_THRESHOLD + 2);
    ASSERT_TRUE(helper.isSystemThresholdReached());
    ASSERT_FALSE(helper.isLocalThresholdReached());
}

TEST(MonitorHelper, Color) {
    REQUIREMENT("SVC_MONITORHELPER_006");
    MonitorHelper helper(LOCAL_THRESHOLD, SYSTEM_THRESHOLD);
    ASSERT_FALSE(helper.setColor(MonitorColor::GREEN));
    const MonitorColor::T colors[] = {MonitorColor::YELLOW, MonitorColor::RED, MonitorColor::BLACK,
                                      MonitorColor::GREEN};
    for (const MonitorColor::T color : colors) {
        ASSERT_TRUE(helper.setColor(color));
        ASSERT_EQ(helper.getColor(), color);
        ASSERT_FALSE(helper.setColor(color));
        ASSERT_EQ(helper.getColor(), color);
    }
}

TEST(MonitorHelper, SystemResponseLatch) {
    REQUIREMENT("SVC_MONITORHELPER_007");
    MonitorHelper helper(LOCAL_THRESHOLD, SYSTEM_THRESHOLD);
    ASSERT_TRUE(helper.latchSystemResponse());
    ASSERT_FALSE(helper.latchSystemResponse());
    const MonitorColor::T holding[] = {MonitorColor::RED, MonitorColor::YELLOW, MonitorColor::BLACK};
    for (const MonitorColor::T color : holding) {
        (void)helper.setColor(color);
        ASSERT_FALSE(helper.latchSystemResponse());
    }
    (void)helper.setColor(MonitorColor::GREEN);
    ASSERT_TRUE(helper.latchSystemResponse());
    ASSERT_FALSE(helper.latchSystemResponse());
    // GREEN re-arms even when the monitor was already GREEN
    (void)helper.setColor(MonitorColor::GREEN);
    (void)helper.setColor(MonitorColor::GREEN);
    ASSERT_TRUE(helper.latchSystemResponse());
}

TEST(MonitorHelper, SetThresholds) {
    REQUIREMENT("SVC_MONITORHELPER_008");
    MonitorHelper helper(LOCAL_THRESHOLD, SYSTEM_THRESHOLD);
    increase(helper, SYSTEM_THRESHOLD);
    helper.setThresholds(LOCAL_THRESHOLD, SYSTEM_THRESHOLD + 2);
    ASSERT_EQ(helper.getErrorCount(), SYSTEM_THRESHOLD);
    ASSERT_FALSE(helper.isSystemThresholdReached());
    increase(helper, 5);
    ASSERT_EQ(helper.getErrorCount(), SYSTEM_THRESHOLD + 2);
    helper.setThresholds(LOCAL_THRESHOLD, 1);
    ASSERT_EQ(helper.getErrorCount(), 1U);
    ASSERT_TRUE(helper.isSystemThresholdReached());
    ASSERT_FALSE(helper.isLocalThresholdReached());
}

}  // namespace FaultProtection
}  // namespace Svc

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}

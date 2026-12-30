// ======================================================================
// \title  MonitorMachineTestMain.cpp
// \author mstarch
// \brief  Unit tests of Svc.FaultProtection.MonitorMachine through the test-only MonitorMachineHarness component
// ======================================================================

#include <gtest/gtest.h>
#include <initializer_list>
#include "Fw/Test/UnitTest.hpp"
#include "Svc/FaultProtection/Interfaces/test/MonitorMachineHarness/MonitorMachineHarness.hpp"

namespace Svc {
namespace FaultProtection {

using Call = MonitorMachineHarness::Call;

class MonitorMachineTest : public ::testing::Test {
  protected:
    static constexpr FwSizeType QUEUE_DEPTH = 4;

    MonitorMachineTest() : m_component("monitorMachineHarness") { this->m_component.init(QUEUE_DEPTH, 0); }

    ~MonitorMachineTest() override { this->m_component.deinit(); }

    //! Set the guard results, run one cycle, and check the calls made and that the machine awaits the next cycle
    void cycleAndExpect(bool precondition,
                        bool test,
                        bool systemThreshold,
                        bool localThreshold,
                        std::initializer_list<Call> expected) {
        this->m_component.m_precondition = precondition;
        this->m_component.m_test = test;
        this->m_component.m_system_threshold = systemThreshold;
        this->m_component.m_local_threshold = localThreshold;
        this->m_component.clearCalls();
        this->m_component.cycle();
        ASSERT_EQ(this->m_component.getCallCount(), static_cast<FwSizeType>(expected.size()));
        FwSizeType index = 0;
        for (const Call call : expected) {
            ASSERT_EQ(this->m_component.getCall(index), call) << "call " << index;
            index++;
        }
        ASSERT_TRUE(this->m_component.isWaitingForCycle());
    }

    MonitorMachineHarness m_component;
};

TEST_F(MonitorMachineTest, Initial) {
    COMMENT("The machine starts waiting for a cycle and calls nothing before the first cycle");
    ASSERT_TRUE(this->m_component.isWaitingForCycle());
    ASSERT_EQ(this->m_component.getCallCount(), 0U);
}

TEST_F(MonitorMachineTest, PreconditionFalse) {
    COMMENT("Precondition false: BLACK only; the test and thresholds are not evaluated, the error count is untouched");
    this->cycleAndExpect(false, true, true, true, {Call::CHECK_PRECONDITION, Call::DO_BLACK});
}

TEST_F(MonitorMachineTest, TestFalse) {
    COMMENT("Test false: the error count decreases, then GREEN; thresholds are not evaluated");
    this->cycleAndExpect(true, false, true, true,
                         {Call::CHECK_PRECONDITION, Call::PERFORM_TEST, Call::DO_ERROR_DECREASE, Call::DO_GREEN});
}

TEST_F(MonitorMachineTest, BelowThresholds) {
    COMMENT("Test true below both thresholds: the error count increases and nothing else");
    this->cycleAndExpect(true, true, false, false,
                         {Call::CHECK_PRECONDITION, Call::PERFORM_TEST, Call::DO_ERROR_INCREASE,
                          Call::CHECK_SYSTEM_THRESHOLD, Call::CHECK_LOCAL_THRESHOLD});
}

TEST_F(MonitorMachineTest, LocalThreshold) {
    COMMENT("Local threshold reached: YELLOW then the local response");
    this->cycleAndExpect(
        true, true, false, true,
        {Call::CHECK_PRECONDITION, Call::PERFORM_TEST, Call::DO_ERROR_INCREASE, Call::CHECK_SYSTEM_THRESHOLD,
         Call::CHECK_LOCAL_THRESHOLD, Call::DO_YELLOW, Call::DO_LOCAL_RESPONSE});
}

TEST_F(MonitorMachineTest, SystemThreshold) {
    COMMENT("System threshold reached: RED then the system response; the local threshold is not evaluated");
    this->cycleAndExpect(true, true, true, true,
                         {Call::CHECK_PRECONDITION, Call::PERFORM_TEST, Call::DO_ERROR_INCREASE,
                          Call::CHECK_SYSTEM_THRESHOLD, Call::DO_RED, Call::DO_SYSTEM_RESPONSE});
}

TEST_F(MonitorMachineTest, SystemThresholdWithoutLocal) {
    COMMENT("The system threshold takes effect even when the local threshold guard is false");
    this->cycleAndExpect(true, true, true, false,
                         {Call::CHECK_PRECONDITION, Call::PERFORM_TEST, Call::DO_ERROR_INCREASE,
                          Call::CHECK_SYSTEM_THRESHOLD, Call::DO_RED, Call::DO_SYSTEM_RESPONSE});
}

TEST_F(MonitorMachineTest, EveryCycleReevaluates) {
    COMMENT("Each cycle is evaluated from the precondition: an excursion escalates, recovers, and is suspended");
    this->cycleAndExpect(true, true, false, false,
                         {Call::CHECK_PRECONDITION, Call::PERFORM_TEST, Call::DO_ERROR_INCREASE,
                          Call::CHECK_SYSTEM_THRESHOLD, Call::CHECK_LOCAL_THRESHOLD});
    this->cycleAndExpect(
        true, true, false, true,
        {Call::CHECK_PRECONDITION, Call::PERFORM_TEST, Call::DO_ERROR_INCREASE, Call::CHECK_SYSTEM_THRESHOLD,
         Call::CHECK_LOCAL_THRESHOLD, Call::DO_YELLOW, Call::DO_LOCAL_RESPONSE});
    // The responses repeat on every cycle the threshold guard holds: reporting once is the component's concern
    for (U32 i = 0; i < 3; i++) {
        this->cycleAndExpect(true, true, true, true,
                             {Call::CHECK_PRECONDITION, Call::PERFORM_TEST, Call::DO_ERROR_INCREASE,
                              Call::CHECK_SYSTEM_THRESHOLD, Call::DO_RED, Call::DO_SYSTEM_RESPONSE});
    }
    this->cycleAndExpect(true, false, true, true,
                         {Call::CHECK_PRECONDITION, Call::PERFORM_TEST, Call::DO_ERROR_DECREASE, Call::DO_GREEN});
    this->cycleAndExpect(false, false, false, false, {Call::CHECK_PRECONDITION, Call::DO_BLACK});
    this->cycleAndExpect(true, false, false, false,
                         {Call::CHECK_PRECONDITION, Call::PERFORM_TEST, Call::DO_ERROR_DECREASE, Call::DO_GREEN});
}

}  // namespace FaultProtection
}  // namespace Svc

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}

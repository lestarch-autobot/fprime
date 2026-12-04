// ======================================================================
// \title  Group.cpp
// \brief  Rule implementations for the Group rule group (black-box)
// ======================================================================

#include <Fw/Test/UnitTest.hpp>
#include <Os/RawTime.hpp>
#include <algorithm>
#include "STest/Pick/Pick.hpp"
#include "Svc/PassiveRateGroup/test/ut/PassiveRateGroupRulesTester.hpp"

namespace Svc {

// ----------------------------------------------------------------------
// Cycle: every connected member is called once, in port order, with its
// context, and the cycle statistics are reported
// ----------------------------------------------------------------------

bool PassiveRateGroupRulesTester::Group__Cycle__precondition() const {
    return true;
}

void PassiveRateGroupRulesTester::Group__Cycle__action() {
    this->clearHistory();
    this->m_calledPorts.clear();
    Os::RawTime cycleStart;
    ASSERT_EQ(Os::RawTime::OP_OK, cycleStart.now());
    this->invoke_to_CycleIn(0, cycleStart);
    this->m_cycles++;

    // Member calls
    U32 called = 0;
    for (FwIndexType port = 0; port < NUM_PORTS; port++) {
        if (this->isConnected(port)) {
            ASSERT_LT(called, this->m_calledPorts.size());
            ASSERT_EQ(port, this->m_calledPorts[called]);
            ASSERT_from_RateGroupMemberOut(called, this->m_contexts[port]);
            called++;
        }
    }
    ASSERT_from_RateGroupMemberOut_SIZE(called);

    // Cycle count and cycle time are written every cycle
    ASSERT_TLM_CycleCount_SIZE(1);
    ASSERT_TLM_CycleCount(0, this->m_cycles);
    ASSERT_TLM_CycleTime_SIZE(1);
    const U32 cycleTime = this->tlmHistory_CycleTime->at(0).arg;

    // The maximum is written only when it changes
    this->m_max = std::max(this->m_max, cycleTime);
    if (this->m_max != this->m_maxReported) {
        ASSERT_TLM_MaxCycleTime_SIZE(1);
        ASSERT_TLM_MaxCycleTime(0, this->m_max);
        this->m_maxReported = this->m_max;
    } else {
        ASSERT_TLM_MaxCycleTime_SIZE(0);
    }

    // Per-port times: unconnected ports report zero and the whole cycle bounds each port
    ASSERT_TLM_PortCycleTime_SIZE(1);
    const PassiveRateGroup_CycleTime portTimes = this->tlmHistory_PortCycleTime->at(0).arg;
    PassiveRateGroup_CycleTime expectedHwm;
    for (FwIndexType port = 0; port < NUM_PORTS; port++) {
        const U32 portTime = portTimes[static_cast<FwSizeType>(port)];
        if (!this->isConnected(port)) {
            ASSERT_EQ(0U, portTime);
        }
        ASSERT_LE(portTime, cycleTime);
        this->m_portHwm[port] = std::max(this->m_portHwm[port], portTime);
        expectedHwm[static_cast<FwSizeType>(port)] = this->m_portHwm[port];
    }
    if (expectedHwm != this->m_portHwmReported) {
        ASSERT_TLM_PortCycleTimeHWM_SIZE(1);
        ASSERT_TLM_PortCycleTimeHWM(0, expectedHwm);
        this->m_portHwmReported = expectedHwm;
    } else {
        ASSERT_TLM_PortCycleTimeHWM_SIZE(0);
    }
    ASSERT_CMD_RESPONSE_SIZE(0);
}

// ----------------------------------------------------------------------
// ClearStatistics: maxima restart from zero, the cycle count keeps running
// ----------------------------------------------------------------------

bool PassiveRateGroupRulesTester::Group__ClearStatistics__precondition() const {
    return true;
}

void PassiveRateGroupRulesTester::Group__ClearStatistics__action() {
    this->clearHistory();
    const U32 cmdSeq = this->m_nextCmdSeq++;
    this->sendCmd_CLEAR_STATISTICS(0, cmdSeq);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, OPCODE_CLEAR_STATISTICS, cmdSeq, Fw::CmdResponse::OK);
    ASSERT_TLM_SIZE(0);
    ASSERT_from_RateGroupMemberOut_SIZE(0);
    this->m_max = 0;
    std::fill(this->m_portHwm, this->m_portHwm + NUM_PORTS, 0);
}

// ----------------------------------------------------------------------
// Configure / ConfigureDeprecated: later cycles use the new contexts
// ----------------------------------------------------------------------

bool PassiveRateGroupRulesTester::Group__Configure__precondition() const {
    return true;
}

void PassiveRateGroupRulesTester::Group__Configure__action() {
    this->clearHistory();
    this->pickContexts();
    PassiveRateGroup::ContextArray contexts;
    for (FwIndexType port = 0; port < NUM_PORTS; port++) {
        contexts[static_cast<FwSizeType>(port)] = this->m_contexts[port];
    }
    this->component.configure(contexts);
    this->checkConfigureTelemetry();
}

bool PassiveRateGroupRulesTester::Group__ConfigureDeprecated__precondition() const {
    return true;
}

void PassiveRateGroupRulesTester::Group__ConfigureDeprecated__action() {
    this->clearHistory();
    this->pickContexts();
// The pointer interface is deprecated but still part of the public interface, so it is still tested
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
    this->component.configure(this->m_contexts, NUM_PORTS);
#pragma GCC diagnostic pop
    this->checkConfigureTelemetry();
}

}  // namespace Svc

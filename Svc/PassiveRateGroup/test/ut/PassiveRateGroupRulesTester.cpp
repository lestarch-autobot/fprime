// ======================================================================
// \title  PassiveRateGroupRulesTester.cpp
// \brief  Black-box, rules-based test harness for PassiveRateGroup
// ======================================================================

#include "PassiveRateGroupRulesTester.hpp"

#include <Fw/Test/UnitTest.hpp>
#include "STest/Pick/Pick.hpp"
#include "STest/Random/Random.hpp"
#include "STest/Scenario/BoundedScenario.hpp"
#include "STest/Scenario/RandomScenario.hpp"

namespace Svc {

namespace {
constexpr U32 RULES_MAX_HISTORY = 100;
constexpr FwEnumStoreType RULES_INSTANCE = 0;
}  // namespace

constexpr FwIndexType PassiveRateGroupRulesTester::NUM_PORTS;
constexpr FwOpcodeType PassiveRateGroupRulesTester::OPCODE_CLEAR_STATISTICS;

// ----------------------------------------------------------------------
// Construction and destruction
// ----------------------------------------------------------------------

PassiveRateGroupRulesTester::PassiveRateGroupRulesTester(FwIndexType connectEvery)
    : PassiveRateGroupGTestBase("PassiveRateGroupRulesTester", RULES_MAX_HISTORY),
      component("PassiveRateGroup"),
      m_connectEvery(connectEvery),
      m_contexts{},
      m_cycles(0),
      m_max(0),
      m_maxReported(0),
      m_portHwm{},
      m_nextCmdSeq(0) {
    this->init();
    this->component.init(RULES_INSTANCE);

    this->connect_to_CycleIn(0, this->component.get_CycleIn_InputPort(0));
    this->connect_to_CmdDisp(0, this->component.get_CmdDisp_InputPort(0));
    this->component.set_CmdReg_OutputPort(0, this->get_from_CmdReg(0));
    this->component.set_CmdStatus_OutputPort(0, this->get_from_CmdStatus(0));
    this->component.set_Tlm_OutputPort(0, this->get_from_Tlm(0));
    this->component.set_Time_OutputPort(0, this->get_from_Time(0));
    for (FwIndexType port = 0; port < NUM_PORTS; port++) {
        if (this->isConnected(port)) {
            this->component.set_RateGroupMemberOut_OutputPort(port, this->get_from_RateGroupMemberOut(port));
        }
    }

    // The component must be configured before its first cycle
    PassiveRateGroup::ContextArray contexts;
    this->pickContexts();
    for (FwIndexType port = 0; port < NUM_PORTS; port++) {
        contexts[static_cast<FwSizeType>(port)] = this->m_contexts[port];
    }
    this->component.configure(contexts);
    this->checkConfigureTelemetry();
}

PassiveRateGroupRulesTester::~PassiveRateGroupRulesTester() {}

// ----------------------------------------------------------------------
// Handlers for typed from ports
// ----------------------------------------------------------------------

void PassiveRateGroupRulesTester::from_RateGroupMemberOut_handler(FwIndexType portNum, U32 context) {
    this->pushFromPortEntry_RateGroupMemberOut(context);
    this->m_calledPorts.push_back(portNum);
}

// ----------------------------------------------------------------------
// Helpers
// ----------------------------------------------------------------------

bool PassiveRateGroupRulesTester::isConnected(FwIndexType port) const {
    return (port % this->m_connectEvery) == 0;
}

void PassiveRateGroupRulesTester::pickContexts() {
    for (FwIndexType port = 0; port < NUM_PORTS; port++) {
        this->m_contexts[port] = STest::Pick::any();
    }
}

void PassiveRateGroupRulesTester::checkConfigureTelemetry() {
    // configure writes every channel so each has a value before the first cycle.
    // MaxCycleTime and PortCycleTimeHWM are "update on change" and may be suppressed when unchanged.
    ASSERT_TLM_CycleTime_SIZE(1);
    ASSERT_TLM_CycleTime(0, 0);
    ASSERT_TLM_CycleCount_SIZE(1);
    ASSERT_TLM_CycleCount(0, this->m_cycles);
    ASSERT_TLM_PortCycleTime_SIZE(1);
    ASSERT_TLM_PortCycleTime(0, PassiveRateGroup_CycleTime());
    ASSERT_from_RateGroupMemberOut_SIZE(0);
    // When the maxima are written they must carry the values expected since the last clear
    if (this->tlmHistory_MaxCycleTime->size() > 0) {
        ASSERT_TLM_MaxCycleTime_SIZE(1);
        ASSERT_TLM_MaxCycleTime(0, this->m_max);
        this->m_maxReported = this->m_max;
    } else {
        ASSERT_EQ(this->m_maxReported, this->m_max);
    }
    PassiveRateGroup_CycleTime expectedHwm;
    for (FwIndexType port = 0; port < NUM_PORTS; port++) {
        expectedHwm[static_cast<FwSizeType>(port)] = this->m_portHwm[port];
    }
    if (this->tlmHistory_PortCycleTimeHWM->size() > 0) {
        ASSERT_TLM_PortCycleTimeHWM_SIZE(1);
        ASSERT_TLM_PortCycleTimeHWM(0, expectedHwm);
        this->m_portHwmReported = expectedHwm;
    } else {
        ASSERT_EQ(this->m_portHwmReported, expectedHwm);
    }
    this->clearHistory();
}

void PassiveRateGroupRulesTester::runRandomScenario(U32 steps) {
    Group__Cycle cycle;
    Group__ClearStatistics clearStatistics;
    Group__Configure configure;
    Group__ConfigureDeprecated configureDeprecated;
    STest::Rule<PassiveRateGroupRulesTester>* rules[] = {&cycle, &clearStatistics, &configure, &configureDeprecated};
    STest::RandomScenario<PassiveRateGroupRulesTester> random("Random Group rules", rules,
                                                              FW_NUM_ARRAY_ELEMENTS(rules));
    STest::BoundedScenario<PassiveRateGroupRulesTester> bounded("Bounded random Group rules", random, steps);
    const U32 applied = bounded.run(*this);
    ASSERT_EQ(steps, applied);
}

}  // namespace Svc

// ----------------------------------------------------------------------
// Tests
// ----------------------------------------------------------------------

namespace {
constexpr U32 RANDOM_STEPS = 5000;
}

TEST(PassiveRateGroupRules, RandomAllConnected) {
    COMMENT("Random dispatch of the Group rules against a shadow model, every member port connected");
    STest::Random::seed();
    Svc::PassiveRateGroupRulesTester tester;
    tester.runRandomScenario(RANDOM_STEPS);
}

TEST(PassiveRateGroupRules, RandomSparselyConnected) {
    COMMENT("Random dispatch of the Group rules with only every third member port connected");
    STest::Random::seed();
    Svc::PassiveRateGroupRulesTester tester(3);
    tester.runRandomScenario(RANDOM_STEPS);
}

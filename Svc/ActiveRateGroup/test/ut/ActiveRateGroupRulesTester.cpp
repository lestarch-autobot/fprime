// ======================================================================
// \title  ActiveRateGroupRulesTester.cpp
// \brief  Black-box, rules-based test harness for ActiveRateGroup
// ======================================================================

#include "ActiveRateGroupRulesTester.hpp"

#include <Fw/Test/UnitTest.hpp>
#include <Os/RawTime.hpp>
#include <algorithm>
#include <config/ActiveRateGroupCfg.hpp>
#include "STest/Pick/Pick.hpp"
#include "STest/Random/Random.hpp"
#include "STest/Scenario/BoundedScenario.hpp"
#include "STest/Scenario/RandomScenario.hpp"

namespace Svc {

namespace {
constexpr U32 RULES_MAX_HISTORY = 100;
constexpr FwEnumStoreType RULES_INSTANCE = 0;
}  // namespace

constexpr FwIndexType ActiveRateGroupRulesTester::NUM_PORTS;
constexpr FwSizeType ActiveRateGroupRulesTester::QUEUE_DEPTH;

// ----------------------------------------------------------------------
// Construction and destruction
// ----------------------------------------------------------------------

ActiveRateGroupRulesTester::ActiveRateGroupRulesTester(FwIndexType connectEvery)
    : ActiveRateGroupGTestBase("ActiveRateGroupRulesTester", RULES_MAX_HISTORY),
      component("ActiveRateGroup"),
      m_connectEvery(connectEvery),
      m_contexts{},
      m_cycles(0),
      m_slips(0),
      m_throttle(0),
      m_max(0),
      m_maxWritten(false),
      m_slipDuringCycle(false),
      m_slipDelivered(false) {
    this->init();
    this->component.init(QUEUE_DEPTH, RULES_INSTANCE);

    this->connect_to_CycleIn(0, this->component.get_CycleIn_InputPort(0));
    this->connect_to_PingIn(0, this->component.get_PingIn_InputPort(0));
    this->component.set_PingOut_OutputPort(0, this->get_from_PingOut(0));
    this->component.set_Log_OutputPort(0, this->get_from_Log(0));
    this->component.set_LogText_OutputPort(0, this->get_from_LogText(0));
    this->component.set_Tlm_OutputPort(0, this->get_from_Tlm(0));
    this->component.set_Time_OutputPort(0, this->get_from_Time(0));
    for (FwIndexType port = 0; port < NUM_PORTS; port++) {
        if (this->isConnected(port)) {
            this->component.set_RateGroupMemberOut_OutputPort(port, this->get_from_RateGroupMemberOut(port));
        }
    }

    // The component must be configured before its first cycle
    this->pickContexts();
    ActiveRateGroup::ContextArray contexts;
    for (FwIndexType port = 0; port < NUM_PORTS; port++) {
        contexts[static_cast<FwSizeType>(port)] = this->m_contexts[port];
    }
    this->component.configure(contexts);
}

ActiveRateGroupRulesTester::~ActiveRateGroupRulesTester() {
    this->component.deinit();
}

// ----------------------------------------------------------------------
// Handlers for typed from ports
// ----------------------------------------------------------------------

void ActiveRateGroupRulesTester::from_RateGroupMemberOut_handler(FwIndexType portNum, U32 context) {
    this->pushFromPortEntry_RateGroupMemberOut(context);
    this->m_calledPorts.push_back(portNum);
    if (this->m_slipDuringCycle && !this->m_slipDelivered) {
        // The next cycle arrives while this cycle's members are still running
        this->m_slipDelivered = true;
        this->sendCycle();
    }
}

// ----------------------------------------------------------------------
// Helpers
// ----------------------------------------------------------------------

bool ActiveRateGroupRulesTester::isConnected(FwIndexType port) const {
    return (port % this->m_connectEvery) == 0;
}

void ActiveRateGroupRulesTester::pickContexts() {
    for (FwIndexType port = 0; port < NUM_PORTS; port++) {
        this->m_contexts[port] = STest::Pick::any();
    }
}

void ActiveRateGroupRulesTester::sendCycle() {
    Os::RawTime cycleStart;
    ASSERT_EQ(Os::RawTime::OP_OK, cycleStart.now());
    this->invoke_to_CycleIn(0, cycleStart);
    // CycleIn is declared "drop": a cycle sent to a full queue is discarded
    if (this->m_queue.size() < QUEUE_DEPTH) {
        this->m_queue.push_back({true, 0});
    }
}

void ActiveRateGroupRulesTester::sendPing() {
    const U32 key = STest::Pick::any();
    this->invoke_to_PingIn(0, key);
    // PingIn is declared "drop": a ping sent to a full queue is discarded
    if (this->m_queue.size() < QUEUE_DEPTH) {
        this->m_queue.push_back({false, key});
    }
}

void ActiveRateGroupRulesTester::dispatchHead(bool slip) {
    ASSERT_FALSE(this->m_queue.empty());
    const Message message = this->m_queue.front();
    this->m_queue.pop_front();
    this->clearHistory();
    this->m_calledPorts.clear();
    this->m_slipDuringCycle = slip;
    this->m_slipDelivered = false;
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, dispatchOne(this->component));
    this->m_slipDuringCycle = false;

    if (!message.isCycle) {
        ASSERT_from_PingOut_SIZE(1);
        ASSERT_from_PingOut(0, message.key);
        ASSERT_from_RateGroupMemberOut_SIZE(0);
        ASSERT_EVENTS_SIZE(0);
        ASSERT_TLM_SIZE(0);
        return;
    }

    // Every connected member is called once, in port order, with its context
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
    ASSERT_from_PingOut_SIZE(0);

    // RgMaxTime is "update on change": it never decreases and repeats are suppressed
    if (this->tlmHistory_RgMaxTime->size() > 0) {
        ASSERT_TLM_RgMaxTime_SIZE(1);
        const U32 reported = this->tlmHistory_RgMaxTime->at(0).arg;
        if (this->m_maxWritten) {
            ASSERT_GT(reported, this->m_max);
        }
        this->m_max = reported;
        this->m_maxWritten = true;
    } else {
        ASSERT_TRUE(this->m_maxWritten);
    }

    ASSERT_EQ(slip, this->m_slipDelivered);
    if (slip) {
        // A slip is counted every time, but its event is throttled
        this->m_slips++;
        ASSERT_TLM_RgCycleSlips_SIZE(1);
        ASSERT_TLM_RgCycleSlips(0, this->m_slips);
        if (this->m_throttle < ACTIVE_RATE_GROUP_OVERRUN_THROTTLE) {
            ASSERT_EVENTS_SIZE(1);
            ASSERT_EVENTS_RateGroupCycleSlip_SIZE(1);
            ASSERT_EVENTS_RateGroupCycleSlip(0, this->m_cycles);
            this->m_throttle++;
        } else {
            ASSERT_EVENTS_SIZE(0);
        }
    } else {
        // Each on-time cycle relaxes the throttle by one
        ASSERT_TLM_RgCycleSlips_SIZE(0);
        ASSERT_EVENTS_SIZE(0);
        if (this->m_throttle > 0) {
            this->m_throttle--;
        }
    }
    this->m_cycles++;
}

void ActiveRateGroupRulesTester::runRandomScenario(U32 steps) {
    Group__QueueCycle queueCycle;
    Group__QueuePing queuePing;
    Group__Dispatch dispatch;
    Group__DispatchSlip dispatchSlip;
    Group__Overflow overflow;
    Group__Configure configure;
    Group__ConfigureDeprecated configureDeprecated;
    STest::Rule<ActiveRateGroupRulesTester>* rules[] = {&queueCycle, &queuePing, &dispatch,           &dispatchSlip,
                                                        &overflow,   &configure, &configureDeprecated};
    STest::RandomScenario<ActiveRateGroupRulesTester> random("Random Group rules", rules, FW_NUM_ARRAY_ELEMENTS(rules));
    STest::BoundedScenario<ActiveRateGroupRulesTester> bounded("Bounded random Group rules", random, steps);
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

TEST(ActiveRateGroupRules, RandomAllConnected) {
    COMMENT("Random dispatch of the Group rules against a shadow model, every member port connected");
    STest::Random::seed();
    Svc::ActiveRateGroupRulesTester tester;
    tester.runRandomScenario(RANDOM_STEPS);
}

TEST(ActiveRateGroupRules, RandomSparselyConnected) {
    COMMENT("Random dispatch of the Group rules with only every third member port connected");
    STest::Random::seed();
    Svc::ActiveRateGroupRulesTester tester(3);
    tester.runRandomScenario(RANDOM_STEPS);
}

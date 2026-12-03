// ======================================================================
// \title  EventManagerRulesTester.cpp
// \brief  Black-box, rules-based test harness for EventManager
// ======================================================================

#include "EventManagerRulesTester.hpp"

#include <Fw/Test/UnitTest.hpp>
#include <config/EventManagerCfg.hpp>
#include "STest/Random/Random.hpp"
#include "STest/Scenario/BoundedScenario.hpp"
#include "STest/Scenario/RandomScenario.hpp"

namespace Svc {

namespace {
constexpr U32 RULES_MAX_HISTORY = 100;
constexpr FwEnumStoreType RULES_INSTANCE = 0;
}  // namespace

constexpr FwOpcodeType EventManagerRulesTester::OPCODE_SET_EVENT_FILTER;
constexpr FwOpcodeType EventManagerRulesTester::OPCODE_SET_ID_FILTER;
constexpr FwOpcodeType EventManagerRulesTester::OPCODE_DUMP_FILTER_STATE;
constexpr U32 EventManagerRulesTester::NUM_FILTERABLE;
constexpr FwSizeType EventManagerRulesTester::QUEUE_DEPTH;

// ----------------------------------------------------------------------
// Construction and destruction
// ----------------------------------------------------------------------

EventManagerRulesTester::EventManagerRulesTester(bool connectOutputs)
    : EventManagerGTestBase("EventManagerRulesTester", RULES_MAX_HISTORY),
      component("EventManager"),
      m_connectOutputs(connectOutputs),
      m_dropped(0),
      m_droppedReported(false),
      m_droppedLastReported(0),
      m_nextCmdSeq(0) {
    this->init();
    this->component.init(QUEUE_DEPTH, RULES_INSTANCE);

    this->connect_to_CmdDisp(0, this->component.get_CmdDisp_InputPort(0));
    this->connect_to_LogRecv(0, this->component.get_LogRecv_InputPort(0));
    this->connect_to_run(0, this->component.get_run_InputPort(0));
    this->connect_to_pingIn(0, this->component.get_pingIn_InputPort(0));
    this->component.set_CmdReg_OutputPort(0, this->get_from_CmdReg(0));
    this->component.set_CmdStatus_OutputPort(0, this->get_from_CmdStatus(0));
    this->component.set_Log_OutputPort(0, this->get_from_Log(0));
#if FW_ENABLE_TEXT_LOGGING == 1
    this->component.set_LogText_OutputPort(0, this->get_from_LogText(0));
#endif
    this->component.set_Tlm_OutputPort(0, this->get_from_Tlm(0));
    this->component.set_Time_OutputPort(0, this->get_from_Time(0));
    this->component.set_pingOut_OutputPort(0, this->get_from_pingOut(0));
    if (connectOutputs) {
        this->component.set_PktSend_OutputPort(0, this->get_from_PktSend(0));
        this->component.set_FatalAnnounce_OutputPort(0, this->get_from_FatalAnnounce(0));
    }

    // Start-up severity filter documented by the configuration
    this->m_enabled[filterIndex(Fw::LogSeverity::WARNING_HI)] = FILTER_WARNING_HI_DEFAULT;
    this->m_enabled[filterIndex(Fw::LogSeverity::WARNING_LO)] = FILTER_WARNING_LO_DEFAULT;
    this->m_enabled[filterIndex(Fw::LogSeverity::COMMAND)] = FILTER_COMMAND_DEFAULT;
    this->m_enabled[filterIndex(Fw::LogSeverity::ACTIVITY_HI)] = FILTER_ACTIVITY_HI_DEFAULT;
    this->m_enabled[filterIndex(Fw::LogSeverity::ACTIVITY_LO)] = FILTER_ACTIVITY_LO_DEFAULT;
    this->m_enabled[filterIndex(Fw::LogSeverity::DIAGNOSTIC)] = FILTER_DIAGNOSTIC_DEFAULT;
}

EventManagerRulesTester::~EventManagerRulesTester() {
    this->component.deinit();
}

// ----------------------------------------------------------------------
// Handlers for typed from ports
// ----------------------------------------------------------------------

void EventManagerRulesTester::from_PktSend_handler(FwIndexType portNum, Fw::ComBuffer& data, U32 context) {
    this->pushFromPortEntry_PktSend(data, context);
    this->m_packets.push_back(data);
}

// ----------------------------------------------------------------------
// Helpers
// ----------------------------------------------------------------------

U32 EventManagerRulesTester::filterIndex(Fw::LogSeverity severity) {
    switch (severity.e) {
        case Fw::LogSeverity::WARNING_HI:
            return 0;
        case Fw::LogSeverity::WARNING_LO:
            return 1;
        case Fw::LogSeverity::COMMAND:
            return 2;
        case Fw::LogSeverity::ACTIVITY_HI:
            return 3;
        case Fw::LogSeverity::ACTIVITY_LO:
            return 4;
        case Fw::LogSeverity::DIAGNOSTIC:
            return 5;
        default:
            return NUM_FILTERABLE;
    }
}

bool EventManagerRulesTester::expectForwarded(FwEventIdType id, Fw::LogSeverity severity) const {
    const U32 index = filterIndex(severity);
    if (index >= NUM_FILTERABLE) {
        // FATAL is never filtered, by severity or by ID
        return true;
    }
    return this->m_enabled[index] && (this->m_idFilter.count(id) == 0);
}

void EventManagerRulesTester::dispatch() {
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, dispatchOne(this->component));
}

void EventManagerRulesTester::assertQueueEmpty() {
    // Dispatching from an empty queue would block, so probe with a ping instead:
    // if the ping is the next message out, nothing was queued ahead of it
    const U32 pingsBefore = this->fromPortHistory_pingOut->size();
    const U32 key = 0xA5A55A5A;
    this->invoke_to_pingIn(0, key);
    this->dispatch();
    ASSERT_from_pingOut_SIZE(pingsBefore + 1);
    ASSERT_from_pingOut(pingsBefore, key);
}

void EventManagerRulesTester::setIdFilter(FwEventIdType id, bool enable) {
    this->clearHistory();
    const U32 cmdSeq = this->m_nextCmdSeq++;
    this->sendCmd_SET_ID_FILTER(0, cmdSeq, id, enable ? EventManager_Enabled::ENABLED : EventManager_Enabled::DISABLED);
    this->dispatch();
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_EVENTS_SIZE(1);
    const bool present = (this->m_idFilter.count(id) != 0);
    if (enable) {
        if (present || (this->m_idFilter.size() < TELEM_ID_FILTER_SIZE)) {
            this->m_idFilter.insert(id);
            ASSERT_EVENTS_ID_FILTER_ENABLED_SIZE(1);
            ASSERT_EVENTS_ID_FILTER_ENABLED(0, id);
            ASSERT_CMD_RESPONSE(0, OPCODE_SET_ID_FILTER, cmdSeq, Fw::CmdResponse::OK);
        } else {
            ASSERT_EVENTS_ID_FILTER_LIST_FULL_SIZE(1);
            ASSERT_EVENTS_ID_FILTER_LIST_FULL(0, id);
            ASSERT_CMD_RESPONSE(0, OPCODE_SET_ID_FILTER, cmdSeq, Fw::CmdResponse::EXECUTION_ERROR);
        }
    } else {
        if (present) {
            this->m_idFilter.erase(id);
            ASSERT_EVENTS_ID_FILTER_REMOVED_SIZE(1);
            ASSERT_EVENTS_ID_FILTER_REMOVED(0, id);
            ASSERT_CMD_RESPONSE(0, OPCODE_SET_ID_FILTER, cmdSeq, Fw::CmdResponse::OK);
        } else {
            ASSERT_EVENTS_ID_FILTER_NOT_FOUND_SIZE(1);
            ASSERT_EVENTS_ID_FILTER_NOT_FOUND(0, id);
            ASSERT_CMD_RESPONSE(0, OPCODE_SET_ID_FILTER, cmdSeq, Fw::CmdResponse::EXECUTION_ERROR);
        }
    }
    ASSERT_from_PktSend_SIZE(0);
    ASSERT_TLM_SIZE(0);
}

void EventManagerRulesTester::runAndCheckDropped() {
    this->clearHistory();
    this->invoke_to_run(0, 0);
    this->dispatch();
    // EventsDropped is "update on change": it is written the first time and when the count changes
    if (!this->m_droppedReported || (this->m_dropped != this->m_droppedLastReported)) {
        ASSERT_TLM_SIZE(1);
        ASSERT_TLM_EventsDropped(0, this->m_dropped);
        this->m_droppedReported = true;
        this->m_droppedLastReported = this->m_dropped;
    } else {
        ASSERT_TLM_SIZE(0);
    }
    ASSERT_EVENTS_SIZE(0);
    ASSERT_from_PktSend_SIZE(0);
    ASSERT_CMD_RESPONSE_SIZE(0);
}

void EventManagerRulesTester::checkPacket(U32 index,
                                          FwEventIdType id,
                                          const Fw::Time& timeTag,
                                          const Fw::LogBuffer& args) {
    ASSERT_LT(index, this->m_packets.size());
    Fw::LogPacket packet;
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, packet.deserializeFrom(this->m_packets[index]));
    ASSERT_EQ(id, packet.getId());
    ASSERT_EQ(timeTag, packet.getTimeTag());
    ASSERT_EQ(args, packet.getLogBuffer());
}

void EventManagerRulesTester::runRandomScenario(U32 steps) {
    Events__Log log;
    Events__LogOversize logOversize;
    Events__SetSeverityFilter setSeverityFilter;
    Events__AddIdFilter addIdFilter;
    Events__RemoveIdFilter removeIdFilter;
    Events__FillIdFilter fillIdFilter;
    Events__DumpFilterState dumpFilterState;
    Events__Run run;
    Events__Ping ping;
    Events__QueueOverflow queueOverflow;
    STest::Rule<EventManagerRulesTester>* rules[] = {
        &log, &logOversize, &setSeverityFilter, &addIdFilter, &removeIdFilter, &fillIdFilter, &dumpFilterState,
        &run, &ping,        &queueOverflow,
    };
    STest::RandomScenario<EventManagerRulesTester> random("Random Events rules", rules, FW_NUM_ARRAY_ELEMENTS(rules));
    STest::BoundedScenario<EventManagerRulesTester> bounded("Bounded random Events rules", random, steps);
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

TEST(EventManagerRules, RandomConnected) {
    COMMENT("Random dispatch of the Events rules against a shadow model, all outputs connected");
    STest::Random::seed();
    Svc::EventManagerRulesTester tester;
    tester.runRandomScenario(RANDOM_STEPS);
}

TEST(EventManagerRules, RandomOutputsDisconnected) {
    COMMENT("Random dispatch of the Events rules with PktSend and FatalAnnounce unconnected");
    STest::Random::seed();
    Svc::EventManagerRulesTester tester(false);
    tester.runRandomScenario(RANDOM_STEPS);
}

// ======================================================================
// \title  ActiveTextLoggerRulesTester.cpp
// \brief  Black-box, rules-based tests for ActiveTextLogger
//
// The component is driven only through its input port and its public
// configuration functions, and observed only through the text it logs.
// Expected behavior comes from a shadow model of the two filters.
// ======================================================================

#include <gtest/gtest.h>
#include <Fw/Logger/Logger.hpp>
#include <Fw/Test/UnitTest.hpp>
#include <Fw/Time/Time.hpp>
#include <Fw/Types/String.hpp>
#include <cinttypes>
#include <cstdio>
#include <deque>
#include <set>
#include <string>
#include <vector>

#include "ActiveTextLoggerGTestBase.hpp"
#include "STest/Pick/Pick.hpp"
#include "STest/Random/Random.hpp"
#include "STest/Scenario/BoundedScenario.hpp"
#include "STest/Scenario/RandomScenario.hpp"
#include "Svc/ActiveTextLogger/ActiveTextLogger.hpp"
#include "TestUtils/RuleBasedTesting.hpp"
#include "config/ActiveTextLoggerCfg.hpp"

namespace Svc {

namespace {

constexpr FwSizeType RULES_QUEUE_DEPTH = 10;
constexpr FwEnumStoreType RULES_INSTANCE = 0;
constexpr FwSizeType RULES_MAX_HISTORY = 10;

//! The severities and the names they are logged with
struct Severity {
    Fw::LogSeverity::T value;
    const char* name;
};
const Severity SEVERITIES[] = {
    {Fw::LogSeverity::FATAL, "FATAL"},
    {Fw::LogSeverity::WARNING_HI, "WARNING_HI"},
    {Fw::LogSeverity::WARNING_LO, "WARNING_LO"},
    {Fw::LogSeverity::COMMAND, "COMMAND"},
    {Fw::LogSeverity::ACTIVITY_HI, "ACTIVITY_HI"},
    {Fw::LogSeverity::ACTIVITY_LO, "ACTIVITY_LO"},
    {Fw::LogSeverity::DIAGNOSTIC, "DIAGNOSTIC"},
};
constexpr U32 NUM_SEVERITIES = FW_NUM_ARRAY_ELEMENTS(SEVERITIES);

//! Event IDs come from a small range so that filtered IDs are hit often
constexpr U32 MAX_EVENT_ID = 40;

//! Logger that keeps every message
class CapturingLogger : public Fw::Logger {
  public:
    void writeMessage(const Fw::ConstStringBase& message) override { this->m_messages.push_back(message.toChar()); }
    std::vector<std::string> m_messages;
};

}  // namespace

class ActiveTextLoggerRulesTester : public ActiveTextLoggerGTestBase {
  public:
    ActiveTextLoggerRulesTester()
        : ActiveTextLoggerGTestBase("Tester", RULES_MAX_HISTORY), component("ActiveTextLogger") {
        this->init();
        this->component.init(RULES_QUEUE_DEPTH, RULES_INSTANCE);
        this->connect_to_TextLogger(0, this->component.get_TextLogger_InputPort(0));
        // Every severity is logged by default, except DIAGNOSTIC
        for (U32 index = 0; index < NUM_SEVERITIES; index++) {
            this->m_enabled[index] = (SEVERITIES[index].value != Fw::LogSeverity::DIAGNOSTIC);
        }
        Fw::Logger::registerLogger(&this->m_logger);
    }

    ~ActiveTextLoggerRulesTester() {
        Fw::Logger::registerLogger(nullptr);
        this->component.deinit();
    }

    // ----------------------------------------------------------------------
    // Rules (group: Log)
    // ----------------------------------------------------------------------

    //! Enable or disable logging of a severity
    FW_RBT_DEFINE_RULE(ActiveTextLoggerRulesTester, Log, SetSeverityFilter);

    //! Replace the list of event IDs that are not logged
    FW_RBT_DEFINE_RULE(ActiveTextLoggerRulesTester, Log, ConfigureIds);

    //! Send an event: it is queued unless a filter removes it
    FW_RBT_DEFINE_RULE(ActiveTextLoggerRulesTester, Log, SendEvent);

    //! Run the component task once: the oldest queued event is logged
    FW_RBT_DEFINE_RULE(ActiveTextLoggerRulesTester, Log, Dispatch);

  public:
    //! Apply the Log rules in a random order
    void runRandomScenario(U32 steps) {
        Log__SetSeverityFilter setSeverityFilter;
        Log__ConfigureIds configureIds;
        Log__SendEvent sendEvent;
        Log__Dispatch dispatch;
        STest::Rule<ActiveTextLoggerRulesTester>* rules[] = {&setSeverityFilter, &configureIds, &sendEvent, &sendEvent,
                                                             &sendEvent,         &dispatch,     &dispatch};
        STest::RandomScenario<ActiveTextLoggerRulesTester> random("Random Log rules", rules,
                                                                  FW_NUM_ARRAY_ELEMENTS(rules));
        STest::BoundedScenario<ActiveTextLoggerRulesTester> bounded("Bounded random Log rules", random, steps);
        const U32 applied = bounded.run(*this);
        ASSERT_EQ(steps, applied);
        // Everything still queued is logged in order
        while (!this->m_queued.empty()) {
            dispatch.apply(*this);
        }
    }

  private:
    ActiveTextLogger component;        //!< Component under test
    CapturingLogger m_logger;          //!< Receives the logged text
    bool m_enabled[NUM_SEVERITIES];    //!< Model: whether each severity is logged
    std::set<FwEventIdType> m_ids;     //!< Model: event IDs that are not logged
    std::deque<std::string> m_queued;  //!< Model: text queued but not yet logged
};

bool ActiveTextLoggerRulesTester::Log__SetSeverityFilter__precondition() const {
    return true;
}

void ActiveTextLoggerRulesTester::Log__SetSeverityFilter__action() {
    const U32 index = STest::Pick::lowerUpper(0, NUM_SEVERITIES - 1);
    const bool enabled = (STest::Pick::lowerUpper(0, 1) == 1);
    this->component.setSeverityFilter(SEVERITIES[index].value, enabled);
    // FATAL events cannot be filtered out
    if (SEVERITIES[index].value != Fw::LogSeverity::FATAL) {
        this->m_enabled[index] = enabled;
    }
}

bool ActiveTextLoggerRulesTester::Log__ConfigureIds__precondition() const {
    return true;
}

void ActiveTextLoggerRulesTester::Log__ConfigureIds__action() {
    // Anything from no IDs to a full list; an ID may appear twice
    FwEventIdType ids[ACTIVE_TEXT_LOGGER_ID_FILTER_SIZE];
    const FwSizeType count = STest::Pick::lowerUpper(0, ACTIVE_TEXT_LOGGER_ID_FILTER_SIZE);
    this->m_ids.clear();
    for (FwSizeType index = 0; index < count; index++) {
        ids[index] = static_cast<FwEventIdType>(STest::Pick::lowerUpper(0, MAX_EVENT_ID));
        this->m_ids.insert(ids[index]);
    }
    this->component.configure((count == 0) ? nullptr : ids, count);
}

bool ActiveTextLoggerRulesTester::Log__SendEvent__precondition() const {
    // A full queue is an assertion failure, which this test does not cover
    return this->m_queued.size() < RULES_QUEUE_DEPTH;
}

void ActiveTextLoggerRulesTester::Log__SendEvent__action() {
    const U32 index = STest::Pick::lowerUpper(0, NUM_SEVERITIES - 1);
    const FwEventIdType id = static_cast<FwEventIdType>(STest::Pick::lowerUpper(0, MAX_EVENT_ID));
    Fw::Time time(TimeBase::TB_PROC_TIME, STest::Pick::any(), STest::Pick::lowerUpper(0, 999999));
    Fw::TextLogString text;
    text.format("message %" PRIu32, STest::Pick::any());
    this->invoke_to_TextLogger(0, id, time, Fw::LogSeverity(SEVERITIES[index].value), text);
    // Nothing is logged until the component task runs
    ASSERT_TRUE(this->m_logger.m_messages.empty());
    if (this->m_enabled[index] && (this->m_ids.count(id) == 0)) {
        Fw::String expected;
        expected.format("EVENT: (%" PRI_FwEventIdType ") (%" PRI_FwTimeBaseStoreType ":%" PRIu32 ",%" PRIu32
                        ") %s: %s\n",
                        id, static_cast<FwTimeBaseStoreType>(time.getTimeBase()), time.getSeconds(), time.getUSeconds(),
                        SEVERITIES[index].name, text.toChar());
        this->m_queued.push_back(expected.toChar());
    }
}

bool ActiveTextLoggerRulesTester::Log__Dispatch__precondition() const {
    // The task blocks on an empty queue
    return !this->m_queued.empty();
}

void ActiveTextLoggerRulesTester::Log__Dispatch__action() {
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, dispatchOne(this->component));
    ASSERT_EQ(1U, this->m_logger.m_messages.size());
    ASSERT_EQ(this->m_queued.front(), this->m_logger.m_messages[0]);
    this->m_queued.pop_front();
    this->m_logger.m_messages.clear();
}

TEST(ActiveTextLoggerRules, Random) {
    REQUIREMENT("ISF-ATL-001");
    REQUIREMENT("ISF-ATL-003");
    STest::Random::seed();
    ActiveTextLoggerRulesTester tester;
    tester.runRandomScenario(20000);
}

}  // namespace Svc

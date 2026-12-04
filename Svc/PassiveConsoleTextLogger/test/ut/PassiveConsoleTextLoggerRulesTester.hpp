// ======================================================================
// \title  PassiveConsoleTextLoggerRulesTester.hpp
// \brief  Black-box, rules-based test harness for PassiveConsoleTextLogger
//
// This tester drives the component exclusively through its TextLogger port
// and its public configuration calls, and observes only the text handed to
// the registered Fw::Logger. It is NOT a friend of the component and never
// reads component internals. Expected results come from a shadow model of
// the severity and event ID filters.
// ======================================================================

#ifndef SVC_PASSIVE_CONSOLE_TEXT_LOGGER_RULES_TESTER_HPP
#define SVC_PASSIVE_CONSOLE_TEXT_LOGGER_RULES_TESTER_HPP

#include <string>
#include <vector>

#include <Fw/Logger/Logger.hpp>
#include "PassiveTextLoggerGTestBase.hpp"
#include "Svc/PassiveConsoleTextLogger/ConsoleTextLoggerImpl.hpp"
#include "TestUtils/RuleBasedTesting.hpp"

namespace Svc {

class PassiveConsoleTextLoggerRulesTester : public PassiveTextLoggerGTestBase {
  public:
    PassiveConsoleTextLoggerRulesTester();

    ~PassiveConsoleTextLoggerRulesTester();

  public:
    // ----------------------------------------------------------------------
    // Rules (group: Log)
    // ----------------------------------------------------------------------

    //! Send a text event with a random severity and ID
    FW_RBT_DEFINE_RULE(PassiveConsoleTextLoggerRulesTester, Log, Event);

    //! Send a text event whose ID is in the ID filter
    FW_RBT_DEFINE_RULE(PassiveConsoleTextLoggerRulesTester, Log, FilteredIdEvent);

    //! Enable or disable a severity
    FW_RBT_DEFINE_RULE(PassiveConsoleTextLoggerRulesTester, Log, SetSeverityFilter);

    //! Replace the event ID filter
    FW_RBT_DEFINE_RULE(PassiveConsoleTextLoggerRulesTester, Log, ConfigureIds);

  public:
    //! Apply the Log rules in a random order
    void runRandomScenario(U32 steps);

  private:
    //! Logger that captures the text written by the component
    class CaptureLogger : public Fw::Logger {
      public:
        void writeMessage(const Fw::ConstStringBase& message) override;
        std::vector<std::string> m_messages;
    };

    //! Number of severities that can be filtered
    static constexpr U32 NUM_FILTERABLE = 6;

    //! Position of a filterable severity in the shadow filter
    static U32 filterIndex(Fw::LogSeverity severity);

    //! Whether the shadow model expects the event to be dropped
    bool expectDropped(FwEventIdType id, Fw::LogSeverity severity) const;

    //! Send an event and check whether and how it was written
    void sendAndCheck(FwEventIdType id, Fw::LogSeverity severity, const char* severityName);

  private:
    ConsoleTextLoggerImpl component;           //!< The component under test
    CaptureLogger m_logger;                    //!< Captures the component's output
    bool m_enabled[NUM_FILTERABLE];            //!< Shadow severity filter
    std::vector<FwEventIdType> m_filteredIds;  //!< Shadow event ID filter
};

}  // namespace Svc

#endif

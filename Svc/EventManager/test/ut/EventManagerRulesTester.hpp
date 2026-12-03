// ======================================================================
// \title  EventManagerRulesTester.hpp
// \brief  Black-box, rules-based test harness for EventManager
//
// This tester drives EventManager exclusively through its ports and
// commands and checks only what leaves the component (packets, FATAL
// announcements, command responses, events, telemetry, ping replies). It
// is deliberately NOT a friend of EventManager and never reads component
// internals. Expected results come from a shadow model of the severity
// filter, the ID filter and the message queue.
// ======================================================================

#ifndef SVC_EVENTMANAGER_RULES_TESTER_HPP
#define SVC_EVENTMANAGER_RULES_TESTER_HPP

#include <set>
#include <vector>

#include <Fw/Log/LogPacket.hpp>
#include "EventManagerGTestBase.hpp"
#include "Svc/EventManager/EventManager.hpp"
#include "TestUtils/RuleBasedTesting.hpp"

namespace Svc {

class EventManagerRulesTester : public EventManagerGTestBase {
  public:
    //! Construct the tester
    //! \param connectOutputs: when false, PktSend and FatalAnnounce are left unconnected
    explicit EventManagerRulesTester(bool connectOutputs = true);

    ~EventManagerRulesTester();

  public:
    // ----------------------------------------------------------------------
    // Rules (group: Events)
    // ----------------------------------------------------------------------

    //! Receive an event with a random severity and ID
    FW_RBT_DEFINE_RULE(EventManagerRulesTester, Events, Log);

    //! Receive an event whose arguments are too large to packetize
    FW_RBT_DEFINE_RULE(EventManagerRulesTester, Events, LogOversize);

    //! SET_EVENT_FILTER command
    FW_RBT_DEFINE_RULE(EventManagerRulesTester, Events, SetSeverityFilter);

    //! SET_ID_FILTER command enabling an ID
    FW_RBT_DEFINE_RULE(EventManagerRulesTester, Events, AddIdFilter);

    //! SET_ID_FILTER command removing an ID
    FW_RBT_DEFINE_RULE(EventManagerRulesTester, Events, RemoveIdFilter);

    //! Fill the ID filter to capacity
    FW_RBT_DEFINE_RULE(EventManagerRulesTester, Events, FillIdFilter);

    //! DUMP_FILTER_STATE command
    FW_RBT_DEFINE_RULE(EventManagerRulesTester, Events, DumpFilterState);

    //! Scheduler tick that reports the dropped-message count
    FW_RBT_DEFINE_RULE(EventManagerRulesTester, Events, Run);

    //! Ping
    FW_RBT_DEFINE_RULE(EventManagerRulesTester, Events, Ping);

    //! Overflow the message queue, then drain it
    FW_RBT_DEFINE_RULE(EventManagerRulesTester, Events, QueueOverflow);

  public:
    //! Apply the Events rules in a random order
    void runRandomScenario(U32 steps);

  private:
    // Command opcodes as declared in EventManager.fpp (the component's own constants are not public)
    static constexpr FwOpcodeType OPCODE_SET_EVENT_FILTER = 0;
    static constexpr FwOpcodeType OPCODE_SET_ID_FILTER = 2;
    static constexpr FwOpcodeType OPCODE_DUMP_FILTER_STATE = 3;

    //! Number of severities that can be filtered
    static constexpr U32 NUM_FILTERABLE = 6;

    //! Queue depth given to the component
    static constexpr FwSizeType QUEUE_DEPTH = 10;

    // ----------------------------------------------------------------------
    // Handlers for typed from ports
    // ----------------------------------------------------------------------

    void from_PktSend_handler(FwIndexType portNum, Fw::ComBuffer& data, U32 context) override;

    // ----------------------------------------------------------------------
    // Helpers
    // ----------------------------------------------------------------------

    //! Position of a filterable severity in the shadow filter (NUM_FILTERABLE for FATAL)
    static U32 filterIndex(Fw::LogSeverity severity);

    //! Whether the shadow model expects the event to be forwarded
    bool expectForwarded(FwEventIdType id, Fw::LogSeverity severity) const;

    //! Dispatch one queued message, which must exist
    void dispatch();

    //! Assert that the queue is empty (adds one entry to the pingOut history)
    void assertQueueEmpty();

    //! Send SET_ID_FILTER and check the response against the model
    void setIdFilter(FwEventIdType id, bool enable);

    //! Send run, dispatch it and check the dropped-message telemetry
    void runAndCheckDropped();

    //! Check the packet captured at the given position
    void checkPacket(U32 index, FwEventIdType id, const Fw::Time& timeTag, const Fw::LogBuffer& args);

  private:
    EventManager component;                //!< The component under test
    const bool m_connectOutputs;           //!< Whether PktSend and FatalAnnounce are connected
    bool m_enabled[NUM_FILTERABLE];        //!< Shadow severity filter
    std::set<FwEventIdType> m_idFilter;    //!< Shadow ID filter
    FwSizeType m_dropped;                  //!< Expected number of dropped messages
    bool m_droppedReported;                //!< Whether the dropped count has been written to telemetry
    FwSizeType m_droppedLastReported;      //!< Last dropped count written to telemetry
    U32 m_nextCmdSeq;                      //!< Command sequence number generator
    std::vector<Fw::ComBuffer> m_packets;  //!< Packets captured on PktSend
};

}  // namespace Svc

#endif

// ======================================================================
// \title  Events.cpp
// \brief  Rule implementations for the Events rule group (black-box)
// ======================================================================

#include <Fw/Test/UnitTest.hpp>
#include <config/EventManagerCfg.hpp>
#include "STest/Pick/Pick.hpp"
#include "Svc/EventManager/test/ut/EventManagerRulesTester.hpp"

namespace Svc {

namespace {

const Fw::LogSeverity::T SEVERITIES[] = {
    Fw::LogSeverity::FATAL,       Fw::LogSeverity::WARNING_HI,  Fw::LogSeverity::WARNING_LO, Fw::LogSeverity::COMMAND,
    Fw::LogSeverity::ACTIVITY_HI, Fw::LogSeverity::ACTIVITY_LO, Fw::LogSeverity::DIAGNOSTIC,
};

const Fw::LogSeverity::T FILTERABLE[] = {
    Fw::LogSeverity::WARNING_HI,  Fw::LogSeverity::WARNING_LO,  Fw::LogSeverity::COMMAND,
    Fw::LogSeverity::ACTIVITY_HI, Fw::LogSeverity::ACTIVITY_LO, Fw::LogSeverity::DIAGNOSTIC,
};

//! Event IDs come from a small range so they collide with the ID filter
constexpr U32 ID_RANGE = 2 * TELEM_ID_FILTER_SIZE;

FwEventIdType pickId() {
    return static_cast<FwEventIdType>(STest::Pick::startLength(0, ID_RANGE));
}

Fw::Time pickTime() {
    return Fw::Time(TimeBase::TB_WORKSTATION_TIME, STest::Pick::any(), STest::Pick::startLength(0, 1000000));
}

}  // namespace

// ----------------------------------------------------------------------
// Log: an event is packetized unless its severity or ID is filtered
// ----------------------------------------------------------------------

bool EventManagerRulesTester::Events__Log__precondition() const {
    return true;
}

void EventManagerRulesTester::Events__Log__action() {
    this->clearHistory();
    this->m_packets.clear();
    const FwEventIdType id = pickId();
    const Fw::LogSeverity severity = SEVERITIES[STest::Pick::startLength(0, FW_NUM_ARRAY_ELEMENTS(SEVERITIES))];
    Fw::Time timeTag = pickTime();
    Fw::LogBuffer args;
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, args.serializeFrom(static_cast<U32>(STest::Pick::any())));
    this->invoke_to_LogRecv(0, id, timeTag, severity, args);

    if (!this->expectForwarded(id, severity)) {
        // A filtered event is not even queued
        this->assertQueueEmpty();
        ASSERT_from_PktSend_SIZE(0);
        ASSERT_from_FatalAnnounce_SIZE(0);
        return;
    }

    // FATAL is announced immediately, before the packet leaves the queue
    const bool fatal = (severity == Fw::LogSeverity::FATAL);
    if (fatal && this->m_connectOutputs) {
        ASSERT_from_FatalAnnounce_SIZE(1);
        ASSERT_from_FatalAnnounce(0, id);
    } else {
        ASSERT_from_FatalAnnounce_SIZE(0);
    }
    ASSERT_from_PktSend_SIZE(0);

    this->dispatch();
    if (this->m_connectOutputs) {
        ASSERT_from_PktSend_SIZE(1);
        this->checkPacket(0, id, timeTag, args);
    } else {
        ASSERT_from_PktSend_SIZE(0);
    }
    ASSERT_EVENTS_SIZE(0);
    ASSERT_TLM_SIZE(0);
    ASSERT_CMD_RESPONSE_SIZE(0);
}

// ----------------------------------------------------------------------
// LogOversize: arguments that fill the log buffer do not fit in a packet
// and the event is dropped instead of being sent
// ----------------------------------------------------------------------

bool EventManagerRulesTester::Events__LogOversize__precondition() const {
    return true;
}

void EventManagerRulesTester::Events__LogOversize__action() {
    this->clearHistory();
    this->m_packets.clear();
    const FwEventIdType id = pickId();
    Fw::Time timeTag = pickTime();
    Fw::LogBuffer args;
    while (args.getDeserializeSizeLeft() < args.getCapacity()) {
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, args.serializeFrom(static_cast<U8>(STest::Pick::any())));
    }
    // FATAL always passes the filters
    this->invoke_to_LogRecv(0, id, timeTag, Fw::LogSeverity::FATAL, args);
    this->dispatch();
    ASSERT_from_PktSend_SIZE(0);
    ASSERT_EVENTS_SIZE(0);
    ASSERT_TLM_SIZE(0);
}

// ----------------------------------------------------------------------
// SetSeverityFilter: enable or disable forwarding of one severity
// ----------------------------------------------------------------------

bool EventManagerRulesTester::Events__SetSeverityFilter__precondition() const {
    return true;
}

void EventManagerRulesTester::Events__SetSeverityFilter__action() {
    this->clearHistory();
    const Fw::LogSeverity severity = FILTERABLE[STest::Pick::startLength(0, FW_NUM_ARRAY_ELEMENTS(FILTERABLE))];
    const U32 index = filterIndex(severity);
    const bool enable = (STest::Pick::lowerUpper(0, 1) == 1);
    const U32 cmdSeq = this->m_nextCmdSeq++;
    // The command's FilterSeverity enumerators are ordered like the filter index
    this->sendCmd_SET_EVENT_FILTER(0, cmdSeq, static_cast<EventManager_FilterSeverity::T>(index),
                                   enable ? EventManager_Enabled::ENABLED : EventManager_Enabled::DISABLED);
    this->m_enabled[index] = enable;
    // The command is synchronous
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, OPCODE_SET_EVENT_FILTER, cmdSeq, Fw::CmdResponse::OK);
    ASSERT_EVENTS_SIZE(0);
    this->assertQueueEmpty();
}

// ----------------------------------------------------------------------
// AddIdFilter / RemoveIdFilter / FillIdFilter
// ----------------------------------------------------------------------

bool EventManagerRulesTester::Events__AddIdFilter__precondition() const {
    return true;
}

void EventManagerRulesTester::Events__AddIdFilter__action() {
    this->setIdFilter(pickId(), true);
}

bool EventManagerRulesTester::Events__RemoveIdFilter__precondition() const {
    return true;
}

void EventManagerRulesTester::Events__RemoveIdFilter__action() {
    this->setIdFilter(pickId(), false);
}

bool EventManagerRulesTester::Events__FillIdFilter__precondition() const {
    return this->m_idFilter.size() < TELEM_ID_FILTER_SIZE;
}

void EventManagerRulesTester::Events__FillIdFilter__action() {
    for (FwEventIdType id = 0; this->m_idFilter.size() < TELEM_ID_FILTER_SIZE; id++) {
        ASSERT_LT(id, ID_RANGE);
        if (this->m_idFilter.count(id) == 0) {
            this->setIdFilter(id, true);
        }
    }
    // The list is full: a new ID is refused, a listed ID is still accepted
    for (FwEventIdType id = 0; id < ID_RANGE; id++) {
        if (this->m_idFilter.count(id) == 0) {
            this->setIdFilter(id, true);
            ASSERT_EQ(0U, this->m_idFilter.count(id));
            break;
        }
    }
    this->setIdFilter(*this->m_idFilter.begin(), true);
}

// ----------------------------------------------------------------------
// DumpFilterState: one event per severity, one per filtered ID
// ----------------------------------------------------------------------

bool EventManagerRulesTester::Events__DumpFilterState__precondition() const {
    return true;
}

void EventManagerRulesTester::Events__DumpFilterState__action() {
    this->clearHistory();
    const U32 cmdSeq = this->m_nextCmdSeq++;
    this->sendCmd_DUMP_FILTER_STATE(0, cmdSeq);
    this->dispatch();
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, OPCODE_DUMP_FILTER_STATE, cmdSeq, Fw::CmdResponse::OK);
    ASSERT_EVENTS_SIZE(NUM_FILTERABLE + this->m_idFilter.size());
    ASSERT_EVENTS_SEVERITY_FILTER_STATE_SIZE(NUM_FILTERABLE);
    for (U32 index = 0; index < NUM_FILTERABLE; index++) {
        ASSERT_EVENTS_SEVERITY_FILTER_STATE(index, static_cast<EventManager_FilterSeverity::T>(index),
                                            this->m_enabled[index]);
    }
    // The order in which filtered IDs are reported is not specified: compare as sets
    ASSERT_EVENTS_ID_FILTER_ENABLED_SIZE(this->m_idFilter.size());
    std::set<FwEventIdType> reported;
    for (U32 i = 0; i < this->eventHistory_ID_FILTER_ENABLED->size(); i++) {
        reported.insert(this->eventHistory_ID_FILTER_ENABLED->at(i).ID);
    }
    ASSERT_EQ(this->m_idFilter, reported);
}

// ----------------------------------------------------------------------
// Run: report the dropped-message count
// ----------------------------------------------------------------------

bool EventManagerRulesTester::Events__Run__precondition() const {
    return true;
}

void EventManagerRulesTester::Events__Run__action() {
    this->runAndCheckDropped();
    // Repeated ticks before a dispatch queue only one report
    this->clearHistory();
    this->invoke_to_run(0, 0);
    this->invoke_to_run(0, 0);
    this->dispatch();
    this->assertQueueEmpty();
    ASSERT_TLM_SIZE(0);
}

// ----------------------------------------------------------------------
// Ping: the key is echoed
// ----------------------------------------------------------------------

bool EventManagerRulesTester::Events__Ping__precondition() const {
    return true;
}

void EventManagerRulesTester::Events__Ping__action() {
    this->clearHistory();
    const U32 key = STest::Pick::any();
    this->invoke_to_pingIn(0, key);
    this->dispatch();
    ASSERT_from_pingOut_SIZE(1);
    ASSERT_from_pingOut(0, key);
}

// ----------------------------------------------------------------------
// QueueOverflow: with the queue full, further events, pings and ticks are
// dropped without disturbing the queued events, and reporting recovers
// ----------------------------------------------------------------------

bool EventManagerRulesTester::Events__QueueOverflow__precondition() const {
    return true;
}

void EventManagerRulesTester::Events__QueueOverflow__action() {
    this->clearHistory();
    this->m_packets.clear();
    Fw::Time timeTag = pickTime();
    Fw::LogBuffer args;
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, args.serializeFrom(static_cast<U32>(STest::Pick::any())));
    // FATAL always passes the filters: fill the queue
    for (FwSizeType i = 0; i < QUEUE_DEPTH; i++) {
        this->invoke_to_LogRecv(0, static_cast<FwEventIdType>(i), timeTag, Fw::LogSeverity::FATAL, args);
    }
    // Each of these arrives at a full queue
    this->invoke_to_LogRecv(0, static_cast<FwEventIdType>(QUEUE_DEPTH), timeTag, Fw::LogSeverity::FATAL, args);
    this->m_dropped++;
    this->invoke_to_pingIn(0, STest::Pick::any());
    this->m_dropped++;
    this->invoke_to_run(0, 0);

    // The queued events come out in order and nothing else does
    for (FwSizeType i = 0; i < QUEUE_DEPTH; i++) {
        this->dispatch();
    }
    ASSERT_from_pingOut_SIZE(0);
    this->assertQueueEmpty();
    ASSERT_TLM_SIZE(0);
    if (this->m_connectOutputs) {
        ASSERT_from_PktSend_SIZE(QUEUE_DEPTH);
        // The announcement is not queued, so the dropped event is announced too
        ASSERT_from_FatalAnnounce_SIZE(QUEUE_DEPTH + 1);
        for (FwSizeType i = 0; i < QUEUE_DEPTH; i++) {
            this->checkPacket(static_cast<U32>(i), static_cast<FwEventIdType>(i), timeTag, args);
        }
    } else {
        ASSERT_from_PktSend_SIZE(0);
        ASSERT_from_FatalAnnounce_SIZE(0);
    }

    // The dropped tick does not block later ticks, which report the new count
    this->runAndCheckDropped();
}

}  // namespace Svc

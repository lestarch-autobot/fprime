// ======================================================================
// \title  Group.cpp
// \brief  Rule implementations for the Group rule group (black-box)
// ======================================================================

#include <Fw/Test/UnitTest.hpp>
#include "Svc/ActiveRateGroup/test/ut/ActiveRateGroupRulesTester.hpp"

namespace Svc {

// ----------------------------------------------------------------------
// QueueCycle / QueuePing: nothing leaves the component until dispatch
// ----------------------------------------------------------------------

bool ActiveRateGroupRulesTester::Group__QueueCycle__precondition() const {
    return this->m_queue.size() < QUEUE_DEPTH;
}

void ActiveRateGroupRulesTester::Group__QueueCycle__action() {
    this->clearHistory();
    this->sendCycle();
    ASSERT_from_RateGroupMemberOut_SIZE(0);
    ASSERT_EVENTS_SIZE(0);
    ASSERT_TLM_SIZE(0);
}

bool ActiveRateGroupRulesTester::Group__QueuePing__precondition() const {
    return this->m_queue.size() < QUEUE_DEPTH;
}

void ActiveRateGroupRulesTester::Group__QueuePing__action() {
    this->clearHistory();
    this->sendPing();
    ASSERT_from_PingOut_SIZE(0);
    ASSERT_EVENTS_SIZE(0);
    ASSERT_TLM_SIZE(0);
}

// ----------------------------------------------------------------------
// Dispatch: messages leave the queue in arrival order
// ----------------------------------------------------------------------

bool ActiveRateGroupRulesTester::Group__Dispatch__precondition() const {
    return !this->m_queue.empty();
}

void ActiveRateGroupRulesTester::Group__Dispatch__action() {
    this->dispatchHead(false);
}

// ----------------------------------------------------------------------
// DispatchSlip: the next cycle arrives before the current one finishes
// ----------------------------------------------------------------------

bool ActiveRateGroupRulesTester::Group__DispatchSlip__precondition() const {
    return !this->m_queue.empty() && this->m_queue.front().isCycle;
}

void ActiveRateGroupRulesTester::Group__DispatchSlip__action() {
    this->dispatchHead(true);
}

// ----------------------------------------------------------------------
// Overflow: messages sent to a full queue are dropped without effect
// ----------------------------------------------------------------------

bool ActiveRateGroupRulesTester::Group__Overflow__precondition() const {
    return true;
}

void ActiveRateGroupRulesTester::Group__Overflow__action() {
    this->clearHistory();
    while (this->m_queue.size() < QUEUE_DEPTH) {
        this->sendPing();
    }
    this->sendCycle();
    this->sendPing();
    ASSERT_EQ(QUEUE_DEPTH, this->m_queue.size());
    // Drain: exactly the messages that fit come out, in order, and no cycle slips
    while (!this->m_queue.empty()) {
        this->dispatchHead(false);
    }
}

// ----------------------------------------------------------------------
// Configure / ConfigureDeprecated: later cycles use the new contexts
// ----------------------------------------------------------------------

bool ActiveRateGroupRulesTester::Group__Configure__precondition() const {
    return true;
}

void ActiveRateGroupRulesTester::Group__Configure__action() {
    this->clearHistory();
    this->pickContexts();
    ActiveRateGroup::ContextArray contexts;
    for (FwIndexType port = 0; port < NUM_PORTS; port++) {
        contexts[static_cast<FwSizeType>(port)] = this->m_contexts[port];
    }
    this->component.configure(contexts);
    ASSERT_from_RateGroupMemberOut_SIZE(0);
    ASSERT_EVENTS_SIZE(0);
    ASSERT_TLM_SIZE(0);
}

bool ActiveRateGroupRulesTester::Group__ConfigureDeprecated__precondition() const {
    return true;
}

void ActiveRateGroupRulesTester::Group__ConfigureDeprecated__action() {
    this->clearHistory();
    this->pickContexts();
// The pointer interface is deprecated but still part of the public interface, so it is still tested
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
    this->component.configure(this->m_contexts, NUM_PORTS);
#pragma GCC diagnostic pop
    ASSERT_from_RateGroupMemberOut_SIZE(0);
    ASSERT_EVENTS_SIZE(0);
    ASSERT_TLM_SIZE(0);
}

}  // namespace Svc

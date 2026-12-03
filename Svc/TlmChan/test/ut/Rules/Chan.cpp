// ======================================================================
// \title  Chan.cpp
// \brief  Rule implementations for the Chan rule group (black-box)
// ======================================================================

#include <Fw/Test/UnitTest.hpp>
#include "STest/Pick/Pick.hpp"
#include "Svc/TlmChan/test/ut/TlmChanRulesTester.hpp"

namespace Svc {

// ----------------------------------------------------------------------
// RecvNew: write a channel that has never been written
// ----------------------------------------------------------------------

bool TlmChanRulesTester::Chan__RecvNew__precondition() const {
    return true;
}

void TlmChanRulesTester::Chan__RecvNew__action() {
    this->recv(this->pickUnknownId());
}

// ----------------------------------------------------------------------
// RecvExisting: write a channel that has been written before
// ----------------------------------------------------------------------

bool TlmChanRulesTester::Chan__RecvExisting__precondition() const {
    return !this->m_known.empty();
}

void TlmChanRulesTester::Chan__RecvExisting__action() {
    const U32 index = STest::Pick::startLength(0, static_cast<U32>(this->m_known.size()));
    this->recv(this->m_known[index]);
}

// ----------------------------------------------------------------------
// GetKnown: read back a channel that has been written before
// ----------------------------------------------------------------------

bool TlmChanRulesTester::Chan__GetKnown__precondition() const {
    return !this->m_known.empty();
}

void TlmChanRulesTester::Chan__GetKnown__action() {
    this->clearHistory();
    const U32 index = STest::Pick::startLength(0, static_cast<U32>(this->m_known.size()));
    this->get(this->m_known[index]);
    ASSERT_EVENTS_SIZE(0);
    ASSERT_from_PktSend_SIZE(0);
}

// ----------------------------------------------------------------------
// GetUnknown: read back a channel that has never been stored
// ----------------------------------------------------------------------

bool TlmChanRulesTester::Chan__GetUnknown__precondition() const {
    return true;
}

void TlmChanRulesTester::Chan__GetUnknown__action() {
    this->clearHistory();
    this->get(this->pickUnknownId());
    ASSERT_EVENTS_SIZE(0);
    ASSERT_from_PktSend_SIZE(0);
}

// ----------------------------------------------------------------------
// Run: downlink every channel updated since the previous Run
// ----------------------------------------------------------------------

bool TlmChanRulesTester::Chan__Run__precondition() const {
    return true;
}

void TlmChanRulesTester::Chan__Run__action() {
    this->clearHistory();
    this->m_packets.clear();
    this->invoke_to_Run(0, STest::Pick::any());
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, dispatchOne(this->component));

    if (!this->m_pktSendConnected) {
        // Without a packet consumer, Run does nothing: values stay readable and pending
        ASSERT_from_PktSend_SIZE(0);
        ASSERT_EVENTS_SIZE(0);
        return;
    }

    // Writes now go to the other store, which starts the cycle with nothing pending
    Store& source = this->m_stores[this->m_active];
    this->m_active = static_cast<U8>(1 - this->m_active);
    for (auto& entry : this->m_stores[this->m_active].values) {
        entry.second.updated = false;
    }

    // Updated channels are downlinked in order of first write, up to the per-Run cap
    std::vector<FwChanIdType> expectedIds;
    U32 deferred = 0;
    for (const FwChanIdType id : source.order) {
        Value& value = source.values.at(id);
        if (!value.updated) {
            continue;
        }
        if (expectedIds.size() >= TLMCHAN_MAX_ENTRIES_PER_RUN) {
            deferred++;
            continue;
        }
        expectedIds.push_back(id);
        value.updated = false;
    }

    ASSERT_from_PktSend_SIZE(static_cast<U32>(this->m_packets.size()));
    this->checkPackets(expectedIds, source);

    if (deferred > 0) {
        this->m_capCount++;
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_TlmChanEpochProcessingCapReached_SIZE(1);
        ASSERT_EVENTS_TlmChanEpochProcessingCapReached(0, deferred, this->m_capCount);
    } else {
        ASSERT_EVENTS_SIZE(0);
    }
}

// ----------------------------------------------------------------------
// Ping: the key is echoed
// ----------------------------------------------------------------------

bool TlmChanRulesTester::Chan__Ping__precondition() const {
    return true;
}

void TlmChanRulesTester::Chan__Ping__action() {
    this->clearHistory();
    const U32 key = STest::Pick::any();
    this->invoke_to_pingIn(0, key);
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, dispatchOne(this->component));
    ASSERT_from_pingOut_SIZE(1);
    ASSERT_from_pingOut(0, key);
    ASSERT_from_PktSend_SIZE(0);
    ASSERT_EVENTS_SIZE(0);
}

// ----------------------------------------------------------------------
// FillStore: fill the store receiving writes, then overflow it
// ----------------------------------------------------------------------

bool TlmChanRulesTester::Chan__FillStore__precondition() const {
    // Rare: only chosen when the store is already at least half full
    return this->m_stores[this->m_active].order.size() >= (TLMCHAN_HASH_BUCKETS / 2);
}

void TlmChanRulesTester::Chan__FillStore__action() {
    while (this->m_stores[this->m_active].order.size() < TLMCHAN_HASH_BUCKETS) {
        this->recv(this->pickUnknownId());
    }
    // The store is full: one more new channel is dropped with a warning
    const U32 dropsBefore = this->m_dropCount;
    this->recv(this->pickUnknownId());
    ASSERT_EQ(dropsBefore + 1, this->m_dropCount);
}

}  // namespace Svc

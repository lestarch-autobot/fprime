// ======================================================================
// \title  TlmChanRulesTester.cpp
// \brief  Black-box, rules-based test harness for TlmChan
// ======================================================================

#include "TlmChanRulesTester.hpp"

#include <Fw/Test/UnitTest.hpp>
#include "STest/Pick/Pick.hpp"
#include "STest/Scenario/BoundedScenario.hpp"
#include "STest/Scenario/RandomScenario.hpp"

namespace Svc {

namespace {
constexpr FwSizeType RULES_QUEUE_DEPTH = 10;
constexpr FwEnumStoreType RULES_INSTANCE = 0;
// One Run can emit at most one packet per stored channel
constexpr U32 RULES_MAX_HISTORY = TLMCHAN_HASH_BUCKETS + 1;
// Largest channel value used by the rules, in bytes
constexpr U32 RULES_MAX_VALUE_SIZE = 12;
// Throttle of the TlmChanBucketPoolExhausted event, as declared in TlmChan.fpp
constexpr U32 RULES_POOL_EXHAUSTED_THROTTLE = 10;
}  // namespace

// ----------------------------------------------------------------------
// Construction and destruction
// ----------------------------------------------------------------------

TlmChanRulesTester::TlmChanRulesTester(bool connectPktSend)
    : TlmChanGTestBase("RulesTester", RULES_MAX_HISTORY),
      component("TlmChan"),
      m_pktSendConnected(connectPktSend),
      m_active(0),
      m_capCount(0),
      m_dropCount(0) {
    this->init();
    this->component.init(RULES_QUEUE_DEPTH, RULES_INSTANCE);

    this->connect_to_TlmRecv(0, this->component.get_TlmRecv_InputPort(0));
    this->connect_to_TlmGet(0, this->component.get_TlmGet_InputPort(0));
    this->connect_to_Run(0, this->component.get_Run_InputPort(0));
    this->connect_to_pingIn(0, this->component.get_pingIn_InputPort(0));
    this->component.set_pingOut_OutputPort(0, this->get_from_pingOut(0));
    this->component.set_eventOut_OutputPort(0, this->get_from_eventOut(0));
    this->component.set_eventOutText_OutputPort(0, this->get_from_eventOutText(0));
    this->component.set_timeCaller_OutputPort(0, this->get_from_timeCaller(0));
    if (connectPktSend) {
        this->component.set_PktSend_OutputPort(0, this->get_from_PktSend(0));
    }
}

TlmChanRulesTester::~TlmChanRulesTester() {
    this->component.deinit();
}

// ----------------------------------------------------------------------
// Handlers for typed from ports
// ----------------------------------------------------------------------

void TlmChanRulesTester::from_PktSend_handler(const FwIndexType portNum, Fw::ComBuffer& data, U32 context) {
    this->pushFromPortEntry_PktSend(data, context);
    this->m_packets.push_back(data);
}

void TlmChanRulesTester::from_pingOut_handler(const FwIndexType portNum, U32 key) {
    this->pushFromPortEntry_pingOut(key);
}

// ----------------------------------------------------------------------
// Helpers
// ----------------------------------------------------------------------

Fw::Time TlmChanRulesTester::pickTime() {
    static const TimeBase bases[] = {TimeBase::TB_NONE, TimeBase::TB_PROC_TIME, TimeBase::TB_WORKSTATION_TIME};
    // Mostly one base so ordered comparisons dominate; other bases make tags incomparable
    const TimeBase base = (STest::Pick::lowerUpper(0, 3) == 0) ? bases[STest::Pick::lowerUpper(1, 2)] : bases[0];
    return Fw::Time(base, STest::Pick::lowerUpper(0, 3), STest::Pick::lowerUpper(0, 2));
}

FwChanIdType TlmChanRulesTester::pickUnknownId() const {
    FwChanIdType id = static_cast<FwChanIdType>(STest::Pick::any());
    while (this->m_stores[0].values.count(id) || this->m_stores[1].values.count(id)) {
        id = static_cast<FwChanIdType>(id + 1);
    }
    return id;
}

void TlmChanRulesTester::recv(FwChanIdType id) {
    this->clearHistory();
    Fw::Time time = pickTime();
    std::vector<U8> data(STest::Pick::lowerUpper(1, RULES_MAX_VALUE_SIZE));
    for (U8& byte : data) {
        byte = static_cast<U8>(STest::Pick::any());
    }
    Fw::TlmBuffer buffer;
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, buffer.serializeFrom(data.data(), data.size(), Fw::Serialization::OMIT_LENGTH));

    Store& store = this->m_stores[this->m_active];
    const bool isNew = (store.values.count(id) == 0);
    const bool dropped = isNew && (store.order.size() >= TLMCHAN_HASH_BUCKETS);

    this->invoke_to_TlmRecv(0, id, time, buffer);

    if (dropped) {
        // A channel that does not fit is dropped and reported, until the event throttle is reached
        if (this->m_dropCount < RULES_POOL_EXHAUSTED_THROTTLE) {
            ASSERT_EVENTS_SIZE(1);
            ASSERT_EVENTS_TlmChanBucketPoolExhausted_SIZE(1);
            ASSERT_EVENTS_TlmChanBucketPoolExhausted(0, id);
        } else {
            ASSERT_EVENTS_SIZE(0);
        }
        this->m_dropCount++;
    } else {
        ASSERT_EVENTS_SIZE(0);
        if (isNew) {
            store.order.push_back(id);
            if ((this->m_stores[0].values.count(id) + this->m_stores[1].values.count(id)) == 0) {
                this->m_known.push_back(id);
            }
        }
        Value& value = store.values[id];
        value.time = time;
        value.data = data;
        value.updated = true;
    }
    ASSERT_from_PktSend_SIZE(0);
    // The stored value must be observable regardless of the outcome
    this->get(id);
}

void TlmChanRulesTester::get(FwChanIdType id) {
    const Store& active = this->m_stores[this->m_active];
    const Store& inactive = this->m_stores[1 - this->m_active];
    const auto activeIt = active.values.find(id);
    const auto inactiveIt = inactive.values.find(id);
    const Value* expected = nullptr;
    if ((activeIt != active.values.end()) && (inactiveIt != inactive.values.end())) {
        // Stored in both: the newer time tag wins; ties and older tags yield the most recently written store
        const Fw::TimeComparison comparison = Fw::Time::compare(inactiveIt->second.time, activeIt->second.time);
        if (comparison == Fw::TimeComparison::GT) {
            expected = &inactiveIt->second;
        } else if (comparison != Fw::TimeComparison::INCOMPARABLE) {
            expected = &activeIt->second;
        } else {
            expected = inactiveIt->second.updated ? &inactiveIt->second : &activeIt->second;
        }
    } else if (activeIt != active.values.end()) {
        expected = &activeIt->second;
    } else if (inactiveIt != inactive.values.end()) {
        expected = &inactiveIt->second;
    }

    // Pre-load the outputs with junk so a missing write is detected
    Fw::Time time(TimeBase::TB_SC_TIME, 0xA5A5, 0x5A);
    Fw::TlmBuffer buffer;
    const U32 junk = 0xDEADBEEF;
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, buffer.serializeFrom(junk));

    const Fw::TlmValid valid = this->invoke_to_TlmGet(0, id, time, buffer);

    if (expected == nullptr) {
        ASSERT_EQ(Fw::TlmValid::INVALID, valid);
        ASSERT_EQ(0U, buffer.getSize());
    } else {
        ASSERT_EQ(Fw::TlmValid::VALID, valid);
        ASSERT_EQ(expected->time.getTimeBase(), time.getTimeBase());
        ASSERT_EQ(expected->time.getSeconds(), time.getSeconds());
        ASSERT_EQ(expected->time.getUSeconds(), time.getUSeconds());
        ASSERT_EQ(expected->data.size(), buffer.getSize());
        for (FwSizeType i = 0; i < expected->data.size(); i++) {
            ASSERT_EQ(expected->data[i], buffer.getBuffAddr()[i]) << "Value mismatch at byte " << i;
        }
    }
}

void TlmChanRulesTester::checkPackets(const std::vector<FwChanIdType>& expectedIds, const Store& source) {
    FwSizeType next = 0;
    for (Fw::ComBuffer& packet : this->m_packets) {
        packet.resetDeser();
        FwPacketDescriptorType descriptor = 0;
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, packet.deserializeTo(descriptor));
        ASSERT_EQ(static_cast<FwPacketDescriptorType>(Fw::ComPacketType::FW_PACKET_TELEM), descriptor);
        // No empty packets
        ASSERT_GT(packet.getDeserializeSizeLeft(), 0U);
        while (packet.getDeserializeSizeLeft() > 0) {
            ASSERT_LT(next, expectedIds.size()) << "More channels downlinked than were updated";
            const Value& expected = source.values.at(expectedIds[next]);
            FwChanIdType id = 0;
            ASSERT_EQ(Fw::FW_SERIALIZE_OK, packet.deserializeTo(id));
            ASSERT_EQ(expectedIds[next], id);
            Fw::Time time;
            ASSERT_EQ(Fw::FW_SERIALIZE_OK, packet.deserializeTo(time));
            ASSERT_EQ(expected.time.getTimeBase(), time.getTimeBase());
            ASSERT_EQ(expected.time.getSeconds(), time.getSeconds());
            ASSERT_EQ(expected.time.getUSeconds(), time.getUSeconds());
            U8 data[RULES_MAX_VALUE_SIZE];
            FwSizeType size = expected.data.size();
            ASSERT_EQ(Fw::FW_SERIALIZE_OK, packet.deserializeTo(data, size, Fw::Serialization::OMIT_LENGTH));
            ASSERT_EQ(expected.data.size(), size);
            for (FwSizeType i = 0; i < size; i++) {
                ASSERT_EQ(expected.data[i], data[i]) << "Value mismatch at byte " << i;
            }
            next++;
        }
    }
    ASSERT_EQ(expectedIds.size(), next) << "Fewer channels downlinked than were updated";
}

void TlmChanRulesTester::runRandomScenario(U32 steps) {
    Chan__RecvNew recvNew;
    Chan__RecvExisting recvExisting;
    Chan__GetKnown getKnown;
    Chan__GetUnknown getUnknown;
    Chan__Run run;
    Chan__Ping ping;
    Chan__FillStore fillStore;
    STest::Rule<TlmChanRulesTester>* rules[] = {
        &recvNew, &recvExisting, &getKnown, &getUnknown, &run, &ping, &fillStore,
    };
    STest::RandomScenario<TlmChanRulesTester> random("Random Chan rules", rules, FW_NUM_ARRAY_ELEMENTS(rules));
    STest::BoundedScenario<TlmChanRulesTester> bounded("Bounded random Chan rules", random, steps);
    const U32 applied = bounded.run(*this);
    ASSERT_EQ(steps, applied);
}

}  // namespace Svc

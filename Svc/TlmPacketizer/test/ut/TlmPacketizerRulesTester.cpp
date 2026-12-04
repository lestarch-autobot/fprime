// ======================================================================
// \title  TlmPacketizerRulesTester.cpp
// \brief  Black-box, rules-based tests for TlmPacketizer
//
// The component is driven only through its commands and ports, and
// observed only through its events, command responses and port calls.
// Expected behavior comes from a shadow model: the bytes of each channel,
// the time of each packet, which packets wait to be sent in each section,
// and what allows a section, a group or a packet to send.
//
// The test connects the packet port of the first section only, and no
// port for the storage of the packet overrides: a deployment may leave
// both open. The rates stay at "send on change": the rules look at what
// is sent, not at when.
// ======================================================================

#include <gtest/gtest.h>
#include <cstring>
#include <set>
#include <vector>

#include "Fw/Com/ComPacket.hpp"
#include "Fw/Test/UnitTest.hpp"
#include "Fw/Time/Time.hpp"
#include "STest/Pick/Pick.hpp"
#include "STest/Random/Random.hpp"
#include "STest/Scenario/BoundedScenario.hpp"
#include "STest/Scenario/RandomScenario.hpp"
#include "Svc/TlmPacketizer/TlmPacketizer.hpp"
#include "Svc/TlmPacketizer/TlmPacketizerTypes.hpp"
#include "TestUtils/RuleBasedTesting.hpp"
#include "TlmPacketizerGTestBase.hpp"

namespace Svc {

namespace {

constexpr FwSizeType RULES_QUEUE_DEPTH = 10;
constexpr FwEnumStoreType RULES_INSTANCE = 0;
constexpr FwSizeType RULES_MAX_HISTORY = 100;

constexpr U32 SECTIONS = TelemetrySection::NUM_SECTIONS;
constexpr U32 GROUPS = NUM_CONFIGURABLE_TLMPACKETIZER_GROUPS;

// The opcodes of the commands
constexpr FwOpcodeType OP_SET_LEVEL = 0;
constexpr FwOpcodeType OP_SEND_PKT = 1;
constexpr FwOpcodeType OP_ENABLE_SECTION = 2;
constexpr FwOpcodeType OP_CONFIGURE_GROUP_SEND = 3;
constexpr FwOpcodeType OP_CONFIGURE_GROUP_RATES = 4;
constexpr FwOpcodeType OP_GET_PACKET_CONFIG = 5;
constexpr FwOpcodeType OP_OVERRIDE_PACKET_SEND = 6;
constexpr FwOpcodeType OP_OVERRIDE_PACKET_RATES = 7;
constexpr FwOpcodeType OP_CLEAR_PACKET_OVERRIDE = 8;

// The packets: three, of three groups. Channel 10 is in all of them.
const TlmPacketizerChannelEntry RULES_PACKET_A_CHANNELS[] = {{10, 4}, {11, 2}, {12, 1}};
const TlmPacketizerChannelEntry RULES_PACKET_B_CHANNELS[] = {{10, 4}, {20, 8}};
const TlmPacketizerChannelEntry RULES_PACKET_C_CHANNELS[] = {{30, 4}, {10, 4}};
const TlmPacketizerPacket RULES_PACKET_A = {RULES_PACKET_A_CHANNELS, 4, 0,
                                            FW_NUM_ARRAY_ELEMENTS(RULES_PACKET_A_CHANNELS)};
const TlmPacketizerPacket RULES_PACKET_B = {RULES_PACKET_B_CHANNELS, 8, 1,
                                            FW_NUM_ARRAY_ELEMENTS(RULES_PACKET_B_CHANNELS)};
const TlmPacketizerPacket RULES_PACKET_C = {RULES_PACKET_C_CHANNELS, 12, 3,
                                            FW_NUM_ARRAY_ELEMENTS(RULES_PACKET_C_CHANNELS)};
const TlmPacketizerPacket* const RULES_PACKETS[] = {&RULES_PACKET_A, &RULES_PACKET_B, &RULES_PACKET_C};
constexpr U32 PACKETS = FW_NUM_ARRAY_ELEMENTS(RULES_PACKETS);
const TlmPacketizerPacketList RULES_PACKET_LIST = {{&RULES_PACKET_A, &RULES_PACKET_B, &RULES_PACKET_C}, PACKETS};

// The channels that the component is told to ignore
const TlmPacketizerChannelEntry RULES_IGNORED_CHANNELS[] = {{40, 0}};
const TlmPacketizerPacket RULES_IGNORED = {RULES_IGNORED_CHANNELS, 0, 0, FW_NUM_ARRAY_ELEMENTS(RULES_IGNORED_CHANNELS)};

// The channels of the packets, with their sizes
const TlmPacketizerChannelEntry RULES_CHANNELS[] = {{10, 4}, {11, 2}, {12, 1}, {20, 8}, {30, 4}};
constexpr U32 CHANNELS = FW_NUM_ARRAY_ELEMENTS(RULES_CHANNELS);
constexpr FwChanIdType IGNORED_CHANNEL = 40;
// Channels that the component does not know
const FwChanIdType RULES_UNKNOWN_CHANNELS[] = {50, 51};

constexpr U32 UNKNOWN_PACKET = 99;  //!< The identifier of no packet
constexpr U32 MAX_CHANNEL_SIZE = 8;

}  // namespace

class TlmPacketizerRulesTester : public TlmPacketizerGTestBase {
  public:
    TlmPacketizerRulesTester() : TlmPacketizerGTestBase("Tester", RULES_MAX_HISTORY), component("TlmPacketizer") {
        this->init();
        this->component.init(RULES_QUEUE_DEPTH, RULES_INSTANCE);
        this->connect_to_Run(0, this->component.get_Run_InputPort(0));
        this->connect_to_TlmRecv(0, this->component.get_TlmRecv_InputPort(0));
        this->connect_to_TlmGet(0, this->component.get_TlmGet_InputPort(0));
        this->connect_to_cmdIn(0, this->component.get_cmdIn_InputPort(0));
        this->connect_to_pingIn(0, this->component.get_pingIn_InputPort(0));
        this->connect_to_controlIn(0, this->component.get_controlIn_InputPort(0));
        this->connect_to_configureSectionGroupRate(0, this->component.get_configureSectionGroupRate_InputPort(0));
        this->component.set_cmdRegOut_OutputPort(0, this->get_from_cmdRegOut(0));
        this->component.set_cmdResponseOut_OutputPort(0, this->get_from_cmdResponseOut(0));
        this->component.set_eventOut_OutputPort(0, this->get_from_eventOut(0));
        this->component.set_textEventOut_OutputPort(0, this->get_from_textEventOut(0));
        this->component.set_timeGetOut_OutputPort(0, this->get_from_timeGetOut(0));
        this->component.set_tlmOut_OutputPort(0, this->get_from_tlmOut(0));
        this->component.set_pingOut_OutputPort(0, this->get_from_pingOut(0));
        this->component.set_paramGetOut_OutputPort(0, this->get_from_paramGetOut(0));
        this->component.set_paramSetOut_OutputPort(0, this->get_from_paramSetOut(0));
        // The packets of the first section have a port. The packets of the other sections have none.
        this->component.set_PktSend_OutputPort(0, this->get_from_PktSend(0));
        this->setTestTime(this->m_now);
        this->component.setPacketList(RULES_PACKET_LIST, RULES_IGNORED, MAX_CONFIGURABLE_TLMPACKETIZER_GROUP);
        // Start from a known state: all sections enabled, all groups as their section, sent on change
        for (U32 section = 0; section < SECTIONS; section++) {
            this->sendCmd_ENABLE_SECTION(RULES_INSTANCE, 0, static_cast<TelemetrySection::T>(section),
                                         Fw::Enabled::ENABLED);
            this->dispatch();
            for (U32 group = 0; group < GROUPS; group++) {
                this->sendCmd_CONFIGURE_GROUP_RATES(RULES_INSTANCE, 0, static_cast<TelemetrySection::T>(section), group,
                                                    RateLogic::ON_CHANGE_MIN, 0, 0);
                this->dispatch();
                this->sendCmd_CONFIGURE_GROUP_SEND(RULES_INSTANCE, 0, static_cast<TelemetrySection::T>(section), group,
                                                   TlmSendState::INHERIT_FROM_PARENT);
                this->dispatch();
                this->m_groupState[section][group] = TlmSendState::INHERIT_FROM_PARENT;
            }
            this->m_enabled[section] = true;
            for (U32 packet = 0; packet < PACKETS; packet++) {
                this->m_flag[section][packet] = Flag::NEVER;
                this->m_overrideSend[section][packet] = false;
                this->m_overrideRates[section][packet] = false;
                this->m_overrideState[section][packet] = TlmSendState::INHERIT_FROM_PARENT;
            }
        }
        for (U32 packet = 0; packet < PACKETS; packet++) {
            this->m_updated[packet] = false;
        }
        for (U32 channel = 0; channel < CHANNELS; channel++) {
            this->m_hasValue[channel] = false;
            (void)memset(this->m_value[channel], 0, sizeof(this->m_value[channel]));
        }
        this->clearHistory();
    }

    ~TlmPacketizerRulesTester() { this->component.deinit(); }

    // ----------------------------------------------------------------------
    // Rules (group: Packets)
    // ----------------------------------------------------------------------

    //! Write a channel: of a packet, ignored, or not known
    FW_RBT_DEFINE_RULE(TlmPacketizerRulesTester, Packets, Write);

    //! Write a channel with more bytes than it has
    FW_RBT_DEFINE_RULE(TlmPacketizerRulesTester, Packets, WriteTooLarge);

    //! Read a channel: of a packet, ignored, or not known
    FW_RBT_DEFINE_RULE(TlmPacketizerRulesTester, Packets, Read);

    //! Run a cycle: the packets that changed and may be sent are sent
    FW_RBT_DEFINE_RULE(TlmPacketizerRulesTester, Packets, Run);

    //! Ask for a packet to be sent
    FW_RBT_DEFINE_RULE(TlmPacketizerRulesTester, Packets, SendPacket);

    //! Set the level: the groups above it send no more
    FW_RBT_DEFINE_RULE(TlmPacketizerRulesTester, Packets, SetLevel);

    //! Enable or disable a section, by command or by port
    FW_RBT_DEFINE_RULE(TlmPacketizerRulesTester, Packets, EnableSection);

    //! Say when a group may send
    FW_RBT_DEFINE_RULE(TlmPacketizerRulesTester, Packets, GroupSend);

    //! Set the rates of a group, by command or by port, to the same rates
    FW_RBT_DEFINE_RULE(TlmPacketizerRulesTester, Packets, GroupRates);

    //! Say when a packet may send, whatever its group
    FW_RBT_DEFINE_RULE(TlmPacketizerRulesTester, Packets, OverrideSend);

    //! Give a packet its own rates, the same as the rates of its group
    FW_RBT_DEFINE_RULE(TlmPacketizerRulesTester, Packets, OverrideRates);

    //! Give a packet back to its group
    FW_RBT_DEFINE_RULE(TlmPacketizerRulesTester, Packets, ClearOverride);

    //! Ask for the configuration of a packet
    FW_RBT_DEFINE_RULE(TlmPacketizerRulesTester, Packets, GetConfig);

    //! Ping the component
    FW_RBT_DEFINE_RULE(TlmPacketizerRulesTester, Packets, Ping);

  public:
    //! Apply the Packets rules in a random order
    void runRandomScenario(U32 steps) {
        Packets__Write write;
        Packets__WriteTooLarge writeTooLarge;
        Packets__Read read;
        Packets__Run run;
        Packets__SendPacket sendPacket;
        Packets__SetLevel setLevel;
        Packets__EnableSection enableSection;
        Packets__GroupSend groupSend;
        Packets__GroupRates groupRates;
        Packets__OverrideSend overrideSend;
        Packets__OverrideRates overrideRates;
        Packets__ClearOverride clearOverride;
        Packets__GetConfig getConfig;
        Packets__Ping ping;
        STest::Rule<TlmPacketizerRulesTester>* rules[] = {
            &write,         &write,         &write,         &write,     &writeTooLarge, &read,
            &read,          &run,           &run,           &run,       &sendPacket,    &sendPacket,
            &setLevel,      &enableSection, &enableSection, &groupSend, &groupRates,    &overrideSend,
            &overrideRates, &clearOverride, &getConfig,     &ping};
        STest::RandomScenario<TlmPacketizerRulesTester> random("Random Packets rules", rules,
                                                               FW_NUM_ARRAY_ELEMENTS(rules));
        STest::BoundedScenario<TlmPacketizerRulesTester> bounded("Bounded random Packets rules", random, steps);
        const U32 applied = bounded.run(*this);
        ASSERT_EQ(steps, applied);
    }

  private:
    //! What the component knows of a packet in a section
    enum class Flag {
        NEVER,     //!< No channel of the packet was ever written
        NEW,       //!< A channel was written since the packet was sent
        PAST,      //!< The packet was sent, and no channel was written since
        REQUESTED  //!< A command asked for the packet
    };

    // ----------------------------------------------------------------------
    // Helpers
    // ----------------------------------------------------------------------

    //! Run the component task once
    void dispatch() { ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, dispatchOne(this->component)); }

    //! Check that the last command gave one response
    void checkResponse(FwOpcodeType opcode, U32 seq, Fw::CmdResponse response) {
        ASSERT_CMD_RESPONSE_SIZE(1);
        ASSERT_CMD_RESPONSE(0, opcode, seq, response);
    }

    //! Pick a section: one of the sections, or sometimes the count of the sections, which is no section
    U32 pickSection() const {
        return STest::Pick::lowerUpper(0, 7) == 0 ? SECTIONS : STest::Pick::lowerUpper(0, SECTIONS - 1);
    }

    //! Pick a group: one of the groups, or sometimes the number after the last
    U32 pickGroup() const {
        return STest::Pick::lowerUpper(0, 7) == 0 ? GROUPS : STest::Pick::lowerUpper(0, GROUPS - 1);
    }

    //! Pick a packet
    //! \return The index of the packet, or the number of the packets for a packet that does not exist
    U32 pickPacket() const {
        return STest::Pick::lowerUpper(0, 7) == 0 ? PACKETS : STest::Pick::lowerUpper(0, PACKETS - 1);
    }

    //! The identifier of a packet picked
    U32 packetId(U32 packet) const { return (packet == PACKETS) ? UNKNOWN_PACKET : RULES_PACKETS[packet]->id; }

    //! Pick when to send
    TlmSendState pickState() const {
        const TlmSendState::T states[] = {TlmSendState::INHERIT_FROM_PARENT, TlmSendState::SEND_ALWAYS,
                                          TlmSendState::SEND_NEVER, TlmSendState::SEND_WHEN_SECTION_ENABLED};
        return states[STest::Pick::lowerUpper(0, FW_NUM_ARRAY_ELEMENTS(states) - 1)];
    }

    //! Whether the model lets a packet send in a section
    bool allowed(U32 section, U32 packet) const {
        TlmSendState state = this->m_groupState[section][RULES_PACKETS[packet]->level];
        if (this->m_overrideSend[section][packet] &&
            (this->m_overrideState[section][packet] != TlmSendState::INHERIT_FROM_PARENT)) {
            state = this->m_overrideState[section][packet];
        }
        if (state == TlmSendState::SEND_ALWAYS) {
            return true;
        }
        if (state == TlmSendState::SEND_NEVER) {
            return false;
        }
        return this->m_enabled[section];
    }

    //! Check a command that names a section and a packet, when one of the two is wrong
    //! \return Whether the section and the packet are good
    bool checkPacketCommand(FwOpcodeType opcode, U32 seq, U32 section, U32 packet) {
        if (section == SECTIONS) {
            ASSERT_EVENTS_SIZE(1);
            ASSERT_EVENTS_InvalidPacketConfig_SIZE(1);
            ASSERT_EVENTS_InvalidPacketConfig(0, this->packetId(packet));
            this->checkResponse(opcode, seq, Fw::CmdResponse::VALIDATION_ERROR);
            return false;
        }
        if (packet == PACKETS) {
            ASSERT_EVENTS_SIZE(1);
            ASSERT_EVENTS_PacketNotFound_SIZE(1);
            ASSERT_EVENTS_PacketNotFound(0, UNKNOWN_PACKET);
            this->checkResponse(opcode, seq, Fw::CmdResponse::VALIDATION_ERROR);
            return false;
        }
        return true;
    }

    //! Check a packet that the component sent against the model
    void checkPacket(U32 index, U32 packet) {
        Fw::ComBuffer data = this->fromPortHistory_PktSend->at(index).data;
        FwPacketDescriptorType descriptor = 0;
        FwTlmPacketizeIdType id = 0;
        Fw::Time time;
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, data.deserializeTo(descriptor));
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, data.deserializeTo(id));
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, data.deserializeTo(time));
        ASSERT_EQ(static_cast<FwPacketDescriptorType>(Fw::ComPacketType::FW_PACKET_PACKETIZED_TLM), descriptor);
        ASSERT_EQ(RULES_PACKETS[packet]->id, id);
        ASSERT_EQ(this->m_time[packet], time);
        for (U32 entry = 0; entry < RULES_PACKETS[packet]->numEntries; entry++) {
            const TlmPacketizerChannelEntry& channel = RULES_PACKETS[packet]->list[entry];
            U8 bytes[MAX_CHANNEL_SIZE];
            FwSizeType size = channel.size;
            ASSERT_EQ(Fw::FW_SERIALIZE_OK, data.deserializeTo(bytes, size, Fw::Serialization::OMIT_LENGTH));
            ASSERT_EQ(0, memcmp(bytes, this->m_value[this->channelIndex(channel.id)], channel.size));
        }
        ASSERT_EQ(0U, data.getDeserializeSizeLeft());
    }

    //! The index of a channel in the model
    U32 channelIndex(FwChanIdType id) const {
        U32 index = 0;
        while ((index < CHANNELS) && (RULES_CHANNELS[index].id != id)) {
            index++;
        }
        return index;
    }

    //! Whether a packet holds a channel
    bool holds(U32 packet, FwChanIdType id) const {
        for (U32 entry = 0; entry < RULES_PACKETS[packet]->numEntries; entry++) {
            if (RULES_PACKETS[packet]->list[entry].id == id) {
                return true;
            }
        }
        return false;
    }

    //! Check the event of a channel that the component does not know: one, the first time
    void checkUnknownChannel(FwChanIdType id) {
        if (this->m_reported.count(id) == 0) {
            ASSERT_EVENTS_SIZE(1);
            ASSERT_EVENTS_NoChan_SIZE(1);
            ASSERT_EVENTS_NoChan(0, id);
            this->m_reported.insert(id);
        } else {
            ASSERT_EVENTS_SIZE(0);
        }
    }

    //! Pick a time for a channel
    Fw::Time pickTime() const {
        return Fw::Time(TimeBase::TB_WORKSTATION_TIME, STest::Pick::lowerUpper(0, 100000),
                        STest::Pick::lowerUpper(0, 999999));
    }

  private:
    TlmPacketizer component;  //!< The component under test

    // The model
    bool m_enabled[SECTIONS];                         //!< Whether each section is enabled
    TlmSendState m_groupState[SECTIONS][GROUPS];      //!< When each group may send
    bool m_overrideSend[SECTIONS][PACKETS];           //!< Whether each packet says itself when it may send
    bool m_overrideRates[SECTIONS][PACKETS];          //!< Whether each packet has its own rates
    TlmSendState m_overrideState[SECTIONS][PACKETS];  //!< When each packet may send, if it says so itself
    Flag m_flag[SECTIONS][PACKETS];                   //!< What the component knows of each packet
    bool m_updated[PACKETS];                          //!< Whether each packet changed since the last cycle
    Fw::Time m_time[PACKETS];                         //!< The time of each packet
    bool m_hasValue[CHANNELS];                        //!< Whether each channel was written
    U8 m_value[CHANNELS][MAX_CHANNEL_SIZE];           //!< The bytes of each channel
    std::set<FwChanIdType> m_reported;                //!< The channels not known that were reported
    Fw::Time m_now = Fw::Time(TimeBase::TB_WORKSTATION_TIME, 7, 7);  //!< The time of the test clock
    U32 m_seq = 0;                                                   //!< The sequence number of the last command
};

// ----------------------------------------------------------------------
// Rule definitions
// ----------------------------------------------------------------------

bool TlmPacketizerRulesTester::Packets__Write__precondition() const {
    return true;
}

void TlmPacketizerRulesTester::Packets__Write__action() {
    this->clearHistory();
    Fw::Time time = this->pickTime();
    Fw::TlmBuffer value;
    const U32 kind = STest::Pick::lowerUpper(0, 9);
    if (kind == 0) {
        // An ignored channel: nothing
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, value.serializeFrom(static_cast<U32>(STest::Pick::any())));
        this->invoke_to_TlmRecv(0, IGNORED_CHANNEL, time, value);
        ASSERT_EVENTS_SIZE(0);
        return;
    }
    if (kind == 1) {
        const FwChanIdType id = RULES_UNKNOWN_CHANNELS[STest::Pick::lowerUpper(0, 1)];
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, value.serializeFrom(static_cast<U32>(STest::Pick::any())));
        this->invoke_to_TlmRecv(0, id, time, value);
        this->checkUnknownChannel(id);
        return;
    }
    // A channel of a packet: all its bytes, or the first of them
    const U32 channel = STest::Pick::lowerUpper(0, CHANNELS - 1);
    const U32 size = STest::Pick::lowerUpper(0, static_cast<U32>(RULES_CHANNELS[channel].size));
    for (U32 i = 0; i < size; i++) {
        const U8 byte = static_cast<U8>(STest::Pick::lowerUpper(0, 255));
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, value.serializeFrom(byte));
        this->m_value[channel][i] = byte;
    }
    this->invoke_to_TlmRecv(0, RULES_CHANNELS[channel].id, time, value);
    ASSERT_EVENTS_SIZE(0);
    this->m_hasValue[channel] = true;
    for (U32 packet = 0; packet < PACKETS; packet++) {
        if (this->holds(packet, RULES_CHANNELS[channel].id)) {
            this->m_updated[packet] = true;
            this->m_time[packet] = time;
        }
    }
}

bool TlmPacketizerRulesTester::Packets__WriteTooLarge__precondition() const {
    return true;
}

void TlmPacketizerRulesTester::Packets__WriteTooLarge__action() {
    this->clearHistory();
    Fw::Time time = this->pickTime();
    Fw::TlmBuffer value;
    const U32 channel = STest::Pick::lowerUpper(0, CHANNELS - 1);
    const U32 size = static_cast<U32>(RULES_CHANNELS[channel].size) + STest::Pick::lowerUpper(1, 4);
    for (U32 i = 0; i < size; i++) {
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, value.serializeFrom(static_cast<U8>(0xFF)));
    }
    this->invoke_to_TlmRecv(0, RULES_CHANNELS[channel].id, time, value);
    // The warning has a throttle, so it is not counted. Nothing else is said, and nothing is written.
    ASSERT_EVENTS_SIZE(this->eventHistory_OversizedChannel->size());
}

bool TlmPacketizerRulesTester::Packets__Read__precondition() const {
    return true;
}

void TlmPacketizerRulesTester::Packets__Read__action() {
    this->clearHistory();
    Fw::Time time;
    Fw::TlmBuffer value;
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, value.serializeFrom(static_cast<U32>(1)));
    const U32 kind = STest::Pick::lowerUpper(0, 9);
    if (kind == 0) {
        ASSERT_EQ(Fw::TlmValid::INVALID, this->invoke_to_TlmGet(0, IGNORED_CHANNEL, time, value));
        ASSERT_EQ(0U, value.getSize());
        ASSERT_EVENTS_SIZE(0);
        return;
    }
    if (kind == 1) {
        const FwChanIdType id = RULES_UNKNOWN_CHANNELS[STest::Pick::lowerUpper(0, 1)];
        ASSERT_EQ(Fw::TlmValid::INVALID, this->invoke_to_TlmGet(0, id, time, value));
        ASSERT_EQ(0U, value.getSize());
        this->checkUnknownChannel(id);
        return;
    }
    const U32 channel = STest::Pick::lowerUpper(0, CHANNELS - 1);
    const Fw::TlmValid valid = this->invoke_to_TlmGet(0, RULES_CHANNELS[channel].id, time, value);
    ASSERT_EVENTS_SIZE(0);
    if (!this->m_hasValue[channel]) {
        ASSERT_EQ(Fw::TlmValid::INVALID, valid);
        ASSERT_EQ(0U, value.getSize());
        return;
    }
    ASSERT_EQ(Fw::TlmValid::VALID, valid);
    ASSERT_EQ(RULES_CHANNELS[channel].size, value.getSize());
    ASSERT_EQ(0, memcmp(value.getBuffAddr(), this->m_value[channel], RULES_CHANNELS[channel].size));
    // The time is the time of the first packet that holds the channel
    U32 first = 0;
    while (!this->holds(first, RULES_CHANNELS[channel].id)) {
        first++;
    }
    ASSERT_EQ(this->m_time[first], time);
}

bool TlmPacketizerRulesTester::Packets__Run__precondition() const {
    return true;
}

void TlmPacketizerRulesTester::Packets__Run__action() {
    this->clearHistory();
    this->invoke_to_Run(0, 0);
    this->dispatch();
    ASSERT_EVENTS_SIZE(0);
    std::vector<U32> sent;
    for (U32 packet = 0; packet < PACKETS; packet++) {
        const bool updated = this->m_updated[packet];
        this->m_updated[packet] = false;
        for (U32 section = 0; section < SECTIONS; section++) {
            Flag& flag = this->m_flag[section][packet];
            if (updated && (flag != Flag::REQUESTED)) {
                flag = Flag::NEW;
            }
            // Only the first section has a port
            if (section != 0) {
                continue;
            }
            // A packet asked for by command goes out, allowed or not
            const bool send = (flag == Flag::REQUESTED) || ((flag == Flag::NEW) && this->allowed(section, packet));
            if (send) {
                sent.push_back(packet);
                flag = Flag::PAST;
            }
        }
    }
    ASSERT_from_PktSend_SIZE(sent.size());
    for (U32 i = 0; i < sent.size(); i++) {
        this->checkPacket(i, sent[i]);
    }
}

bool TlmPacketizerRulesTester::Packets__SendPacket__precondition() const {
    return true;
}

void TlmPacketizerRulesTester::Packets__SendPacket__action() {
    const U32 section = this->pickSection();
    const U32 packet = this->pickPacket();
    const U32 seq = ++this->m_seq;
    this->clearHistory();
    this->sendCmd_SEND_PKT(RULES_INSTANCE, seq, this->packetId(packet), static_cast<TelemetrySection::T>(section));
    this->dispatch();
    if (!this->checkPacketCommand(OP_SEND_PKT, seq, section, packet)) {
        return;
    }
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_PacketSent_SIZE(1);
    ASSERT_EVENTS_PacketSent(0, this->packetId(packet));
    this->checkResponse(OP_SEND_PKT, seq, Fw::CmdResponse::OK);
    this->m_updated[packet] = true;
    this->m_time[packet] = this->m_now;
    this->m_flag[section][packet] = Flag::REQUESTED;
}

bool TlmPacketizerRulesTester::Packets__SetLevel__precondition() const {
    return true;
}

void TlmPacketizerRulesTester::Packets__SetLevel__action() {
    const U32 level = STest::Pick::lowerUpper(0, GROUPS + 1);
    const U32 seq = ++this->m_seq;
    this->clearHistory();
    this->sendCmd_SET_LEVEL(RULES_INSTANCE, seq, level);
    this->dispatch();
    ASSERT_EVENTS_SIZE(1);
    if (level >= GROUPS) {
        ASSERT_EVENTS_MaxLevelExceed_SIZE(1);
        ASSERT_EVENTS_MaxLevelExceed(0, level, MAX_CONFIGURABLE_TLMPACKETIZER_GROUP);
        this->checkResponse(OP_SET_LEVEL, seq, Fw::CmdResponse::VALIDATION_ERROR);
        return;
    }
    ASSERT_EVENTS_LevelSet_SIZE(1);
    ASSERT_EVENTS_LevelSet(0, level);
    this->checkResponse(OP_SET_LEVEL, seq, Fw::CmdResponse::OK);
    for (U32 section = 0; section < SECTIONS; section++) {
        for (U32 group = 0; group < GROUPS; group++) {
            this->m_groupState[section][group] =
                (group <= level) ? TlmSendState::INHERIT_FROM_PARENT : TlmSendState::SEND_NEVER;
        }
    }
}

bool TlmPacketizerRulesTester::Packets__EnableSection__precondition() const {
    return true;
}

void TlmPacketizerRulesTester::Packets__EnableSection__action() {
    const U32 section = this->pickSection();
    const bool enable = STest::Pick::lowerUpper(0, 1) == 0;
    const Fw::Enabled enabled = enable ? Fw::Enabled::ENABLED : Fw::Enabled::DISABLED;
    this->clearHistory();
    if (STest::Pick::lowerUpper(0, 1) == 0) {
        const U32 seq = ++this->m_seq;
        this->sendCmd_ENABLE_SECTION(RULES_INSTANCE, seq, static_cast<TelemetrySection::T>(section), enabled);
        this->dispatch();
        ASSERT_EVENTS_SIZE(0);
        this->checkResponse(OP_ENABLE_SECTION, seq,
                            (section == SECTIONS) ? Fw::CmdResponse::VALIDATION_ERROR : Fw::CmdResponse::OK);
    } else {
        this->invoke_to_controlIn(0, static_cast<TelemetrySection::T>(section), enabled);
        this->dispatch();
        ASSERT_EVENTS_SIZE((section == SECTIONS) ? 1 : 0);
        ASSERT_EVENTS_SectionUnconfigurable_SIZE((section == SECTIONS) ? 1 : 0);
    }
    if (section != SECTIONS) {
        this->m_enabled[section] = enable;
    }
}

bool TlmPacketizerRulesTester::Packets__GroupSend__precondition() const {
    return true;
}

void TlmPacketizerRulesTester::Packets__GroupSend__action() {
    const U32 section = this->pickSection();
    const U32 group = this->pickGroup();
    const TlmSendState state = this->pickState();
    const U32 seq = ++this->m_seq;
    this->clearHistory();
    this->sendCmd_CONFIGURE_GROUP_SEND(RULES_INSTANCE, seq, static_cast<TelemetrySection::T>(section), group, state);
    this->dispatch();
    if ((section == SECTIONS) || (group == GROUPS)) {
        ASSERT_EVENTS_SIZE(0);
        this->checkResponse(OP_CONFIGURE_GROUP_SEND, seq, Fw::CmdResponse::VALIDATION_ERROR);
        return;
    }
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_GroupSendStateSet_SIZE(1);
    this->checkResponse(OP_CONFIGURE_GROUP_SEND, seq, Fw::CmdResponse::OK);
    this->m_groupState[section][group] = state;
}

bool TlmPacketizerRulesTester::Packets__GroupRates__precondition() const {
    return true;
}

void TlmPacketizerRulesTester::Packets__GroupRates__action() {
    this->clearHistory();
    if (STest::Pick::lowerUpper(0, 1) == 0) {
        const U32 section = this->pickSection();
        const U32 group = this->pickGroup();
        const U32 seq = ++this->m_seq;
        this->sendCmd_CONFIGURE_GROUP_RATES(RULES_INSTANCE, seq, static_cast<TelemetrySection::T>(section), group,
                                            RateLogic::ON_CHANGE_MIN, 0, 0);
        this->dispatch();
        this->checkResponse(
            OP_CONFIGURE_GROUP_RATES, seq,
            ((section == SECTIONS) || (group == GROUPS)) ? Fw::CmdResponse::VALIDATION_ERROR : Fw::CmdResponse::OK);
    } else {
        // The port takes no section and no group that does not exist
        this->invoke_to_configureSectionGroupRate(
            0, static_cast<TelemetrySection::T>(STest::Pick::lowerUpper(0, SECTIONS - 1)),
            STest::Pick::lowerUpper(0, GROUPS - 1), RateLogic::ON_CHANGE_MIN, 0, 0);
        this->dispatch();
    }
    ASSERT_EVENTS_SIZE(0);
}

bool TlmPacketizerRulesTester::Packets__OverrideSend__precondition() const {
    return true;
}

void TlmPacketizerRulesTester::Packets__OverrideSend__action() {
    const U32 section = this->pickSection();
    const U32 packet = this->pickPacket();
    const TlmSendState state = this->pickState();
    const U32 seq = ++this->m_seq;
    this->clearHistory();
    this->sendCmd_OVERRIDE_PACKET_SEND(RULES_INSTANCE, seq, static_cast<TelemetrySection::T>(section),
                                       this->packetId(packet), state);
    this->dispatch();
    if (!this->checkPacketCommand(OP_OVERRIDE_PACKET_SEND, seq, section, packet)) {
        return;
    }
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_PacketOverrideSet_SIZE(1);
    this->checkResponse(OP_OVERRIDE_PACKET_SEND, seq, Fw::CmdResponse::OK);
    this->m_overrideSend[section][packet] = true;
    this->m_overrideState[section][packet] = state;
}

bool TlmPacketizerRulesTester::Packets__OverrideRates__precondition() const {
    return true;
}

void TlmPacketizerRulesTester::Packets__OverrideRates__action() {
    const U32 section = this->pickSection();
    const U32 packet = this->pickPacket();
    const U32 seq = ++this->m_seq;
    this->clearHistory();
    this->sendCmd_OVERRIDE_PACKET_RATES(RULES_INSTANCE, seq, static_cast<TelemetrySection::T>(section),
                                        this->packetId(packet), RateLogic::ON_CHANGE_MIN, 0, 0);
    this->dispatch();
    if (!this->checkPacketCommand(OP_OVERRIDE_PACKET_RATES, seq, section, packet)) {
        return;
    }
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_PacketOverrideSet_SIZE(1);
    this->checkResponse(OP_OVERRIDE_PACKET_RATES, seq, Fw::CmdResponse::OK);
    // The packet keeps what it said of when it may send
    this->m_overrideRates[section][packet] = true;
}

bool TlmPacketizerRulesTester::Packets__ClearOverride__precondition() const {
    return true;
}

void TlmPacketizerRulesTester::Packets__ClearOverride__action() {
    const U32 section = this->pickSection();
    const U32 packet = this->pickPacket();
    const U32 seq = ++this->m_seq;
    this->clearHistory();
    this->sendCmd_CLEAR_PACKET_OVERRIDE(RULES_INSTANCE, seq, static_cast<TelemetrySection::T>(section),
                                        this->packetId(packet));
    this->dispatch();
    if (!this->checkPacketCommand(OP_CLEAR_PACKET_OVERRIDE, seq, section, packet)) {
        return;
    }
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_PacketOverrideCleared_SIZE(1);
    this->checkResponse(OP_CLEAR_PACKET_OVERRIDE, seq, Fw::CmdResponse::OK);
    this->m_overrideSend[section][packet] = false;
    this->m_overrideRates[section][packet] = false;
    this->m_overrideState[section][packet] = TlmSendState::INHERIT_FROM_PARENT;
}

bool TlmPacketizerRulesTester::Packets__GetConfig__precondition() const {
    return true;
}

void TlmPacketizerRulesTester::Packets__GetConfig__action() {
    const U32 section = this->pickSection();
    const U32 packet = this->pickPacket();
    const U32 seq = ++this->m_seq;
    this->clearHistory();
    this->sendCmd_GET_PACKET_CONFIG(RULES_INSTANCE, seq, static_cast<TelemetrySection::T>(section),
                                    this->packetId(packet));
    this->dispatch();
    if (!this->checkPacketCommand(OP_GET_PACKET_CONFIG, seq, section, packet)) {
        return;
    }
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_PacketConfigReport_SIZE(1);
    this->checkResponse(OP_GET_PACKET_CONFIG, seq, Fw::CmdResponse::OK);
    // The report tells what the packet says itself, and what comes of it with its group
    const auto& report = this->eventHistory_PacketConfigReport->at(0);
    PacketOverrideType::T type = PacketOverrideType::GROUP_DEFAULT;
    if (this->m_overrideSend[section][packet] && this->m_overrideRates[section][packet]) {
        type = PacketOverrideType::OVERRIDE_SEND_AND_RATES;
    } else if (this->m_overrideSend[section][packet]) {
        type = PacketOverrideType::OVERRIDE_SEND;
    } else if (this->m_overrideRates[section][packet]) {
        type = PacketOverrideType::OVERRIDE_RATES;
    }
    ASSERT_EQ(PacketOverrideType(type), report.override.get_overrideType());
    ASSERT_EQ(this->m_overrideState[section][packet], report.override.get_sendConfig().get_sendState());
    TlmSendState effective = this->m_groupState[section][RULES_PACKETS[packet]->level];
    if (this->m_overrideSend[section][packet] &&
        (this->m_overrideState[section][packet] != TlmSendState::INHERIT_FROM_PARENT)) {
        effective = this->m_overrideState[section][packet];
    }
    ASSERT_EQ(effective, report.effective.get_sendState());
}

bool TlmPacketizerRulesTester::Packets__Ping__precondition() const {
    return true;
}

void TlmPacketizerRulesTester::Packets__Ping__action() {
    const U32 key = STest::Pick::any();
    this->clearHistory();
    this->invoke_to_pingIn(0, key);
    this->dispatch();
    ASSERT_from_pingOut_SIZE(1);
    ASSERT_from_pingOut(0, key);
}

// ----------------------------------------------------------------------
// Tests
// ----------------------------------------------------------------------

TEST(TlmPacketizerRules, Random) {
    REQUIREMENT("TPK-001");
    REQUIREMENT("TPK-002");
    REQUIREMENT("TPK-003");
    REQUIREMENT("TPK-004");
    REQUIREMENT("TPK-008");
    REQUIREMENT("TPK-009");
    REQUIREMENT("TPK-012");
    STest::Random::seed();
    TlmPacketizerRulesTester tester;
    tester.runRandomScenario(20000);
}

}  // namespace Svc

// ======================================================================
// \title  SeqDispatcherRulesTester.cpp
// \brief  Black-box, rules-based test harness for SeqDispatcher
// ======================================================================

#include "SeqDispatcherRulesTester.hpp"

#include <Fw/Test/UnitTest.hpp>
#include "STest/Pick/Pick.hpp"
#include "STest/Random/Random.hpp"
#include "STest/Scenario/BoundedScenario.hpp"
#include "STest/Scenario/RandomScenario.hpp"

namespace Svc {

namespace {
constexpr U32 RULES_MAX_HISTORY = 4 * SeqDispatcherSequencerPorts + 10;
constexpr FwSizeType RULES_QUEUE_DEPTH = 10;
constexpr FwEnumStoreType RULES_INSTANCE = 0;
}  // namespace

constexpr FwOpcodeType SeqDispatcherRulesTester::OPCODE_RUN;
constexpr FwOpcodeType SeqDispatcherRulesTester::OPCODE_RUN_ARGS;
constexpr FwOpcodeType SeqDispatcherRulesTester::OPCODE_LOG_STATUS;
constexpr FwOpcodeType SeqDispatcherRulesTester::OPCODE_CANCEL_NAME;
constexpr FwOpcodeType SeqDispatcherRulesTester::OPCODE_CANCEL_ALL;

// ----------------------------------------------------------------------
// Construction and destruction
// ----------------------------------------------------------------------

SeqDispatcherRulesTester::SeqDispatcherRulesTester(bool connectLast)
    : SeqDispatcherGTestBase("SeqDispatcherRulesTester", RULES_MAX_HISTORY),
      component("SeqDispatcher"),
      m_connectLast(connectLast),
      m_dispatched(0),
      m_errors(0),
      m_canceled(0),
      m_nextCmdSeq(0) {
    this->init();
    this->component.init(RULES_QUEUE_DEPTH, RULES_INSTANCE);

    this->connect_to_cmdIn(0, this->component.get_cmdIn_InputPort(0));
    this->component.set_cmdRegOut_OutputPort(0, this->get_from_cmdRegOut(0));
    this->component.set_cmdResponseOut_OutputPort(0, this->get_from_cmdResponseOut(0));
    this->component.set_logOut_OutputPort(0, this->get_from_logOut(0));
#if FW_ENABLE_TEXT_LOGGING == 1
    this->component.set_logTextOut_OutputPort(0, this->get_from_logTextOut(0));
#endif
    this->component.set_timeCaller_OutputPort(0, this->get_from_timeCaller(0));
    this->component.set_tlmOut_OutputPort(0, this->get_from_tlmOut(0));
    this->connect_to_seqRunIn(0, this->component.get_seqRunIn_InputPort(0));
    for (FwIndexType i = 0; i < SeqDispatcherSequencerPorts; i++) {
        this->connect_to_seqDoneIn(i, this->component.get_seqDoneIn_InputPort(i));
        this->connect_to_seqStartIn(i, this->component.get_seqStartIn_InputPort(i));
        if (this->isConnected(i)) {
            this->component.set_seqCancelOut_OutputPort(i, this->get_from_seqCancelOut(i));
            this->component.set_seqRunOut_OutputPort(i, this->get_from_seqRunOut(i));
        }
    }
}

SeqDispatcherRulesTester::~SeqDispatcherRulesTester() {
    this->component.deinit();
}

// ----------------------------------------------------------------------
// Handlers for typed from ports
// ----------------------------------------------------------------------

void SeqDispatcherRulesTester::from_seqRunOut_handler(FwIndexType portNum,
                                                      const Fw::StringBase& filename,
                                                      const Svc::SeqArgs& args) {
    this->pushFromPortEntry_seqRunOut(filename, args);
    this->m_runPorts.push_back(portNum);
}

void SeqDispatcherRulesTester::from_seqCancelOut_handler(FwIndexType portNum) {
    this->pushFromPortEntry_seqCancelOut();
    this->m_cancelPorts.push_back(portNum);
}

// ----------------------------------------------------------------------
// Helpers
// ----------------------------------------------------------------------

bool SeqDispatcherRulesTester::isConnected(FwIndexType idx) const {
    return this->m_connectLast || (idx != (SeqDispatcherSequencerPorts - 1));
}

U32 SeqDispatcherRulesTester::available() const {
    U32 count = 0;
    for (const Slot& slot : this->m_slots) {
        count += (slot.state == SeqDispatcher_CmdSequencerState::AVAILABLE) ? 1 : 0;
    }
    return count;
}

FwIndexType SeqDispatcherRulesTester::nextAvailable() const {
    for (FwIndexType i = 0; i < SeqDispatcherSequencerPorts; i++) {
        if (this->isConnected(i) && (this->m_slots[i].state == SeqDispatcher_CmdSequencerState::AVAILABLE)) {
            return i;
        }
    }
    return -1;
}

Fw::String SeqDispatcherRulesTester::pickName() {
    static const char* const names[] = {"a.bin", "b.bin", "c.bin"};
    return Fw::String(names[STest::Pick::startLength(0, FW_NUM_ARRAY_ELEMENTS(names))]);
}

Svc::SeqArgs SeqDispatcherRulesTester::pickArgs() {
    return Svc::SeqArgs(STest::Pick::lowerUpper(0, SequenceArgumentsMaxSize), static_cast<U8>(STest::Pick::any()));
}

void SeqDispatcherRulesTester::dispatch() {
    this->m_runPorts.clear();
    this->m_cancelPorts.clear();
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, dispatchOne(this->component));
}

void SeqDispatcherRulesTester::checkRun(bool isCommand,
                                        FwOpcodeType opCode,
                                        U32 cmdSeq,
                                        const Fw::String& name,
                                        Svc::BlockState block,
                                        const Svc::SeqArgs& args) {
    const FwIndexType idx = this->nextAvailable();
    if (idx == -1) {
        // Nothing can take the sequence: warn, and fail a command
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_NoAvailableSequencers_SIZE(1);
        ASSERT_from_seqRunOut_SIZE(0);
        ASSERT_TLM_SIZE(0);
        if (isCommand) {
            ASSERT_CMD_RESPONSE_SIZE(1);
            ASSERT_CMD_RESPONSE(0, opCode, cmdSeq, Fw::CmdResponse::EXECUTION_ERROR);
        } else {
            ASSERT_CMD_RESPONSE_SIZE(0);
        }
        return;
    }

    Slot& slot = this->m_slots[idx];
    slot.state = (block == Svc::BlockState::NO_BLOCK) ? SeqDispatcher_CmdSequencerState::RUNNING_SEQUENCE_NO_BLOCK
                                                      : SeqDispatcher_CmdSequencerState::RUNNING_SEQUENCE_BLOCK;
    slot.sequence = name.toChar();
    slot.opCode = opCode;
    slot.cmdSeq = cmdSeq;
    this->m_dispatched++;

    // The sequence goes to the first available sequencer
    ASSERT_EVENTS_SIZE(0);
    ASSERT_from_seqRunOut_SIZE(1);
    ASSERT_from_seqRunOut(0, name, args);
    ASSERT_EQ(idx, this->m_runPorts.at(0));
    ASSERT_TLM_SIZE(2);
    ASSERT_TLM_sequencersAvailable(0, this->available());
    ASSERT_TLM_dispatchedCount(0, this->m_dispatched);
    if (isCommand && (block == Svc::BlockState::NO_BLOCK)) {
        ASSERT_CMD_RESPONSE_SIZE(1);
        ASSERT_CMD_RESPONSE(0, opCode, cmdSeq, Fw::CmdResponse::OK);
    } else {
        // A blocking command responds only when the sequence finishes
        ASSERT_CMD_RESPONSE_SIZE(0);
    }
}

U32 SeqDispatcherRulesTester::checkCancel(const std::vector<FwIndexType>& candidates) {
    U32 canceled = 0;
    for (const FwIndexType idx : candidates) {
        // A sequencer whose cancel port is unconnected cannot be canceled
        if (!this->isConnected(idx)) {
            continue;
        }
        this->m_canceled++;
        EXPECT_EQ(idx, this->m_cancelPorts.at(canceled));
        ASSERT_EVENTS_SequenceCanceled(canceled, static_cast<U16>(idx), this->m_slots[idx].sequence.c_str());
        ASSERT_TLM_canceledCount(canceled, this->m_canceled);
        canceled++;
    }
    ASSERT_from_seqCancelOut_SIZE(canceled);
    ASSERT_EVENTS_SequenceCanceled_SIZE(canceled);
    ASSERT_TLM_SIZE(canceled);
    ASSERT_from_seqRunOut_SIZE(0);
    return canceled;
}

void SeqDispatcherRulesTester::runRandomScenario(U32 steps) {
    Dispatch__RunCmd runCmd;
    Dispatch__RunArgsCmd runArgsCmd;
    Dispatch__RunPort runPort;
    Dispatch__SeqStart seqStart;
    Dispatch__SeqDone seqDone;
    Dispatch__LogStatus logStatus;
    Dispatch__CancelName cancelName;
    Dispatch__CancelAll cancelAll;
    STest::Rule<SeqDispatcherRulesTester>* rules[] = {
        &runCmd, &runArgsCmd, &runPort, &seqStart, &seqDone, &logStatus, &cancelName, &cancelAll,
    };
    STest::RandomScenario<SeqDispatcherRulesTester> random("Random Dispatch rules", rules,
                                                           FW_NUM_ARRAY_ELEMENTS(rules));
    STest::BoundedScenario<SeqDispatcherRulesTester> bounded("Bounded random Dispatch rules", random, steps);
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

TEST(SeqDispatcherRules, RandomAllConnected) {
    COMMENT("Random dispatch of the Dispatch rules against a shadow model, every sequencer connected");
    STest::Random::seed();
    Svc::SeqDispatcherRulesTester tester;
    tester.runRandomScenario(RANDOM_STEPS);
}

TEST(SeqDispatcherRules, RandomLastSequencerUnconnected) {
    COMMENT("Random dispatch of the Dispatch rules with the last sequencer's run and cancel ports unconnected");
    STest::Random::seed();
    Svc::SeqDispatcherRulesTester tester(false);
    tester.runRandomScenario(RANDOM_STEPS);
}

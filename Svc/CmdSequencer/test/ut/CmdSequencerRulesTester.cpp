// ======================================================================
// \title  CmdSequencerRulesTester.cpp
// \brief  Black-box, rules-based tests for CmdSequencer
//
// The component is driven only through its commands and ports, and
// observed only through its events, command responses and port calls.
// Expected behavior comes from a shadow model: whether a sequence runs,
// which sequence is loaded, how many of its commands are left, and which
// command waits for the end of the sequence.
//
// The random rules run the component in its automatic mode, with
// sequences whose commands are due at once. The manual mode has its own
// test.
// ======================================================================

#include <gtest/gtest.h>
#include <string>
#include <vector>

#include "CmdSequencerGTestBase.hpp"
#include "Fw/Test/UnitTest.hpp"
#include "Fw/Types/MallocAllocator.hpp"
#include "Fw/Types/String.hpp"
#include "STest/Pick/Pick.hpp"
#include "STest/Random/Random.hpp"
#include "STest/Scenario/BoundedScenario.hpp"
#include "STest/Scenario/RandomScenario.hpp"
#include "Svc/CmdSequencer/CmdSequencerImpl.hpp"
#include "Svc/CmdSequencer/formats/AMPCSSequence.hpp"
#include "Svc/CmdSequencer/test/ut/SequenceFiles/AMPCS/AMPCS.hpp"
#include "Svc/CmdSequencer/test/ut/SequenceFiles/FPrime/FPrime.hpp"
#include "Svc/CmdSequencer/test/ut/SequenceFiles/ImmediateFile.hpp"
#include "TestUtils/RuleBasedTesting.hpp"

namespace Svc {

namespace {

constexpr FwSizeType RULES_QUEUE_DEPTH = 10;
constexpr FwEnumStoreType RULES_INSTANCE = 0;
constexpr FwSizeType RULES_MAX_HISTORY = 100;
constexpr FwEnumStoreType RULES_ALLOCATOR_ID = 100;
constexpr FwSizeType RULES_BUFFER_SIZE = 1024;

constexpr U32 MAX_COMMANDS = 4;  //!< The sequence files hold from one command to this number

// The opcodes of the commands
constexpr FwOpcodeType OP_RUN = 0;
constexpr FwOpcodeType OP_VALIDATE = 1;
constexpr FwOpcodeType OP_CANCEL = 2;
constexpr FwOpcodeType OP_START = 3;
constexpr FwOpcodeType OP_STEP = 4;
constexpr FwOpcodeType OP_AUTO = 5;
constexpr FwOpcodeType OP_MANUAL = 6;
constexpr FwOpcodeType OP_JOIN_WAIT = 7;

//! The name of a file that does not exist
const char* const MISSING_FILE = "bin/rules_missing.bin";

//! The size of a command that is too large for a command buffer, and fits in the sequence buffer
constexpr U32 LARGE_COMMAND_SIZE = FW_COM_BUFFER_MAX_SIZE + 8;

//! A file whose only record holds a command too large for a command buffer
class LargeCommandFile : public SequenceFiles::File {
  public:
    explicit LargeCommandFile(const Format::t a_format) : File("rules_large_command", a_format) {}

    void serializeFPrime(Fw::LinearBufferBase& buffer) override {
        const U32 recordSize = sizeof(U8) + 3 * sizeof(U32) + LARGE_COMMAND_SIZE;
        SequenceFiles::FPrime::Headers::serialize(recordSize + SequenceFiles::FPrime::CRCs::SIZE, 1,
                                                  TimeBase::TB_WORKSTATION_TIME, 0, buffer);
        ASSERT_EQ(Fw::FW_SERIALIZE_OK,
                  buffer.serializeFrom(static_cast<U8>(CmdSequencerComponentImpl::Sequence::Record::RELATIVE)));
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, buffer.serializeFrom(static_cast<U32>(0)));
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, buffer.serializeFrom(static_cast<U32>(0)));
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, buffer.serializeFrom(static_cast<U32>(LARGE_COMMAND_SIZE)));
        for (U32 i = 0; i < LARGE_COMMAND_SIZE; i++) {
            ASSERT_EQ(Fw::FW_SERIALIZE_OK, buffer.serializeFrom(static_cast<U8>(i)));
        }
        SequenceFiles::FPrime::CRCs::serialize(buffer);
    }

    void serializeAMPCS(Fw::LinearBufferBase& buffer) override {
        SequenceFiles::AMPCS::Headers::serialize(buffer);
        const AMPCSSequence::Record::TimeFlag::Serial::t flag = AMPCSSequence::Record::TimeFlag::RELATIVE;
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, buffer.serializeFrom(flag));
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, buffer.serializeFrom(static_cast<AMPCSSequence::Record::Time::t>(0)));
        ASSERT_EQ(Fw::FW_SERIALIZE_OK,
                  buffer.serializeFrom(static_cast<AMPCSSequence::Record::CmdLength::t>(LARGE_COMMAND_SIZE)));
        for (U32 i = 0; i < LARGE_COMMAND_SIZE; i++) {
            ASSERT_EQ(Fw::FW_SERIALIZE_OK, buffer.serializeFrom(static_cast<U8>(i)));
        }
        SequenceFiles::AMPCS::CRCs::createFile(buffer, this->getName().toChar());
    }
};

//! A file that ends before the end of its records
class ShortFile : public SequenceFiles::File {
  public:
    explicit ShortFile(const Format::t a_format) : File("rules_short", a_format) {}

    //! The header tells of two records. The file holds one.
    void serializeFPrime(Fw::LinearBufferBase& buffer) override {
        SequenceFiles::FPrime::Headers::serialize(
            SequenceFiles::FPrime::Records::STANDARD_SIZE + SequenceFiles::FPrime::CRCs::SIZE, 2,
            TimeBase::TB_WORKSTATION_TIME, 0, buffer);
        Fw::Time time(TimeBase::TB_WORKSTATION_TIME, 0, 0);
        SequenceFiles::FPrime::Records::serialize(CmdSequencerComponentImpl::Sequence::Record::RELATIVE, time, 0, 1,
                                                  buffer);
        SequenceFiles::FPrime::CRCs::serialize(buffer);
    }

    //! The record tells of a command longer than the rest of the file
    void serializeAMPCS(Fw::LinearBufferBase& buffer) override {
        SequenceFiles::AMPCS::Headers::serialize(buffer);
        const AMPCSSequence::Record::TimeFlag::Serial::t flag = AMPCSSequence::Record::TimeFlag::RELATIVE;
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, buffer.serializeFrom(flag));
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, buffer.serializeFrom(static_cast<AMPCSSequence::Record::Time::t>(0)));
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, buffer.serializeFrom(static_cast<AMPCSSequence::Record::CmdLength::t>(100)));
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, buffer.serializeFrom(static_cast<U32>(0)));
        SequenceFiles::AMPCS::CRCs::createFile(buffer, this->getName().toChar());
    }
};

}  // namespace

class CmdSequencerRulesTester : public CmdSequencerGTestBase {
  public:
    CmdSequencerRulesTester()
        : CmdSequencerGTestBase("Tester", RULES_MAX_HISTORY), component("CmdSequencer"), m_ampcs(component) {
        this->init();
        this->component.init(RULES_QUEUE_DEPTH, RULES_INSTANCE);
        this->connect_to_cmdIn(0, this->component.get_cmdIn_InputPort(0));
        this->connect_to_cmdResponseIn(0, this->component.get_cmdResponseIn_InputPort(0));
        this->connect_to_pingIn(0, this->component.get_pingIn_InputPort(0));
        this->connect_to_schedIn(0, this->component.get_schedIn_InputPort(0));
        this->connect_to_seqCancelIn(0, this->component.get_seqCancelIn_InputPort(0));
        this->connect_to_seqDispatchIn(0, this->component.get_seqDispatchIn_InputPort(0));
        this->connect_to_seqRunIn(0, this->component.get_seqRunIn_InputPort(0));
        this->component.set_LogText_OutputPort(0, this->get_from_LogText(0));
        this->component.set_cmdRegOut_OutputPort(0, this->get_from_cmdRegOut(0));
        this->component.set_cmdResponseOut_OutputPort(0, this->get_from_cmdResponseOut(0));
        this->component.set_comCmdOut_OutputPort(0, this->get_from_comCmdOut(0));
        this->component.set_logOut_OutputPort(0, this->get_from_logOut(0));
        this->component.set_pingOut_OutputPort(0, this->get_from_pingOut(0));
        this->component.set_seqDone_OutputPort(0, this->get_from_seqDone(0));
        this->component.set_seqStartOut_OutputPort(0, this->get_from_seqStartOut(0));
        this->component.set_timeCaller_OutputPort(0, this->get_from_timeCaller(0));
        this->component.set_tlmOut_OutputPort(0, this->get_from_tlmOut(0));
        this->component.allocateBuffer(RULES_ALLOCATOR_ID, this->m_allocator, RULES_BUFFER_SIZE);
        // The time base of the sequence files is the one of the test clock
        this->setTestTime(Fw::Time(TimeBase::TB_WORKSTATION_TIME, 1, 1));
        // The sequence files: file n holds n commands, all due at once
        for (U32 n = 1; n <= MAX_COMMANDS; n++) {
            SequenceFiles::ImmediateFile file(n, SequenceFiles::File::Format::F_PRIME);
            file.write();
            this->m_fileNames.push_back(file.getName().toChar());
        }
    }

    ~CmdSequencerRulesTester() {
        this->component.deallocateBuffer(this->m_allocator);
        this->component.deinit();
        for (U32 n = 1; n <= MAX_COMMANDS; n++) {
            SequenceFiles::ImmediateFile file(n, SequenceFiles::File::Format::F_PRIME);
            file.remove();
        }
    }

    // ----------------------------------------------------------------------
    // Rules (group: Sequencer)
    // ----------------------------------------------------------------------

    //! Run a sequence by command: a good file or a missing one, waiting for its end or not
    FW_RBT_DEFINE_RULE(CmdSequencerRulesTester, Sequencer, RunCommand);

    //! Run a sequence by port: a good file, a missing one, or the sequence already loaded
    FW_RBT_DEFINE_RULE(CmdSequencerRulesTester, Sequencer, RunPort);

    //! Report the end of a command: good or failed, expected or not
    FW_RBT_DEFINE_RULE(CmdSequencerRulesTester, Sequencer, CommandResponse);

    //! Cancel the sequence, by command or by port
    FW_RBT_DEFINE_RULE(CmdSequencerRulesTester, Sequencer, Cancel);

    //! Wait for the end of the sequence
    FW_RBT_DEFINE_RULE(CmdSequencerRulesTester, Sequencer, JoinWait);

    //! Validate a file
    FW_RBT_DEFINE_RULE(CmdSequencerRulesTester, Sequencer, Validate);

    //! Start the sequence already loaded
    FW_RBT_DEFINE_RULE(CmdSequencerRulesTester, Sequencer, Start);

    //! Ask for a step, which the automatic mode refuses
    FW_RBT_DEFINE_RULE(CmdSequencerRulesTester, Sequencer, Step);

    //! Ask for the automatic mode
    FW_RBT_DEFINE_RULE(CmdSequencerRulesTester, Sequencer, Auto);

    //! Run the schedule port: no command waits for its time
    FW_RBT_DEFINE_RULE(CmdSequencerRulesTester, Sequencer, Sched);

    //! Ping the component
    FW_RBT_DEFINE_RULE(CmdSequencerRulesTester, Sequencer, Ping);

  public:
    //! Apply the Sequencer rules in a random order
    void runRandomScenario(U32 steps) {
        Sequencer__RunCommand runCommand;
        Sequencer__RunPort runPort;
        Sequencer__CommandResponse commandResponse;
        Sequencer__Cancel cancel;
        Sequencer__JoinWait joinWait;
        Sequencer__Validate validate;
        Sequencer__Start start;
        Sequencer__Step step;
        Sequencer__Auto autoMode;
        Sequencer__Sched sched;
        Sequencer__Ping ping;
        STest::Rule<CmdSequencerRulesTester>* rules[] = {
            &runCommand,      &runCommand, &runPort,  &runPort,  &commandResponse, &commandResponse, &commandResponse,
            &commandResponse, &cancel,     &joinWait, &joinWait, &validate,        &start,           &step,
            &autoMode,        &sched,      &ping};
        STest::RandomScenario<CmdSequencerRulesTester> random("Random Sequencer rules", rules,
                                                              FW_NUM_ARRAY_ELEMENTS(rules));
        STest::BoundedScenario<CmdSequencerRulesTester> bounded("Bounded random Sequencer rules", random, steps);
        const U32 applied = bounded.run(*this);
        ASSERT_EQ(steps, applied);
    }

    // ----------------------------------------------------------------------
    // Helpers, public for the tests of a single path
    // ----------------------------------------------------------------------

    //! Run the component task once
    void dispatch() { ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, dispatchOne(this->component)); }

    //! The name of the file with a number of commands
    Fw::String fileName(U32 commands) const { return Fw::String(this->m_fileNames[commands - 1].c_str()); }

    //! Check that the last command or port call gave one command response
    void checkResponse(FwOpcodeType opcode, U32 seq, Fw::CmdResponse response) {
        ASSERT_CMD_RESPONSE_SIZE(1);
        ASSERT_CMD_RESPONSE(0, opcode, seq, response);
    }

    //! Send a command with no argument, and run it
    void sendSimple(FwOpcodeType opcode, U32 seq) {
        this->clearHistory();
        switch (opcode) {
            case OP_CANCEL:
                this->sendCmd_CS_CANCEL(RULES_INSTANCE, seq);
                break;
            case OP_START:
                this->sendCmd_CS_START(RULES_INSTANCE, seq);
                break;
            case OP_STEP:
                this->sendCmd_CS_STEP(RULES_INSTANCE, seq);
                break;
            case OP_AUTO:
                this->sendCmd_CS_AUTO(RULES_INSTANCE, seq);
                break;
            case OP_MANUAL:
                this->sendCmd_CS_MANUAL(RULES_INSTANCE, seq);
                break;
            default:
                this->sendCmd_CS_JOIN_WAIT(RULES_INSTANCE, seq);
                break;
        }
        this->dispatch();
    }

    //! Send the command that runs a file, and run it
    void sendRun(U32 seq, const Fw::String& name, bool block) {
        this->clearHistory();
        this->sendCmd_CS_RUN(RULES_INSTANCE, seq, name, block ? Svc::BlockState::BLOCK : Svc::BlockState::NO_BLOCK);
        this->dispatch();
    }

    //! Ask by port for a file to be run
    void sendRunPort(const Fw::String& name) {
        this->clearHistory();
        this->invoke_to_seqRunIn(0, name, Svc::SeqArgs());
        this->dispatch();
    }

    //! Report the end of a command
    void sendResponse(Fw::CmdResponse response) {
        this->clearHistory();
        this->invoke_to_cmdResponseIn(0, 0, 0, response);
        this->dispatch();
    }

    //! Load a file with the call that the component offers for use at startup
    void loadSequence(const Fw::String& name) {
        this->clearHistory();
        this->component.loadSequence(name);
    }

    // Check the number of events, and of port calls, since the last command or port call
    //! Send the command that validates a file, and run it
    void sendValidate(U32 seq, const Fw::StringBase& name) {
        this->clearHistory();
        this->sendCmd_CS_VALIDATE(RULES_INSTANCE, seq, name);
        this->dispatch();
    }

    //! Read the files in the AMPCS format from now on
    void useAmpcs() {
        // Each reader has its own buffer
        this->component.deallocateBuffer(this->m_allocator);
        this->component.setSequenceFormat(this->m_ampcs);
        this->component.allocateBuffer(RULES_ALLOCATOR_ID, this->m_allocator, RULES_BUFFER_SIZE);
    }

    void assertRecordInvalid(U32 size) { ASSERT_EVENTS_CS_RecordInvalid_SIZE(size); }
    void assertSequenceValid(U32 size) { ASSERT_EVENTS_CS_SequenceValid_SIZE(size); }

    // The bodies of the rules
    void runCommand();
    void runPort();
    void commandResponse();
    void cancelSequence();
    void joinWait();
    void validate();
    void startLoaded();
    void step();
    void autoMode();
    void sched();
    void ping();

    void assertInvalidMode(U32 size) { ASSERT_EVENTS_CS_InvalidMode_SIZE(size); }
    void assertNoSequenceActive(U32 size) { ASSERT_EVENTS_CS_NoSequenceActive_SIZE(size); }
    void assertCmdStarted(U32 size) { ASSERT_EVENTS_CS_CmdStarted_SIZE(size); }
    void assertCmdStepped(U32 size) { ASSERT_EVENTS_CS_CmdStepped_SIZE(size); }
    void assertCommandComplete(U32 size) { ASSERT_EVENTS_CS_CommandComplete_SIZE(size); }
    void assertSequenceComplete(U32 size) { ASSERT_EVENTS_CS_SequenceComplete_SIZE(size); }
    void assertSequenceLoaded(U32 size) { ASSERT_EVENTS_CS_SequenceLoaded_SIZE(size); }
    void assertFileNotFound(U32 size) { ASSERT_EVENTS_CS_FileNotFound_SIZE(size); }
    void assertPortSequenceStarted(U32 size) { ASSERT_EVENTS_CS_PortSequenceStarted_SIZE(size); }
    void assertModeSwitched(U32 size) { ASSERT_EVENTS_CS_ModeSwitched_SIZE(size); }
    void assertCommandsOut(U32 size) { ASSERT_from_comCmdOut_SIZE(size); }
    void assertSeqStart(U32 size) { ASSERT_from_seqStartOut_SIZE(size); }
    void assertSeqDone(Fw::CmdResponse response) {
        ASSERT_from_seqDone_SIZE(1);
        ASSERT_from_seqDone(0, 0U, 0U, response);
    }

  private:
    //! A command response that the component owes
    struct Response {
        FwOpcodeType opcode;
        U32 seq;
        Fw::CmdResponse response;
    };

    // ----------------------------------------------------------------------
    // The model
    // ----------------------------------------------------------------------

    //! Forget what the component sent, and what the model expects it to send
    void begin() {
        this->clearHistory();
        this->m_expectResponses.clear();
        this->m_expectDone.clear();
        this->m_expectCommands = 0;
        this->m_expectStarts = 0;
    }

    //! Check what the component sent against what the model expects
    void check() {
        ASSERT_CMD_RESPONSE_SIZE(this->m_expectResponses.size());
        for (U32 i = 0; i < this->m_expectResponses.size(); i++) {
            const Response& expected = this->m_expectResponses[i];
            ASSERT_CMD_RESPONSE(i, expected.opcode, expected.seq, expected.response);
        }
        ASSERT_from_seqDone_SIZE(this->m_expectDone.size());
        for (U32 i = 0; i < this->m_expectDone.size(); i++) {
            ASSERT_from_seqDone(i, 0U, 0U, this->m_expectDone[i]);
        }
        ASSERT_from_comCmdOut_SIZE(this->m_expectCommands);
        ASSERT_from_seqStartOut_SIZE(this->m_expectStarts);
    }

    void expectResponse(FwOpcodeType opcode, U32 seq, Fw::CmdResponse response) {
        this->m_expectResponses.push_back({opcode, seq, response});
    }

    //! The sequence with a number of commands is loaded
    void load(U32 commands) {
        this->m_loaded = commands;
        ASSERT_EVENTS_CS_SequenceLoaded_SIZE(1);
    }

    //! The sequence loaded starts: its first command goes out
    void start() {
        this->m_running = true;
        this->m_remaining = this->m_loaded;
        this->m_expectCommands++;
        this->m_expectStarts++;
    }

    //! The sequence ends, with all its commands done or not, and the command that waits has its answer
    void end(Fw::CmdResponse response) {
        this->m_running = false;
        this->m_expectDone.push_back(response);
        if (this->m_block || this->m_join) {
            this->expectResponse(this->m_waitOpcode, this->m_waitSeq, response);
        }
        this->m_block = false;
        this->m_join = false;
    }

    //! The sequence is canceled. It stays loaded.
    void cancel() { this->end(Fw::CmdResponse::EXECUTION_ERROR); }

    //! Pick a file: one of the good ones, or sometimes the missing one
    //! \return The number of commands, or zero for the missing file
    U32 pickFile() const { return (STest::Pick::lowerUpper(0, 5) == 0) ? 0 : STest::Pick::lowerUpper(1, MAX_COMMANDS); }

    Fw::String pickedName(U32 commands) const {
        return (commands == 0) ? Fw::String(MISSING_FILE) : this->fileName(commands);
    }

  private:
    CmdSequencerComponentImpl component;   //!< The component under test
    AMPCSSequence m_ampcs;                 //!< The reader of the AMPCS format
    Fw::MallocAllocator m_allocator;       //!< The source of the sequence buffer
    std::vector<std::string> m_fileNames;  //!< The names of the sequence files

    // The model
    bool m_running = false;         //!< Whether a sequence runs
    U32 m_loaded = 0;               //!< The number of commands of the sequence loaded, or zero
    U32 m_remaining = 0;            //!< The commands of the sequence that are not done
    bool m_block = false;           //!< Whether the command that ran the sequence waits for its end
    bool m_join = false;            //!< Whether a join command waits for the end of the sequence
    FwOpcodeType m_waitOpcode = 0;  //!< The opcode of the command that waits
    U32 m_waitSeq = 0;              //!< The sequence number of the command that waits
    U32 m_seq = 0;                  //!< The sequence number of the last command

    // What the model expects since the start of the step
    std::vector<Response> m_expectResponses;    //!< Command responses, in order
    std::vector<Fw::CmdResponse> m_expectDone;  //!< Calls of the port that tells the end of a sequence
    U32 m_expectCommands = 0;                   //!< Commands of the sequence sent out
    U32 m_expectStarts = 0;                     //!< Calls of the port that tells the start of a sequence
};

// ----------------------------------------------------------------------
// Rule definitions
// ----------------------------------------------------------------------

bool CmdSequencerRulesTester::Sequencer__RunCommand__precondition() const {
    return true;
}

void CmdSequencerRulesTester::Sequencer__RunCommand__action() {
    this->runCommand();
}

bool CmdSequencerRulesTester::Sequencer__RunPort__precondition() const {
    return true;
}

void CmdSequencerRulesTester::Sequencer__RunPort__action() {
    this->runPort();
}

bool CmdSequencerRulesTester::Sequencer__CommandResponse__precondition() const {
    return true;
}

void CmdSequencerRulesTester::Sequencer__CommandResponse__action() {
    this->commandResponse();
}

bool CmdSequencerRulesTester::Sequencer__Cancel__precondition() const {
    return true;
}

void CmdSequencerRulesTester::Sequencer__Cancel__action() {
    this->cancelSequence();
}

bool CmdSequencerRulesTester::Sequencer__JoinWait__precondition() const {
    return true;
}

void CmdSequencerRulesTester::Sequencer__JoinWait__action() {
    this->joinWait();
}

bool CmdSequencerRulesTester::Sequencer__Validate__precondition() const {
    return true;
}

void CmdSequencerRulesTester::Sequencer__Validate__action() {
    this->validate();
}

bool CmdSequencerRulesTester::Sequencer__Start__precondition() const {
    return true;
}

void CmdSequencerRulesTester::Sequencer__Start__action() {
    this->startLoaded();
}

bool CmdSequencerRulesTester::Sequencer__Step__precondition() const {
    return true;
}

void CmdSequencerRulesTester::Sequencer__Step__action() {
    this->step();
}

bool CmdSequencerRulesTester::Sequencer__Auto__precondition() const {
    return true;
}

void CmdSequencerRulesTester::Sequencer__Auto__action() {
    this->autoMode();
}

bool CmdSequencerRulesTester::Sequencer__Sched__precondition() const {
    return true;
}

void CmdSequencerRulesTester::Sequencer__Sched__action() {
    this->sched();
}

bool CmdSequencerRulesTester::Sequencer__Ping__precondition() const {
    return true;
}

void CmdSequencerRulesTester::Sequencer__Ping__action() {
    this->ping();
}

void CmdSequencerRulesTester::runCommand() {
    const U32 commands = this->pickFile();
    const bool block = STest::Pick::lowerUpper(0, 1) == 0;
    const U32 seq = ++this->m_seq;
    this->begin();
    this->sendCmd_CS_RUN(RULES_INSTANCE, seq, this->pickedName(commands),
                         block ? Svc::BlockState::BLOCK : Svc::BlockState::NO_BLOCK);
    this->dispatch();
    if (this->m_running) {
        // One sequence at a time
        ASSERT_EVENTS_CS_InvalidMode_SIZE(1);
        ASSERT_EVENTS_CS_JoinWaitingNotComplete_SIZE(this->m_join ? 1 : 0);
        this->expectResponse(OP_RUN, seq, Fw::CmdResponse::EXECUTION_ERROR);
    } else if (commands == 0) {
        // No file: nothing is loaded any more
        ASSERT_EVENTS_CS_FileNotFound_SIZE(1);
        this->m_loaded = 0;
        this->expectResponse(OP_RUN, seq, Fw::CmdResponse::EXECUTION_ERROR);
    } else {
        this->load(commands);
        this->start();
        if (block) {
            this->m_block = true;
            this->m_waitOpcode = OP_RUN;
            this->m_waitSeq = seq;
        } else {
            this->expectResponse(OP_RUN, seq, Fw::CmdResponse::OK);
        }
    }
    this->check();
}

void CmdSequencerRulesTester::runPort() {
    // One time in four, the name is empty: the sequence already loaded is to run
    const bool loaded = STest::Pick::lowerUpper(0, 3) == 0;
    const U32 commands = this->pickFile();
    Fw::String name = loaded ? Fw::String("") : this->pickedName(commands);
    this->begin();
    if (STest::Pick::lowerUpper(0, 1) == 0) {
        this->invoke_to_seqRunIn(0, name, Svc::SeqArgs());
    } else {
        this->invoke_to_seqDispatchIn(0, name);
    }
    this->dispatch();
    if (this->m_running) {
        ASSERT_EVENTS_CS_InvalidMode_SIZE(1);
        this->m_expectDone.push_back(Fw::CmdResponse::EXECUTION_ERROR);
    } else if (loaded && (this->m_loaded == 0)) {
        ASSERT_EVENTS_CS_NoSequenceActive_SIZE(1);
        this->m_expectDone.push_back(Fw::CmdResponse::EXECUTION_ERROR);
    } else if ((!loaded) && (commands == 0)) {
        ASSERT_EVENTS_CS_FileNotFound_SIZE(1);
        this->m_loaded = 0;
        this->m_expectDone.push_back(Fw::CmdResponse::EXECUTION_ERROR);
    } else {
        if (!loaded) {
            this->load(commands);
        }
        this->start();
        ASSERT_EVENTS_CS_PortSequenceStarted_SIZE(1);
    }
    this->check();
}

void CmdSequencerRulesTester::commandResponse() {
    // One time in five, the command failed
    const bool good = STest::Pick::lowerUpper(0, 4) != 0;
    const FwOpcodeType opcode = STest::Pick::lowerUpper(0, 100);
    this->begin();
    this->invoke_to_cmdResponseIn(0, opcode, STest::Pick::any(),
                                  good ? Fw::CmdResponse::OK : Fw::CmdResponse::EXECUTION_ERROR);
    this->dispatch();
    if (!this->m_running) {
        ASSERT_EVENTS_CS_UnexpectedCompletion_SIZE(1);
    } else if (!good) {
        ASSERT_EVENTS_CS_CommandError_SIZE(1);
        this->cancel();
    } else {
        ASSERT_EVENTS_CS_CommandComplete_SIZE(1);
        this->m_remaining--;
        if (this->m_remaining == 0) {
            // The end of the sequence: nothing is loaded any more
            ASSERT_EVENTS_CS_SequenceComplete_SIZE(1);
            this->m_loaded = 0;
            this->end(Fw::CmdResponse::OK);
        } else {
            this->m_expectCommands++;
        }
    }
    this->check();
}

void CmdSequencerRulesTester::cancelSequence() {
    const bool byCommand = STest::Pick::lowerUpper(0, 1) == 0;
    const U32 seq = ++this->m_seq;
    this->begin();
    if (byCommand) {
        this->sendCmd_CS_CANCEL(RULES_INSTANCE, seq);
    } else {
        this->invoke_to_seqCancelIn(0);
    }
    this->dispatch();
    if (this->m_running) {
        ASSERT_EVENTS_CS_SequenceCanceled_SIZE(1);
        this->cancel();
    } else {
        ASSERT_EVENTS_CS_NoSequenceActive_SIZE(1);
    }
    if (byCommand) {
        this->expectResponse(OP_CANCEL, seq, Fw::CmdResponse::OK);
    }
    this->check();
}

void CmdSequencerRulesTester::joinWait() {
    const U32 seq = ++this->m_seq;
    this->begin();
    this->sendCmd_CS_JOIN_WAIT(RULES_INSTANCE, seq);
    this->dispatch();
    if (!this->m_running) {
        ASSERT_EVENTS_CS_NoSequenceActive_SIZE(1);
        this->expectResponse(OP_JOIN_WAIT, seq, Fw::CmdResponse::OK);
    } else if (this->m_block || this->m_join) {
        // A command waits already
        ASSERT_EVENTS_CS_JoinWaitingNotComplete_SIZE(1);
        this->expectResponse(OP_JOIN_WAIT, seq, Fw::CmdResponse::EXECUTION_ERROR);
    } else {
        ASSERT_EVENTS_CS_JoinWaiting_SIZE(1);
        this->m_join = true;
        this->m_waitOpcode = OP_JOIN_WAIT;
        this->m_waitSeq = seq;
    }
    this->check();
}

void CmdSequencerRulesTester::validate() {
    const U32 commands = this->pickFile();
    const U32 seq = ++this->m_seq;
    this->begin();
    this->sendCmd_CS_VALIDATE(RULES_INSTANCE, seq, this->pickedName(commands));
    this->dispatch();
    if (this->m_running) {
        ASSERT_EVENTS_CS_InvalidMode_SIZE(1);
        this->expectResponse(OP_VALIDATE, seq, Fw::CmdResponse::EXECUTION_ERROR);
    } else {
        // Good file or not, nothing is loaded any more
        this->m_loaded = 0;
        ASSERT_EVENTS_CS_SequenceValid_SIZE((commands == 0) ? 0 : 1);
        ASSERT_EVENTS_CS_FileNotFound_SIZE((commands == 0) ? 1 : 0);
        this->expectResponse(OP_VALIDATE, seq,
                             (commands == 0) ? Fw::CmdResponse::EXECUTION_ERROR : Fw::CmdResponse::OK);
    }
    this->check();
}

void CmdSequencerRulesTester::startLoaded() {
    const U32 seq = ++this->m_seq;
    this->begin();
    this->sendCmd_CS_START(RULES_INSTANCE, seq);
    this->dispatch();
    if (this->m_running) {
        // The component looks first for a command of the sequence that is not sent yet
        ASSERT_EVENTS_CS_NoSequenceActive_SIZE((this->m_remaining == 1) ? 1 : 0);
        ASSERT_EVENTS_CS_InvalidMode_SIZE((this->m_remaining == 1) ? 0 : 1);
        this->expectResponse(OP_START, seq, Fw::CmdResponse::EXECUTION_ERROR);
    } else if (this->m_loaded == 0) {
        ASSERT_EVENTS_CS_NoSequenceActive_SIZE(1);
        this->expectResponse(OP_START, seq, Fw::CmdResponse::EXECUTION_ERROR);
    } else {
        // A sequence that was canceled is still loaded, and starts again
        ASSERT_EVENTS_CS_CmdStarted_SIZE(1);
        this->start();
        this->expectResponse(OP_START, seq, Fw::CmdResponse::OK);
    }
    this->check();
}

void CmdSequencerRulesTester::step() {
    const U32 seq = ++this->m_seq;
    this->begin();
    this->sendCmd_CS_STEP(RULES_INSTANCE, seq);
    this->dispatch();
    ASSERT_EVENTS_CS_InvalidMode_SIZE(1);
    this->expectResponse(OP_STEP, seq, Fw::CmdResponse::EXECUTION_ERROR);
    this->check();
}

void CmdSequencerRulesTester::autoMode() {
    const U32 seq = ++this->m_seq;
    this->begin();
    this->sendCmd_CS_AUTO(RULES_INSTANCE, seq);
    this->dispatch();
    ASSERT_EVENTS_CS_InvalidMode_SIZE(this->m_running ? 1 : 0);
    ASSERT_EVENTS_CS_ModeSwitched_SIZE(this->m_running ? 0 : 1);
    this->expectResponse(OP_AUTO, seq, this->m_running ? Fw::CmdResponse::EXECUTION_ERROR : Fw::CmdResponse::OK);
    this->check();
}

void CmdSequencerRulesTester::sched() {
    this->begin();
    this->invoke_to_schedIn(0, 0);
    this->dispatch();
    ASSERT_EVENTS_SIZE(0);
    this->check();
}

void CmdSequencerRulesTester::ping() {
    const U32 key = STest::Pick::any();
    this->begin();
    this->invoke_to_pingIn(0, key);
    this->dispatch();
    ASSERT_from_pingOut_SIZE(1);
    ASSERT_from_pingOut(0, key);
    this->check();
}

// ----------------------------------------------------------------------
// Tests
// ----------------------------------------------------------------------

TEST(CmdSequencerRules, Random) {
    REQUIREMENT("ISF-CMDS-001");
    REQUIREMENT("ISF-CMDS-003");
    REQUIREMENT("ISF-CMDS-004");
    REQUIREMENT("ISF-CMDS-005");
    STest::Random::seed();
    CmdSequencerRulesTester tester;
    tester.runRandomScenario(20000);
}

// The manual mode: the commands of the sequence go out one by one, each on a command
TEST(CmdSequencerRules, ManualMode) {
    REQUIREMENT("ISF-CMDS-001");
    CmdSequencerRulesTester tester;
    tester.sendSimple(OP_MANUAL, 1);
    tester.checkResponse(OP_MANUAL, 1, Fw::CmdResponse::OK);
    tester.assertModeSwitched(1);

    // A run that waits for the end of the sequence is refused: the answer would never come
    tester.sendRun(2, tester.fileName(2), true);
    tester.checkResponse(OP_RUN, 2, Fw::CmdResponse::EXECUTION_ERROR);
    tester.assertInvalidMode(1);
    tester.assertSequenceLoaded(0);
    // A run by port is refused
    tester.sendRunPort(tester.fileName(2));
    tester.assertInvalidMode(1);
    tester.assertSeqDone(Fw::CmdResponse::EXECUTION_ERROR);

    // A run that does not wait loads the sequence, and sends no command
    tester.sendRun(3, tester.fileName(2), false);
    tester.checkResponse(OP_RUN, 3, Fw::CmdResponse::OK);
    tester.assertSequenceLoaded(1);
    tester.assertCommandsOut(0);
    tester.assertSeqStart(0);
    // A step is refused before the start
    tester.sendSimple(OP_STEP, 4);
    tester.checkResponse(OP_STEP, 4, Fw::CmdResponse::EXECUTION_ERROR);
    tester.assertInvalidMode(1);

    // The start sends the first command
    tester.sendSimple(OP_START, 5);
    tester.checkResponse(OP_START, 5, Fw::CmdResponse::OK);
    tester.assertCmdStarted(1);
    tester.assertCommandsOut(1);
    tester.assertSeqStart(1);
    // The end of the first command sends nothing
    tester.sendResponse(Fw::CmdResponse::OK);
    tester.assertCommandComplete(1);
    tester.assertCommandsOut(0);
    // A step sends the second command, which is the last
    tester.sendSimple(OP_STEP, 6);
    tester.checkResponse(OP_STEP, 6, Fw::CmdResponse::OK);
    tester.assertCmdStepped(1);
    tester.assertCommandsOut(1);
    // One more step finds no command
    tester.sendSimple(OP_STEP, 7);
    tester.checkResponse(OP_STEP, 7, Fw::CmdResponse::EXECUTION_ERROR);
    tester.assertNoSequenceActive(1);
    tester.assertCommandsOut(0);
    // The end of the last command is the end of the sequence
    tester.sendResponse(Fw::CmdResponse::OK);
    tester.assertCommandComplete(1);
    tester.assertSequenceComplete(1);
    tester.assertSeqDone(Fw::CmdResponse::OK);

    // Back to the automatic mode
    tester.sendSimple(OP_AUTO, 8);
    tester.checkResponse(OP_AUTO, 8, Fw::CmdResponse::OK);
}

// A sequence loaded at startup runs when the port asks for it with no file name
TEST(CmdSequencerRules, LoadSequence) {
    REQUIREMENT("ISF-CMDS-001");
    CmdSequencerRulesTester tester;
    // A file that does not exist leaves nothing to run
    tester.loadSequence(Fw::String(MISSING_FILE));
    tester.assertFileNotFound(1);
    tester.sendRunPort(Fw::String(""));
    tester.assertNoSequenceActive(1);
    tester.assertSeqDone(Fw::CmdResponse::EXECUTION_ERROR);
    // A good file runs
    tester.loadSequence(tester.fileName(1));
    tester.assertSequenceLoaded(1);
    tester.sendRunPort(Fw::String(""));
    tester.assertPortSequenceStarted(1);
    tester.assertCommandsOut(1);
    tester.assertSeqStart(1);
    tester.sendResponse(Fw::CmdResponse::OK);
    tester.assertSequenceComplete(1);
    tester.assertSeqDone(Fw::CmdResponse::OK);
}

namespace {

//! Check that the validation of a file fails on its first record
void checkRecordInvalid(CmdSequencerRulesTester& tester, SequenceFiles::File& file) {
    file.write();
    tester.sendValidate(1, file.getName());
    file.remove();
    if (file.format == SequenceFiles::File::Format::AMPCS) {
        SequenceFiles::AMPCS::CRCs::removeFile(file.getName().toChar());
    }
    tester.checkResponse(OP_VALIDATE, 1, Fw::CmdResponse::EXECUTION_ERROR);
    tester.assertRecordInvalid(1);
    tester.assertSequenceValid(0);
}

}  // namespace

// Files whose records are wrong, with a good checksum
TEST(CmdSequencerRules, BadRecords) {
    REQUIREMENT("ISF-CMDS-003");
    CmdSequencerRulesTester tester;
    LargeCommandFile large(SequenceFiles::File::Format::F_PRIME);
    checkRecordInvalid(tester, large);
    ShortFile shortFile(SequenceFiles::File::Format::F_PRIME);
    checkRecordInvalid(tester, shortFile);
}

TEST(CmdSequencerRules, BadRecordsAMPCS) {
    REQUIREMENT("ISF-CMDS-003");
    CmdSequencerRulesTester tester;
    tester.useAmpcs();
    LargeCommandFile large(SequenceFiles::File::Format::AMPCS);
    checkRecordInvalid(tester, large);
    ShortFile shortFile(SequenceFiles::File::Format::AMPCS);
    checkRecordInvalid(tester, shortFile);
}

}  // namespace Svc

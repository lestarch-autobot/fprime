// ======================================================================
// \title  SeqDispatcherRulesTester.hpp
// \brief  Black-box, rules-based test harness for SeqDispatcher
//
// This tester drives SeqDispatcher exclusively through its commands and
// ports and checks only what leaves the component (port calls, command
// responses, events, telemetry). It is deliberately NOT a friend of
// SeqDispatcher and never reads component internals. Expected results come
// from a shadow model of the sequencer table.
// ======================================================================

#ifndef SVC_SEQDISPATCHER_RULES_TESTER_HPP
#define SVC_SEQDISPATCHER_RULES_TESTER_HPP

#include <string>
#include <vector>

#include "SeqDispatcherGTestBase.hpp"
#include "Svc/SeqDispatcher/SeqDispatcher.hpp"
#include "TestUtils/RuleBasedTesting.hpp"

namespace Svc {

class SeqDispatcherRulesTester : public SeqDispatcherGTestBase {
  public:
    //! Construct the tester
    //! \param connectLast: when false the last sequencer's seqRunOut and seqCancelOut ports are left unconnected
    explicit SeqDispatcherRulesTester(bool connectLast = true);

    ~SeqDispatcherRulesTester();

  public:
    // ----------------------------------------------------------------------
    // Rules (group: Dispatch)
    // ----------------------------------------------------------------------

    //! Dispatch a sequence with the RUN command
    FW_RBT_DEFINE_RULE(SeqDispatcherRulesTester, Dispatch, RunCmd);

    //! Dispatch a sequence with the RUN_ARGS command
    FW_RBT_DEFINE_RULE(SeqDispatcherRulesTester, Dispatch, RunArgsCmd);

    //! Dispatch a sequence through the seqRunIn port
    FW_RBT_DEFINE_RULE(SeqDispatcherRulesTester, Dispatch, RunPort);

    //! A sequencer reports that it started a sequence
    FW_RBT_DEFINE_RULE(SeqDispatcherRulesTester, Dispatch, SeqStart);

    //! A sequencer reports that it finished a sequence
    FW_RBT_DEFINE_RULE(SeqDispatcherRulesTester, Dispatch, SeqDone);

    //! LOG_STATUS command
    FW_RBT_DEFINE_RULE(SeqDispatcherRulesTester, Dispatch, LogStatus);

    //! CANCEL_NAME command
    FW_RBT_DEFINE_RULE(SeqDispatcherRulesTester, Dispatch, CancelName);

    //! CANCEL_ALL command
    FW_RBT_DEFINE_RULE(SeqDispatcherRulesTester, Dispatch, CancelAll);

  public:
    //! Apply the Dispatch rules in a random order
    void runRandomScenario(U32 steps);

  private:
    // ----------------------------------------------------------------------
    // Handlers for typed from ports
    // ----------------------------------------------------------------------

    void from_seqRunOut_handler(FwIndexType portNum, const Fw::StringBase& filename, const Svc::SeqArgs& args) override;

    void from_seqCancelOut_handler(FwIndexType portNum) override;

  private:
    // Command opcodes as declared in SeqDispatcherCommands.fppi (the component's own constants are not public)
    static constexpr FwOpcodeType OPCODE_RUN = 0;
    static constexpr FwOpcodeType OPCODE_RUN_ARGS = 1;
    static constexpr FwOpcodeType OPCODE_LOG_STATUS = 2;
    static constexpr FwOpcodeType OPCODE_CANCEL_NAME = 3;
    static constexpr FwOpcodeType OPCODE_CANCEL_ALL = 4;

  private:
    // ----------------------------------------------------------------------
    // Shadow model
    // ----------------------------------------------------------------------

    //! Expected view of one sequencer
    struct Slot {
        SeqDispatcher_CmdSequencerState state = SeqDispatcher_CmdSequencerState::AVAILABLE;
        std::string sequence = "<no seq>";
        FwOpcodeType opCode = 0;
        U32 cmdSeq = 0;
    };

    // ----------------------------------------------------------------------
    // Helpers
    // ----------------------------------------------------------------------

    //! Whether the dispatcher can reach sequencer idx to run or cancel
    bool isConnected(FwIndexType idx) const;

    //! Expected number of available sequencers
    U32 available() const;

    //! First sequencer a dispatch would use, or -1
    FwIndexType nextAvailable() const;

    //! Pick a sequence name from a small pool so names collide
    static Fw::String pickName();

    //! Pick random sequence arguments
    static Svc::SeqArgs pickArgs();

    //! Dispatch one queued message
    void dispatch();

    //! Check a dispatch request and update the model
    //! \param isCommand: whether the request was a command (expects a response) or a port call
    void checkRun(bool isCommand,
                  FwOpcodeType opCode,
                  U32 cmdSeq,
                  const Fw::String& name,
                  Svc::BlockState block,
                  const Svc::SeqArgs& args);

    //! Check a cancel request applied to the given sequencers
    //! \return the number of sequencers canceled
    U32 checkCancel(const std::vector<FwIndexType>& candidates);

  private:
    SeqDispatcher component;                    //!< The component under test
    const bool m_connectLast;                   //!< Whether the last sequencer's output ports are connected
    Slot m_slots[SeqDispatcherSequencerPorts];  //!< Shadow sequencer table
    U32 m_dispatched;                           //!< Expected dispatchedCount
    U32 m_errors;                               //!< Expected errorCount
    U32 m_canceled;                             //!< Expected canceledCount
    U32 m_nextCmdSeq;                           //!< Command sequence number generator
    std::vector<FwIndexType> m_runPorts;        //!< Port numbers of captured seqRunOut calls
    std::vector<FwIndexType> m_cancelPorts;     //!< Port numbers of captured seqCancelOut calls
};

}  // namespace Svc

#endif

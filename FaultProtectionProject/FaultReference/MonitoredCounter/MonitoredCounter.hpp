// ======================================================================
// \title  MonitoredCounter.hpp
// \author mstarch
// \brief  hpp file for MonitoredCounter component implementation class
// ======================================================================

#ifndef FaultReference_MonitoredCounter_HPP
#define FaultReference_MonitoredCounter_HPP

#include "FaultReference/MonitoredCounter/MonitoredCounterComponentAc.hpp"
#include "Svc/FaultProtection/MonitorHelper/MonitorHelper.hpp"

namespace FaultReference {

class MonitoredCounter final : public MonitoredCounterComponentBase {
  public:
    // ----------------------------------------------------------------------
    // Component construction and destruction
    // ----------------------------------------------------------------------

    //! Construct MonitoredCounter object
    explicit MonitoredCounter(const char* const compName  //!< The component name
    );

    //! Destroy MonitoredCounter object
    ~MonitoredCounter();

  private:
    // ----------------------------------------------------------------------
    // Handler implementations for typed input ports
    // ----------------------------------------------------------------------

    //! Handler implementation for run
    //!
    //! Increments the count and cycles the monitor
    void run_handler(FwIndexType portNum,  //!< The port number
                     U32 context           //!< The call order
                     ) override;

    // ----------------------------------------------------------------------
    // Handler implementations for commands
    // ----------------------------------------------------------------------

    //! Handler implementation for command RESET_COUNT
    void RESET_COUNT_cmdHandler(FwOpcodeType opCode,  //!< The opcode
                                U32 cmdSeq            //!< The command sequence number
                                ) override;

    //! Handler implementation for command SET_MONITORING
    void SET_MONITORING_cmdHandler(FwOpcodeType opCode,  //!< The opcode
                                   U32 cmdSeq,           //!< The command sequence number
                                   const Fw::Enabled& enabled) override;

    //! Handler implementation for command INJECT_FATAL
    void INJECT_FATAL_cmdHandler(FwOpcodeType opCode,  //!< The opcode
                                 U32 cmdSeq            //!< The command sequence number
                                 ) override;

    // ----------------------------------------------------------------------
    // Implementations for internal state machine actions
    // ----------------------------------------------------------------------

    //! Implementation for action doBlack of state machine Svc_FaultProtection_MonitorMachine
    void Svc_FaultProtection_MonitorMachine_action_doBlack(SmId smId,
                                                           Svc_FaultProtection_MonitorMachine::Signal signal) override;

    //! Implementation for action doGreen of state machine Svc_FaultProtection_MonitorMachine
    void Svc_FaultProtection_MonitorMachine_action_doGreen(SmId smId,
                                                           Svc_FaultProtection_MonitorMachine::Signal signal) override;

    //! Implementation for action doYellow of state machine Svc_FaultProtection_MonitorMachine
    void Svc_FaultProtection_MonitorMachine_action_doYellow(SmId smId,
                                                            Svc_FaultProtection_MonitorMachine::Signal signal) override;

    //! Implementation for action doRed of state machine Svc_FaultProtection_MonitorMachine
    void Svc_FaultProtection_MonitorMachine_action_doRed(SmId smId,
                                                         Svc_FaultProtection_MonitorMachine::Signal signal) override;

    //! Implementation for action doErrorDecrease of state machine Svc_FaultProtection_MonitorMachine
    void Svc_FaultProtection_MonitorMachine_action_doErrorDecrease(
        SmId smId,
        Svc_FaultProtection_MonitorMachine::Signal signal) override;

    //! Implementation for action doErrorIncrease of state machine Svc_FaultProtection_MonitorMachine
    void Svc_FaultProtection_MonitorMachine_action_doErrorIncrease(
        SmId smId,
        Svc_FaultProtection_MonitorMachine::Signal signal) override;

    //! Implementation for action doSystemResponse of state machine Svc_FaultProtection_MonitorMachine
    void Svc_FaultProtection_MonitorMachine_action_doSystemResponse(
        SmId smId,
        Svc_FaultProtection_MonitorMachine::Signal signal) override;

    //! Implementation for action doLocalResponse of state machine Svc_FaultProtection_MonitorMachine
    void Svc_FaultProtection_MonitorMachine_action_doLocalResponse(
        SmId smId,
        Svc_FaultProtection_MonitorMachine::Signal signal) override;

    // ----------------------------------------------------------------------
    // Implementations for internal state machine guards
    // ----------------------------------------------------------------------

    //! Implementation for guard checkPrecondition of state machine Svc_FaultProtection_MonitorMachine
    bool Svc_FaultProtection_MonitorMachine_guard_checkPrecondition(
        SmId smId,
        Svc_FaultProtection_MonitorMachine::Signal signal) const override;

    //! Implementation for guard performTest of state machine Svc_FaultProtection_MonitorMachine
    bool Svc_FaultProtection_MonitorMachine_guard_performTest(
        SmId smId,
        Svc_FaultProtection_MonitorMachine::Signal signal) const override;

    //! Implementation for guard checkSystemThreshold of state machine Svc_FaultProtection_MonitorMachine
    bool Svc_FaultProtection_MonitorMachine_guard_checkSystemThreshold(
        SmId smId,
        Svc_FaultProtection_MonitorMachine::Signal signal) const override;

    //! Implementation for guard checkLocalThreshold of state machine Svc_FaultProtection_MonitorMachine
    bool Svc_FaultProtection_MonitorMachine_guard_checkLocalThreshold(
        SmId smId,
        Svc_FaultProtection_MonitorMachine::Signal signal) const override;

    // ----------------------------------------------------------------------
    // Helpers
    // ----------------------------------------------------------------------

    //! Read the threshold parameters; called at construction and then each cycle on the component thread, where the
    //! monitor uses them
    void readThresholds();

    //! Set the monitor color, emitting an event and telemetry on change
    void setColor(const Svc::FaultProtection::MonitorColor& color);

    // ----------------------------------------------------------------------
    // Member variables
    // ----------------------------------------------------------------------

    U32 m_count;                                    //!< Cycle count
    Fw::Enabled m_monitoring;                       //!< Monitoring precondition
    U32 m_count_threshold;                          //!< COUNT_THRESHOLD parameter as of the current cycle
    Svc::FaultProtection::MonitorHelper m_monitor;  //!< Monitor error count, color, and error thresholds
};

}  // namespace FaultReference

#endif

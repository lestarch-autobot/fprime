// ======================================================================
// \title  MonitorMachineHarness.hpp
// \author mstarch
// \brief  hpp file for the test-only component hosting Svc.FaultProtection.MonitorMachine
// ======================================================================

#ifndef Svc_FaultProtection_MonitorMachineHarness_HPP
#define Svc_FaultProtection_MonitorMachineHarness_HPP

#include "Svc/FaultProtection/Interfaces/test/MonitorMachineHarness/MonitorMachineHarnessComponentAc.hpp"

namespace Svc {
namespace FaultProtection {

//! Hosts a MonitorMachine instance: the test sets the guard results and reads back the guards evaluated and the
//! actions performed, in order
class MonitorMachineHarness final : public MonitorMachineHarnessComponentBase {
  public:
    //! A guard evaluation or an action performed by the state machine
    enum class Call : U8 {
        CHECK_PRECONDITION,
        PERFORM_TEST,
        CHECK_SYSTEM_THRESHOLD,
        CHECK_LOCAL_THRESHOLD,
        DO_BLACK,
        DO_GREEN,
        DO_YELLOW,
        DO_RED,
        DO_ERROR_DECREASE,
        DO_ERROR_INCREASE,
        DO_SYSTEM_RESPONSE,
        DO_LOCAL_RESPONSE,
    };

    //! Maximum calls recorded between clears: more than the longest path through one cycle
    static constexpr FwSizeType MAX_CALLS = 16;

    //! Construct object MonitorMachineHarness
    explicit MonitorMachineHarness(const char* const compName);

    //! Destroy object MonitorMachineHarness
    ~MonitorMachineHarness();

    //! Send the cycle signal and dispatch it
    void cycle();

    //! Forget the recorded calls
    void clearCalls();

    //! Number of calls recorded since the last clear
    FwSizeType getCallCount() const;

    //! Call recorded at an index
    Call getCall(FwSizeType index) const;

    //! Whether the state machine is waiting for the next cycle
    bool isWaitingForCycle() const;

    bool m_precondition;      //!< Result of guard checkPrecondition
    bool m_test;              //!< Result of guard performTest
    bool m_system_threshold;  //!< Result of guard checkSystemThreshold
    bool m_local_threshold;   //!< Result of guard checkLocalThreshold

  private:
    // ----------------------------------------------------------------------
    // Implementations for internal state machine actions
    // ----------------------------------------------------------------------

    void Svc_FaultProtection_MonitorMachine_action_doBlack(SmId smId,
                                                           Svc_FaultProtection_MonitorMachine::Signal signal) override;

    void Svc_FaultProtection_MonitorMachine_action_doGreen(SmId smId,
                                                           Svc_FaultProtection_MonitorMachine::Signal signal) override;

    void Svc_FaultProtection_MonitorMachine_action_doYellow(SmId smId,
                                                            Svc_FaultProtection_MonitorMachine::Signal signal) override;

    void Svc_FaultProtection_MonitorMachine_action_doRed(SmId smId,
                                                         Svc_FaultProtection_MonitorMachine::Signal signal) override;

    void Svc_FaultProtection_MonitorMachine_action_doErrorDecrease(
        SmId smId,
        Svc_FaultProtection_MonitorMachine::Signal signal) override;

    void Svc_FaultProtection_MonitorMachine_action_doErrorIncrease(
        SmId smId,
        Svc_FaultProtection_MonitorMachine::Signal signal) override;

    void Svc_FaultProtection_MonitorMachine_action_doSystemResponse(
        SmId smId,
        Svc_FaultProtection_MonitorMachine::Signal signal) override;

    void Svc_FaultProtection_MonitorMachine_action_doLocalResponse(
        SmId smId,
        Svc_FaultProtection_MonitorMachine::Signal signal) override;

    // ----------------------------------------------------------------------
    // Implementations for internal state machine guards
    // ----------------------------------------------------------------------

    bool Svc_FaultProtection_MonitorMachine_guard_checkPrecondition(
        SmId smId,
        Svc_FaultProtection_MonitorMachine::Signal signal) const override;

    bool Svc_FaultProtection_MonitorMachine_guard_performTest(
        SmId smId,
        Svc_FaultProtection_MonitorMachine::Signal signal) const override;

    bool Svc_FaultProtection_MonitorMachine_guard_checkSystemThreshold(
        SmId smId,
        Svc_FaultProtection_MonitorMachine::Signal signal) const override;

    bool Svc_FaultProtection_MonitorMachine_guard_checkLocalThreshold(
        SmId smId,
        Svc_FaultProtection_MonitorMachine::Signal signal) const override;

    //! Record a call; guards are const, hence the mutable record
    void record(Call call) const;

    mutable Call m_calls[MAX_CALLS];  //!< Calls recorded since the last clear, in order
    mutable FwSizeType m_call_count;  //!< Number of calls recorded since the last clear
};

}  // namespace FaultProtection
}  // namespace Svc

#endif

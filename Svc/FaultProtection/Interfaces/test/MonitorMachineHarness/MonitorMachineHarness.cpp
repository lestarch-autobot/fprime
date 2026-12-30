// ======================================================================
// \title  MonitorMachineHarness.cpp
// \author mstarch
// \brief  cpp file for the test-only component hosting Svc.FaultProtection.MonitorMachine
// ======================================================================

#include "Svc/FaultProtection/Interfaces/test/MonitorMachineHarness/MonitorMachineHarness.hpp"
#include "Fw/Types/Assert.hpp"

namespace Svc {
namespace FaultProtection {

constexpr FwSizeType MonitorMachineHarness::MAX_CALLS;

MonitorMachineHarness ::MonitorMachineHarness(const char* const compName)
    : MonitorMachineHarnessComponentBase(compName),
      m_precondition(false),
      m_test(false),
      m_system_threshold(false),
      m_local_threshold(false),
      m_calls(),
      m_call_count(0) {}

MonitorMachineHarness ::~MonitorMachineHarness() {}

void MonitorMachineHarness ::cycle() {
    this->monitorMachine_sendSignal_cycle();
    const MsgDispatchStatus status = this->doDispatch();
    FW_ASSERT(status == MSG_DISPATCH_OK, static_cast<FwAssertArgType>(status));
}

void MonitorMachineHarness ::clearCalls() {
    this->m_call_count = 0;
}

FwSizeType MonitorMachineHarness ::getCallCount() const {
    return this->m_call_count;
}

MonitorMachineHarness::Call MonitorMachineHarness ::getCall(FwSizeType index) const {
    FW_ASSERT(index < this->m_call_count, static_cast<FwAssertArgType>(index));
    return this->m_calls[index];
}

bool MonitorMachineHarness ::isWaitingForCycle() const {
    return this->monitorMachine_getState() == Svc_FaultProtection_MonitorMachine::State::WAIT_CYCLE;
}

void MonitorMachineHarness ::record(Call call) const {
    FW_ASSERT(this->m_call_count < MAX_CALLS, static_cast<FwAssertArgType>(this->m_call_count));
    this->m_calls[this->m_call_count] = call;
    this->m_call_count++;
}

// ----------------------------------------------------------------------
// Implementations for internal state machine actions
// ----------------------------------------------------------------------

void MonitorMachineHarness ::Svc_FaultProtection_MonitorMachine_action_doBlack(
    SmId smId,
    Svc_FaultProtection_MonitorMachine::Signal signal) {
    this->record(Call::DO_BLACK);
}

void MonitorMachineHarness ::Svc_FaultProtection_MonitorMachine_action_doGreen(
    SmId smId,
    Svc_FaultProtection_MonitorMachine::Signal signal) {
    this->record(Call::DO_GREEN);
}

void MonitorMachineHarness ::Svc_FaultProtection_MonitorMachine_action_doYellow(
    SmId smId,
    Svc_FaultProtection_MonitorMachine::Signal signal) {
    this->record(Call::DO_YELLOW);
}

void MonitorMachineHarness ::Svc_FaultProtection_MonitorMachine_action_doRed(
    SmId smId,
    Svc_FaultProtection_MonitorMachine::Signal signal) {
    this->record(Call::DO_RED);
}

void MonitorMachineHarness ::Svc_FaultProtection_MonitorMachine_action_doErrorDecrease(
    SmId smId,
    Svc_FaultProtection_MonitorMachine::Signal signal) {
    this->record(Call::DO_ERROR_DECREASE);
}

void MonitorMachineHarness ::Svc_FaultProtection_MonitorMachine_action_doErrorIncrease(
    SmId smId,
    Svc_FaultProtection_MonitorMachine::Signal signal) {
    this->record(Call::DO_ERROR_INCREASE);
}

void MonitorMachineHarness ::Svc_FaultProtection_MonitorMachine_action_doSystemResponse(
    SmId smId,
    Svc_FaultProtection_MonitorMachine::Signal signal) {
    this->record(Call::DO_SYSTEM_RESPONSE);
}

void MonitorMachineHarness ::Svc_FaultProtection_MonitorMachine_action_doLocalResponse(
    SmId smId,
    Svc_FaultProtection_MonitorMachine::Signal signal) {
    this->record(Call::DO_LOCAL_RESPONSE);
}

// ----------------------------------------------------------------------
// Implementations for internal state machine guards
// ----------------------------------------------------------------------

bool MonitorMachineHarness ::Svc_FaultProtection_MonitorMachine_guard_checkPrecondition(
    SmId smId,
    Svc_FaultProtection_MonitorMachine::Signal signal) const {
    this->record(Call::CHECK_PRECONDITION);
    return this->m_precondition;
}

bool MonitorMachineHarness ::Svc_FaultProtection_MonitorMachine_guard_performTest(
    SmId smId,
    Svc_FaultProtection_MonitorMachine::Signal signal) const {
    this->record(Call::PERFORM_TEST);
    return this->m_test;
}

bool MonitorMachineHarness ::Svc_FaultProtection_MonitorMachine_guard_checkSystemThreshold(
    SmId smId,
    Svc_FaultProtection_MonitorMachine::Signal signal) const {
    this->record(Call::CHECK_SYSTEM_THRESHOLD);
    return this->m_system_threshold;
}

bool MonitorMachineHarness ::Svc_FaultProtection_MonitorMachine_guard_checkLocalThreshold(
    SmId smId,
    Svc_FaultProtection_MonitorMachine::Signal signal) const {
    this->record(Call::CHECK_LOCAL_THRESHOLD);
    return this->m_local_threshold;
}

}  // namespace FaultProtection
}  // namespace Svc

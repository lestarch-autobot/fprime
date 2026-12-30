// ======================================================================
// \title  MonitoredCounter.cpp
// \author mstarch
// \brief  cpp file for MonitoredCounter component implementation class
// ======================================================================

#include "FaultReference/MonitoredCounter/MonitoredCounter.hpp"

namespace FaultReference {

using Svc::FaultProtection::MonitorColor;

// ----------------------------------------------------------------------
// Component construction and destruction
// ----------------------------------------------------------------------

MonitoredCounter ::MonitoredCounter(const char* const compName)
    : MonitoredCounterComponentBase(compName),
      m_count(0),
      m_monitoring(Fw::Enabled::DISABLED),
      m_count_threshold(0),
      m_monitor(0, 0) {
    this->readThresholds();
}

MonitoredCounter ::~MonitoredCounter() {}

// ----------------------------------------------------------------------
// Handler implementations for typed input ports
// ----------------------------------------------------------------------

void MonitoredCounter ::run_handler(FwIndexType portNum, U32 context) {
    this->m_count++;
    this->tlmWrite_Count(this->m_count);
    // Parameters are read here, on the component thread, rather than cached from parameterUpdated, which runs on
    // the thread of the commanding component
    this->readThresholds();
    // The signal is queued: the monitor evaluates this cycle once the run handler returns
    this->monitorMachine_sendSignal_cycle();
}

// ----------------------------------------------------------------------
// Handler implementations for commands
// ----------------------------------------------------------------------

void MonitoredCounter ::RESET_COUNT_cmdHandler(FwOpcodeType opCode, U32 cmdSeq) {
    this->log_ACTIVITY_HI_CountReset(this->m_count);
    this->m_count = 0;
    this->tlmWrite_Count(this->m_count);
    this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
}

void MonitoredCounter ::SET_MONITORING_cmdHandler(FwOpcodeType opCode, U32 cmdSeq, const Fw::Enabled& enabled) {
    this->m_monitoring = enabled;
    this->log_ACTIVITY_HI_MonitoringSet(enabled);
    this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
}

void MonitoredCounter ::INJECT_FATAL_cmdHandler(FwOpcodeType opCode, U32 cmdSeq) {
    // Respond first: the FATAL handler may not return to this thread
    this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
    this->log_FATAL_InjectedFatal();
}

// ----------------------------------------------------------------------
// Implementations for internal state machine actions
// ----------------------------------------------------------------------

void MonitoredCounter ::Svc_FaultProtection_MonitorMachine_action_doBlack(
    SmId smId,
    Svc_FaultProtection_MonitorMachine::Signal signal) {
    this->setColor(MonitorColor::BLACK);
    this->tlmWrite_ErrorCount(this->m_monitor.getErrorCount());
}

void MonitoredCounter ::Svc_FaultProtection_MonitorMachine_action_doGreen(
    SmId smId,
    Svc_FaultProtection_MonitorMachine::Signal signal) {
    // Turning GREEN also re-arms the helper's system response latch, so the next excursion reports its fault
    this->setColor(MonitorColor::GREEN);
}

void MonitoredCounter ::Svc_FaultProtection_MonitorMachine_action_doYellow(
    SmId smId,
    Svc_FaultProtection_MonitorMachine::Signal signal) {
    this->setColor(MonitorColor::YELLOW);
}

void MonitoredCounter ::Svc_FaultProtection_MonitorMachine_action_doRed(
    SmId smId,
    Svc_FaultProtection_MonitorMachine::Signal signal) {
    this->setColor(MonitorColor::RED);
}

void MonitoredCounter ::Svc_FaultProtection_MonitorMachine_action_doErrorDecrease(
    SmId smId,
    Svc_FaultProtection_MonitorMachine::Signal signal) {
    this->m_monitor.decreaseErrors();
    this->tlmWrite_ErrorCount(this->m_monitor.getErrorCount());
}

void MonitoredCounter ::Svc_FaultProtection_MonitorMachine_action_doErrorIncrease(
    SmId smId,
    Svc_FaultProtection_MonitorMachine::Signal signal) {
    this->m_monitor.increaseErrors();
    this->tlmWrite_ErrorCount(this->m_monitor.getErrorCount());
}

void MonitoredCounter ::Svc_FaultProtection_MonitorMachine_action_doSystemResponse(
    SmId smId,
    Svc_FaultProtection_MonitorMachine::Signal signal) {
    // Monitor specific: report COUNTER_HIGH once per excursion
    if (this->m_monitor.latchSystemResponse()) {
        this->log_WARNING_HI_CountHighFault(this->m_count, this->m_monitor.getErrorCount());
        if (this->isConnected_faultOut_OutputPort(0)) {
            this->faultOut_out(0, FaultConfig::Fault::COUNTER_HIGH);
        }
    }
}

void MonitoredCounter ::Svc_FaultProtection_MonitorMachine_action_doLocalResponse(
    SmId smId,
    Svc_FaultProtection_MonitorMachine::Signal signal) {
    // Monitor specific: warn
    this->log_WARNING_LO_CountHighWarning(this->m_count, this->m_monitor.getErrorCount());
}

// ----------------------------------------------------------------------
// Implementations for internal state machine guards
// ----------------------------------------------------------------------

bool MonitoredCounter ::Svc_FaultProtection_MonitorMachine_guard_checkPrecondition(
    SmId smId,
    Svc_FaultProtection_MonitorMachine::Signal signal) const {
    // Monitor specific: monitoring is enabled
    return this->m_monitoring == Fw::Enabled::ENABLED;
}

bool MonitoredCounter ::Svc_FaultProtection_MonitorMachine_guard_performTest(
    SmId smId,
    Svc_FaultProtection_MonitorMachine::Signal signal) const {
    // Monitor specific: the count is high
    return this->m_count > this->m_count_threshold;
}

bool MonitoredCounter ::Svc_FaultProtection_MonitorMachine_guard_checkSystemThreshold(
    SmId smId,
    Svc_FaultProtection_MonitorMachine::Signal signal) const {
    return this->m_monitor.isSystemThresholdReached();
}

bool MonitoredCounter ::Svc_FaultProtection_MonitorMachine_guard_checkLocalThreshold(
    SmId smId,
    Svc_FaultProtection_MonitorMachine::Signal signal) const {
    return this->m_monitor.isLocalThresholdReached();
}

// ----------------------------------------------------------------------
// Helpers
// ----------------------------------------------------------------------

void MonitoredCounter ::setColor(const MonitorColor& color) {
    const MonitorColor previous = this->m_monitor.getColor();
    if (this->m_monitor.setColor(color)) {
        this->log_ACTIVITY_LO_MonitorColorChanged(previous, color, this->m_count, this->m_monitor.getErrorCount());
        this->tlmWrite_Monitor(color);
    }
}

void MonitoredCounter ::readThresholds() {
    // Parameters have defaults, hence the getters return the default when the parameter database has no value
    Fw::ParamValid valid = Fw::ParamValid::INVALID;
    this->m_count_threshold = this->paramGet_COUNT_THRESHOLD(valid);
    const U32 localThreshold = this->paramGet_LOCAL_ERROR_THRESHOLD(valid);
    const U32 systemThreshold = this->paramGet_SYSTEM_ERROR_THRESHOLD(valid);
    this->m_monitor.setThresholds(localThreshold, systemThreshold);
}

}  // namespace FaultReference

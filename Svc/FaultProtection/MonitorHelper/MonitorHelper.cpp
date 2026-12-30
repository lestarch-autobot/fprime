// ======================================================================
// \title  MonitorHelper.cpp
// \author mstarch
// \brief  cpp file for the state shared by fault monitors using Svc.FaultProtection.MonitorMachine
// ======================================================================

#include "Svc/FaultProtection/MonitorHelper/MonitorHelper.hpp"

namespace Svc {
namespace FaultProtection {

MonitorHelper ::MonitorHelper(U32 localThreshold, U32 systemThreshold)
    : m_errors(0),
      m_local_threshold(localThreshold),
      m_system_threshold(systemThreshold),
      m_color(MonitorColor::GREEN),
      m_system_response_taken(false) {}

void MonitorHelper ::setThresholds(U32 localThreshold, U32 systemThreshold) {
    this->m_local_threshold = localThreshold;
    this->m_system_threshold = systemThreshold;
    if (this->m_errors > systemThreshold) {
        this->m_errors = systemThreshold;
    }
}

bool MonitorHelper ::isSystemThresholdReached() const {
    return this->m_errors >= this->m_system_threshold;
}

bool MonitorHelper ::isLocalThresholdReached() const {
    return this->m_errors >= this->m_local_threshold;
}

void MonitorHelper ::increaseErrors() {
    if (this->m_errors < this->m_system_threshold) {
        this->m_errors++;
    }
}

void MonitorHelper ::decreaseErrors() {
    if (this->m_errors > 0) {
        this->m_errors--;
    }
}

bool MonitorHelper ::setColor(const MonitorColor& color) {
    const bool changed = (color != this->m_color);
    this->m_color = color;
    if (color == MonitorColor::GREEN) {
        this->m_system_response_taken = false;
    }
    return changed;
}

bool MonitorHelper ::latchSystemResponse() {
    const bool first = not this->m_system_response_taken;
    this->m_system_response_taken = true;
    return first;
}

U32 MonitorHelper ::getErrorCount() const {
    return this->m_errors;
}

MonitorColor MonitorHelper ::getColor() const {
    return this->m_color;
}

}  // namespace FaultProtection
}  // namespace Svc

// ======================================================================
// \title  MonitorHelper.hpp
// \author mstarch
// \brief  hpp file for the state shared by fault monitors using Svc.FaultProtection.MonitorMachine
// ======================================================================

#ifndef Svc_FaultProtection_MonitorHelper_HPP
#define Svc_FaultProtection_MonitorHelper_HPP

#include "Fw/FPrimeBasicTypes.hpp"
#include "Svc/FaultProtection/Types/MonitorColorEnumAc.hpp"

namespace Svc {
namespace FaultProtection {

//! Error count, color, thresholds, and system response latch of one fault monitor
//!
//! A component holds one MonitorHelper per MonitorMachine instance and delegates to it the guards and actions that
//! are the same for every monitor. Not thread safe: call every member on the thread dispatching the state machine.
class MonitorHelper final {
  public:
    //! Construct a GREEN monitor without errors
    MonitorHelper(U32 localThreshold,  //!< Error count at which the local threshold is reached
                  U32 systemThreshold  //!< Error count at which the system threshold is reached
    );

    //! Set the thresholds, clamping the error count to the system threshold
    void setThresholds(U32 localThreshold,  //!< Error count at which the local threshold is reached
                       U32 systemThreshold  //!< Error count at which the system threshold is reached
    );

    //! Guard checkSystemThreshold: the error count is at least the system threshold
    bool isSystemThresholdReached() const;

    //! Guard checkLocalThreshold: the error count is at least the local threshold
    bool isLocalThresholdReached() const;

    //! Action doErrorIncrease: raise the error count by one, saturating at the system threshold
    //!
    //! Saturation keeps an excursion left uncorrected from accumulating errors that would outlast the correction
    void increaseErrors();

    //! Action doErrorDecrease: lower the error count by one, stopping at zero
    void decreaseErrors();

    //! Actions doBlack, doGreen, doYellow, doRed: set the color; GREEN re-arms the system response
    //! \return true when the color changed
    bool setColor(const MonitorColor& color  //!< The new color
    );

    //! Action doSystemResponse: latch the system response
    //! \return true on the first call since construction or since the monitor last turned GREEN
    bool latchSystemResponse();

    //! Get the error count
    U32 getErrorCount() const;

    //! Get the color
    MonitorColor getColor() const;

  private:
    U32 m_errors;                  //!< Error count
    U32 m_local_threshold;         //!< Error count at which the local threshold is reached
    U32 m_system_threshold;        //!< Error count at which the system threshold is reached
    MonitorColor m_color;          //!< Color last set
    bool m_system_response_taken;  //!< The system response was permitted and the monitor has not turned GREEN since
};

}  // namespace FaultProtection
}  // namespace Svc

#endif

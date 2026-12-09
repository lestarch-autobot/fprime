// ======================================================================
// \title  ApidSequenceValidatorTester.hpp
// \brief  hpp file for ApidSequenceValidator component test harness implementation class
// ======================================================================

#ifndef Svc_Ccsds_ApidSequenceValidatorTester_HPP
#define Svc_Ccsds_ApidSequenceValidatorTester_HPP

#include "Svc/Ccsds/ApidSequenceValidator/ApidSequenceValidator.hpp"
#include "Svc/Ccsds/ApidSequenceValidator/ApidSequenceValidatorGTestBase.hpp"

namespace Svc {

namespace Ccsds {

class ApidSequenceValidatorTester : public ApidSequenceValidatorGTestBase {
  public:
    // ----------------------------------------------------------------------
    // Constants
    // ----------------------------------------------------------------------

    //! Maximum size of histories storing events, telemetry, and port outputs
    static const FwSizeType MAX_HISTORY_SIZE = 100;

    //! Instance ID supplied to the component instance under test
    static const FwEnumStoreType TEST_INSTANCE_ID = 0;

    //! Number of ComCfg.Apid members the component validates
    static constexpr FwSizeType NUM_VALIDATED = ComCfg::Apid::NUM_CONSTANTS - 2;

    //! Every ComCfg.Apid member the component validates
    static const ComCfg::Apid::T VALIDATED_APIDS[NUM_VALIDATED];

    //! Events the throttle lets through before a match
    static constexpr U32 THROTTLE = 5;

  public:
    // ----------------------------------------------------------------------
    // Construction and destruction
    // ----------------------------------------------------------------------

    //! Construct object ApidSequenceValidatorTester
    ApidSequenceValidatorTester();

    //! Destroy object ApidSequenceValidatorTester
    ~ApidSequenceValidatorTester();

  public:
    // ----------------------------------------------------------------------
    // Tests
    // ----------------------------------------------------------------------

    void testFirstCountAccepted();
    void testInOrderCounts();
    void testWrapAt16384();
    void testMismatchEvent();
    void testEventThrottle();
    void testThrottleClearedByMatch();
    void testReportingCommand();
    void testReportingDisabled();
    void testApidIndependence();
    void testLowFourteenBits();
    void testIgnoredApids();
    void testInvalidApidAsserts();
    void testConcurrentApids();
    void testPacketNameAsCount();
    void testMismatchCountTelemetry();
    void testMismatchCountSaturates();
    void testThrottleWhileDisabled();
    void testRandomSequences();

  private:
    // ----------------------------------------------------------------------
    // Helper functions
    // ----------------------------------------------------------------------

    //! Validate one received count; returns what the port returned
    U16 validate(ComCfg::Apid::T apid, U16 count);

    //! Send SET_REPORTING and check that it responds OK
    void setReporting(Fw::Enabled::T enabled);

    //! Check the number of mismatch events in the history and that no other event was emitted
    void assertMismatchEvents(U32 count);

    //! Check the expected count the component holds for an APID
    void assertExpected(ComCfg::Apid::T apid, U16 expected);

    //! Check the latest value of each telemetry channel
    void assertLastTelemetry(U32 mismatchCount, Fw::Enabled::T reporting);

    //! Connect ports
    void connectPorts();

    //! Initialize components
    void initComponents();

  private:
    // ----------------------------------------------------------------------
    // Member variables
    // ----------------------------------------------------------------------

    //! The component under test
    ApidSequenceValidator component;

    //! Sequence number of the last command sent
    U32 m_cmdSeq = 0;
};

}  // namespace Ccsds

}  // namespace Svc

#endif

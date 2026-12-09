// ======================================================================
// \title  ApidSequenceGeneratorTester.hpp
// \brief  hpp file for ApidSequenceGenerator component test harness implementation class
// ======================================================================

#ifndef Svc_Ccsds_ApidSequenceGeneratorTester_HPP
#define Svc_Ccsds_ApidSequenceGeneratorTester_HPP

#include "Svc/Ccsds/ApidSequenceGenerator/ApidSequenceGenerator.hpp"
#include "Svc/Ccsds/ApidSequenceGenerator/ApidSequenceGeneratorGTestBase.hpp"
#include "Svc/Ccsds/TestUtils/TestUtils.hpp"

namespace Svc {

namespace Ccsds {

class ApidSequenceGeneratorTester : public ApidSequenceGeneratorGTestBase {
  public:
    // ----------------------------------------------------------------------
    // Constants
    // ----------------------------------------------------------------------

    //! Maximum size of histories storing events, telemetry, and port outputs
    static const FwSizeType MAX_HISTORY_SIZE = 10;

    //! Instance ID supplied to the component instance under test
    static const FwEnumStoreType TEST_INSTANCE_ID = 0;

    //! Number of distinct counts, written out so the tests do not use the code under test
    static constexpr U32 MODULUS = 16384;

    //! Every ComCfg.Apid member
    const CcsdsTestUtils::ApidList ALL_APIDS;

  public:
    // ----------------------------------------------------------------------
    // Construction and destruction
    // ----------------------------------------------------------------------

    //! Construct object ApidSequenceGeneratorTester
    ApidSequenceGeneratorTester();

    //! Destroy object ApidSequenceGeneratorTester
    ~ApidSequenceGeneratorTester();

  public:
    // ----------------------------------------------------------------------
    // Tests
    // ----------------------------------------------------------------------

    void testFirstCountZero();
    void testIncrement();
    void testWrapAt16384();
    void testApidIndependence();
    void testAllApids();
    void testInvalidApidAsserts();
    void testConcurrentRequests();
    void testArgumentUnused();
    void testRandomRequests();

  private:
    // ----------------------------------------------------------------------
    // Helper functions
    // ----------------------------------------------------------------------

    //! Request the next count for an APID
    U16 request(ComCfg::Apid::T apid, U16 argument = 0);

    //! Connect ports
    void connectPorts();

    //! Initialize components
    void initComponents();

  private:
    // ----------------------------------------------------------------------
    // Member variables
    // ----------------------------------------------------------------------

    //! The component under test
    ApidSequenceGenerator component;
};

}  // namespace Ccsds

}  // namespace Svc

#endif

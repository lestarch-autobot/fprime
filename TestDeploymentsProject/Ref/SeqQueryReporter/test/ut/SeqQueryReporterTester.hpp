// ======================================================================
// \title  SeqQueryReporterTester.hpp
// \brief  Test harness of the SeqQueryReporter test component
// ======================================================================

#ifndef Ref_SeqQueryReporterTester_HPP
#define Ref_SeqQueryReporterTester_HPP

#include "Fw/Types/FileNameString.hpp"
#include "Ref/SeqQueryReporter/SeqQueryReporter.hpp"
#include "SeqQueryReporterGTestBase.hpp"

namespace Ref {

class SeqQueryReporterTester : public SeqQueryReporterGTestBase {
  public:
    // Maximum size of histories storing events, telemetry, and port outputs
    static const U32 MAX_HISTORY_SIZE = 20;
    // Instance ID supplied to the component instance under test
    static const FwEnumStoreType TEST_INSTANCE_ID = 0;

    //! Construct object SeqQueryReporterTester
    SeqQueryReporterTester();

    //! Destroy object SeqQueryReporterTester
    ~SeqQueryReporterTester();

    //! Query count positions of a scheduler with the given number of upcoming rows: one UpcomingRow event per
    //! position below both, in order, with the reply's time and file, then QueryDone, and no query past the first
    //! invalid reply
    void query(FwSizeType count, FwSizeType upcoming);

  private:
    //! Handler for from_queryOut: position i is valid below m_upcoming; an invalid reply leaves its arguments alone
    bool from_queryOut_handler(FwIndexType portNum, FwSizeType i, Fw::Time& timeDue, Fw::StringBase& fileName) override;

    //! Time the stand-in scheduler returns for position i
    static Fw::Time timeOf(FwSizeType i);

    //! File the stand-in scheduler returns for position i
    static Fw::FileNameString fileOf(FwSizeType i);

    //! Connect ports
    void connectPorts();

    //! Initialize components
    void initComponents();

    //! The component under test
    SeqQueryReporter component;

    FwSizeType m_upcoming;  //!< Upcoming rows of the stand-in scheduler
    FwSizeType m_queries;   //!< Queries received
    bool m_inOrder;         //!< Every query so far asked the position after the one before, from 0
};

}  // namespace Ref

#endif

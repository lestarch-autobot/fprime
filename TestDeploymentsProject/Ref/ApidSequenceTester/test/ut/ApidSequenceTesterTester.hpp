// ======================================================================
// \title  ApidSequenceTesterTester.hpp
// \brief  hpp file for ApidSequenceTester component test harness implementation class
// ======================================================================

#ifndef Ref_ApidSequenceTesterTester_HPP
#define Ref_ApidSequenceTesterTester_HPP

#include "Ref/ApidSequenceTester/ApidSequenceTester.hpp"
#include "Ref/ApidSequenceTester/ApidSequenceTesterGTestBase.hpp"

namespace Ref {

class ApidSequenceTesterTester : public ApidSequenceTesterGTestBase {
  public:
    // ----------------------------------------------------------------------
    // Constants
    // ----------------------------------------------------------------------

    //! Maximum size of histories storing events and port outputs
    static const FwSizeType MAX_HISTORY_SIZE = 32;

    //! Instance ID supplied to the component instance under test
    static const FwEnumStoreType TEST_INSTANCE_ID = 0;

    //! Number of counts the request port can be told to return
    static const FwSizeType MAX_ANSWERS = 8;

  public:
    // ----------------------------------------------------------------------
    // Construction and destruction
    // ----------------------------------------------------------------------

    //! Construct object ApidSequenceTesterTester
    ApidSequenceTesterTester();

    //! Destroy object ApidSequenceTesterTester
    ~ApidSequenceTesterTester();

  public:
    // ----------------------------------------------------------------------
    // Tests
    // ----------------------------------------------------------------------

    void testValidateSequence();
    void testValidateRawWrap();
    void testValidateStep();
    void testValidateZeroLength();
    void testRequestConsecutive();
    void testRequestWrap();
    void testRequestBreaks();
    void testRequestZeroLength();

  private:
    // ----------------------------------------------------------------------
    // Handlers for typed from ports
    // ----------------------------------------------------------------------

    //! The validation port: records the call and returns the low 14 bits of the count
    U16 from_validateOut_handler(FwIndexType portNum, const ComCfg::Apid& apid, U16 sequenceCount) override;

    //! The generation port: records the call and returns the next of the counts set by setAnswers
    U16 from_requestOut_handler(FwIndexType portNum, const ComCfg::Apid& apid, U16 sequenceCount) override;

  private:
    // ----------------------------------------------------------------------
    // Helper functions
    // ----------------------------------------------------------------------

    //! Set the counts the generation port returns, in order
    void setAnswers(const U16* answers, FwSizeType size);

    //! Check that the last command was answered once with the given response
    void checkResponse(FwOpcodeType opCode, Fw::CmdResponse response);

    //! Connect ports
    void connectPorts();

    //! Initialize components
    void initComponents();

  private:
    // ----------------------------------------------------------------------
    // Member variables
    // ----------------------------------------------------------------------

    //! The component under test
    ApidSequenceTester component;

    //! Counts the generation port returns
    U16 m_answers[MAX_ANSWERS];

    //! Number of counts in m_answers
    FwSizeType m_answerSize;

    //! Index of the next count the generation port returns
    FwSizeType m_answerNext;
};

}  // namespace Ref

#endif

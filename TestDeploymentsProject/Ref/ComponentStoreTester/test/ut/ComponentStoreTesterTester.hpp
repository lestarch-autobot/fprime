// ======================================================================
// \title  ComponentStoreTesterTester.hpp
// \brief  Unit-test harness of the ComponentStoreTester test component
// ======================================================================

#ifndef Ref_ComponentStoreTesterTester_HPP
#define Ref_ComponentStoreTesterTester_HPP

#include "ComponentStoreTesterGTestBase.hpp"
#include "Ref/ComponentStoreTester/ComponentStoreTester.hpp"

namespace Ref {

class ComponentStoreTesterTester final : public ComponentStoreTesterGTestBase {
  public:
    // Maximum size of histories storing events, telemetry, and port outputs
    static const FwSizeType MAX_HISTORY_SIZE = 20;
    // Instance ID supplied to the component instance under test
    static const FwEnumStoreType TEST_INSTANCE_ID = 0;
    // Queue depth supplied to the component instance under test
    static const FwSizeType TEST_INSTANCE_QUEUE_DEPTH = 10;

    ComponentStoreTesterTester();
    ~ComponentStoreTesterTester();

    //! Started is emitted by the task preamble
    void testStarted();

    //! patternByte gives the values of plan decision 3, computed outside this code
    void testPattern();

    //! STORE sends the pattern; StoreDone carries every status unchanged
    void testStore();

    //! LOAD sends a buffer with no byte of the pattern; LoadDone carries status, returned size and mismatches
    void testLoad();

    //! STORE_STORE_LOAD sends store A, store B and a load expecting B before any completion
    void testStoreStoreLoad();

    //! STORE_ALTERNATE resends each returned buffer and reports once at the end
    void testStoreAlternate();

    //! STORE_ALTERNATE ends at the first status that is neither OK nor SUPERSEDED and reports it
    void testStoreAlternateFailure();

    //! LOAD_EITHER reports the closer pattern; its buffer starts with no byte of either
    void testLoadEither();

    //! Every completion that matches no outstanding request is reported, and the request stays outstanding
    void testUnexpected();

    //! Commands that cannot be sent are refused and send nothing
    void testRefused();

  private:
    //! Record a request in the order it was sent
    void from_storeOut_handler(FwIndexType portNum, U16 recordNumber, U32 typeTag, Fw::Buffer& data) override;
    void from_loadOut_handler(FwIndexType portNum, U16 recordNumber, U32 typeTag, Fw::Buffer& data) override;

    //! Dispatch one message and check the response of the command it carried
    void dispatchCommand(FwOpcodeType opCode, Fw::CmdResponse::T response);

    //! Complete a request and dispatch the completion
    void completeStore(FwIndexType client, U16 recordNumber, Svc::ComponentStoreStatus::T status, Fw::Buffer data);
    void completeLoad(FwIndexType client, U16 recordNumber, Svc::ComponentStoreStatus::T status, Fw::Buffer data);

    //! Number of bytes of a buffer equal to the pattern of a seed
    static FwSizeType matches(const Fw::Buffer& data, U32 seed);

    //! Write the pattern of a seed into a buffer
    static void writePattern(Fw::Buffer& data, U32 seed);

    void connectPorts();
    void initComponents();

    static constexpr U32 CMD_SEQ = 17;

    ComponentStoreTester component;
    U32 m_sent;                //!< Requests received from the component
    U32 m_loadPosition;        //!< Position of the newest load among them, from 1
    Fw::Buffer m_lastStore;    //!< Buffer of the newest store
    Fw::Buffer m_beforeStore;  //!< Buffer of the store before it
    Fw::Buffer m_lastLoad;     //!< Buffer of the newest load
};

}  // namespace Ref

#endif

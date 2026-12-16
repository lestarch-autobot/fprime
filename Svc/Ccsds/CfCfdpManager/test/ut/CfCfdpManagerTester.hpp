// ======================================================================
// \title  CfCfdpManagerTester.hpp
// \brief  CfCfdpManager under test
// ======================================================================
#ifndef SVC_CCSDS_CFCFDPMANAGER_TEST_CFCFDPMANAGERTESTER_HPP
#define SVC_CCSDS_CFCFDPMANAGER_TEST_CFCFDPMANAGERTESTER_HPP

#include <Svc/Ccsds/CfCfdpManager/CfCfdpManager.hpp>
#include <Svc/Ccsds/CfCfdpManager/CfCfdpManagerGTestBase.hpp>
#include <Svc/Ccsds/CfCfdpManager/test/ut/Node.hpp>

namespace Svc {
namespace Ccsds {
namespace Cfdp {

class CfCfdpManagerTester : public NodeMixin<CfCfdpManagerTester, CfCfdpManagerGTestBase> {
  public:
    static constexpr FwSizeType TEST_INSTANCE_QUEUE_DEPTH = 10;
    static constexpr FwEnumStoreType TEST_INSTANCE_ID = 0;

    explicit CfCfdpManagerTester(const NodeConfig& config);
    ~CfCfdpManagerTester() override;

    void dispatchAll();
    //! Invoke the port that runs one cycle
    void invokeRun() { this->invoke_to_run(0, 0); }

    //! The ChannelPeers value that binds the given channels
    static CfChannelPeers peersOf(const std::map<U8, EntityId>& bound);
    //! The ChannelConfig parameter as the component holds it
    ChannelArrayParams channelConfigParameter();

    //! The ChannelPeers parameter as the component reads it
    CfChannelPeers channelPeersParameter();
    //! Make the next transaction this entity starts use sequence number `next`
    void setNextSequenceNumber(TransactionSeq next);
    //! Number of engine chunk lists that are neither free nor owned by a transaction
    U32 unaccountedChunkLists();
    //! Close the Os::File of every file the engine has open, so that its next read, write or seek fails
    void failOpenFiles();
    //! The most entries read from one open directory in the cycle so far
    U32 directoryEntriesThisCycle() const;
    //! Raise an event as the engine does
    void engineEvent(U16 eventId, U16 eventType, const char* text);
    //! Raise an engine event with its text and arguments, as the engine does
    void raiseEngineEvent(U16 eventId, U16 eventType, const char* spec, ...);
    //! Number of engine events forwarded as text (EngineError, EngineInfo, EngineDebug)
    U32 textEngineEvents() const;
    //! Add to the 16-bit counter of dropped PDUs of the engine
    void addToEngineDroppedCounter(U8 channel, U16 count);
    //! The checksum octets per cycle the engine was given
    U32 engineRxCrcBytesPerCycle();
    //! Number of directories the engine has open
    U32 openDirectories() const;
    //! Number of files the engine has open
    U32 openFiles() const;

    CfCfdpManager component;

  private:
    void connectPorts();
    void initComponents();
};

}  // namespace Cfdp
}  // namespace Ccsds
}  // namespace Svc

#endif

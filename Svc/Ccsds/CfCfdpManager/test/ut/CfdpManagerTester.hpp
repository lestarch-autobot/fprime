// ======================================================================
// \title  CfdpManagerTester.hpp
// \brief  The existing CfdpManager as a reference entity and peer for CfCfdpManager tests
// ======================================================================
#ifndef SVC_CCSDS_CFCFDPMANAGER_TEST_CFDPMANAGERTESTER_HPP
#define SVC_CCSDS_CFCFDPMANAGER_TEST_CFDPMANAGERTESTER_HPP

#include <Svc/Ccsds/CfCfdpManager/test/ut/Node.hpp>
#include <Svc/Ccsds/CfdpManager/CfdpManager.hpp>
#include <Svc/Ccsds/CfdpManager/CfdpManagerGTestBase.hpp>

namespace Svc {
namespace Ccsds {
namespace Cfdp {

class CfdpManagerTester final : public NodeMixin<CfdpManagerTester, CfdpManagerGTestBase> {
  public:
    static constexpr FwSizeType TEST_INSTANCE_QUEUE_DEPTH = 10;
    static constexpr FwEnumStoreType TEST_INSTANCE_ID = 0;

    explicit CfdpManagerTester(const NodeConfig& config);
    ~CfdpManagerTester() override;

    void dispatchAll();
    //! Invoke the port that runs one cycle
    void invokeRun() { this->invoke_to_run1Hz(0, 0); }

    //! The ChannelConfig parameter as the component holds it
    ChannelArrayParams channelConfigParameter();
    //! Make the next transaction this entity starts use sequence number `next`
    void setNextSequenceNumber(TransactionSeq next);

    CfdpManager component;

  private:
    void connectPorts();
    void initComponents();
};

}  // namespace Cfdp
}  // namespace Ccsds
}  // namespace Svc

#endif

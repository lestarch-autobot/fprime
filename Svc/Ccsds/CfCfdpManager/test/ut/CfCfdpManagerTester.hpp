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

class CfCfdpManagerTester final : public NodeMixin<CfCfdpManagerTester, CfCfdpManagerGTestBase> {
  public:
    static constexpr FwSizeType TEST_INSTANCE_QUEUE_DEPTH = 10;
    static constexpr FwEnumStoreType TEST_INSTANCE_ID = 0;

    explicit CfCfdpManagerTester(const NodeConfig& config);
    ~CfCfdpManagerTester() override;

    void dispatchAll();

    //! Make the next transaction this entity starts use sequence number `next`
    void setNextSequenceNumber(TransactionSeq next);

    CfCfdpManager component;

  private:
    void connectPorts();
    void initComponents();
};

}  // namespace Cfdp
}  // namespace Ccsds
}  // namespace Svc

#endif

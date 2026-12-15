// ======================================================================
// \title  CfCfdpManagerTester.cpp
// \brief  CfCfdpManager under test
// ======================================================================
#include <Svc/Ccsds/CfCfdpManager/test/ut/CfCfdpManagerTester.hpp>

extern "C" void CfCfdpTest_SetSequenceNumber(U32 value);

namespace Svc {
namespace Ccsds {
namespace Cfdp {

CfCfdpManagerTester ::CfCfdpManagerTester(const NodeConfig& config)
    : NodeMixin("CfCfdpManagerTester", config), component("CfCfdpManager") {
    this->connectPorts();
    this->initComponents();
    this->setParameters();
    this->component.loadParameters();
    this->component.configure(this->m_allocator, config.fileQueueDepth);
}

CfCfdpManagerTester ::~CfCfdpManagerTester() {
    this->component.cleanup();
}

void CfCfdpManagerTester ::dispatchAll() {
    while (this->component.m_queue.getMessagesAvailable() > 0) {
        (void)this->component.doDispatch();
    }
}

void CfCfdpManagerTester ::setNextSequenceNumber(TransactionSeq next) {
    const CfCfdpManager::EngineScope scope(this->component);
    CfCfdpTest_SetSequenceNumber(next - 1);
}

}  // namespace Cfdp
}  // namespace Ccsds
}  // namespace Svc

// ======================================================================
// \title  CfCfdpManagerTester.cpp
// \brief  CfCfdpManager under test
// ======================================================================
#include <Svc/Ccsds/CfCfdpManager/test/ut/CfCfdpManagerTester.hpp>

extern "C" void CfCfdpTest_SetSequenceNumber(U32 value);
extern "C" U32 CfCfdpTest_UnaccountedChunkLists(void);

namespace Svc {
namespace Ccsds {
namespace Cfdp {

CfCfdpManagerTester ::CfCfdpManagerTester(const NodeConfig& config)
    : NodeMixin("CfCfdpManagerTester", config), component("CfCfdpManager") {
    this->connectPorts();
    this->initComponents();
    this->setParameters();
    this->component.loadParameters();
    if (config.configure) {
        this->component.configure(this->m_allocator, config.fileQueueDepth);
    }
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

void CfCfdpManagerTester ::failOpenFiles() {
    for (FwSizeType i = 0; i < FW_NUM_ARRAY_ELEMENTS(this->component.m_files); i++) {
        if (this->component.m_files[i].used) {
            this->component.m_files[i].file.close();
        }
    }
}

U32 CfCfdpManagerTester ::unaccountedChunkLists() {
    const CfCfdpManager::EngineScope scope(this->component);
    return CfCfdpTest_UnaccountedChunkLists();
}

}  // namespace Cfdp
}  // namespace Ccsds
}  // namespace Svc

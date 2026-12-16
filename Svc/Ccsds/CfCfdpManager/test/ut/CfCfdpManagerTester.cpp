// ======================================================================
// \title  CfCfdpManagerTester.cpp
// \brief  CfCfdpManager under test
// ======================================================================
#include <Svc/Ccsds/CfCfdpManager/test/ut/CfCfdpManagerTester.hpp>

extern "C" void CfCfdpTest_SetSequenceNumber(U32 value);
extern "C" U32 CfCfdpTest_UnaccountedChunkLists(void);
extern "C" void CfCfdpTest_AddToDroppedCounter(U8 channel, U16 count);
extern "C" U32 CfCfdpTest_RxCrcBytesPerCycle(void);
extern "C" I32 CFE_EVS_SendEvent(U16 EventID, U16 EventType, const char* Spec, ...);

namespace Svc {
namespace Ccsds {
namespace Cfdp {

CfCfdpManagerTester ::CfCfdpManagerTester(const NodeConfig& config)
    : NodeMixin("CfCfdpManagerTester", config), component("CfCfdpManager") {
    this->connectPorts();
    // as initComponents(), with the queue depth of the configuration
    this->init();
    this->component.init(config.queueDepth, TEST_INSTANCE_ID);
    this->setParameters();
    if (config.configure && config.configureFirst) {
        this->component.configure(this->m_allocator, config.fileQueueDepth, 0, config.ticksPerSecond);
    }
    this->component.loadParameters();
    if (config.configure && !config.configureFirst) {
        this->component.configure(this->m_allocator, config.fileQueueDepth, 0, config.ticksPerSecond);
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

U32 CfCfdpManagerTester ::directoryEntriesThisCycle() const {
    U32 most = 0;
    for (FwSizeType i = 0; i < FW_NUM_ARRAY_ELEMENTS(this->component.m_directories); i++) {
        most = FW_MAX(most, this->component.m_directories[i].entriesThisCycle);
    }
    return most;
}

U32 CfCfdpManagerTester ::openDirectories() const {
    U32 open = 0;
    for (FwSizeType i = 0; i < FW_NUM_ARRAY_ELEMENTS(this->component.m_directories); i++) {
        open += this->component.m_directories[i].used ? 1 : 0;
    }
    return open;
}

void CfCfdpManagerTester ::engineEvent(U16 eventId, U16 eventType, const char* text) {
    const CfCfdpManager::EngineScope scope(this->component);
    // as the engine raises it: through the cFE event function of the shim, which the wrapper formats
    (void)CFE_EVS_SendEvent(eventId, eventType, "%s", text);
}

void CfCfdpManagerTester ::addToEngineDroppedCounter(U8 channel, U16 count) {
    const CfCfdpManager::EngineScope scope(this->component);
    CfCfdpTest_AddToDroppedCounter(channel, count);
}

U32 CfCfdpManagerTester ::engineRxCrcBytesPerCycle() {
    const CfCfdpManager::EngineScope scope(this->component);
    return CfCfdpTest_RxCrcBytesPerCycle();
}

U32 CfCfdpManagerTester ::unaccountedChunkLists() {
    const CfCfdpManager::EngineScope scope(this->component);
    return CfCfdpTest_UnaccountedChunkLists();
}

}  // namespace Cfdp
}  // namespace Ccsds
}  // namespace Svc

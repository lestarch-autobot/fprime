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

CfChannelPeers CfCfdpManagerTester ::peersOf(const std::map<U8, EntityId>& bound) {
    CfChannelPeers peers;
    for (U8 i = 0; i < NumChannels; i++) {
        const auto found = bound.find(i);
        CfChannelPeer peer;
        peer.set_bound((found == bound.end()) ? Fw::Enabled::DISABLED : Fw::Enabled::ENABLED);
        peer.set_entity((found == bound.end()) ? 0 : found->second);
        peers[i] = peer;
    }
    return peers;
}

ChannelArrayParams CfCfdpManagerTester ::channelConfigParameter() {
    Fw::ParamValid valid;
    return this->component.paramGet_ChannelConfig(valid);
}

namespace {

//! Undoes a connection made by connectPorts(), which connects every port
struct PortAccess : public Fw::PortBase {
    static void disconnect(Fw::PortBase& port) { port.*(&PortAccess::m_connObj) = nullptr; }
};

}  // namespace

CfChannelPeers CfCfdpManagerTester ::channelPeersParameter() {
    Fw::ParamValid valid;
    return this->component.paramGet_ChannelPeers(valid);
}

CfCfdpManagerTester ::CfCfdpManagerTester(const NodeConfig& config)
    : NodeMixin("CfCfdpManagerTester", config), component("CfCfdpManager") {
    this->connectPorts();
    if (!config.connectFileAnnounce) {
        PortAccess::disconnect(this->component.m_fileAnnounce_OutputPort[0]);
    }
    // as initComponents(), with the queue depth of the configuration
    this->init();
    this->component.init(config.queueDepth, TEST_INSTANCE_ID);
    this->setParameters();
    if (config.setChannelPeers) {
        this->paramSet_ChannelPeers(peersOf(config.boundPeers), Fw::ParamValid::VALID);
    }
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

U32 CfCfdpManagerTester ::openFiles() const {
    U32 open = 0;
    for (FwSizeType i = 0; i < FW_NUM_ARRAY_ELEMENTS(this->component.m_files); i++) {
        open += this->component.m_files[i].used ? 1 : 0;
    }
    return open;
}

U32 CfCfdpManagerTester ::openDirectories() const {
    U32 open = 0;
    for (FwSizeType i = 0; i < FW_NUM_ARRAY_ELEMENTS(this->component.m_directories); i++) {
        open += this->component.m_directories[i].used ? 1 : 0;
    }
    return open;
}

void CfCfdpManagerTester ::raiseEngineEvent(U16 eventId, U16 eventType, const char* spec, ...) {
    const CfCfdpManager::EngineScope scope(this->component);
    va_list args;
    va_start(args, spec);
    this->component.shimEvent(eventId, eventType, spec, args);
    va_end(args);
}

U32 CfCfdpManagerTester ::textEngineEvents() const {
    return static_cast<U32>(this->eventHistory_EngineError->size() + this->eventHistory_EngineInfo->size() +
                            this->eventHistory_EngineDebug->size());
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

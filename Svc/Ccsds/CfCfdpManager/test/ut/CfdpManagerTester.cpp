// ======================================================================
// \title  CfdpManagerTester.cpp
// \brief  The existing CfdpManager as a reference entity and peer for CfCfdpManager tests
// ======================================================================
#include <Svc/Ccsds/CfCfdpManager/test/ut/CfdpManagerTester.hpp>
#include <Svc/Ccsds/CfdpManager/Engine.hpp>

namespace Svc {
namespace Ccsds {
namespace Cfdp {

CfdpManagerTester ::CfdpManagerTester(const NodeConfig& config)
    : NodeMixin("CfdpManagerTester", config), component("CfdpManager") {
    this->connectPorts();
    this->initComponents();
    this->setParameters();
    this->component.loadParameters();
    this->component.configure(this->m_allocator, config.fileQueueDepth);
}

CfdpManagerTester ::~CfdpManagerTester() {
    this->component.cleanup();
}

ChannelArrayParams CfdpManagerTester ::channelConfigParameter() {
    Fw::ParamValid valid;
    return this->component.paramGet_ChannelConfig(valid);
}

void CfdpManagerTester ::dispatchAll() {
    while (this->component.m_queue.getMessagesAvailable() > 0) {
        (void)this->component.doDispatch();
    }
}

void CfdpManagerTester ::setNextSequenceNumber(TransactionSeq next) {
    this->component.m_engine->m_seqNum = next - 1;
}

}  // namespace Cfdp
}  // namespace Ccsds
}  // namespace Svc

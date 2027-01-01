// ======================================================================
// \title  ComponentStoreTesterTester.cpp
// \brief  Unit-test harness of the ComponentStoreTester test component
// ======================================================================

#include "ComponentStoreTesterTester.hpp"

namespace Ref {

using Status = Svc::ComponentStoreStatus;

ComponentStoreTesterTester::ComponentStoreTesterTester()
    : ComponentStoreTesterGTestBase("ComponentStoreTesterTester", MAX_HISTORY_SIZE),
      component("ComponentStoreTester"),
      m_sent(0),
      m_loadPosition(0),
      m_lastStore(),
      m_beforeStore(),
      m_lastLoad() {
    this->initComponents();
    this->connectPorts();
}

ComponentStoreTesterTester::~ComponentStoreTesterTester() {
    this->component.deinit();
}

// ----------------------------------------------------------------------
// Tests
// ----------------------------------------------------------------------

void ComponentStoreTesterTester::testStarted() {
    this->component.preamble();
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_Started_SIZE(1);
}

void ComponentStoreTesterTester::testPattern() {
    // First eight bytes and byte 4095, computed in Python from the definition in plan decision 3
    const U8 seed1001[8] = {0x38, 0x13, 0xCB, 0x45, 0xFF, 0xD4, 0x0C, 0xC8};
    const U8 seedF1F1[8] = {0x37, 0x1C, 0xC4, 0x4A, 0xF0, 0xDB, 0x03, 0xC7};
    for (FwSizeType i = 0; i < 8; i++) {
        ASSERT_EQ(ComponentStoreTester::patternByte(0x1001, i), seed1001[i]);
        ASSERT_EQ(ComponentStoreTester::patternByte(0xF1F1, i), seedF1F1[i]);
    }
    ASSERT_EQ(ComponentStoreTester::patternByte(0x2002, 4095), 0x2F);
    // A seed that makes the start value zero uses 0xFFFFFFFF in its place
    ASSERT_EQ(ComponentStoreTester::patternByte(0x9E3779B9, 0), 0x1F);
}

void ComponentStoreTesterTester::testStore() {
    for (Status::SerialType value = 0; value < Status::NUM_CONSTANTS; value++) {
        const Status::T status = static_cast<Status::T>(value);
        const U16 client = value % ComponentStoreTester::NUM_CLIENTS;
        this->clearHistory();
        this->sendCmd_STORE(0, CMD_SEQ, client, 7, 0x1111, 64, 0x1001);
        this->dispatchCommand(ComponentStoreTester::OPCODE_STORE, Fw::CmdResponse::OK);
        ASSERT_from_storeOut_SIZE(1);
        ASSERT_EQ(this->fromPortHistory_storeOut->at(0).recordNumber, 7);
        ASSERT_EQ(this->fromPortHistory_storeOut->at(0).typeTag, 0x1111U);
        ASSERT_EQ(this->m_lastStore.getSize(), 64U);
        ASSERT_EQ(matches(this->m_lastStore, 0x1001), 64U);
        ASSERT_EVENTS_SIZE(0);
        this->completeStore(client, 7, status, this->m_lastStore);
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_StoreDone_SIZE(1);
        ASSERT_EVENTS_StoreDone(0, client, 7, status, 0x1001);
    }
}

void ComponentStoreTesterTester::testLoad() {
    // The full record, a shorter record, and one with two wrong bytes
    for (const FwSizeType size : {64U, 40U}) {
        for (const FwSizeType wrong : {0U, 2U}) {
            this->clearHistory();
            this->sendCmd_LOAD(0, CMD_SEQ, 1, 3, 0x2222, 64, 0x2002);
            this->dispatchCommand(ComponentStoreTester::OPCODE_LOAD, Fw::CmdResponse::OK);
            ASSERT_from_loadOut_SIZE(1);
            ASSERT_EQ(this->fromPortHistory_loadOut->at(0).recordNumber, 3);
            ASSERT_EQ(this->fromPortHistory_loadOut->at(0).typeTag, 0x2222U);
            ASSERT_EQ(this->m_lastLoad.getSize(), 64U);
            ASSERT_EQ(matches(this->m_lastLoad, 0x2002), 0U);
            Fw::Buffer data = this->m_lastLoad;
            data.setSize(size);
            writePattern(data, 0x2002);
            for (FwSizeType i = 0; i < wrong; i++) {
                data.getData()[size - 1 - i] ^= 0x80;
            }
            this->completeLoad(1, 3, Status::OK, data);
            ASSERT_EVENTS_SIZE(1);
            ASSERT_EVENTS_LoadDone(0, 1, 3, Status::OK, size, 0x2002, wrong);
        }
    }
    // A store that reports OK and writes nothing is seen: every byte differs
    this->clearHistory();
    this->sendCmd_LOAD(0, CMD_SEQ, 1, 3, 0x2222, 64, 0x2002);
    this->dispatchCommand(ComponentStoreTester::OPCODE_LOAD, Fw::CmdResponse::OK);
    this->completeLoad(1, 3, Status::OK, this->m_lastLoad);
    ASSERT_EVENTS_LoadDone(0, 1, 3, Status::OK, 64, 0x2002, 64);
    // Every other status, with the size the store set
    for (Status::SerialType value = Status::SUPERSEDED; value < Status::NUM_CONSTANTS; value++) {
        this->clearHistory();
        this->sendCmd_LOAD(0, CMD_SEQ, 0, 3, 0x2222, 64, 0x2002);
        this->dispatchCommand(ComponentStoreTester::OPCODE_LOAD, Fw::CmdResponse::OK);
        Fw::Buffer data = this->m_lastLoad;
        data.setSize(0);
        this->completeLoad(0, 3, static_cast<Status::T>(value), data);
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_LoadDone(0, 0, 3, static_cast<Status::T>(value), 0, 0x2002, 0);
    }
}

void ComponentStoreTesterTester::testStoreStoreLoad() {
    this->sendCmd_STORE_STORE_LOAD(0, CMD_SEQ, 1, 5, 0x4444, 128, 0x4001, 0x4002);
    this->dispatchCommand(ComponentStoreTester::OPCODE_STORE_STORE_LOAD, Fw::CmdResponse::OK);
    ASSERT_from_storeOut_SIZE(2);
    ASSERT_from_loadOut_SIZE(1);
    ASSERT_EQ(this->m_loadPosition, 3U);
    const Fw::Buffer first = this->m_beforeStore;
    const Fw::Buffer second = this->m_lastStore;
    ASSERT_EQ(matches(first, 0x4001), 128U);
    ASSERT_EQ(matches(second, 0x4002), 128U);
    ASSERT_EQ(matches(this->m_lastLoad, 0x4002), 0U);
    ASSERT_EVENTS_SIZE(0);

    this->completeStore(1, 5, Status::SUPERSEDED, first);
    writePattern(this->m_lastLoad, 0x4002);
    this->completeLoad(1, 5, Status::OK, this->m_lastLoad);
    this->completeStore(1, 5, Status::OK, second);
    ASSERT_EVENTS_SIZE(3);
    ASSERT_EVENTS_StoreDone_SIZE(2);
    ASSERT_EVENTS_StoreDone(0, 1, 5, Status::SUPERSEDED, 0x4001);
    ASSERT_EVENTS_StoreDone(1, 1, 5, Status::OK, 0x4002);
    ASSERT_EVENTS_LoadDone_SIZE(1);
    ASSERT_EVENTS_LoadDone(0, 1, 5, Status::OK, 128, 0x4002, 0);
}

void ComponentStoreTesterTester::testStoreAlternate() {
    this->sendCmd_STORE_ALTERNATE(0, CMD_SEQ, 0, 6, 0x6666, 64, 0x6001, 0x6002, 5);
    this->dispatchCommand(ComponentStoreTester::OPCODE_STORE_ALTERNATE, Fw::CmdResponse::OK);
    ASSERT_from_storeOut_SIZE(2);
    // A second sequence is refused while this one runs
    this->clearHistory();
    this->sendCmd_STORE_ALTERNATE(0, CMD_SEQ, 0, 7, 0x6666, 64, 0x6001, 0x6002, 5);
    this->dispatchCommand(ComponentStoreTester::OPCODE_STORE_ALTERNATE, Fw::CmdResponse::BUSY);
    ASSERT_from_storeOut_SIZE(0);
    // Each completion returns the older buffer, which is sent again until five stores were sent
    Fw::Buffer older = this->m_beforeStore;
    Fw::Buffer newer = this->m_lastStore;
    U32 seed = 0x6001;
    for (U32 completed = 0; completed < 5; completed++) {
        ASSERT_EVENTS_SIZE(0);
        ASSERT_EQ(matches(older, seed), 64U);
        this->clearHistory();
        this->completeStore(0, 6, (completed == 2) ? Status::OK : Status::SUPERSEDED, older);
        ASSERT_from_storeOut_SIZE((completed < 3) ? 1 : 0);
        const Fw::Buffer returned = older;
        older = newer;
        newer = returned;
        seed = (seed == 0x6001) ? 0x6002 : 0x6001;
    }
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_StoreAlternateDone(0, 0, 6, Status::OK, 5);
}

void ComponentStoreTesterTester::testStoreAlternateFailure() {
    this->sendCmd_STORE_ALTERNATE(0, CMD_SEQ, 0, 6, 0x6666, 64, 0x6001, 0x6002, 1000);
    this->dispatchCommand(ComponentStoreTester::OPCODE_STORE_ALTERNATE, Fw::CmdResponse::OK);
    const Fw::Buffer first = this->m_beforeStore;
    const Fw::Buffer second = this->m_lastStore;
    this->clearHistory();
    this->completeStore(0, 6, Status::STORAGE_ERROR, first);
    ASSERT_EVENTS_SIZE(0);
    this->completeStore(0, 6, Status::BUSY, second);
    ASSERT_from_storeOut_SIZE(0);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_StoreAlternateDone(0, 0, 6, Status::STORAGE_ERROR, 2);
}

void ComponentStoreTesterTester::testLoadEither() {
    for (const U32 written : {0x6001U, 0x6002U}) {
        this->clearHistory();
        this->sendCmd_LOAD_EITHER(0, CMD_SEQ, 0, 6, 0x6666, 4096, 0x6001, 0x6002);
        this->dispatchCommand(ComponentStoreTester::OPCODE_LOAD_EITHER, Fw::CmdResponse::OK);
        ASSERT_from_loadOut_SIZE(1);
        ASSERT_EQ(matches(this->m_lastLoad, 0x6001), 0U);
        ASSERT_EQ(matches(this->m_lastLoad, 0x6002), 0U);
        writePattern(this->m_lastLoad, written);
        this->m_lastLoad.getData()[9] ^= 0x01;
        this->completeLoad(0, 6, Status::OK, this->m_lastLoad);
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_LoadEitherDone(0, 0, 6, Status::OK, 4096, written, 1);
    }
}

void ComponentStoreTesterTester::testUnexpected() {
    U8 foreign[64] = {};
    Fw::Buffer unknown(foreign, sizeof foreign);
    this->completeStore(0, 1, Status::OK, unknown);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_UnexpectedCompletion(0, 0, 1, Status::OK);
    this->completeLoad(1, 2, Status::CORRUPT, unknown);
    ASSERT_EVENTS_SIZE(2);
    ASSERT_EVENTS_UnexpectedCompletion(1, 1, 2, Status::CORRUPT);

    this->clearHistory();
    this->sendCmd_STORE(0, CMD_SEQ, 0, 1, 0x1111, 64, 0x1001);
    this->dispatchCommand(ComponentStoreTester::OPCODE_STORE, Fw::CmdResponse::OK);
    this->sendCmd_LOAD(0, CMD_SEQ, 0, 1, 0x1111, 64, 0x1001);
    this->clearHistory();
    this->component.doDispatch();
    const Fw::Buffer store = this->m_lastStore;
    const Fw::Buffer load = this->m_lastLoad;
    ASSERT_NE(store.getData(), load.getData());

    this->clearHistory();
    this->completeStore(1, 1, Status::OK, store);                              // other client
    this->completeStore(0, 2, Status::OK, store);                              // other record
    this->completeStore(0, 1, Status::OK, unknown);                            // other buffer
    this->completeStore(0, 1, Status::OK, Fw::Buffer(store.getData(), 63));    // other capacity
    this->completeStore(0, 1, Status::OK, load);                               // the load's buffer
    this->completeLoad(0, 1, Status::OK, store);                               // the store's buffer
    this->completeLoad(0, 1, Status::OK, Fw::Buffer(load.getData() + 1, 64));  // address moved by one
    Fw::Buffer shorter = store;
    shorter.setSize(63);
    this->completeStore(0, 1, Status::OK, shorter);  // same buffer, other size
    ASSERT_EVENTS_SIZE(8);
    ASSERT_EVENTS_UnexpectedCompletion_SIZE(8);

    // Both requests are still outstanding; a second completion of each is unexpected
    this->clearHistory();
    this->completeStore(0, 1, Status::OK, store);
    this->completeLoad(0, 1, Status::OK, load);
    ASSERT_EVENTS_SIZE(2);
    ASSERT_EVENTS_StoreDone_SIZE(1);
    ASSERT_EVENTS_LoadDone_SIZE(1);
    this->completeStore(0, 1, Status::OK, store);
    this->completeLoad(0, 1, Status::OK, load);
    ASSERT_EVENTS_SIZE(4);
    ASSERT_EVENTS_UnexpectedCompletion_SIZE(2);
}

void ComponentStoreTesterTester::testRefused() {
    const FwSizeType tooLarge = ComponentStoreTester::BUFFER_SIZE + 1;
    this->sendCmd_STORE(0, CMD_SEQ, 2, 0, 0, 64, 1);
    this->dispatchCommand(ComponentStoreTester::OPCODE_STORE, Fw::CmdResponse::VALIDATION_ERROR);
    this->sendCmd_STORE(0, CMD_SEQ, 0, 0, 0, tooLarge, 1);
    this->dispatchCommand(ComponentStoreTester::OPCODE_STORE, Fw::CmdResponse::VALIDATION_ERROR);
    this->sendCmd_LOAD(0, CMD_SEQ, 0, 0, 0, tooLarge, 1);
    this->dispatchCommand(ComponentStoreTester::OPCODE_LOAD, Fw::CmdResponse::VALIDATION_ERROR);
    this->sendCmd_LOAD_EITHER(0, CMD_SEQ, 2, 0, 0, 64, 1, 2);
    this->dispatchCommand(ComponentStoreTester::OPCODE_LOAD_EITHER, Fw::CmdResponse::VALIDATION_ERROR);
    this->sendCmd_STORE_STORE_LOAD(0, CMD_SEQ, 2, 0, 0, 64, 1, 2);
    this->dispatchCommand(ComponentStoreTester::OPCODE_STORE_STORE_LOAD, Fw::CmdResponse::VALIDATION_ERROR);
    this->sendCmd_STORE_ALTERNATE(0, CMD_SEQ, 0, 0, 0, 64, 1, 2, 1);
    this->dispatchCommand(ComponentStoreTester::OPCODE_STORE_ALTERNATE, Fw::CmdResponse::VALIDATION_ERROR);
    ASSERT_EQ(this->m_sent, 0U);

    // Three of four store buffers in use, with the largest size: two more stores do not fit, one does
    for (U16 record = 0; record < 3; record++) {
        this->sendCmd_STORE(0, CMD_SEQ, 0, record, 0, ComponentStoreTester::BUFFER_SIZE, 1);
        this->dispatchCommand(ComponentStoreTester::OPCODE_STORE, Fw::CmdResponse::OK);
    }
    this->sendCmd_STORE_STORE_LOAD(0, CMD_SEQ, 0, 3, 0, 64, 1, 2);
    this->dispatchCommand(ComponentStoreTester::OPCODE_STORE_STORE_LOAD, Fw::CmdResponse::BUSY);
    ASSERT_EQ(this->m_sent, 3U);
    this->sendCmd_STORE(0, CMD_SEQ, 0, 3, 0, 64, 1);
    this->dispatchCommand(ComponentStoreTester::OPCODE_STORE, Fw::CmdResponse::OK);
    this->sendCmd_STORE(0, CMD_SEQ, 0, 4, 0, 64, 1);
    this->dispatchCommand(ComponentStoreTester::OPCODE_STORE, Fw::CmdResponse::BUSY);
    for (U16 record = 0; record < 4; record++) {
        this->sendCmd_LOAD(0, CMD_SEQ, 0, record, 0, 64, 1);
        this->dispatchCommand(ComponentStoreTester::OPCODE_LOAD, Fw::CmdResponse::OK);
    }
    this->sendCmd_LOAD(0, CMD_SEQ, 0, 4, 0, 64, 1);
    this->dispatchCommand(ComponentStoreTester::OPCODE_LOAD, Fw::CmdResponse::BUSY);
    ASSERT_EQ(this->m_sent, 8U);
    ASSERT_EVENTS_SIZE(0);
}

// ----------------------------------------------------------------------
// Helpers
// ----------------------------------------------------------------------

void ComponentStoreTesterTester::from_storeOut_handler(FwIndexType portNum,
                                                       U16 recordNumber,
                                                       U32 typeTag,
                                                       Fw::Buffer& data) {
    this->pushFromPortEntry_storeOut(recordNumber, typeTag, data);
    this->m_sent++;
    this->m_beforeStore = this->m_lastStore;
    this->m_lastStore = data;
}

void ComponentStoreTesterTester::from_loadOut_handler(FwIndexType portNum,
                                                      U16 recordNumber,
                                                      U32 typeTag,
                                                      Fw::Buffer& data) {
    this->pushFromPortEntry_loadOut(recordNumber, typeTag, data);
    this->m_sent++;
    this->m_loadPosition = this->m_sent;
    this->m_lastLoad = data;
}

void ComponentStoreTesterTester::dispatchCommand(FwOpcodeType opCode, Fw::CmdResponse::T response) {
    const U32 before = static_cast<U32>(this->cmdResponseHistory->size());
    this->component.doDispatch();
    ASSERT_CMD_RESPONSE_SIZE(before + 1);
    ASSERT_CMD_RESPONSE(before, opCode, CMD_SEQ, response);
}

void ComponentStoreTesterTester::completeStore(FwIndexType client,
                                               U16 recordNumber,
                                               Status::T status,
                                               Fw::Buffer data) {
    this->invoke_to_storeDoneIn(client, recordNumber, status, data);
    this->component.doDispatch();
}

void ComponentStoreTesterTester::completeLoad(FwIndexType client, U16 recordNumber, Status::T status, Fw::Buffer data) {
    this->invoke_to_loadDoneIn(client, recordNumber, status, data);
    this->component.doDispatch();
}

FwSizeType ComponentStoreTesterTester::matches(const Fw::Buffer& data, U32 seed) {
    FwSizeType count = 0;
    for (FwSizeType i = 0; i < data.getSize(); i++) {
        if (data.getData()[i] == ComponentStoreTester::patternByte(seed, i)) {
            count++;
        }
    }
    return count;
}

void ComponentStoreTesterTester::writePattern(Fw::Buffer& data, U32 seed) {
    for (FwSizeType i = 0; i < data.getSize(); i++) {
        data.getData()[i] = ComponentStoreTester::patternByte(seed, i);
    }
}

}  // namespace Ref

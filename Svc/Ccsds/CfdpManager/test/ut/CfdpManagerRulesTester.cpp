// ======================================================================
// \title  CfdpManagerRulesTester.cpp
// \brief  Black-box, rules-based tests for CfdpManager
//
// The component is driven only through its commands and ports, and
// observed only through its events, telemetry, command responses, port
// calls and the files it writes. The test is the other CFDP entity: it
// reads each PDU that the component sends, and answers with the PDUs
// that a peer sends.
//
// Each rule runs one transaction to its end, so the model is small: the
// next sequence number of the component, and the bytes of each file.
// ======================================================================

#include <gtest/gtest.h>
#include <cstring>
#include <set>
#include <vector>

#include "CFDP/Checksum/Checksum.hpp"
#include "CfdpManagerGTestBase.hpp"
#include "Fw/Com/ComPacket.hpp"
#include "Fw/Test/UnitTest.hpp"
#include "Fw/Types/MallocAllocator.hpp"
#include "Os/File.hpp"
#include "Os/FileSystem.hpp"
#include "STest/Pick/Pick.hpp"
#include "STest/Random/Random.hpp"
#include "STest/Scenario/BoundedScenario.hpp"
#include "STest/Scenario/RandomScenario.hpp"
#include "Svc/Ccsds/CfdpManager/CfdpManager.hpp"
#include "Svc/Ccsds/CfdpManager/Types/AckPdu.hpp"
#include "Svc/Ccsds/CfdpManager/Types/EofPdu.hpp"
#include "Svc/Ccsds/CfdpManager/Types/FileDataPdu.hpp"
#include "Svc/Ccsds/CfdpManager/Types/FinPdu.hpp"
#include "Svc/Ccsds/CfdpManager/Types/MetadataPdu.hpp"
#include "Svc/Ccsds/CfdpManager/Types/NakPdu.hpp"
#include "TestUtils/RuleBasedTesting.hpp"

namespace Svc {
namespace Ccsds {
namespace Cfdp {

namespace {

constexpr FwSizeType RULES_QUEUE_DEPTH = 30;
constexpr FwEnumStoreType RULES_INSTANCE = 0;
constexpr FwSizeType RULES_MAX_HISTORY = 400;
constexpr FwSizeType RULES_FILE_QUEUE_DEPTH = 10;
constexpr U32 RULES_MAX_DISPATCH = 100000;
constexpr U32 RULES_MAX_CYCLES = 400;       //!< The most cycles that one transaction gets
constexpr U32 RULES_QUIET_CYCLES = 3;       //!< The cycles without a PDU after which a receive transaction is over
constexpr U32 RULES_MAX_FILE_BYTES = 6000;  //!< The size of the largest file
constexpr EntityId RULES_LOCAL_EID = 42;    //!< The default of the LocalEid parameter
constexpr EntityId RULES_PEER_EID = 100;    //!< The entity that the test is
constexpr U8 RULES_DESCRIPTOR_BYTES = sizeof(FwPacketDescriptorType);

const char* const SOURCE_FILE = "CfdpManagerRules_source.bin";
const char* const DEST_FILE = "CfdpManagerRules_dest.bin";
const char* const PEER_FILE = "CfdpManagerRules_peer.bin";

//! The opcodes of the commands: the constants of the component are not public
enum CommandOpcode : FwOpcodeType { OPCODE_SEND_FILE = 0 };

//! The kinds of PDU, from the bytes on the wire
enum PduKind : U32 { KIND_FILE_DATA, KIND_EOF, KIND_FIN, KIND_ACK, KIND_METADATA, KIND_NAK, KIND_UNKNOWN };

}  // namespace

class CfdpManagerRulesTester : public CfdpManagerGTestBase {
  public:
    CfdpManagerRulesTester()
        : CfdpManagerGTestBase("CfdpManagerRulesTester", RULES_MAX_HISTORY), component("CfdpManager") {
        this->init();
        this->component.init(RULES_QUEUE_DEPTH, RULES_INSTANCE);
        this->connect_to_cmdIn(0, this->component.get_cmdIn_InputPort(0));
        this->connect_to_fileIn(0, this->component.get_fileIn_InputPort(0));
        this->connect_to_pingIn(0, this->component.get_pingIn_InputPort(0));
        this->connect_to_run1Hz(0, this->component.get_run1Hz_InputPort(0));
        this->component.set_cmdRegOut_OutputPort(0, this->get_from_cmdRegOut(0));
        this->component.set_cmdResponseOut_OutputPort(0, this->get_from_cmdResponseOut(0));
        this->component.set_logOut_OutputPort(0, this->get_from_logOut(0));
        this->component.set_logTextOut_OutputPort(0, this->get_from_logTextOut(0));
        this->component.set_prmGetOut_OutputPort(0, this->get_from_prmGetOut(0));
        this->component.set_prmSetOut_OutputPort(0, this->get_from_prmSetOut(0));
        this->component.set_timeCaller_OutputPort(0, this->get_from_timeCaller(0));
        this->component.set_tlmOut_OutputPort(0, this->get_from_tlmOut(0));
        this->component.set_fileDoneOut_OutputPort(0, this->get_from_fileDoneOut(0));
        this->component.set_pingOut_OutputPort(0, this->get_from_pingOut(0));
        for (FwIndexType channel = 0; channel < NumChannels; channel++) {
            this->connect_to_dataIn(channel, this->component.get_dataIn_InputPort(channel));
            this->connect_to_dataReturnIn(channel, this->component.get_dataReturnIn_InputPort(channel));
            this->component.set_bufferAllocate_OutputPort(channel, this->get_from_bufferAllocate(channel));
            this->component.set_bufferDeallocate_OutputPort(channel, this->get_from_bufferDeallocate(channel));
            this->component.set_dataInReturn_OutputPort(channel, this->get_from_dataInReturn(channel));
            this->component.set_dataOut_OutputPort(channel, this->get_from_dataOut(channel));
        }
        this->component.loadParameters();
        this->component.configure(this->m_allocator, RULES_FILE_QUEUE_DEPTH);
        this->clearHistory();
    }

    ~CfdpManagerRulesTester() {
        this->component.cleanup();
        this->component.deinit();
        for (U8* const memory : this->m_allocated) {
            delete[] memory;
        }
        (void)Os::FileSystem::removeFile(SOURCE_FILE);
        (void)Os::FileSystem::removeFile(DEST_FILE);
        (void)Os::FileSystem::removeFile(PEER_FILE);
    }

    // ----------------------------------------------------------------------
    // Rules (group: Cfdp)
    // ----------------------------------------------------------------------

    //! Send a file without acknowledgment
    FW_RBT_DEFINE_RULE(CfdpManagerRulesTester, Cfdp, SendClass1);
    //! Send a file with acknowledgment, to a peer that loses some of it
    FW_RBT_DEFINE_RULE(CfdpManagerRulesTester, Cfdp, SendClass2);
    //! Receive a file without acknowledgment
    FW_RBT_DEFINE_RULE(CfdpManagerRulesTester, Cfdp, ReceiveClass1);
    //! Receive a file with acknowledgment, with parts that come late
    FW_RBT_DEFINE_RULE(CfdpManagerRulesTester, Cfdp, ReceiveClass2);
    //! Ping the component
    FW_RBT_DEFINE_RULE(CfdpManagerRulesTester, Cfdp, Ping);

    void runRandomScenario(U32 steps) {
        Cfdp__SendClass1 sendClass1;
        Cfdp__SendClass2 sendClass2;
        Cfdp__ReceiveClass1 receiveClass1;
        Cfdp__ReceiveClass2 receiveClass2;
        Cfdp__Ping ping;
        STest::Rule<CfdpManagerRulesTester>* rules[] = {&sendClass1, &sendClass2, &receiveClass1, &receiveClass2,
                                                        &ping};
        STest::RandomScenario<CfdpManagerRulesTester> random("Random Cfdp rules", rules, FW_NUM_ARRAY_ELEMENTS(rules));
        STest::BoundedScenario<CfdpManagerRulesTester> bounded("Bounded random Cfdp rules", random, steps);
        const U32 applied = bounded.run(*this);
        ASSERT_EQ(steps, applied);
    }

  private:
    // ----------------------------------------------------------------------
    // Ports that hold buffers
    // ----------------------------------------------------------------------

    Fw::Buffer from_bufferAllocate_handler(FwIndexType portNum, FwSizeType size) override {
        U8* const memory = new U8[size];
        this->m_allocated.insert(memory);
        return Fw::Buffer(memory, size, static_cast<U32>(portNum));
    }

    void from_bufferDeallocate_handler(FwIndexType portNum, Fw::Buffer& fwBuffer) override {
        ASSERT_EQ(1U, this->m_allocated.erase(fwBuffer.getData()));
        delete[] fwBuffer.getData();
    }

    void from_dataOut_handler(FwIndexType portNum, Fw::Buffer& fwBuffer) override {
        // Keep the bytes: the component gets the buffer back, and frees it
        ASSERT_GE(fwBuffer.getSize(), RULES_DESCRIPTOR_BYTES);
        Sent sent;
        sent.channel = portNum;
        sent.bytes.assign(fwBuffer.getData() + RULES_DESCRIPTOR_BYTES, fwBuffer.getData() + fwBuffer.getSize());
        this->m_sent.push_back(sent);
        this->m_toReturn.push_back(fwBuffer);
    }

    void from_dataInReturn_handler(FwIndexType portNum, Fw::Buffer& fwBuffer) override { this->m_returned++; }

    // ----------------------------------------------------------------------
    // Helpers
    // ----------------------------------------------------------------------

    //! One PDU that the component sent, without the packet descriptor
    struct Sent {
        FwIndexType channel;
        std::vector<U8> bytes;
    };

    //! Run the component until its queue is empty
    void drain() {
        U32 count = 0;
        while ((dispatchCurrentMessages(this->component) == Fw::QueuedComponentBase::MSG_DISPATCH_OK) &&
               (count < RULES_MAX_DISPATCH)) {
            count++;
        }
        ASSERT_LT(count, RULES_MAX_DISPATCH);
    }

    //! Run one cycle of the component, and give back the buffers of the PDUs that it sent
    void cycle() {
        this->invoke_to_run1Hz(0, 0);
        ASSERT_NO_FATAL_FAILURE(this->drain());
        std::vector<Fw::Buffer> toReturn;
        toReturn.swap(this->m_toReturn);
        for (Fw::Buffer& buffer : toReturn) {
            this->invoke_to_dataReturnIn(static_cast<FwIndexType>(buffer.getContext()), buffer);
            ASSERT_NO_FATAL_FAILURE(this->drain());
        }
    }

    //! Take the PDUs that the component sent since the last call
    std::vector<Sent> takeSent() {
        std::vector<Sent> sent;
        sent.swap(this->m_sent);
        return sent;
    }

    //! The kind of a PDU
    static PduKind kindOf(const std::vector<U8>& bytes) {
        if (bytes.size() < 4) {
            return KIND_UNKNOWN;
        }
        if ((bytes[0] & 0x10) != 0) {
            return KIND_FILE_DATA;
        }
        const FwSizeType header = 4U + 2U * (((bytes[3] >> 4) & 0x7U) + 1U) + ((bytes[3] & 0x7U) + 1U);
        if (bytes.size() <= header) {
            return KIND_UNKNOWN;
        }
        switch (bytes[header]) {
            case 4:
                return KIND_EOF;
            case 5:
                return KIND_FIN;
            case 6:
                return KIND_ACK;
            case 7:
                return KIND_METADATA;
            case 8:
                return KIND_NAK;
            default:
                return KIND_UNKNOWN;
        }
    }

    //! Read a PDU that the component sent
    template <typename PDU>
    static void readPdu(const std::vector<U8>& bytes, PDU& pdu) {
        // A file data PDU points to its data in the bytes, so the bytes are not a copy
        Fw::SerialBuffer buffer(const_cast<U8*>(bytes.data()), bytes.size());
        buffer.setBuffLen(bytes.size());
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, pdu.deserializeFrom(buffer));
    }

    //! Send a PDU to the component
    template <typename PDU>
    void sendPdu(FwIndexType channel, const PDU& pdu) {
        std::vector<U8> bytes(RULES_DESCRIPTOR_BYTES + pdu.getBufferSize());
        const FwPacketDescriptorType descriptor =
            static_cast<FwPacketDescriptorType>(Fw::ComPacketType::FW_PACKET_FILE);
        Fw::ExternalSerializeBuffer whole(bytes.data(), bytes.size());
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, whole.serializeFrom(descriptor));
        Fw::SerialBuffer body(bytes.data() + RULES_DESCRIPTOR_BYTES, bytes.size() - RULES_DESCRIPTOR_BYTES);
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, pdu.serializeTo(body));
        ASSERT_NO_FATAL_FAILURE(this->sendBytes(channel, bytes.data(), RULES_DESCRIPTOR_BYTES + body.getSize()));
    }

    //! Send bytes to the component
    void sendBytes(FwIndexType channel, U8* bytes, FwSizeType size) {
        Fw::Buffer buffer(bytes, size);
        const U32 returned = this->m_returned;
        this->invoke_to_dataIn(channel, buffer);
        ASSERT_NO_FATAL_FAILURE(this->drain());
        // The component gives each buffer back
        ASSERT_EQ(returned + 1, this->m_returned);
    }

    //! Fill the file contents with random bytes
    void pickContents() {
        const U32 choice = STest::Pick::lowerUpper(0, 9);
        U32 size = 0;
        if (choice == 0) {
            size = 1;
        } else if (choice == 1) {
            size = this->paramGet_chunk();
        } else {
            size = STest::Pick::lowerUpper(1, RULES_MAX_FILE_BYTES);
        }
        this->m_contents.resize(size);
        for (U8& byte : this->m_contents) {
            byte = static_cast<U8>(STest::Pick::any());
        }
    }

    //! The size of the file data in one PDU: the default of the OutgoingFileChunkSize parameter
    static U32 paramGet_chunk() { return 981; }

    //! Write the file contents to a file
    void writeFile(const char* name) {
        Os::File file;
        ASSERT_EQ(Os::File::OP_OK, file.open(name, Os::File::OPEN_CREATE, Os::File::OVERWRITE));
        FwSizeType size = this->m_contents.size();
        ASSERT_EQ(Os::File::OP_OK, file.write(this->m_contents.data(), size, Os::File::WAIT));
        ASSERT_EQ(this->m_contents.size(), size);
        file.close();
    }

    //! Check that a file has the file contents
    void checkFile(const char* name) {
        FwSizeType fileSize = 0;
        ASSERT_EQ(Os::FileSystem::OP_OK, Os::FileSystem::getFileSize(name, fileSize));
        ASSERT_EQ(this->m_contents.size(), fileSize);
        std::vector<U8> read(this->m_contents.size() + 1);
        Os::File file;
        ASSERT_EQ(Os::File::OP_OK, file.open(name, Os::File::OPEN_READ));
        FwSizeType size = read.size();
        ASSERT_EQ(Os::File::OP_OK, file.read(read.data(), size, Os::File::WAIT));
        file.close();
        ASSERT_EQ(this->m_contents.size(), size);
        read.resize(size);
        ASSERT_EQ(this->m_contents, read);
    }

    //! The checksum of the file contents
    U32 checksum() const {
        CFDP::Checksum sum;
        sum.update(this->m_contents.data(), 0, static_cast<U32>(this->m_contents.size()));
        return sum.getValue();
    }

    //! Send a file from the component to the test
    //! \param cfdpClass The class of the transaction
    void sendFile(Class::T cfdpClass) {
        const FwIndexType channel = static_cast<FwIndexType>(STest::Pick::lowerUpper(0, NumChannels - 1));
        const Keep::T keep = (STest::Pick::lowerUpper(0, 1) == 1) ? Keep::KEEP : Keep::DELETE;
        const U8 priority = static_cast<U8>(STest::Pick::any());
        this->pickContents();
        ASSERT_NO_FATAL_FAILURE(this->writeFile(SOURCE_FILE));
        this->clearHistory();
        this->sendCmd_SendFile(RULES_INSTANCE, ++this->m_cmdSeq, static_cast<U8>(channel), RULES_PEER_EID,
                               Class(cfdpClass), Keep(keep), priority, Fw::CmdStringArg(SOURCE_FILE),
                               Fw::CmdStringArg(DEST_FILE));
        ASSERT_NO_FATAL_FAILURE(this->drain());
        ASSERT_CMD_RESPONSE_SIZE(1);
        ASSERT_CMD_RESPONSE(0, OPCODE_SEND_FILE, this->m_cmdSeq, Fw::CmdResponse::OK);

        // What the peer has of the file
        std::vector<U8> received(this->m_contents.size(), 0);
        std::vector<bool> have(this->m_contents.size(), false);
        // The peer loses some file data the first time that it comes
        U32 toLose = (cfdpClass == Class::CLASS_2) ? STest::Pick::lowerUpper(0, 3) : 0;
        bool metadata = false;
        bool eof = false;
        bool finSent = false;
        bool finAcked = false;
        U32 eofCycle = 0;
        const TransactionSeq seq = this->m_nextSeq;
        for (U32 count = 0; count < RULES_MAX_CYCLES; count++) {
            ASSERT_NO_FATAL_FAILURE(this->cycle());
            const std::vector<Sent> sentNow = this->takeSent();
            // The peer asks again for what it lost when the component sends nothing more
            const bool quiet = sentNow.empty();
            for (const Sent& sent : sentNow) {
                ASSERT_EQ(channel, sent.channel);
                switch (kindOf(sent.bytes)) {
                    case KIND_METADATA: {
                        MetadataPdu pdu;
                        ASSERT_NO_FATAL_FAILURE(readPdu(sent.bytes, pdu));
                        ASSERT_EQ(RULES_LOCAL_EID, pdu.getSourceEid());
                        ASSERT_EQ(RULES_PEER_EID, pdu.getDestEid());
                        ASSERT_EQ(seq, pdu.getTransactionSeq());
                        ASSERT_EQ(cfdpClass, pdu.getTxmMode());
                        ASSERT_EQ(this->m_contents.size(), pdu.getFileSize());
                        ASSERT_STREQ(SOURCE_FILE, pdu.getSourceFilename().toChar());
                        ASSERT_STREQ(DEST_FILE, pdu.getDestFilename().toChar());
                        metadata = true;
                        break;
                    }
                    case KIND_FILE_DATA: {
                        FileDataPdu pdu;
                        ASSERT_NO_FATAL_FAILURE(readPdu(sent.bytes, pdu));
                        ASSERT_EQ(seq, pdu.getTransactionSeq());
                        ASSERT_TRUE(metadata);
                        ASSERT_LE(static_cast<FwSizeType>(pdu.getOffset()) + pdu.getDataSize(), received.size());
                        // The component sends the bytes of the file, also when it sends them again
                        ASSERT_EQ(0,
                                  memcmp(pdu.getData(), this->m_contents.data() + pdu.getOffset(), pdu.getDataSize()));
                        if ((toLose > 0) && (STest::Pick::lowerUpper(0, 2) == 0)) {
                            toLose--;
                            break;
                        }
                        for (U32 i = 0; i < pdu.getDataSize(); i++) {
                            received[pdu.getOffset() + i] = pdu.getData()[i];
                            have[pdu.getOffset() + i] = true;
                        }
                        break;
                    }
                    case KIND_EOF: {
                        EofPdu pdu;
                        ASSERT_NO_FATAL_FAILURE(readPdu(sent.bytes, pdu));
                        ASSERT_EQ(seq, pdu.getTransactionSeq());
                        ASSERT_EQ(ConditionCode::CONDITION_CODE_NO_ERROR, pdu.getConditionCode());
                        ASSERT_EQ(this->m_contents.size(), pdu.getFileSize());
                        ASSERT_EQ(this->checksum(), pdu.getChecksum());
                        eof = true;
                        eofCycle = count;
                        if (cfdpClass == Class::CLASS_1) {
                            break;
                        }
                        // Acknowledge the EOF
                        AckPdu ack;
                        ack.initialize(PduDirection::DIRECTION_TOWARD_SENDER, cfdpClass, RULES_LOCAL_EID, seq,
                                       RULES_PEER_EID, FileDirective::FILE_DIRECTIVE_END_OF_FILE, 0,
                                       ConditionCode::CONDITION_CODE_NO_ERROR, AckTxnStatus::ACK_TXN_STATUS_ACTIVE);
                        ASSERT_NO_FATAL_FAILURE(this->sendPdu(channel, ack));
                        break;
                    }
                    case KIND_ACK: {
                        AckPdu pdu;
                        ASSERT_NO_FATAL_FAILURE(readPdu(sent.bytes, pdu));
                        ASSERT_EQ(seq, pdu.getTransactionSeq());
                        ASSERT_EQ(FileDirective::FILE_DIRECTIVE_FIN, pdu.getDirectiveCode());
                        ASSERT_TRUE(finSent);
                        finAcked = true;
                        break;
                    }
                    default:
                        FAIL() << "The component sent a PDU of kind " << kindOf(sent.bytes);
                        break;
                }
            }
            if (eof && (cfdpClass == Class::CLASS_2) && !finSent && (quiet || (count == eofCycle))) {
                // Ask for what the peer lost, or say that the file is whole
                NakPdu nak;
                nak.initialize(PduDirection::DIRECTION_TOWARD_SENDER, cfdpClass, RULES_LOCAL_EID, seq, RULES_PEER_EID,
                               0, static_cast<FileSize>(received.size()));
                U32 segments = 0;
                for (FwSizeType i = 0; i < have.size();) {
                    if (have[i]) {
                        i++;
                        continue;
                    }
                    FwSizeType end = i;
                    while ((end < have.size()) && !have[end]) {
                        end++;
                    }
                    ASSERT_TRUE(nak.addSegment(static_cast<FileSize>(i), static_cast<FileSize>(end)));
                    segments++;
                    i = end;
                }
                if (segments > 0) {
                    ASSERT_NO_FATAL_FAILURE(this->sendPdu(channel, nak));
                } else if (!finSent) {
                    FinPdu fin;
                    fin.initialize(PduDirection::DIRECTION_TOWARD_SENDER, cfdpClass, RULES_LOCAL_EID, seq,
                                   RULES_PEER_EID, ConditionCode::CONDITION_CODE_NO_ERROR,
                                   FinDeliveryCode::FIN_DELIVERY_CODE_COMPLETE,
                                   FinFileStatus::FIN_FILE_STATUS_RETAINED);
                    ASSERT_NO_FATAL_FAILURE(this->sendPdu(channel, fin));
                    finSent = true;
                }
            }
            if (eof && ((cfdpClass == Class::CLASS_1) || finAcked)) {
                break;
            }
        }
        ASSERT_TRUE(eof);
        if (cfdpClass == Class::CLASS_2) {
            ASSERT_TRUE(finAcked);
            ASSERT_EQ(this->m_contents, received);
        }
        this->m_nextSeq++;
        ASSERT_EVENTS_TxFileTransferCompleted_SIZE(1);
        ASSERT_EVENTS_TxFileTransferCompleted(0, Class(cfdpClass), seq, RULES_LOCAL_EID, SOURCE_FILE, RULES_PEER_EID,
                                              DEST_FILE, static_cast<U32>(this->m_contents.size()));
        // The file is there after the transaction only when the command says to keep it
        ASSERT_EQ(keep == Keep::KEEP, Os::FileSystem::exists(SOURCE_FILE));
    }

    //! Send a file from the test to the component
    //! \param cfdpClass The class of the transaction
    void receiveFile(Class::T cfdpClass) {
        const FwIndexType channel = static_cast<FwIndexType>(STest::Pick::lowerUpper(0, NumChannels - 1));
        const TransactionSeq seq = ++this->m_peerSeq;
        const U32 chunk = STest::Pick::lowerUpper(1, paramGet_chunk());
        this->pickContents();
        (void)Os::FileSystem::removeFile(DEST_FILE);
        this->clearHistory();
        MetadataPdu metadata;
        metadata.initialize(PduDirection::DIRECTION_TOWARD_RECEIVER, cfdpClass, RULES_PEER_EID, seq, RULES_LOCAL_EID,
                            static_cast<FileSize>(this->m_contents.size()), Fw::String(PEER_FILE),
                            Fw::String(DEST_FILE), ChecksumType::CHECKSUM_TYPE_MODULAR,
                            (cfdpClass == Class::CLASS_2) ? 1 : 0);
        ASSERT_NO_FATAL_FAILURE(this->sendPdu(channel, metadata));
        // The parts of the file, some of which come only when the component asks for them
        const U32 parts = static_cast<U32>((this->m_contents.size() + chunk - 1) / chunk);
        for (U32 part = 0; part < parts; part++) {
            if ((cfdpClass == Class::CLASS_2) && (STest::Pick::lowerUpper(0, 3) == 0)) {
                continue;
            }
            ASSERT_NO_FATAL_FAILURE(this->sendFileData(channel, cfdpClass, seq, part * chunk, chunk));
        }
        EofPdu eof;
        eof.initialize(PduDirection::DIRECTION_TOWARD_RECEIVER, cfdpClass, RULES_PEER_EID, seq, RULES_LOCAL_EID,
                       ConditionCode::CONDITION_CODE_NO_ERROR, this->checksum(),
                       static_cast<FileSize>(this->m_contents.size()));
        ASSERT_NO_FATAL_FAILURE(this->sendPdu(channel, eof));
        bool eofAcked = false;
        bool fin = false;
        U32 quietCycles = 0;
        for (U32 count = 0; count < RULES_MAX_CYCLES; count++) {
            // The file is complete before the component sends the FIN, which the peer acknowledges.
            // The component sends the FIN again when its acknowledgment timer runs out in the cycle
            // in which it sent the FIN: it then does not take the acknowledgment. So the transaction
            // is over only when the component has nothing more to send.
            if ((this->eventHistory_RxFileTransferCompleted->size() > 0) &&
                ((cfdpClass == Class::CLASS_1) || (fin && (quietCycles >= RULES_QUIET_CYCLES)))) {
                break;
            }
            ASSERT_NO_FATAL_FAILURE(this->cycle());
            const std::vector<Sent> sentNow = this->takeSent();
            quietCycles = sentNow.empty() ? (quietCycles + 1) : 0;
            for (const Sent& sent : sentNow) {
                ASSERT_EQ(channel, sent.channel);
                ASSERT_EQ(Class::CLASS_2, cfdpClass);
                switch (kindOf(sent.bytes)) {
                    case KIND_ACK: {
                        AckPdu pdu;
                        ASSERT_NO_FATAL_FAILURE(readPdu(sent.bytes, pdu));
                        ASSERT_EQ(seq, pdu.getTransactionSeq());
                        ASSERT_EQ(FileDirective::FILE_DIRECTIVE_END_OF_FILE, pdu.getDirectiveCode());
                        eofAcked = true;
                        break;
                    }
                    case KIND_NAK: {
                        NakPdu pdu;
                        ASSERT_NO_FATAL_FAILURE(readPdu(sent.bytes, pdu));
                        ASSERT_EQ(seq, pdu.getTransactionSeq());
                        for (U8 i = 0; i < pdu.getNumSegments(); i++) {
                            const SegmentRequest& segment = pdu.getSegment(i);
                            ASSERT_LT(segment.offsetStart, segment.offsetEnd);
                            ASSERT_LE(segment.offsetEnd, this->m_contents.size());
                            for (FileSize offset = segment.offsetStart; offset < segment.offsetEnd; offset += chunk) {
                                ASSERT_NO_FATAL_FAILURE(this->sendFileData(channel, cfdpClass, seq, offset,
                                                                           FW_MIN(chunk, segment.offsetEnd - offset)));
                            }
                        }
                        break;
                    }
                    case KIND_FIN: {
                        FinPdu pdu;
                        ASSERT_NO_FATAL_FAILURE(readPdu(sent.bytes, pdu));
                        ASSERT_EQ(seq, pdu.getTransactionSeq());
                        ASSERT_EQ(ConditionCode::CONDITION_CODE_NO_ERROR, pdu.getConditionCode());
                        ASSERT_EQ(FinDeliveryCode::FIN_DELIVERY_CODE_COMPLETE, pdu.getDeliveryCode());
                        fin = true;
                        AckPdu ack;
                        ack.initialize(PduDirection::DIRECTION_TOWARD_RECEIVER, cfdpClass, RULES_PEER_EID, seq,
                                       RULES_LOCAL_EID, FileDirective::FILE_DIRECTIVE_FIN, 1,
                                       ConditionCode::CONDITION_CODE_NO_ERROR, AckTxnStatus::ACK_TXN_STATUS_TERMINATED);
                        ASSERT_NO_FATAL_FAILURE(this->sendPdu(channel, ack));
                        break;
                    }
                    default:
                        FAIL() << "The component sent a PDU of kind " << kindOf(sent.bytes);
                        break;
                }
            }
        }
        ASSERT_EVENTS_RxFileTransferCompleted_SIZE(1);
        ASSERT_EVENTS_RxFileTransferCompleted(0, Class(cfdpClass), seq, RULES_PEER_EID, PEER_FILE, RULES_LOCAL_EID,
                                              DEST_FILE, static_cast<U32>(this->m_contents.size()));
        if (cfdpClass == Class::CLASS_2) {
            ASSERT_TRUE(eofAcked);
            ASSERT_TRUE(fin);
        }
        ASSERT_NO_FATAL_FAILURE(this->checkFile(DEST_FILE));
    }

    //! Send one part of the file contents to the component
    void sendFileData(FwIndexType channel, Class::T cfdpClass, TransactionSeq seq, U32 offset, U32 size) {
        const U32 left = static_cast<U32>(this->m_contents.size()) - offset;
        FileDataPdu pdu;
        pdu.initialize(PduDirection::DIRECTION_TOWARD_RECEIVER, cfdpClass, RULES_PEER_EID, seq, RULES_LOCAL_EID, offset,
                       static_cast<U16>(FW_MIN(size, left)), this->m_contents.data() + offset);
        ASSERT_NO_FATAL_FAILURE(this->sendPdu(channel, pdu));
    }

  private:
    CfdpManager component;               //!< The component under test
    Fw::MallocAllocator m_allocator;     //!< The memory of the component
    std::set<U8*> m_allocated;           //!< The buffers that the component holds
    std::vector<Sent> m_sent;            //!< The PDUs that the component sent
    std::vector<Fw::Buffer> m_toReturn;  //!< The buffers of the PDUs that the component sent
    U32 m_returned = 0;                  //!< The buffers that the component gave back
    U32 m_cmdSeq = 0;                    //!< The sequence number of the last command

    // The model
    TransactionSeq m_nextSeq = 1;  //!< The sequence number of the next transaction that the component starts
    TransactionSeq m_peerSeq = 0;  //!< The sequence number of the last transaction that the test started
    std::vector<U8> m_contents;    //!< The bytes of the file of the transaction
};

// ----------------------------------------------------------------------
// Rule definitions
// ----------------------------------------------------------------------

bool CfdpManagerRulesTester::Cfdp__SendClass1__precondition() const {
    return true;
}

void CfdpManagerRulesTester::Cfdp__SendClass1__action() {
    ASSERT_NO_FATAL_FAILURE(this->sendFile(Class::CLASS_1));
}

bool CfdpManagerRulesTester::Cfdp__SendClass2__precondition() const {
    return true;
}

void CfdpManagerRulesTester::Cfdp__SendClass2__action() {
    ASSERT_NO_FATAL_FAILURE(this->sendFile(Class::CLASS_2));
}

bool CfdpManagerRulesTester::Cfdp__ReceiveClass1__precondition() const {
    return true;
}

void CfdpManagerRulesTester::Cfdp__ReceiveClass1__action() {
    ASSERT_NO_FATAL_FAILURE(this->receiveFile(Class::CLASS_1));
}

bool CfdpManagerRulesTester::Cfdp__ReceiveClass2__precondition() const {
    return true;
}

void CfdpManagerRulesTester::Cfdp__ReceiveClass2__action() {
    ASSERT_NO_FATAL_FAILURE(this->receiveFile(Class::CLASS_2));
}

bool CfdpManagerRulesTester::Cfdp__Ping__precondition() const {
    return true;
}

void CfdpManagerRulesTester::Cfdp__Ping__action() {
    this->clearHistory();
    const U32 key = STest::Pick::any();
    this->invoke_to_pingIn(0, key);
    ASSERT_NO_FATAL_FAILURE(this->drain());
    ASSERT_from_pingOut_SIZE(1);
    ASSERT_from_pingOut(0, key);
    ASSERT_EVENTS_SIZE(0);
}

// ----------------------------------------------------------------------
// Tests
// ----------------------------------------------------------------------

TEST(CfdpManagerRules, Random) {
    REQUIREMENT("CFDP-001");
    REQUIREMENT("CFDP-002");
    REQUIREMENT("CFDP-003");
    REQUIREMENT("CFDP-004");
    REQUIREMENT("CFDP-005");
    STest::Random::seed();
    CfdpManagerRulesTester tester;
    tester.runRandomScenario(300);
}

}  // namespace Cfdp
}  // namespace Ccsds
}  // namespace Svc

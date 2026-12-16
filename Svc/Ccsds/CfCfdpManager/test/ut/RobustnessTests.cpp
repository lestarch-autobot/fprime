// ======================================================================
// \title  RobustnessTests.cpp
// \brief  Unit tests of CfCfdpManager against bad input, bad state and concurrent instances
// ======================================================================
#include <STest/Pick/Pick.hpp>
#include <Svc/Ccsds/CfCfdpManager/test/ut/Pair.hpp>
#include <cstdio>
#include <random>
#include <thread>

namespace Svc {
namespace Ccsds {
namespace Cfdp {

namespace {

//! Seeded source of U32 values
struct Random {
    explicit Random(U32 seed) : engine(seed) {}
    U32 operator()() { return static_cast<U32>(engine()); }
    std::mt19937 engine;
};

//! Two CfCfdpManager instances on one link, exchanging a Class 2 file each way
void exchange(const char* name, bool* completed) {
    ScratchDir scratch;
    NodeConfig configA;
    configA.localEid = UNIT_EID;
    configA.tmpDir = scratch.mkdir("a_tmp");
    NodeConfig configB;
    configB.localEid = PEER_EID;
    configB.tmpDir = scratch.mkdir("b_tmp");
    Unit nodeA(configA);
    Unit nodeB(configB);
    Link link(nodeA, nodeB);
    const std::string srcA = scratch.path(std::string(name) + "a.src");
    const std::string srcB = scratch.path(std::string(name) + "b.src");
    const std::string dstA = scratch.path(std::string(name) + "a.dst");
    const std::string dstB = scratch.path(std::string(name) + "b.dst");
    writeFile(srcA, 40000, 3);
    writeFile(srcB, 40000, 4);
    ASSERT_TRUE(nodeA.sendFile(0, PEER_EID, Class::CLASS_2, Keep::KEEP, srcA.c_str(), dstA.c_str()));
    ASSERT_TRUE(nodeB.sendFile(1, UNIT_EID, Class::CLASS_2, Keep::KEEP, srcB.c_str(), dstB.c_str()));
    for (U32 i = 0; i < 80; i++) {
        link.step();
        nodeA.clear();
        nodeB.clear();
    }
    *completed = sameContent(srcA, dstA) && sameContent(srcB, dstB);
}

}  // namespace

// ----------------------------------------------------------------------
// Engine not initialized (CFCFDP-042)
// ----------------------------------------------------------------------

TEST(EngineNotReady, CommandsFileInAndBuffersAreRejected) {
    Pair pair;
    pair.unitConfig.configure = false;
    pair.start();
    const std::string src = pair.src("a.src");
    const std::string dst = pair.scratch.path("a.dst");
    EXPECT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_1, Keep::KEEP, src.c_str(), dst.c_str()),
              Fw::CmdResponse::EXECUTION_ERROR);
    EXPECT_EQ(pair.unit->playbackCmd(0, PEER_EID, Class::CLASS_1, Keep::KEEP, pair.scratch.root().c_str(),
                                     pair.scratch.path("d").c_str()),
              Fw::CmdResponse::EXECUTION_ERROR);
    EXPECT_EQ(pair.unit->cancelCmd(0, 1, UNIT_EID), Fw::CmdResponse::EXECUTION_ERROR);
    EXPECT_EQ(pair.unit->resetCountersCmd(0), Fw::CmdResponse::EXECUTION_ERROR);
    EXPECT_EQ(pair.unit->n_EngineNotReady(), 4U);
    // every other command
    EXPECT_EQ(pair.unit->pollCmd(0, 0, PEER_EID, Class::CLASS_1, 1, pair.scratch.root().c_str(),
                                 pair.scratch.path("d").c_str()),
              Fw::CmdResponse::EXECUTION_ERROR);
    EXPECT_EQ(pair.unit->stopPollCmd(0, 0), Fw::CmdResponse::EXECUTION_ERROR);
    EXPECT_EQ(pair.unit->flowCmd(0, Flow::FROZEN), Fw::CmdResponse::EXECUTION_ERROR);
    EXPECT_EQ(pair.unit->suspendResumeCmd(0, 1, UNIT_EID, SuspendResume::SUSPEND), Fw::CmdResponse::EXECUTION_ERROR);
    EXPECT_EQ(pair.unit->abandonCmd(0, 1, UNIT_EID), Fw::CmdResponse::EXECUTION_ERROR);
    EXPECT_EQ(pair.unit->n_EngineNotReady(), 9U);
    EXPECT_EQ(pair.unit->fileIn(src.c_str(), dst.c_str()).get_status(), Svc::SendFileStatus::STATUS_INVALID);
    EXPECT_EQ(pair.unit->n_EngineNotReady(), 10U);
    EXPECT_EQ(pair.unit->fileDone().size(), 0U);
    // the event tells the three kinds of request apart
    ASSERT_EQ(pair.unit->ev_EngineNotReady().size(), 10U);
    for (U32 i = 0; i < 10; i++) {
        EXPECT_EQ(pair.unit->ev_EngineNotReady().at(i).kind, (i == 3)   ? CfNotReadyRequest::RESET_COUNTERS
                                                             : (i == 9) ? CfNotReadyRequest::FILE_IN
                                                                        : CfNotReadyRequest::COMMAND)
            << i;
    }

    // a PDU from the peer is returned and has no effect
    pair.peerSends(src, dst, Class::CLASS_1);
    pair.steps(10);
    EXPECT_FALSE(fileExists(dst));
    EXPECT_TRUE(pair.unit->outbox.empty());
    EXPECT_TRUE(pair.link->fromA.empty());
    EXPECT_EQ(pair.unit->ev_RxFileTransferCompleted().size(), 0U);
    // it is reported as a dropped buffer, and every refused command still has its event
    EXPECT_EQ(pair.unit->n_EngineNotReady(), 10U);
    ASSERT_GE(pair.unit->ev_RxBufferDropped().size(), 1U);
    for (U32 i = 0; i < pair.unit->ev_RxBufferDropped().size(); i++) {
        EXPECT_EQ(pair.unit->ev_RxBufferDropped().at(i).reason, CfRxDropReason::ENGINE_NOT_READY);
        EXPECT_EQ(pair.unit->ev_RxBufferDropped().at(i).channelId, 0U);
    }
    EXPECT_EQ(pair.unit->resetCountersCmd(0), Fw::CmdResponse::EXECUTION_ERROR);
    EXPECT_EQ(pair.unit->n_EngineNotReady(), 11U);
}

// ----------------------------------------------------------------------
// Arbitrary received buffers (CFCFDP-013)
// ----------------------------------------------------------------------

//! Mutate one PDU of the corpus
Pdu mutated(const std::vector<Pdu>& corpus, Random& random) {
    Pdu pdu = corpus[random() % corpus.size()];
    pdu.channel = static_cast<U8>(random() % NumChannels);
    const U32 mode = random() % 9;
    const size_t header = PduField::headerSize(pdu);
    if ((mode >= 1) && (mode <= 4)) {
        const U32 changes = 1 + (random() % 4);
        for (U32 j = 0; j < changes; j++) {
            size_t at = random() % pdu.bytes.size();
            if ((mode == 2) && (pdu.bytes.size() > header)) {
                // the fields right after the header: directive code, offsets, sizes
                at = header + (random() % std::min<size_t>(pdu.bytes.size() - header, 24));
            }
            const U32 kind = random() % 4;
            pdu.bytes[at] = (kind == 0)   ? static_cast<U8>(0xFF)
                            : (kind == 1) ? static_cast<U8>(0)
                            : (kind == 2) ? static_cast<U8>(pdu.bytes[at] ^ (1U << (random() % 8)))
                                          : static_cast<U8>(random());
        }
    } else if (((mode == 5) || (mode == 6)) && (pdu.bytes.size() > header)) {
        // shorter, or longer with random octets up to the largest PDU, with a matching length field
        const size_t size = (mode == 5) ? (header + (random() % (pdu.bytes.size() - header + 1)))
                                        : (header + (random() % (MaxPduSize - header + 1)));
        const size_t before = pdu.bytes.size();
        pdu.bytes.resize(size);
        for (size_t j = before; j < size; j++) {
            pdu.bytes[j] = static_cast<U8>(random());
        }
        pdu.bytes[1] = static_cast<U8>((size - header) >> 8);
        pdu.bytes[2] = static_cast<U8>(size - header);
    } else if ((mode == 7) && (pdu.bytes.size() > (header + 6))) {
        // directive code and offsets at and near the largest values
        for (size_t j = header; j < (header + 6); j++) {
            pdu.bytes[j] = ((random() % 2) == 0) ? static_cast<U8>(0xFF) : static_cast<U8>(random());
        }
    } else if (mode == 8) {
        pdu.bytes.resize(random() % 48);
        for (U8& octet : pdu.bytes) {
            octet = static_cast<U8>(random());
        }
    }
    return pdu;
}

void fuzzReceive(U32 seed);

TEST(FuzzReceive, MutatedPdusRaiseNoAssertion) {
    const U32 seed = STest::Pick::any();
    fuzzReceive(seed);
}

TEST(FuzzReceive, SeedThatEndsASendWhileAnotherWithItsSequenceNumberWaits) {
    // With this seed a send ended while a send with the same sequence number waited on the pending
    // queue; the engine then asserted in CF_CFDP_SendMd. A change of the order of the random draws of
    // fuzzReceive voids this test: no shorter sequence of events was found that reaches the state.
    fuzzReceive(1474329122U);
}

void fuzzReceive(U32 seed) {
    constexpr U32 BUFFERS = 100000;
    // to standard error, which is not buffered: the seed of a run that ends in an assertion is kept
    std::fprintf(stderr, "[   INFO   ] FuzzReceive seed %u\n", seed);
    ::testing::Test::RecordProperty("seed", std::to_string(seed));
    Random random(seed);

    // Every PDU type the unit receives, as CfdpManager emits them over a lossy link: a Class 2 and
    // a Class 1 reception, and the answers to a Class 2 send, with sequence numbers 1 to 3
    std::vector<Pdu> corpus;
    {
        Pair pair;
        pair.unitConfig.maxPdusPerCycle = 2;
        pair.peerConfig.maxPdusPerCycle = 2;
        pair.unitConfig.rxDir = pair.scratch.mkdir("rx");
        pair.start();
        const std::string src = pair.src("a.src", 5000);
        U32 n = 0;
        pair.link->filter = [&n](LinkDirection, Pdu&) {
            n++;
            return (n % 5) != 3;
        };
        // relative destinations, which the fuzzed unit stores in its rx_dir; the Class 1 file is one
        // File Data PDU, so that a reception of it can complete in the mutated stream
        const std::string small = pair.src("small.src", 400);
        pair.peerSends(src, "a2.dst", Class::CLASS_2);
        pair.peerSends(small, "a1.dst", Class::CLASS_1);
        ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_2, Keep::KEEP, src.c_str(),
                                         pair.scratch.path("b.dst").c_str()),
                  Fw::CmdResponse::OK);
        pair.steps(80);
        corpus = pair.link->fromB;
        const auto has = [&corpus](bool fileData, U8 directive) { return count(corpus, fileData, directive) > 0; };
        ASSERT_TRUE(has(true, 0) && has(false, PduField::METADATA) && has(false, PduField::EOF_PDU) &&
                    has(false, PduField::FIN) && has(false, PduField::ACK) && has(false, PduField::NAK));
    }

    ScratchDir scratch;
    NodeConfig config;
    config.localEid = UNIT_EID;
    config.tmpDir = scratch.mkdir("tmp");
    config.rxDir = scratch.mkdir("rx");
    config.ackLimit = 2;
    config.nackLimit = 2;
    config.inactivityTimer = 10;
    Unit unit(config);
    const std::string src = scratch.path("s.src");
    writeFile(src, 5000);
    U32 queued = 0;
    U32 receptions = 0;
    U32 stored = 0;
    for (U32 i = 0; i < BUFFERS; i++) {
        stored += static_cast<U32>(unit.ev_RxFileTransferCompleted().size());
        unit.clear();
        unit.outbox.clear();
        if ((i % 97) == 0) {
            // sends with the sequence numbers of the corpus, so its ACK, NAK and FIN PDUs find them
            unit.setNextSequenceNumber(1 + (random() % 3));
            const Fw::CmdResponse response = unit.sendFileCmd(static_cast<U8>(random() % NumChannels), PEER_EID,
                                                              ((random() % 2) == 0) ? Class::CLASS_2 : Class::CLASS_1,
                                                              Keep::KEEP, src.c_str(), scratch.path("s.dst").c_str());
            queued += (response == Fw::CmdResponse::OK) ? 1 : 0;
        }
        if ((random() % 7) == 0) {
            // ground commands between the buffers, on the transactions the corpus opens
            const U8 channel = static_cast<U8>(random() % NumChannels);
            const TransactionSeq seq = 1 + (random() % 3);
            const EntityId eid = ((random() % 2) == 0) ? PEER_EID : UNIT_EID;
            switch (random() % 4) {
                case 0:
                    (void)unit.cancelCmd(channel, seq, eid);
                    break;
                case 1:
                    (void)unit.abandonCmd(channel, seq, eid);
                    break;
                case 2:
                    (void)unit.suspendResumeCmd(channel, seq, eid, SuspendResume::SUSPEND);
                    break;
                default:
                    (void)unit.suspendResumeCmd(channel, seq, eid, SuspendResume::RESUME);
                    break;
            }
            stored += static_cast<U32>(unit.ev_RxFileTransferCompleted().size());
            unit.clear();
        }
        const Pdu pdu = mutated(corpus, random);
        unit.receive(pdu, random() % 3);
        ASSERT_FALSE(::testing::Test::HasFatalFailure()) << "buffer " << i << " of seed " << seed;
        if ((random() % 3) == 0) {
            unit.setTestTime(Fw::Time(TimeBase::TB_NONE, 1000 + i, 0));
            unit.cycle();
            receptions += (unit.telemetry(0).get_queueRx() + unit.telemetry(1).get_queueRx()) > 0 ? 1 : 0;
        }
    }
    // the input reached transactions in both directions
    EXPECT_GT(queued, BUFFERS / 400) << "seed " << seed;
    EXPECT_GT(receptions, BUFFERS / 400) << "seed " << seed;
    // and receptions were stored: the write, checksum and move of a file ran on mutated input
    EXPECT_GT(stored, 0U) << "seed " << seed;

    // every transaction ends, and the unit then transfers a file in each direction
    for (U8 channel = 0; channel < NumChannels; channel++) {
        for (TransactionSeq seq = 1; seq <= 3; seq++) {
            // one left suspended by the commands above is not run by the engine
            (void)unit.suspendResumeCmd(channel, seq, PEER_EID, SuspendResume::RESUME);
            (void)unit.suspendResumeCmd(channel, seq, UNIT_EID, SuspendResume::RESUME);
        }
    }
    for (U32 i = 0; i < 60; i++) {
        unit.clear();
        unit.cycle();
    }
    unit.outbox.clear();
    for (U8 channel = 0; channel < NumChannels; channel++) {
        EXPECT_EQ(unit.telemetry(channel).get_queueRx(), 0U) << "seed " << seed;
        EXPECT_EQ(unit.telemetry(channel).get_queueTxActive(), 0U) << "seed " << seed;
    }
    EXPECT_EQ(countEntries(config.tmpDir), 0U) << "seed " << seed;
    EXPECT_EQ(unit.unaccountedChunkLists(), 0U) << "seed " << seed;
    NodeConfig peerConfig;
    peerConfig.localEid = PEER_EID;
    peerConfig.tmpDir = scratch.mkdir("peer_tmp");
    CfdpManagerTester peer(peerConfig);
    peer.setNextSequenceNumber(1000);
    unit.setNextSequenceNumber(1000);
    Link link(unit, peer);
    const std::string received = config.rxDir + "/after.dst";
    const std::string sent = scratch.path("after.dst");
    ASSERT_TRUE(peer.sendFile(0, UNIT_EID, Class::CLASS_2, Keep::KEEP, src.c_str(), received.c_str()));
    ASSERT_EQ(unit.sendFileCmd(1, PEER_EID, Class::CLASS_2, Keep::KEEP, src.c_str(), sent.c_str()),
              Fw::CmdResponse::OK);
    for (U32 i = 0; i < 40; i++) {
        link.step();
        unit.clear();
    }
    EXPECT_TRUE(sameContent(src, received)) << "seed " << seed;
    EXPECT_TRUE(sameContent(src, sent)) << "seed " << seed;
}

// One PDU of each kind that reached an engine assertion before the shim guarded it

TEST(FuzzReceive, FileDataOffsetAtTheLargestValueFailsTheReception) {
    for (const Class::T cfdpClass : {Class::CLASS_1, Class::CLASS_2}) {
        Pair pair;
        pair.peerConfig.maxPdusPerCycle = 1;
        pair.start();
        const std::string src = pair.src("a.src", 5000);
        const std::string dst = pair.scratch.path("a.dst");
        pair.peerSends(src, dst, cfdpClass);
        Pdu fileData;
        const bool found = pair.link->run(10, [&]() {
            for (const Pdu& pdu : pair.link->fromB) {
                if (PduField::isFileData(pdu)) {
                    fileData = pdu;
                    return true;
                }
            }
            return false;
        });
        ASSERT_TRUE(found);
        const size_t header = PduField::headerSize(fileData);
        for (U32 value : {0xFFFFFFFFU, 0xFFFFFFFEU, 0x80000000U, 0x7FFFFFFFU}) {
            for (size_t j = 0; j < 4; j++) {
                fileData.bytes[header + j] = static_cast<U8>(value >> (8 * (3 - j)));
            }
            pair.unit->receive(fileData);
        }
        pair.steps(30);
        EXPECT_FALSE(sameContent(src, dst)) << "the file was written at a wrong offset";
        EXPECT_GE(pair.unit->telemetry(0).get_faultFileSeek() + pair.unit->telemetry(0).get_faultFileWrite(), 1U);
        EXPECT_EQ(pair.unit->ev_RxFileTransferCompleted().size(), 0U);
    }
}

namespace {

//! NAK from PEER_EID for transaction `seq` of UNIT_EID that requests the Metadata PDU (segment 0 to 0)
Pdu nakForMetadata(TransactionSeq seq) {
    Pdu pdu;
    pdu.channel = 0;
    pdu.bytes = {0x28,
                 0x00,
                 0x11,
                 0x00,
                 static_cast<U8>(UNIT_EID),
                 static_cast<U8>(seq),
                 static_cast<U8>(PEER_EID),
                 0x08,
                 0,
                 0,
                 0,
                 0,
                 0,
                 0,
                 0,
                 0,
                 0,
                 0,
                 0,
                 0,
                 0,
                 0,
                 0,
                 0};
    return pdu;
}

//! FIN from PEER_EID for transaction `seq` of UNIT_EID, file complete
Pdu fin(TransactionSeq seq) {
    Pdu pdu;
    pdu.channel = 0;
    pdu.bytes = {0x28, 0x00, 0x02, 0x00, static_cast<U8>(UNIT_EID), static_cast<U8>(seq), static_cast<U8>(PEER_EID),
                 0x05, 0x02};
    return pdu;
}

//! A unit that has sent the first `cycles` cycles of a Class 2 file
struct Sender {
    Pair pair;
    TransactionSeq seq = 0;
    explicit Sender(U32 cycles, U32 maxPdusPerCycle = 64) {
        pair.unitConfig.maxPdusPerCycle = maxPdusPerCycle;
        pair.unitConfig.inactivityTimer = 10;
        pair.start();
        const std::string src = pair.src("a.src", 9000);
        EXPECT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_2, Keep::KEEP, src.c_str(),
                                         pair.scratch.path("a.dst").c_str()),
                  Fw::CmdResponse::OK);
        seq = pair.unit->ev_TxFileQueued().at(0).transactionSeq;
        cycle(cycles);
    }
    void cycle(U32 cycles) {
        for (U32 i = 0; i < cycles; i++) {
            pair.unit->cycle();
        }
    }
};

}  // namespace

TEST(FuzzReceive, EndOfASendLeavesTheMetadataOfAnotherSendToBeSent) {
    Pair pair;
    pair.start();
    // send A waits for the peer, which hears nothing yet
    const std::string asrc = pair.src("a.src", 9000);
    ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_2, Keep::KEEP, asrc.c_str(),
                                     pair.scratch.path("a.dst").c_str()),
              Fw::CmdResponse::OK);
    const TransactionSeq aseq = pair.unit->ev_TxFileQueued().at(0).transactionSeq;
    for (U32 i = 0; i < 12; i++) {
        pair.unit->cycle();
    }
    // send B starts and has no buffer for its Metadata PDU
    pair.unit->failAllocation = true;
    const std::string bsrc = pair.src("b.src", 2000);
    const std::string bdst = pair.scratch.path("b.dst");
    ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_1, Keep::KEEP, bsrc.c_str(), bdst.c_str()),
              Fw::CmdResponse::OK);
    for (U32 i = 0; i < 3; i++) {
        pair.unit->cycle();
    }
    // A ends: B keeps its Metadata request
    pair.unit->outbox.clear();
    ASSERT_EQ(pair.unit->abandonCmd(0, aseq, UNIT_EID), Fw::CmdResponse::OK);
    pair.unit->failAllocation = false;
    pair.steps(40);
    EXPECT_GE(count(pair.link->fromA, false, PduField::METADATA), 1U);
    EXPECT_TRUE(sameContent(bsrc, bdst)) << "the peer stored B";
}

TEST(FuzzReceive, EndOfASendLeavesASendWithItsSequenceNumber) {
    // after the sequence counter wraps two sends of a channel may have one number
    {
        // the second has started: it keeps its Metadata request when the first ends
        Pair pair;
        pair.start();
        pair.unit->setNextSequenceNumber(1);
        const std::string asrc = pair.src("a.src", 3000);
        ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_2, Keep::KEEP, asrc.c_str(),
                                         pair.scratch.path("a.dst").c_str()),
                  Fw::CmdResponse::OK);
        pair.unit->cycle();
        pair.unit->cycle();
        pair.unit->setNextSequenceNumber(1);
        const std::string bsrc = pair.src("b.src", 2000);
        const std::string bdst = pair.scratch.path("b.dst");
        ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_1, Keep::KEEP, bsrc.c_str(), bdst.c_str()),
                  Fw::CmdResponse::OK);
        pair.unit->cycle();
        ASSERT_EQ(pair.unit->telemetry(0).get_queueTxActive(), 2U);
        pair.unit->outbox.clear();
        ASSERT_EQ(pair.unit->abandonCmd(0, 1, UNIT_EID), Fw::CmdResponse::OK);
        for (U32 i = 0; i < 12; i++) {
            pair.unit->cycle();
        }
        EXPECT_EQ(count(pair.unit->outbox, false, PduField::METADATA), 1U) << "of the second send";
        EXPECT_EQ(pair.unit->ev_TxFileTransferCompleted().size(), 1U);
    }
    for (U32 before = 1; before <= 5; before++) {
        // the second fails its setup in a cycle in which the first may end: it is reported, and the
        // channel keeps its count of commanded sends
        SCOPED_TRACE(before);
        Pair pair;
        pair.start();
        pair.unit->setNextSequenceNumber(1);
        ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_1, Keep::KEEP, pair.src("a.src", 400).c_str(),
                                         pair.scratch.path("a.dst").c_str()),
                  Fw::CmdResponse::OK);
        for (U32 i = 0; i < before; i++) {
            pair.unit->cycle();
        }
        pair.unit->setNextSequenceNumber(1);
        ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_1, Keep::KEEP, pair.scratch.path("none.src").c_str(),
                                         pair.scratch.path("b.dst").c_str()),
                  Fw::CmdResponse::OK);
        for (U32 i = 0; i < 30; i++) {
            pair.unit->cycle();
        }
        EXPECT_EQ(pair.unit->ev_TxFileTransferFailed().size(), 1U);
        U32 accepted = 0;
        const std::string src = pair.src("c.src", 10);
        for (U32 i = 0; i < 10; i++) {
            accepted += (pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_1, Keep::KEEP, src.c_str(),
                                                pair.scratch.path("c.dst").c_str()) == Fw::CmdResponse::OK)
                            ? 1
                            : 0;
        }
        EXPECT_EQ(accepted, 10U);
    }
}

TEST(FuzzReceive, NakForMetadataAroundTheEndOfASend) {
    // FIN, then the NAK 0 to 3 cycles later; FIN sent 0 to 4 cycles into the send
    for (U32 before = 0; before <= 4; before++) {
        for (U32 between = 0; between <= 3; between++) {
            Sender sender(before);
            sender.pair.unit->receive(fin(sender.seq));
            sender.cycle(between);
            sender.pair.unit->receive(nakForMetadata(sender.seq));
            sender.cycle(30);
            EXPECT_EQ(sender.pair.unit->telemetry(0).get_queueTxActive(), 0U) << before << " " << between;
        }
    }
    // NAK first, then FIN in the same cycle
    {
        Sender sender(3, 1);
        sender.pair.unit->receive(nakForMetadata(sender.seq));
        sender.pair.unit->receive(fin(sender.seq));
        sender.cycle(30);
        EXPECT_EQ(sender.pair.unit->telemetry(0).get_queueTxActive(), 0U);
    }
    // NAK, then a cancel command, an abandon command, the inactivity limit
    {
        Sender sender(3, 1);
        sender.pair.unit->receive(nakForMetadata(sender.seq));
        EXPECT_EQ(sender.pair.unit->cancelCmd(0, sender.seq, UNIT_EID), Fw::CmdResponse::OK);
        sender.cycle(30);
        EXPECT_EQ(sender.pair.unit->ev_TxFileTransferFailed().size(), 1U);
    }
    {
        Sender sender(3, 1);
        sender.pair.unit->receive(nakForMetadata(sender.seq));
        EXPECT_EQ(sender.pair.unit->abandonCmd(0, sender.seq, UNIT_EID), Fw::CmdResponse::OK);
        sender.cycle(30);
        EXPECT_EQ(sender.pair.unit->ev_TxFileTransferFailed().size(), 1U);
    }
    {
        Sender sender(0, 1);
        for (U32 i = 0; i < 60; i++) {
            sender.pair.unit->receive(nakForMetadata(sender.seq));
            sender.pair.unit->cycle();
            sender.pair.unit->clear();
        }
    }
}

TEST(FuzzReceive, NakForMetadataAfterANominalSend) {
    for (U32 extra = 0; extra <= 3; extra++) {
        Pair pair;
        pair.start();
        const std::string src = pair.src("a.src");
        const std::string dst = pair.scratch.path("a.dst");
        ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_2, Keep::KEEP, src.c_str(), dst.c_str()),
                  Fw::CmdResponse::OK);
        const TransactionSeq seq = pair.unit->ev_TxFileQueued().at(0).transactionSeq;
        ASSERT_TRUE(pair.link->run(60, [&]() { return count(pair.link->fromB, false, PduField::FIN) > 0; }));
        for (U32 i = 0; i < extra; i++) {
            pair.unit->cycle();
        }
        pair.unit->receive(nakForMetadata(seq));
        pair.steps(20);
        EXPECT_TRUE(sameContent(src, dst));
        EXPECT_EQ(pair.unit->ev_TxFileTransferCompleted().size(), 1U) << extra;
        EXPECT_EQ(pair.unit->ev_TxFileTransferFailed().size(), 0U) << extra;
    }
}

TEST(FuzzReceive, DirectiveForASendThatHasNotStarted) {
    for (U32 kind = 0; kind < 2; kind++) {
        Pair pair;
        pair.start();
        const std::string src = pair.src("a.src");
        ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_2, Keep::KEEP, src.c_str(),
                                         pair.scratch.path("a.dst").c_str()),
                  Fw::CmdResponse::OK);
        const TransactionSeq seq = pair.unit->ev_TxFileQueued().at(0).transactionSeq;
        pair.unit->receive((kind == 0) ? fin(seq) : nakForMetadata(seq));
        for (U32 i = 0; i < 30; i++) {
            pair.unit->cycle();
        }
        // the peer cannot know a send that has sent nothing: neither PDU reaches it, and it starts
        ASSERT_EQ(pair.unit->ev_RxBufferDropped().size(), 1U) << kind;
        EXPECT_EQ(pair.unit->ev_RxBufferDropped().at(0).reason, CfRxDropReason::SEND_NOT_STARTED) << kind;
        EXPECT_EQ(pair.unit->ev_TxFileTransferFailed().size(), 0U) << kind;
        EXPECT_EQ(count(pair.unit->outbox, false, PduField::METADATA), 1U) << kind;
        EXPECT_EQ(pair.unit->telemetry(0).get_queueTxActive(), 1U) << kind;
    }
}

TEST(FuzzReceive, FinForASendQueuedBeforeAChangeOfTheLocalEntityIsDropped) {
    Pair pair;
    // the first send takes several cycles; it is Class 1 and needs no PDU of the peer
    pair.unitConfig.maxPdusPerCycle = 1;
    pair.start();
    const std::string first = pair.src("a.src", 5000);
    const std::string second = pair.src("b.src");
    ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_1, Keep::KEEP, first.c_str(),
                                     pair.scratch.path("a.dst").c_str()),
              Fw::CmdResponse::OK);
    ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_1, Keep::KEEP, second.c_str(),
                                     pair.scratch.path("b.dst").c_str()),
              Fw::CmdResponse::OK);
    const TransactionSeq seq = pair.unit->ev_TxFileQueued().at(1).transactionSeq;
    // the pending send keeps the entity ID it was queued under
    ASSERT_EQ(pair.unit->setLocalEid(77), Fw::CmdResponse::OK);
    pair.unit->cycle();
    pair.unit->clear();
    pair.unit->receive(fin(seq));
    ASSERT_EQ(pair.unit->ev_RxBufferDropped().size(), 1U);
    EXPECT_EQ(pair.unit->ev_RxBufferDropped().at(0).reason, CfRxDropReason::SEND_NOT_STARTED);
    // and the send takes place
    pair.steps(60);
    EXPECT_EQ(pair.unit->ev_TxFileTransferFailed().size(), 0U);
    EXPECT_EQ(pair.unit->ev_TxFileTransferCompleted().size(), 2U);
    EXPECT_TRUE(sameContent(second, pair.scratch.path("b.dst")));
}

TEST(FuzzReceive, PendingSendIsLookedUpOnTheChannelOfThePduUnlessTheSourceIsLocal) {
    Pair pair;
    pair.unitConfig.maxPdusPerCycle = 1;
    pair.start();
    const std::string first = pair.src("a.src", 5000);
    const std::string second = pair.src("b.src");
    ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_1, Keep::KEEP, first.c_str(),
                                     pair.scratch.path("a.dst").c_str()),
              Fw::CmdResponse::OK);
    ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_1, Keep::KEEP, second.c_str(),
                                     pair.scratch.path("b.dst").c_str()),
              Fw::CmdResponse::OK);
    const TransactionSeq seq = pair.unit->ev_TxFileQueued().at(1).transactionSeq;
    // source is the local entity: the send pending on channel 0 is found from channel 1
    Pdu finished = fin(seq);
    finished.channel = 1;
    pair.unit->receive(finished);
    ASSERT_EQ(pair.unit->ev_RxBufferDropped().size(), 1U);
    EXPECT_EQ(pair.unit->ev_RxBufferDropped().at(0).reason, CfRxDropReason::SEND_NOT_STARTED);

    // the entity ID changes; the pending send keeps the old one, which is now that of another entity
    ASSERT_EQ(pair.unit->setLocalEid(77), Fw::CmdResponse::OK);
    pair.unit->cycle();
    pair.unit->clear();
    // File Data from the former entity ID to the new one, with the sequence number of the pending send
    Pdu data;
    data.bytes = {0x30, 0x00, 0x05, 0x00, static_cast<U8>(UNIT_EID), static_cast<U8>(seq), 77, 0, 0, 0, 0, 0xAA};
    data.channel = 0;
    pair.unit->receive(data);
    ASSERT_EQ(pair.unit->ev_RxBufferDropped().size(), 1U) << "on the channel of the pending send";
    EXPECT_EQ(pair.unit->ev_RxBufferDropped().at(0).reason, CfRxDropReason::SEND_NOT_STARTED);
    data.channel = 1;
    pair.unit->receive(data);
    EXPECT_EQ(pair.unit->ev_RxBufferDropped().size(), 1U) << "on the other channel it starts a reception";
    pair.unit->cycle();
    EXPECT_EQ(pair.unit->telemetry(1).get_queueRx(), 1U);
}

TEST(FuzzReceive, FinForASendQueuedBehindAnotherIsDropped) {
    Pair pair;
    pair.start();
    const std::string first = pair.src("a.src", 5000);
    const std::string second = pair.src("b.src");
    ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_2, Keep::KEEP, first.c_str(),
                                     pair.scratch.path("a.dst").c_str()),
              Fw::CmdResponse::OK);
    ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_1, Keep::KEEP, second.c_str(),
                                     pair.scratch.path("b.dst").c_str()),
              Fw::CmdResponse::OK);
    const TransactionSeq seq = pair.unit->ev_TxFileQueued().at(1).transactionSeq;
    pair.unit->receive(fin(seq));
    ASSERT_EQ(pair.unit->ev_RxBufferDropped().size(), 1U);
    EXPECT_EQ(pair.unit->ev_RxBufferDropped().at(0).reason, CfRxDropReason::SEND_NOT_STARTED);
    pair.steps(60);
    EXPECT_EQ(pair.unit->ev_TxFileTransferFailed().size(), 0U);
    EXPECT_EQ(pair.unit->ev_TxFileTransferCompleted().size(), 2U);
    EXPECT_TRUE(sameContent(first, pair.scratch.path("a.dst")));
    EXPECT_TRUE(sameContent(second, pair.scratch.path("b.dst")));
}

TEST(Instances, QueueNoDeeperThanTheReserveAsserts) {
    EXPECT_DEATH(
        {
            Fw::MallocAllocator allocator;
            CfCfdpManager component("shallow");
            component.init(4, 8);
            component.configure(allocator, 2);
        },
        // the assertion of configure() on the queue depth, which is its argument
        "CfCfdpManager\\.cpp:[0-9]+\" 4");
}

// ----------------------------------------------------------------------
// Transaction ended before it started
// ----------------------------------------------------------------------

TEST(Control, CanceledPendingSendReportsCancelNotFilestore) {
    Pair pair;
    pair.start();
    ASSERT_EQ(pair.unit->flowCmd(0, Flow::FROZEN), Fw::CmdResponse::OK);
    const std::string src = pair.src("a.src");
    ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_2, Keep::KEEP, src.c_str(),
                                     pair.scratch.path("a.dst").c_str()),
              Fw::CmdResponse::OK);
    ASSERT_EQ(pair.unit->ev_TxFileQueued().size(), 1U);
    const U32 seq = pair.unit->ev_TxFileQueued().at(0).transactionSeq;
    ASSERT_EQ(pair.unit->cancelCmd(0, seq, UNIT_EID), Fw::CmdResponse::OK);
    // the send waits, canceled, through cycles: it stays canceled
    pair.steps(3);
    ASSERT_EQ(pair.unit->flowCmd(0, Flow::NOT_FROZEN), Fw::CmdResponse::OK);
    pair.steps(10);
    ASSERT_EQ(pair.unit->ev_TxFileTransferFailed().size(), 1U);
    EXPECT_EQ(pair.unit->ev_TxFileTransferFailed().at(0).conditionCode, 15) << "cancel request received";
    EXPECT_EQ(pair.unit->ev_TxFileTransferCompleted().size(), 0U);
    EXPECT_TRUE(fileExists(src));
    EXPECT_FALSE(fileExists(pair.scratch.path("a.dst")));
}

// ----------------------------------------------------------------------
// Instances on separate threads
// ----------------------------------------------------------------------

TEST(Instances, FourInstancesOnTwoThreadsTransferConcurrently) {
    bool first = false;
    bool second = false;
    std::thread other([&second]() { exchange("t", &second); });
    exchange("m", &first);
    other.join();
    EXPECT_TRUE(first);
    EXPECT_TRUE(second);
}

// An instance with static storage is destroyed after main() returns, when function-local statics of the
// component and of the framework may already be gone. A deployment calls cleanup() and deinit() before it
// exits (SDD 3.3); the destructor then has nothing left to do and the process must exit 0.
TEST(Instances, StaticInstanceIsCleanedUpAtExit) {
    EXPECT_EXIT(
        {
            static Fw::MallocAllocator allocator;
            static CfCfdpManager component("staticCfCfdpManager");
            component.init(5, 7);
            component.configure(allocator, 2);
            component.cleanup();
            component.deinit();
            std::exit(0);
        },
        ::testing::ExitedWithCode(0), "");
}

// ----------------------------------------------------------------------
// The engine reuses the history of an ended transaction
// ----------------------------------------------------------------------

TEST(HistoryReuse, TransfersSucceedAfterMoreFailedTransactionsThanHistories) {
    // CfCfdpEngineCfg.h gives each channel 256 histories
    constexpr U32 FAILED = 300;
    Pair pair;
    pair.unitConfig.inactivityTimer = 8;
    pair.start();
    const std::string src = pair.src("a.src");
    pair.unit->cycle();
    const U16 free = pair.unit->telemetry(0).get_queueFree();
    for (U32 i = 0; i < FAILED; i++) {
        pair.unit->clear();
        ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, ((i % 2) == 0) ? Class::CLASS_2 : Class::CLASS_1, Keep::KEEP,
                                         src.c_str(), pair.scratch.path("failed.dst").c_str()),
                  Fw::CmdResponse::OK)
            << i;
        const TransactionSeq seq = pair.unit->ev_TxFileQueued().at(0).transactionSeq;
        ASSERT_EQ(pair.unit->cancelCmd(0, seq, UNIT_EID), Fw::CmdResponse::OK) << i;
        // until the engine has let go of the transaction
        for (U32 j = 0; j < 12; j++) {
            pair.unit->cycle();
        }
        ASSERT_EQ(pair.unit->ev_TxFileTransferFailed().size(), 1U) << i;
        ASSERT_EQ(pair.unit->telemetry(0).get_queueFree(), free) << i;
        pair.unit->outbox.clear();
    }
    pair.unit->clear();
    pair.unit->outbox.clear();
    for (const Class::T cfdpClass : {Class::CLASS_1, Class::CLASS_2}) {
        const std::string name = (cfdpClass == Class::CLASS_1) ? "c1" : "c2";
        const std::string sent = pair.scratch.path(name + "_sent.dst");
        const std::string received = pair.scratch.path(name + "_received.dst");
        pair.unit->clear();
        ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, cfdpClass, Keep::KEEP, src.c_str(), sent.c_str()),
                  Fw::CmdResponse::OK);
        pair.peerSends(src, received, cfdpClass);
        pair.steps(20);
        EXPECT_TRUE(sameContent(src, sent));
        EXPECT_TRUE(sameContent(src, received));
        EXPECT_EQ(pair.unit->ev_TxFileTransferCompleted().size(), 1U);
        EXPECT_EQ(pair.unit->ev_RxFileTransferCompleted().size(), 1U);
        EXPECT_EQ(pair.unit->ev_TxFileTransferFailed().size(), 0U);
        EXPECT_EQ(pair.unit->ev_RxFileTransferFailed().size(), 0U);
    }
}

TEST(HistoryReuse, ReceptionsStartedBetweenTwoCyclesTakeNoStatusOfFailedSends) {
    Pair pair;
    pair.start();
    const std::string src = pair.src("a.src", 100);
    // more sends canceled before they start than the channel has histories
    for (U32 i = 0; i < 260; i++) {
        pair.unit->clear();
        ASSERT_EQ(pair.unit->flowCmd(0, Flow::FROZEN), Fw::CmdResponse::OK);
        ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_1, Keep::KEEP, src.c_str(),
                                         pair.scratch.path("canceled.dst").c_str()),
                  Fw::CmdResponse::OK);
        ASSERT_EQ(pair.unit->cancelCmd(0, pair.unit->ev_TxFileQueued().at(0).transactionSeq, UNIT_EID),
                  Fw::CmdResponse::OK);
        ASSERT_EQ(pair.unit->flowCmd(0, Flow::NOT_FROZEN), Fw::CmdResponse::OK);
        for (U32 step = 0; (step < 20) && (pair.unit->ev_TxFileTransferFailed().size() == 0U); step++) {
            pair.steps(1);
        }
        ASSERT_EQ(pair.unit->ev_TxFileTransferFailed().size(), 1U) << i;
    }
    // the engine keeps no history of a send that did not start: each went back to the free histories
    // with its status
    pair.steps(2 * pair.unitConfig.ackTimer + 3);
    pair.unit->clear();
    pair.peer->forget();
    // the PDUs of as many sends of the peer as the unit receives at once (MaxSimultaneousRx) are kept back, then given
    // to the unit with no cycle between
    constexpr U32 RECEPTIONS = MaxSimultaneousRx;
    pair.link->filter = [](LinkDirection, Pdu&) { return false; };
    const size_t before = pair.link->fromB.size();
    for (U32 i = 0; i < RECEPTIONS; i++) {
        const std::string name = std::to_string(i);
        pair.peerSends(pair.src(name + ".src", 300), pair.scratch.path(name + ".dst"), Class::CLASS_1, 0);
    }
    pair.steps(40);
    ASSERT_EQ(count(pair.link->fromB, false, PduField::EOF_PDU), RECEPTIONS);
    const std::vector<Pdu> kept(pair.link->fromB.begin() + static_cast<std::ptrdiff_t>(before), pair.link->fromB.end());
    for (const bool metadata : {true, false}) {
        for (const Pdu& pdu : kept) {
            if ((!PduField::isFileData(pdu) && (PduField::directive(pdu) == PduField::METADATA)) == metadata) {
                pair.unit->receive(pdu);
            }
        }
    }
    pair.steps(2 * pair.unitConfig.ackTimer + 10);
    EXPECT_EQ(pair.unit->ev_RxFileTransferCompleted().size(), RECEPTIONS);
    for (U32 i = 0; i < RECEPTIONS; i++) {
        const std::string name = std::to_string(i);
        EXPECT_TRUE(sameContent(pair.scratch.path(name + ".src"), pair.scratch.path(name + ".dst"))) << i;
    }
}

// A playback and a poll start their sends in the same engine function (CF_CFDP_ProcessPlaybackDirectory)
static void playbackFileStartedInTheCycleThatRecyclesAFailedSendIsSent(const U8 channel) {
    // more completed sends than the channel has histories: none is free, and a transaction takes the
    // history the engine returned last
    constexpr U32 COMPLETED = 260;
    Pair pair;
    pair.start();
    const std::string src = pair.src("a.src", 100);
    // the oldest histories the engine keeps are of sends that ended in error: the sends that take them,
    // once no history is free, complete
    constexpr U32 CANCELED = 5;
    for (U32 i = 0; i < CANCELED; i++) {
        pair.unit->clear();
        pair.peer->forget();
        pair.link->filter = [](LinkDirection, Pdu&) { return false; };
        ASSERT_EQ(pair.unit->sendFileCmd(channel, PEER_EID, Class::CLASS_2, Keep::KEEP, src.c_str(),
                                         pair.scratch.path("canceled.dst").c_str()),
                  Fw::CmdResponse::OK);
        pair.steps(2);
        ASSERT_EQ(pair.unit->cancelCmd(channel, pair.unit->ev_TxFileQueued().at(0).transactionSeq, UNIT_EID),
                  Fw::CmdResponse::OK);
        pair.steps(40);
        ASSERT_EQ(pair.unit->ev_TxFileTransferFailed().size(), 1U);
        ASSERT_EQ(pair.unit->telemetry(channel).get_queueTxActive(), 0U);
    }
    ASSERT_EQ(pair.unit->telemetry(channel).get_queueHistory(), CANCELED);
    pair.link->filter = nullptr;
    for (U32 i = 0; i < COMPLETED; i++) {
        pair.unit->clear();
        pair.peer->forget();
        ASSERT_EQ(pair.unit->sendFileCmd(channel, PEER_EID, Class::CLASS_1, Keep::KEEP, src.c_str(),
                                         pair.scratch.path("a.dst").c_str()),
                  Fw::CmdResponse::OK)
            << i;
        for (U32 step = 0; (step < 20) && (pair.unit->ev_TxFileTransferCompleted().size() == 0U); step++) {
            pair.steps(1);
        }
        ASSERT_EQ(pair.unit->ev_TxFileTransferFailed().size(), 0U) << i;
        ASSERT_EQ(pair.unit->ev_TxFileTransferCompleted().size(), 1U) << i;
    }
    pair.steps(2 * pair.unitConfig.ackTimer + 3);
    ASSERT_EQ(pair.unit->telemetry(channel).get_queueHistory(), 256U);
    pair.unit->clear();
    pair.peer->forget();
    // the setup of this send fails in the cycle in which the playback starts its file
    const std::string dir = pair.scratch.mkdir("pb_src");
    const std::string dstDir = pair.scratch.mkdir("pb_dst");
    writeFile(dir + "/one", 300);
    ASSERT_EQ(pair.unit->sendFileCmd(channel, PEER_EID, Class::CLASS_1, Keep::KEEP,
                                     pair.scratch.path("missing").c_str(), pair.scratch.path("missing.dst").c_str()),
              Fw::CmdResponse::OK);
    ASSERT_EQ(pair.unit->playbackCmd(channel, PEER_EID, Class::CLASS_1, Keep::KEEP, dir.c_str(), dstDir.c_str()),
              Fw::CmdResponse::OK);
    pair.steps(30);
    ASSERT_EQ(pair.unit->ev_TxFileTransferFailed().size(), 1U);
    EXPECT_STREQ(pair.unit->ev_TxFileTransferFailed().at(0).srcFile.toChar(), pair.scratch.path("missing").c_str());
    ASSERT_EQ(pair.unit->ev_TxFileTransferCompleted().size(), 1U);
    EXPECT_TRUE(sameContent(dir + "/one", dstDir + "/one"));
}

TEST(HistoryReuse, PlaybackFileStartedInTheCycleThatRecyclesAFailedSendIsSent) {
    for (U8 channel = 0; channel < 2; channel++) {
        SCOPED_TRACE(channel);
        playbackFileStartedInTheCycleThatRecyclesAFailedSendIsSent(channel);
    }
}

}  // namespace Cfdp
}  // namespace Ccsds
}  // namespace Svc

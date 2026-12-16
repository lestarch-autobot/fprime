// ======================================================================
// \title  CfCfdpManagerTestMain.cpp
// \brief  Unit tests of CfCfdpManager
// ======================================================================
#include <STest/Random/Random.hpp>
#include <Svc/Ccsds/CfCfdpManager/test/ut/CfCfdpManagerTester.hpp>
#include <Svc/Ccsds/CfCfdpManager/test/ut/CfdpManagerTester.hpp>
#include <Svc/Ccsds/CfCfdpManager/test/ut/Link.hpp>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <memory>

namespace Svc {
namespace Ccsds {
namespace Cfdp {

namespace {

constexpr EntityId NEW_EID = 42;
constexpr EntityId OLD_EID = 43;

NodeConfig configFor(EntityId eid, const ScratchDir& scratch) {
    NodeConfig config;
    config.localEid = eid;
    config.tmpDir = scratch.root();
    return config;
}

//! Transfer one file from `sender` to `receiver` over a clean link and check the stored file
void transferAndCheck(Node& sender,
                      Node& receiver,
                      const ScratchDir& scratch,
                      Class cfdpClass,
                      FwSizeType size,
                      const char* name) {
    const std::string src = scratch.path(std::string(name) + ".src");
    const std::string dst = scratch.path(std::string(name) + ".dst");
    writeFile(src, size);
    Link link(sender, receiver);
    ASSERT_TRUE(sender.sendFile(0, receiver.eid(), cfdpClass, Keep::KEEP, src.c_str(), dst.c_str()));
    bool exists = false;
    const bool done = link.run(60, [&]() { return fileExists(dst); });
    ASSERT_TRUE(done) << "file stored at the destination";
    // let the close-out PDUs pass
    for (U32 i = 0; i < 10; i++) {
        link.step();
    }
    bool srcExists = false;
    EXPECT_EQ(readFile(dst, exists), readFile(src, srcExists));
    EXPECT_TRUE(exists && srcExists);
}

}  // namespace

TEST(Interoperation, NewSendsClass1ToOld) {
    ScratchDir scratch;
    CfCfdpManagerTester newNode(configFor(NEW_EID, scratch));
    CfdpManagerTester oldNode(configFor(OLD_EID, scratch));
    transferAndCheck(newNode, oldNode, scratch, Class::CLASS_1, 3000, "c1");
}

TEST(Interoperation, NewSendsClass2ToOld) {
    ScratchDir scratch;
    CfCfdpManagerTester newNode(configFor(NEW_EID, scratch));
    CfdpManagerTester oldNode(configFor(OLD_EID, scratch));
    transferAndCheck(newNode, oldNode, scratch, Class::CLASS_2, 3000, "c2");
}

TEST(Interoperation, OldSendsClass1ToNew) {
    ScratchDir scratch;
    CfCfdpManagerTester newNode(configFor(NEW_EID, scratch));
    CfdpManagerTester oldNode(configFor(OLD_EID, scratch));
    transferAndCheck(oldNode, newNode, scratch, Class::CLASS_1, 3000, "c1");
}

TEST(Interoperation, OldSendsClass2ToNew) {
    ScratchDir scratch;
    CfCfdpManagerTester newNode(configFor(NEW_EID, scratch));
    CfdpManagerTester oldNode(configFor(OLD_EID, scratch));
    transferAndCheck(oldNode, newNode, scratch, Class::CLASS_2, 3000, "c2");
}

// ----------------------------------------------------------------------
// Reference transfers (SDD Table 7): the same transfer on CfdpManager and on CfCfdpManager
// ----------------------------------------------------------------------

namespace {

//! One reference transfer
struct Reference {
    Class cfdpClass = Class::CLASS_2;
    FwSizeType fileSize = 3000;
    EntityId unitEid = NEW_EID;  //!< entity of the unit compared
    EntityId peerEid = OLD_EID;
    U32 steps = 60;
    TransactionSeq seqNum = 1;
    //! Destination in a directory that does not exist
    bool unstorable = false;
    //! The unit has an rx_dir, which the destination is outside of
    bool outsideRxDir = false;
    //! Remove NAK PDUs of CfdpManager before comparing (PostInactivitySendRetries, SDD section 7)
    bool dropOldNaks = false;
    //! Link filter; the unit compared is always node A
    std::function<Link::Filter(Node& unit, Node& peer)> makeFilter;
    //! Called before each step with the step number
    std::function<void(U32 step, Node& unit, Node& peer, const Link& link)> onStep;
};

NodeConfig referenceConfig(EntityId eid, const ScratchDir& scratch) {
    NodeConfig config = configFor(eid, scratch);
    config.maxPdusPerCycle = 1;
    config.ackTimer = 3;
    config.ackLimit = 2;
    config.nackLimit = 10;
    config.inactivityTimer = 10;
    return config;
}

//! What one run of a reference transfer produced
struct Recording {
    std::vector<Pdu> unitPdus;
    std::vector<Pdu> peerPdus;  //!< as emitted, before the link filter
    bool stored = false;
    std::vector<U8> storedContent;
};

template <class UnitTester>
Recording runReference(const Reference& reference, bool unitSends, const ScratchDir& scratch) {
    Recording recording;
    const std::string src = scratch.path("ref.src");
    const std::string dst = scratch.path(reference.unstorable ? "no/such/ref.dst" : "ref.dst");
    (void)::remove(dst.c_str());
    writeFile(src, reference.fileSize);
    {
        NodeConfig unitConfig = referenceConfig(reference.unitEid, scratch);
        if (reference.outsideRxDir) {
            // both runs of a comparison share the scratch directory
            unitConfig.rxDir = scratch.path("rx");
            (void)::mkdir(unitConfig.rxDir.c_str(), 0700);
        }
        UnitTester unit(unitConfig);
        CfdpManagerTester peer(referenceConfig(reference.peerEid, scratch));
        Link link(unit, peer);
        if (reference.makeFilter) {
            link.filter = reference.makeFilter(unit, peer);
        }
        unit.setNextSequenceNumber(reference.seqNum);
        peer.setNextSequenceNumber(reference.seqNum);
        Node& sender = unitSends ? static_cast<Node&>(unit) : static_cast<Node&>(peer);
        Node& receiver = unitSends ? static_cast<Node&>(peer) : static_cast<Node&>(unit);
        EXPECT_TRUE(sender.sendFile(0, receiver.eid(), reference.cfdpClass, Keep::KEEP, src.c_str(), dst.c_str()));
        for (U32 step = 0; step < reference.steps; step++) {
            if (reference.onStep) {
                reference.onStep(step, unit, peer, link);
            }
            link.step();
        }
        recording.unitPdus = link.fromA;
        recording.peerPdus = link.fromB;
        if (::getenv("CFCFDP_UT_TRACE") != nullptr) {
            for (const Pdu& pdu : link.fromA) {
                ::printf("  unit step %u: %.60s\n", pdu.step, PduField::hex(pdu).c_str());
            }
            for (const Pdu& pdu : link.fromB) {
                ::printf("  peer step %u: %.60s\n", pdu.step, PduField::hex(pdu).c_str());
            }
        }
    }
    recording.storedContent = readFile(dst, recording.stored);
    return recording;
}

//! Rewrite the SDD Table 6 fields of a CfdpManager PDU to the values CfCfdpManager emits.
//! Table6.* tests pin the values on both sides; here they are set aside so that every
//! other octet is compared.
Pdu table6(const Pdu& original, bool fromOld) {
    Pdu pdu = original;
    const FwSizeType header = PduField::headerSize(pdu);
    if (PduField::isFileData(pdu) || (pdu.bytes.size() < (header + 2))) {
        return pdu;
    }
    const U8 directive = pdu.bytes[header];
    const bool class2 = (pdu.bytes[0] & 0x04) == 0;
    if ((directive == PduField::METADATA) && class2 && fromOld) {
        // row 1: closure requested
        pdu.bytes[header + 1] &= static_cast<U8>(~0x40U);
    } else if ((directive == PduField::ACK) && ((pdu.bytes[header + 1] >> 4) == PduField::EOF_PDU) && fromOld) {
        // row 2: directive subtype of ACK of EOF
        pdu.bytes[header + 1] &= 0xF0;
    } else if ((directive == PduField::ACK) && ((pdu.bytes[header + 1] >> 4) == PduField::FIN)) {
        // row 5: transaction status and header transmission mode of ACK of FIN
        pdu.bytes[header + 2] &= 0xFC;
        pdu.bytes[0] &= static_cast<U8>(~0x04U);
    } else if ((directive == PduField::FIN) && ((pdu.bytes[header + 1] >> 4) != 0) && fromOld) {
        // row 4: delivery code after a checksum failure
        if ((pdu.bytes[header + 1] >> 4) == 5) {
            pdu.bytes[header + 1] &= static_cast<U8>(~0x04U);
        }
        // row 3: fault location entity ID in the fewest octets
        const FwSizeType tlv = header + 2;
        if ((pdu.bytes.size() >= (tlv + 2)) && (pdu.bytes[tlv] == 0x06) &&
            (pdu.bytes.size() == (tlv + 2 + pdu.bytes[tlv + 1]))) {
            U8 length = pdu.bytes[tlv + 1];
            while ((length > 1) && (pdu.bytes[tlv + 2] == 0)) {
                pdu.bytes.erase(pdu.bytes.begin() + static_cast<std::ptrdiff_t>(tlv + 2));
                length--;
            }
            pdu.bytes[tlv + 1] = length;
            const FwSizeType dataLength = pdu.bytes.size() - header;
            pdu.bytes[1] = static_cast<U8>(dataLength >> 8);
            pdu.bytes[2] = static_cast<U8>(dataLength & 0xFF);
        }
    } else {
        // identical
    }
    return pdu;
}

//! The PDUs to compare: Table 6 fields set aside, and a PDU repeated in a row counted once,
//! since the cycle on which a PDU is emitted or repeated is not compared
std::vector<Pdu> comparable(const std::vector<Pdu>& pdus, bool fromOld, bool dropNaks) {
    std::vector<Pdu> result;
    for (const Pdu& original : pdus) {
        const Pdu pdu = table6(original, fromOld);
        if (dropNaks && (PduField::directive(pdu) == PduField::NAK)) {
            continue;
        }
        if (result.empty() || (result.back().bytes != pdu.bytes) || (result.back().channel != pdu.channel)) {
            result.push_back(pdu);
        }
    }
    return result;
}

//! Compare the PDUs of a reference transfer octet by octet, in order
void compareReference(const Reference& reference,
                      bool unitSends,
                      bool expectStored,
                      Recording* newRecording = nullptr,
                      Recording* oldRecording = nullptr) {
    ScratchDir scratch;
    const Recording oldRun = runReference<CfdpManagerTester>(reference, unitSends, scratch);
    const Recording newRun = runReference<CfCfdpManagerTester>(reference, unitSends, scratch);
    const std::vector<Pdu> oldPdus = comparable(oldRun.unitPdus, true, reference.dropOldNaks);
    const std::vector<Pdu> newPdus = comparable(newRun.unitPdus, false, false);
    if (unitSends || (reference.cfdpClass == Class::CLASS_2)) {
        ASSERT_FALSE(oldPdus.empty());
    }
    EXPECT_EQ(newPdus.size(), oldPdus.size());
    const size_t count = std::min(newPdus.size(), oldPdus.size());
    for (size_t i = 0; i < count; i++) {
        EXPECT_TRUE(newPdus[i].bytes == oldPdus[i].bytes)
            << "PDU " << i << "\n  CfdpManager:   " << PduField::hex(oldPdus[i])
            << "\n  CfCfdpManager: " << PduField::hex(newPdus[i]);
        EXPECT_EQ(newPdus[i].channel, oldPdus[i].channel);
    }
    for (size_t i = count; i < oldPdus.size(); i++) {
        ADD_FAILURE() << "only CfdpManager PDU " << i << ": " << PduField::hex(oldPdus[i]);
    }
    for (size_t i = count; i < newPdus.size(); i++) {
        ADD_FAILURE() << "only CfCfdpManager PDU " << i << ": " << PduField::hex(newPdus[i]);
    }
    EXPECT_EQ(oldRun.stored, expectStored);
    EXPECT_EQ(newRun.stored, expectStored);
    EXPECT_TRUE(newRun.storedContent == oldRun.storedContent);
    if (newRecording != nullptr) {
        *newRecording = newRun;
    }
    if (oldRecording != nullptr) {
        *oldRecording = oldRun;
    }
}

//! Number of PDUs of a file directive in a recording
U32 directiveCount(const std::vector<Pdu>& pdus, U8 directive) {
    U32 n = 0;
    for (const Pdu& pdu : pdus) {
        n += (!PduField::isFileData(pdu) && (PduField::directive(pdu) == directive)) ? 1 : 0;
    }
    return n;
}

//! Number of File Data PDUs in a recording
U32 fileDataPdus(const std::vector<Pdu>& pdus) {
    U32 n = 0;
    for (const Pdu& pdu : pdus) {
        n += PduField::isFileData(pdu) ? 1 : 0;
    }
    return n;
}

//! Drop the n-th (from 0) PDU of the given kind in one direction, once
Link::Filter dropNth(LinkDirection direction, bool fileData, U8 directive, U32 n) {
    auto seen = std::make_shared<U32>(0);
    return [=](LinkDirection d, Pdu& pdu) {
        if ((d != direction) || (PduField::isFileData(pdu) != fileData) ||
            (!fileData && (PduField::directive(pdu) != directive))) {
            return true;
        }
        return (*seen)++ != n;
    };
}

}  // namespace

TEST(Reference, R1SenderClass1) {
    Reference reference;
    reference.cfdpClass = Class::CLASS_1;
    compareReference(reference, true, true);
}

TEST(Reference, R2SenderClass2) {
    Reference reference;
    compareReference(reference, true, true);
}

TEST(Reference, R3SenderClass2Nak) {
    Reference reference;
    reference.fileSize = 5000;
    reference.makeFilter = [](Node&, Node&) {
        // two separate segments missing
        const Link::Filter first = dropNth(LinkDirection::A_TO_B, true, 0, 1);
        const Link::Filter second = dropNth(LinkDirection::A_TO_B, true, 0, 3);
        return [first, second](LinkDirection d, Pdu& pdu) {
            const bool keepFirst = first(d, pdu);
            const bool keepSecond = second(d, pdu);
            return keepFirst && keepSecond;
        };
    };
    Recording newRun;
    Recording oldRun;
    compareReference(reference, true, true, &newRun, &oldRun);
    // the scenario took place: the peer asked for the segments, and each unit sent them again
    for (const Recording* run : {&newRun, &oldRun}) {
        EXPECT_GE(directiveCount(run->peerPdus, PduField::NAK), 1U);
        EXPECT_GE(fileDataPdus(run->unitPdus), 5000U / 981U + 1U + 2U);
    }
}

TEST(Reference, R5ReceiverClass1) {
    Reference reference;
    reference.cfdpClass = Class::CLASS_1;
    compareReference(reference, false, true);
}

TEST(Reference, R6ReceiverClass2) {
    Reference reference;
    compareReference(reference, false, true);
}

TEST(Reference, R7ReceiverClass2Nak) {
    Reference reference;
    reference.makeFilter = [](Node&, Node&) { return dropNth(LinkDirection::B_TO_A, true, 0, 1); };
    Recording newRun;
    Recording oldRun;
    compareReference(reference, false, true, &newRun, &oldRun);
    // the scenario took place: each unit asked for the segment, and the peer sent it again
    for (const Recording* run : {&newRun, &oldRun}) {
        EXPECT_GE(directiveCount(run->unitPdus, PduField::NAK), 1U);
        EXPECT_EQ(fileDataPdus(run->peerPdus), 3000U / 981U + 1U + 1U);
    }
}

TEST(Reference, R8ReceiverClass2BadChecksum) {
    Reference reference;
    reference.makeFilter = [](Node&, Node&) {
        return [](LinkDirection d, Pdu& pdu) {
            if ((d == LinkDirection::B_TO_A) && (PduField::directive(pdu) == PduField::EOF_PDU)) {
                // checksum follows the directive code and condition code octets
                pdu.bytes[PduField::headerSize(pdu) + 2] ^= 0xFF;
            }
            return true;
        };
    };
    compareReference(reference, false, false);
}

TEST(Reference, R10SenderClass2NoResponse) {
    Reference reference;
    reference.makeFilter = [](Node&, Node&) {
        return [](LinkDirection d, Pdu&) { return d == LinkDirection::A_TO_B; };
    };
    Recording newRun;
    Recording oldRun;
    compareReference(reference, true, true, &newRun, &oldRun);
    // the scenario took place: the peer answered, nothing reached the unit, and each unit sent
    // its EOF again; the comparison counts a PDU repeated in a row once
    for (const Recording* run : {&newRun, &oldRun}) {
        EXPECT_GE(directiveCount(run->peerPdus, PduField::ACK), 1U);
        EXPECT_GE(directiveCount(run->unitPdus, PduField::EOF_PDU), 2U);
        EXPECT_EQ(directiveCount(run->unitPdus, PduField::ACK), 0U) << "no FIN reached the unit";
    }
}

TEST(Reference, R11ReceiverClass2Inactivity) {
    Reference reference;
    reference.dropOldNaks = true;
    reference.makeFilter = [](Node&, Node&) {
        auto count = std::make_shared<U32>(0);
        return [count](LinkDirection d, Pdu&) { return (d == LinkDirection::A_TO_B) || ((*count)++ < 2); };
    };
    compareReference(reference, false, false);
}

TEST(Reference, R12ReceiverClass2MetadataLast) {
    Reference reference;
    reference.makeFilter = [](Node&, Node&) { return dropNth(LinkDirection::B_TO_A, false, PduField::METADATA, 0); };
    Recording newRun;
    Recording oldRun;
    compareReference(reference, false, true, &newRun, &oldRun);
    // the scenario took place: each unit asked for the Metadata, and the peer sent it again
    for (const Recording* run : {&newRun, &oldRun}) {
        EXPECT_GE(directiveCount(run->unitPdus, PduField::NAK), 1U);
        EXPECT_EQ(directiveCount(run->peerPdus, PduField::METADATA), 2U);
    }
}

TEST(Reference, R4SenderClass2Cancel) {
    // The engine ends a cancelled send without an EOF (SDD section 7, other differences), so
    // the PDUs are compared up to the cancel and the close-out of each is checked on its own.
    Reference reference;
    auto cancelled = std::make_shared<bool>(false);
    reference.onStep = [cancelled](U32, Node& unit, Node&, const Link& link) {
        // Metadata and two File Data PDUs sent
        if (!*cancelled && (link.fromA.size() == 3)) {
            *cancelled = true;
            EXPECT_TRUE(unit.cancel(0, 1, NEW_EID));
        }
    };
    ScratchDir scratch;
    const Recording oldRun = runReference<CfdpManagerTester>(reference, true, scratch);
    *cancelled = false;
    const Recording newRun = runReference<CfCfdpManagerTester>(reference, true, scratch);
    // at least one ACK of FIN from each
    ASSERT_GE(oldRun.unitPdus.size(), 5U);
    ASSERT_GE(newRun.unitPdus.size(), 4U);
    for (size_t i = 0; i < 3; i++) {
        EXPECT_TRUE(table6(oldRun.unitPdus[i], true).bytes == newRun.unitPdus[i].bytes) << "PDU " << i;
    }
    // CfdpManager: EOF with condition code cancel request received (15), then ACK of FIN only
    EXPECT_EQ(PduField::directive(oldRun.unitPdus[3]), PduField::EOF_PDU);
    EXPECT_EQ(oldRun.unitPdus[3].bytes[PduField::headerSize(oldRun.unitPdus[3]) + 1] >> 4, 15);
    for (size_t i = 4; i < oldRun.unitPdus.size(); i++) {
        EXPECT_EQ(PduField::directive(oldRun.unitPdus[i]), PduField::ACK) << "PDU " << i;
    }
    // CfCfdpManager: no more File Data and no EOF, then ACK of FIN only
    for (size_t i = 3; i < newRun.unitPdus.size(); i++) {
        EXPECT_EQ(PduField::directive(newRun.unitPdus[i]), PduField::ACK) << "PDU " << i;
    }
    EXPECT_FALSE(oldRun.stored);
    EXPECT_FALSE(newRun.stored);
}

TEST(Reference, R13SenderClass2FinRepeated) {
    Reference reference;
    reference.makeFilter = [](Node&, Node&) {
        auto repeated = std::make_shared<bool>(false);
        return [repeated](LinkDirection d, Pdu& pdu) {
            // withhold the first ACK of FIN so that the peer sends its FIN again
            if ((d == LinkDirection::A_TO_B) && !*repeated && (PduField::directive(pdu) == PduField::ACK) &&
                ((pdu.bytes[PduField::headerSize(pdu) + 1] >> 4) == PduField::FIN)) {
                *repeated = true;
                return false;
            }
            return true;
        };
    };
    Recording newRun;
    Recording oldRun;
    compareReference(reference, true, true, &newRun, &oldRun);
    // the scenario took place: the peer sent its FIN again, and each unit acknowledged both
    for (const Recording* run : {&newRun, &oldRun}) {
        EXPECT_GE(directiveCount(run->peerPdus, PduField::FIN), 2U);
        EXPECT_GE(directiveCount(run->unitPdus, PduField::ACK), 2U);
    }
}

TEST(Reference, R9IdentifierWidths) {
    // entity IDs and sequence numbers at each encoded width boundary
    const U32 values[] = {255, 256, 65535, 65536, 0xFFFFFF, 0x1000000};
    for (const U32 value : values) {
        SCOPED_TRACE(value);
        Reference reference;
        reference.fileSize = 100;
        reference.unitEid = value;
        reference.peerEid = value + 7;
        reference.seqNum = value;
        compareReference(reference, true, true);
        compareReference(reference, false, true);
        reference.unitEid = 3;
        compareReference(reference, true, true);
        compareReference(reference, false, true);
    }
}

// ----------------------------------------------------------------------
// SDD Table 6: each field value that differs, pinned on both implementations
// ----------------------------------------------------------------------

namespace {

//! Octet `offset` after the header of each directive PDU of the given kind; for an ACK,
//! `acked` selects the directive acknowledged
std::vector<Pdu> directives(const std::vector<Pdu>& pdus, U8 directive, U8 acked = 0) {
    std::vector<Pdu> result;
    for (const Pdu& pdu : pdus) {
        const FwSizeType header = PduField::headerSize(pdu);
        if (PduField::isFileData(pdu) || (PduField::directive(pdu) != directive) || (pdu.bytes.size() < (header + 3))) {
            continue;
        }
        if ((directive == PduField::ACK) && ((pdu.bytes[header + 1] >> 4) != acked)) {
            continue;
        }
        result.push_back(pdu);
    }
    return result;
}

U8 after(const Pdu& pdu, FwSizeType offset) {
    return pdu.bytes.at(PduField::headerSize(pdu) + offset);
}

struct BothRuns {
    Recording oldRun;
    Recording newRun;
};

BothRuns runBoth(const Reference& reference, bool unitSends) {
    ScratchDir scratch;
    BothRuns runs;
    runs.oldRun = runReference<CfdpManagerTester>(reference, unitSends, scratch);
    runs.newRun = runReference<CfCfdpManagerTester>(reference, unitSends, scratch);
    return runs;
}

}  // namespace

TEST(Table6, AckOfEofDirectiveSubtype) {
    const BothRuns runs = runBoth(Reference(), false);
    const std::vector<Pdu> oldAcks = directives(runs.oldRun.unitPdus, PduField::ACK, PduField::EOF_PDU);
    const std::vector<Pdu> newAcks = directives(runs.newRun.unitPdus, PduField::ACK, PduField::EOF_PDU);
    ASSERT_EQ(oldAcks.size(), 1U);
    ASSERT_EQ(newAcks.size(), 1U);
    EXPECT_EQ(after(oldAcks[0], 1) & 0x0F, 1);
    EXPECT_EQ(after(newAcks[0], 1) & 0x0F, 0);
}

TEST(Table6, Class2MetadataClosureRequested) {
    const BothRuns runs = runBoth(Reference(), true);
    const std::vector<Pdu> oldMd = directives(runs.oldRun.unitPdus, PduField::METADATA);
    const std::vector<Pdu> newMd = directives(runs.newRun.unitPdus, PduField::METADATA);
    ASSERT_EQ(oldMd.size(), 1U);
    ASSERT_EQ(newMd.size(), 1U);
    EXPECT_EQ(after(oldMd[0], 1) & 0x40, 0x40);
    EXPECT_EQ(after(newMd[0], 1) & 0x40, 0);
    // Class 1 Metadata is the same on both and is compared whole by R1
}

TEST(Table6, FinAfterChecksumFailureDeliveryCodeAndFaultLocation) {
    Reference reference;
    reference.makeFilter = [](Node&, Node&) {
        return [](LinkDirection d, Pdu& pdu) {
            if ((d == LinkDirection::B_TO_A) && (PduField::directive(pdu) == PduField::EOF_PDU)) {
                pdu.bytes[PduField::headerSize(pdu) + 2] ^= 0xFF;
            }
            return true;
        };
    };
    const BothRuns runs = runBoth(reference, false);
    const std::vector<Pdu> oldFin = directives(runs.oldRun.unitPdus, PduField::FIN);
    const std::vector<Pdu> newFin = directives(runs.newRun.unitPdus, PduField::FIN);
    ASSERT_GE(oldFin.size(), 1U);
    ASSERT_GE(newFin.size(), 1U);
    // condition code 5: file checksum failure
    EXPECT_EQ(after(oldFin[0], 1) >> 4, 5);
    EXPECT_EQ(after(newFin[0], 1) >> 4, 5);
    // delivery code
    EXPECT_EQ(after(oldFin[0], 1) & 0x04, 0x04);
    EXPECT_EQ(after(newFin[0], 1) & 0x04, 0);
    // fault location TLV: type 6, then the length of the entity ID
    EXPECT_EQ(after(oldFin[0], 2), 0x06);
    EXPECT_EQ(after(newFin[0], 2), 0x06);
    EXPECT_EQ(after(oldFin[0], 3), sizeof(EntityId));
    EXPECT_EQ(after(newFin[0], 3), 1) << "entity 42 fits one octet";
    EXPECT_EQ(after(newFin[0], 4), NEW_EID);
}

TEST(Table6, FinOfAFileThatCannotBeStored) {
    Reference reference;
    reference.unstorable = true;
    const BothRuns runs = runBoth(reference, false);
    const std::vector<Pdu> oldFin = directives(runs.oldRun.unitPdus, PduField::FIN);
    const std::vector<Pdu> newFin = directives(runs.newRun.unitPdus, PduField::FIN);
    ASSERT_GE(oldFin.size(), 1U);
    ASSERT_GE(newFin.size(), 1U);
    // condition code 4, filestore rejection; delivery code; file status
    EXPECT_EQ(after(oldFin[0], 1), 0x44) << "delivery incomplete, file status discarded deliberately";
    EXPECT_EQ(after(newFin[0], 1), 0x41) << "delivery complete, file status filestore rejection";
    EXPECT_FALSE(runs.oldRun.stored);
    EXPECT_FALSE(runs.newRun.stored);
    // order: CfdpManager sends the FIN when it cannot open the file, before the EOF arrives; the engine
    // acknowledges the EOF and sends the FIN after
    const std::vector<Pdu> newAcks = directives(runs.newRun.unitPdus, PduField::ACK, PduField::EOF_PDU);
    ASSERT_GE(newAcks.size(), 1U);
    EXPECT_GT(newFin[0].step, newAcks[0].step);
    EXPECT_LT(oldFin[0].step, newAcks[0].step);
}

TEST(Table6, DestinationOutsideRxDirIsAnsweredWithFin) {
    Reference reference;
    reference.outsideRxDir = true;
    const BothRuns runs = runBoth(reference, false);
    EXPECT_EQ(runs.oldRun.unitPdus.size(), 0U) << "CfdpManager answers nothing";
    const std::vector<Pdu> newFin = directives(runs.newRun.unitPdus, PduField::FIN);
    ASSERT_GE(newFin.size(), 1U);
    EXPECT_EQ(after(newFin[0], 1), 0x45) << "filestore rejection, delivery incomplete, file status filestore rejection";
    EXPECT_FALSE(runs.oldRun.stored);
    EXPECT_FALSE(runs.newRun.stored);
}

TEST(Table6, AckOfFinTransactionStatusAndMode) {
    // R13: the first ACK of FIN is withheld, so a second is sent after the send has closed
    Reference reference;
    reference.makeFilter = [](Node&, Node&) {
        auto repeated = std::make_shared<bool>(false);
        return [repeated](LinkDirection d, Pdu& pdu) {
            if ((d == LinkDirection::A_TO_B) && !*repeated && (PduField::directive(pdu) == PduField::ACK) &&
                ((pdu.bytes[PduField::headerSize(pdu) + 1] >> 4) == PduField::FIN)) {
                *repeated = true;
                return false;
            }
            return true;
        };
    };
    const BothRuns runs = runBoth(reference, true);
    const std::vector<Pdu> oldAcks = directives(runs.oldRun.unitPdus, PduField::ACK, PduField::FIN);
    const std::vector<Pdu> newAcks = directives(runs.newRun.unitPdus, PduField::ACK, PduField::FIN);
    ASSERT_EQ(oldAcks.size(), 2U);
    ASSERT_EQ(newAcks.size(), 2U);
    for (const Pdu& ack : oldAcks) {
        EXPECT_EQ(after(ack, 2) & 0x03, 2) << "terminated";
        EXPECT_EQ(ack.bytes[0] & 0x04, 0) << "acknowledged mode";
    }
    // the first while the engine still holds the send open, the second after it closed
    EXPECT_EQ(after(newAcks[0], 2) & 0x03, 1) << "active";
    EXPECT_EQ(newAcks[0].bytes[0] & 0x04, 0) << "acknowledged mode";
    EXPECT_EQ(after(newAcks[1], 2) & 0x03, 2) << "terminated";
    EXPECT_EQ(newAcks[1].bytes[0] & 0x04, 0x04) << "unacknowledged mode";
}

// ----------------------------------------------------------------------
// Class 1 receptions beyond MaxSimultaneousRx (SDD section 7, other differences): the same
// recorded PDUs given to CfdpManager and to CfCfdpManager as receiver
// ----------------------------------------------------------------------

namespace {

struct Class1Corpus {
    std::vector<std::vector<Pdu>> files;  //!< PDUs of each file, in the order sent
    std::vector<std::string> src;
    std::vector<std::string> dst;
};

//! Class 1 files of 300 octets sent by a CfdpManager and recorded
void recordClass1(const ScratchDir& scratch, U32 count, Class1Corpus& corpus) {
    NodeConfig senderConfig = configFor(OLD_EID, scratch);
    senderConfig.maxPdusPerCycle = 100;
    CfdpManagerTester sender(senderConfig);
    for (U32 i = 0; i < count; i++) {
        const std::string src = scratch.path("s" + std::to_string(i));
        const std::string dst = scratch.path("d" + std::to_string(i));
        writeFile(src, 300, i + 1);
        ASSERT_TRUE(sender.sendFile(0, NEW_EID, Class::CLASS_1, Keep::KEEP, src.c_str(), dst.c_str()));
        for (U32 cycle = 0; cycle < 8; cycle++) {
            sender.cycle();
        }
        // Metadata, one File Data, EOF
        ASSERT_EQ(sender.outbox.size(), 3U);
        corpus.files.push_back(sender.outbox);
        sender.outbox.clear();
        corpus.src.push_back(src);
        corpus.dst.push_back(dst);
    }
}

//! Give the receiver `perGroup` files, then `cyclesPerGroup` cycles, and so on; the number stored whole
template <class Receiver>
U32 storedOf(const ScratchDir& scratch, const Class1Corpus& corpus, U32 ackTimer, U32 perGroup, U32 cyclesPerGroup) {
    const U32 files = static_cast<U32>(corpus.files.size());
    for (U32 i = 0; i < files; i++) {
        (void)::remove(corpus.dst[i].c_str());
    }
    NodeConfig config = configFor(NEW_EID, scratch);
    config.ackTimer = ackTimer;
    U32 stored = 0;
    {
        Receiver receiver(config);
        for (U32 i = 0; i < files; i += perGroup) {
            for (U32 j = i; (j < (i + perGroup)) && (j < files); j++) {
                for (const Pdu& pdu : corpus.files[j]) {
                    receiver.receive(pdu);
                }
            }
            for (U32 cycle = 0; cycle < cyclesPerGroup; cycle++) {
                receiver.cycle();
            }
        }
        for (U32 cycle = 0; cycle < 40; cycle++) {
            receiver.cycle();
        }
        EXPECT_EQ(receiver.buffersOutstanding, 0U);
    }
    for (U32 i = 0; i < files; i++) {
        bool existsSrc = false;
        bool existsDst = false;
        const std::vector<U8> src = readFile(corpus.src[i], existsSrc);
        const std::vector<U8> dst = readFile(corpus.dst[i], existsDst);
        stored += (existsSrc && existsDst && (src == dst)) ? 1 : 0;
    }
    return stored;
}

}  // namespace

TEST(RxCapacity, Class1FilesStoredByCfdpManagerAndByCfCfdpManager) {
    ScratchDir scratch;
    Class1Corpus corpus;
    recordClass1(scratch, 20, corpus);
    ASSERT_FALSE(::testing::Test::HasFatalFailure());
    struct Row {
        U32 ackTimer;
        U32 perGroup;
        U32 cyclesPerGroup;
        U32 oldStored;
        U32 newStored;
    };
    // Both hold a finished reception for twice ack_timer and count it against MaxSimultaneousRx (5);
    // CfdpManager ends a Class 1 reception when its EOF arrives, the CF engine over the cycles after
    // it. A change of these numbers is a change of the SDD table of differences.
    const Row rows[] = {
        {2, 1, 2, 20, 20},  // one file in two cycles: both store all
        {2, 1, 1, 20, 10},  // one file a cycle
        {2, 2, 1, 14, 5},
        {2, 3, 1, 10, 5},
        {2, 6, 1, 5, 5},  // more files than MaxSimultaneousRx between two cycles: both store five
        {1, 1, 1, 20, 14},
        {1, 3, 1, 17, 5},
        {3, 1, 1, 17, 10},  // CfdpManager loses files too
        // a reception holds its place 2 * ack_timer + 6 = 16 cycles: one file in three cycles is six in
        // 16, one too many; one in four is four
        {5, 1, 3, 20, 17},
        {5, 1, 4, 20, 20},
        {3, 1, 2, 20, 17},
        {3, 1, 3, 20, 20},
        // files in groups: a group of MaxSimultaneousRx is stored whole when 2 * ack_timer + 6 cycles follow it
        {2, 5, 9, 20, 10},
        {2, 5, 10, 20, 20},
    };
    for (const Row& row : rows) {
        SCOPED_TRACE(row.ackTimer);
        SCOPED_TRACE(row.perGroup);
        SCOPED_TRACE(row.cyclesPerGroup);
        EXPECT_EQ(storedOf<CfdpManagerTester>(scratch, corpus, row.ackTimer, row.perGroup, row.cyclesPerGroup),
                  row.oldStored);
        EXPECT_EQ(storedOf<CfCfdpManagerTester>(scratch, corpus, row.ackTimer, row.perGroup, row.cyclesPerGroup),
                  row.newStored);
    }
}

}  // namespace Cfdp
}  // namespace Ccsds
}  // namespace Svc

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    STest::Random::seed();
    return RUN_ALL_TESTS();
}

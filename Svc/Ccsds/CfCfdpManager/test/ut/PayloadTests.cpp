// ======================================================================
// \title  PayloadTests.cpp
// \brief  CfCfdpManager unit tests of event arguments, per-channel values, telemetry values,
//         port indices and transfer order
// ======================================================================
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#include <Svc/Ccsds/CfCfdpManager/test/ut/Pair.hpp>
#include <algorithm>
#include <climits>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace Svc {
namespace Ccsds {
namespace Cfdp {

namespace {

//! Directory of the open file descriptors of this process, on Linux and on macOS
const char* const OPEN_DESCRIPTORS = "/dev/fd";

Link::Filter unitIsNotHeard() {
    return [](LinkDirection d, Pdu&) { return d != LinkDirection::A_TO_B; };
}
Link::Filter nothingIsHeard() {
    return [](LinkDirection, Pdu&) { return false; };
}

U32 field(const Pdu& pdu, FwSizeType offset, FwSizeType length) {
    U32 value = 0;
    for (FwSizeType i = 0; i < length; i++) {
        value = (value << 8) | pdu.bytes.at(offset + i);
    }
    return value;
}
FwSizeType eidLength(const Pdu& pdu) {
    return ((pdu.bytes.at(3) >> 4) & 0x7U) + 1U;
}
FwSizeType seqLength(const Pdu& pdu) {
    return (pdu.bytes.at(3) & 0x7U) + 1U;
}
U32 seqOf(const Pdu& pdu) {
    return field(pdu, 4 + eidLength(pdu), seqLength(pdu));
}
U32 destOf(const Pdu& pdu) {
    return field(pdu, 4 + eidLength(pdu) + seqLength(pdu), eidLength(pdu));
}
//! true for an unacknowledged-mode (Class 1) PDU
bool unacknowledged(const Pdu& pdu) {
    return (pdu.bytes.at(0) & 0x04U) != 0;
}
//! Sequence numbers of the EOF PDUs of a channel, in the order first sent: the order the file data went out.
//! The engine starts a pending send (Metadata PDU) in the order queued and orders the file data by priority.
std::vector<U32> eofOrder(const std::vector<Pdu>& pdus, U8 channel) {
    std::vector<U32> order;
    for (const Pdu& pdu : pdus) {
        if ((pdu.channel == channel) && !PduField::isFileData(pdu) && (PduField::directive(pdu) == PduField::EOF_PDU) &&
            (std::find(order.begin(), order.end(), seqOf(pdu)) == order.end())) {
            order.push_back(seqOf(pdu));
        }
    }
    return order;
}
U32 countOn(const std::vector<Pdu>& pdus, U8 channel) {
    U32 n = 0;
    for (const Pdu& pdu : pdus) {
        n += (pdu.channel == channel) ? 1U : 0U;
    }
    return n;
}
std::string onlyEntry(const std::string& directory) {
    std::string found;
    DIR* const dir = ::opendir(directory.c_str());
    EXPECT_NE(dir, nullptr);
    if (dir != nullptr) {
        for (struct dirent* e = ::readdir(dir); e != nullptr; e = ::readdir(dir)) {
            const std::string name = e->d_name;
            if ((name != ".") && (name != "..")) {
                EXPECT_TRUE(found.empty());
                found = directory + "/" + name;
            }
        }
        (void)::closedir(dir);
    }
    return found;
}

}  // namespace

// ----------------------------------------------------------------------
// Event arguments (CFCFDP-023, 036)
// ----------------------------------------------------------------------

TEST(EventPayloads, FlowAndTransactionCommands) {
    Pair pair;
    pair.unitConfig.maxPdusPerCycle = 1;
    pair.start();
    Unit& unit = *pair.unit;
    const std::string src = pair.src("a.src", 9000);
    const std::string other = pair.src("b.src", 9000);
    ASSERT_EQ(
        unit.sendFileCmd(1, PEER_EID, Class::CLASS_2, Keep::KEEP, src.c_str(), pair.scratch.path("a.dst").c_str()),
        Fw::CmdResponse::OK);
    ASSERT_EQ(
        unit.sendFileCmd(1, PEER_EID, Class::CLASS_2, Keep::KEEP, other.c_str(), pair.scratch.path("b.dst").c_str()),
        Fw::CmdResponse::OK);
    ASSERT_EQ(unit.ev_TxFileQueued().size(), 2U);
    EXPECT_STREQ(unit.ev_TxFileQueued().at(0).sourceFileName.toChar(), src.c_str());
    EXPECT_STREQ(unit.ev_TxFileQueued().at(1).sourceFileName.toChar(), other.c_str());
    const TransactionSeq seq = unit.ev_TxFileQueued().at(0).transactionSeq;
    const TransactionSeq seq2 = unit.ev_TxFileQueued().at(1).transactionSeq;
    ASSERT_NE(seq, seq2);
    ASSERT_NE(seq, UNIT_EID);
    pair.steps(3);

    ASSERT_EQ(unit.flowCmd(1, Flow::FROZEN), Fw::CmdResponse::OK);
    ASSERT_EQ(unit.flowCmd(1, Flow::NOT_FROZEN), Fw::CmdResponse::OK);
    ASSERT_EQ(unit.ev_SetFlowState().size(), 2U);
    EXPECT_EQ(unit.ev_SetFlowState().at(0).channelId, 1U);
    EXPECT_EQ(unit.ev_SetFlowState().at(0).flowState, Flow::FROZEN);
    EXPECT_EQ(unit.ev_SetFlowState().at(1).channelId, 1U);
    EXPECT_EQ(unit.ev_SetFlowState().at(1).flowState, Flow::NOT_FROZEN);

    ASSERT_EQ(unit.suspendResumeCmd(1, seq, UNIT_EID, SuspendResume::SUSPEND), Fw::CmdResponse::OK);
    ASSERT_EQ(unit.ev_TransactionSuspended().size(), 1U);
    EXPECT_EQ(unit.ev_TransactionSuspended().at(0).transactionSeq, seq);
    EXPECT_EQ(unit.ev_TransactionSuspended().at(0).entityId, UNIT_EID);
    ASSERT_EQ(unit.suspendResumeCmd(1, seq, UNIT_EID, SuspendResume::RESUME), Fw::CmdResponse::OK);
    ASSERT_EQ(unit.ev_TransactionResumed().size(), 1U);
    EXPECT_EQ(unit.ev_TransactionResumed().at(0).transactionSeq, seq);
    EXPECT_EQ(unit.ev_TransactionResumed().at(0).entityId, UNIT_EID);
    ASSERT_EQ(unit.cancelCmd(1, seq, UNIT_EID), Fw::CmdResponse::OK);
    ASSERT_EQ(unit.ev_TransactionCanceled().size(), 1U);
    EXPECT_EQ(unit.ev_TransactionCanceled().at(0).transactionSeq, seq);
    EXPECT_EQ(unit.ev_TransactionCanceled().at(0).entityId, UNIT_EID);
    ASSERT_EQ(unit.abandonCmd(1, seq2, UNIT_EID), Fw::CmdResponse::OK);
    ASSERT_EQ(unit.ev_TransactionAbandoned().size(), 1U);
    EXPECT_EQ(unit.ev_TransactionAbandoned().at(0).transactionSeq, seq2);
    EXPECT_EQ(unit.ev_TransactionAbandoned().at(0).entityId, UNIT_EID);
    ASSERT_EQ(unit.cancelCmd(1, 77, 1234), Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EQ(unit.ev_TransactionNotFound().size(), 1U);
    EXPECT_EQ(unit.ev_TransactionNotFound().at(0).transactionSeq, 77U);
    EXPECT_EQ(unit.ev_TransactionNotFound().at(0).entityId, 1234U);
}

TEST(EventPayloads, PollPlaybackAndFileInRequests) {
    Pair pair;
    pair.start();
    Unit& unit = *pair.unit;
    const std::string srcDir = pair.scratch.mkdir("src");
    const std::string dstDir = pair.scratch.mkdir("dst");
    ASSERT_EQ(unit.pollCmd(1, 2, PEER_EID, Class::CLASS_1, 5, srcDir.c_str(), dstDir.c_str()), Fw::CmdResponse::OK);
    ASSERT_EQ(unit.ev_PollDirInitiated().size(), 1U);
    EXPECT_STREQ(unit.ev_PollDirInitiated().at(0).sourceDirectory.toChar(), srcDir.c_str());
    EXPECT_EQ(unit.ev_PollDirInitiated().at(0).pollId, 2U);
    ASSERT_EQ(unit.pollCmd(1, 2, PEER_EID, Class::CLASS_1, 5, srcDir.c_str(), dstDir.c_str()),
              Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EQ(unit.ev_PollDirBusy().size(), 1U);
    EXPECT_EQ(unit.ev_PollDirBusy().at(0).channelId, 1U);
    EXPECT_EQ(unit.ev_PollDirBusy().at(0).pollId, 2U);
    ASSERT_EQ(unit.stopPollCmd(1, 2), Fw::CmdResponse::OK);
    ASSERT_EQ(unit.ev_PollDirStopped().size(), 1U);
    EXPECT_EQ(unit.ev_PollDirStopped().at(0).channelId, 1U);
    EXPECT_EQ(unit.ev_PollDirStopped().at(0).pollId, 2U);
    ASSERT_EQ(unit.stopPollCmd(1, 2), Fw::CmdResponse::OK);
    ASSERT_EQ(unit.ev_PollDirNotActive().size(), 1U);
    EXPECT_EQ(unit.ev_PollDirNotActive().at(0).channelId, 1U);
    EXPECT_EQ(unit.ev_PollDirNotActive().at(0).pollId, 2U);
    ASSERT_EQ(unit.pollCmd(1, 2, PEER_EID, Class::CLASS_1, 0, srcDir.c_str(), dstDir.c_str()),
              Fw::CmdResponse::VALIDATION_ERROR);
    ASSERT_EQ(unit.ev_InvalidPollInterval().size(), 1U);
    EXPECT_EQ(unit.ev_InvalidPollInterval().at(0).interval, 0U);

    ASSERT_EQ(unit.playbackCmd(0, PEER_EID, Class::CLASS_1, Keep::KEEP, srcDir.c_str(), dstDir.c_str()),
              Fw::CmdResponse::OK);
    ASSERT_EQ(unit.ev_PlaybackInitiated().size(), 1U);
    EXPECT_STREQ(unit.ev_PlaybackInitiated().at(0).sourceDirectory.toChar(), srcDir.c_str());

    EXPECT_EQ(unit.fileIn("s", "d", 3, 0).get_status(), Svc::SendFileStatus::STATUS_INVALID);
    EXPECT_EQ(unit.fileIn("s", "d", 0, 5).get_status(), Svc::SendFileStatus::STATUS_INVALID);
    ASSERT_EQ(unit.ev_UnsupportedSendFileArguments().size(), 2U);
    EXPECT_EQ(unit.ev_UnsupportedSendFileArguments().at(0).offset, 3U);
    EXPECT_EQ(unit.ev_UnsupportedSendFileArguments().at(0).length, 0U);
    EXPECT_EQ(unit.ev_UnsupportedSendFileArguments().at(1).offset, 0U);
    EXPECT_EQ(unit.ev_UnsupportedSendFileArguments().at(1).length, 5U);
}

TEST(EventPayloads, TransferEventsNameTheTransactionAndItsFiles) {
    // Class 2 on channel 1 with a sequence number of its own and four different names
    {
        Pair pair;
        pair.start();
        const std::string src = pair.src("tx.src", 700);
        const std::string dst = pair.scratch.path("tx.dst");
        pair.unit->setNextSequenceNumber(21);
        ASSERT_EQ(pair.unit->sendFileCmd(1, PEER_EID, Class::CLASS_2, Keep::KEEP, src.c_str(), dst.c_str()),
                  Fw::CmdResponse::OK);
        pair.steps(30);
        ASSERT_EQ(pair.unit->ev_TxFileTransferCompleted().size(), 1U);
        const auto& done = pair.unit->ev_TxFileTransferCompleted().at(0);
        EXPECT_EQ(done.cfdpClass, Class::CLASS_2);
        EXPECT_EQ(done.seqNum, 21U);
        EXPECT_EQ(done.srcEid, UNIT_EID);
        EXPECT_STREQ(done.srcFile.toChar(), src.c_str());
        EXPECT_EQ(done.destEid, PEER_EID);
        EXPECT_STREQ(done.destFile.toChar(), dst.c_str());
        EXPECT_EQ(done.fileSize, 700U);
    }
    {
        Pair pair;
        pair.start();
        pair.link->filter = unitIsNotHeard();
        const std::string src = pair.src("txf.src", 700);
        const std::string dst = pair.scratch.path("txf.dst");
        pair.unit->setNextSequenceNumber(22);
        ASSERT_EQ(pair.unit->sendFileCmd(1, PEER_EID, Class::CLASS_2, Keep::KEEP, src.c_str(), dst.c_str()),
                  Fw::CmdResponse::OK);
        pair.steps(60);
        ASSERT_EQ(pair.unit->ev_TxFileTransferFailed().size(), 1U);
        const auto& failed = pair.unit->ev_TxFileTransferFailed().at(0);
        EXPECT_EQ(failed.cfdpClass, Class::CLASS_2);
        EXPECT_EQ(failed.seqNum, 22U);
        EXPECT_EQ(failed.srcEid, UNIT_EID);
        EXPECT_STREQ(failed.srcFile.toChar(), src.c_str());
        EXPECT_EQ(failed.destEid, PEER_EID);
        EXPECT_STREQ(failed.destFile.toChar(), dst.c_str());
        // condition code 7: the engine reports an EOF that is not acknowledged within ack_limit as NAK limit reached
        EXPECT_EQ(failed.conditionCode, 7);
    }
    {
        Pair pair;
        pair.start();
        const std::string src = pair.src("rx.src", 700);
        const std::string dst = pair.scratch.path("rx.dst");
        pair.peer->setNextSequenceNumber(23);
        pair.peerSends(src, dst, Class::CLASS_2, 1);
        pair.steps(30);
        ASSERT_EQ(pair.unit->ev_RxFileTransferCompleted().size(), 1U);
        const auto& done = pair.unit->ev_RxFileTransferCompleted().at(0);
        EXPECT_EQ(done.cfdpClass, Class::CLASS_2);
        EXPECT_EQ(done.seqNum, 23U);
        EXPECT_EQ(done.srcEid, PEER_EID);
        EXPECT_STREQ(done.srcFile.toChar(), src.c_str());
        EXPECT_EQ(done.destEid, UNIT_EID);
        EXPECT_STREQ(done.destFile.toChar(), dst.c_str());
        EXPECT_EQ(done.fileSize, 700U);
    }
    {
        Pair pair;
        pair.start();
        // the checksum of the EOF is wrong
        pair.link->filter = [](LinkDirection d, Pdu& pdu) {
            if ((d == LinkDirection::B_TO_A) && (PduField::directive(pdu) == PduField::EOF_PDU)) {
                pdu.bytes.at(PduField::headerSize(pdu) + 2) ^= 0xFF;
            }
            return true;
        };
        const std::string src = pair.src("rxf.src", 700);
        const std::string dst = pair.scratch.path("rxf.dst");
        pair.peer->setNextSequenceNumber(24);
        pair.peerSends(src, dst, Class::CLASS_2, 1);
        pair.steps(40);
        ASSERT_EQ(pair.unit->ev_RxFileTransferFailed().size(), 1U);
        const auto& failed = pair.unit->ev_RxFileTransferFailed().at(0);
        EXPECT_EQ(failed.cfdpClass, Class::CLASS_2);
        EXPECT_EQ(failed.seqNum, 24U);
        EXPECT_EQ(failed.srcEid, PEER_EID);
        EXPECT_STREQ(failed.srcFile.toChar(), src.c_str());
        EXPECT_EQ(failed.destEid, UNIT_EID);
        EXPECT_STREQ(failed.destFile.toChar(), dst.c_str());
        // condition code 5: file checksum failure
        EXPECT_EQ(failed.conditionCode, 5);
    }
}

TEST(EventPayloads, ReceptionWithoutMetadataNamesNoFileOfAnEarlierTransaction) {
    Pair pair;
    pair.unitConfig.inactivityTimer = 3;
    pair.start();
    // every history of the channel is used once, by sends that name files
    for (U32 i = 0; i < 300; i++) {
        ASSERT_EQ(
            pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_1, Keep::KEEP, "/nonexistent/earlier.src", "earlier.dst"),
            Fw::CmdResponse::OK);
        pair.unit->cycle();
        pair.unit->cycle();
        pair.unit->clear();
    }
    // a reception whose Metadata PDU is lost ends at the inactivity timer
    pair.link->filter = [](LinkDirection d, Pdu& pdu) {
        return (d == LinkDirection::B_TO_A) && PduField::isFileData(pdu);
    };
    pair.peerSends(pair.src("a.src", 300), pair.scratch.path("a.dst"), Class::CLASS_1);
    pair.steps(15);
    ASSERT_EQ(pair.unit->ev_RxFileTransferFailed().size(), 1U);
    EXPECT_STREQ(pair.unit->ev_RxFileTransferFailed().at(0).srcFile.toChar(), "");
    EXPECT_STREQ(pair.unit->ev_RxFileTransferFailed().at(0).destFile.toChar(), "");
    // condition code 8: inactivity detected
    EXPECT_EQ(pair.unit->ev_RxFileTransferFailed().at(0).conditionCode, 8);
}

TEST(EventPayloads, EngineStatusAboveTheConditionCodesIsReportedAsItIs) {
    // a Finished PDU before the EOF was sent: engine status 21, early FIN
    Pair pair;
    pair.unitConfig.maxPdusPerCycle = 1;
    pair.start();
    pair.link->filter = unitIsNotHeard();
    ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_2, Keep::KEEP, pair.src("a.src", 9000).c_str(),
                                     pair.scratch.path("x").c_str()),
              Fw::CmdResponse::OK);
    pair.steps(3);
    ASSERT_EQ(count(pair.link->fromA, false, PduField::EOF_PDU), 0U);
    Pdu fin = pair.link->fromA.at(0);
    const FwSizeType header = PduField::headerSize(fin);
    fin.bytes.resize(header + 2);
    fin.bytes[0] = 0x28;  // file directive, toward the sender, acknowledged mode
    fin.bytes[1] = 0;
    fin.bytes[2] = 2;
    fin.bytes[header] = PduField::FIN;
    fin.bytes[header + 1] = 0x00;
    pair.unit->receive(fin);
    pair.steps(10);
    ASSERT_EQ(pair.unit->ev_TxFileTransferFailed().size(), 1U);
    EXPECT_EQ(pair.unit->ev_TxFileTransferFailed().at(0).conditionCode, 21);
}

TEST(RxPath, DestinationThatCannotBeResolvedIsRejected) {
    Pair pair;
    pair.unitConfig.rxDir = pair.scratch.mkdir("rx");
    pair.start();
    // the destination name of the Metadata PDU is cut to no name at all
    pair.link->filter = [](LinkDirection d, Pdu& pdu) {
        if ((d == LinkDirection::B_TO_A) && (PduField::directive(pdu) == PduField::METADATA)) {
            const FwSizeType header = PduField::headerSize(pdu);
            const FwSizeType sourceLength = pdu.bytes.at(header + 6);
            const FwSizeType destinationLv = header + 7 + sourceLength;
            pdu.bytes.resize(destinationLv + 1);
            pdu.bytes[destinationLv] = 0;
            const FwSizeType dataLength = pdu.bytes.size() - header;
            pdu.bytes[1] = static_cast<U8>(dataLength >> 8);
            pdu.bytes[2] = static_cast<U8>(dataLength & 0xFF);
        }
        return true;
    };
    pair.peerSends(pair.src("a.src", 700), "a.dst", Class::CLASS_1);
    pair.steps(15);
    ASSERT_EQ(pair.unit->ev_RxDestPathRejected().size(), 1U);
    EXPECT_EQ(pair.unit->ev_RxDestPathRejected().at(0).reason, RxDestPathRejectReason::PATH_UNRESOLVABLE);
    EXPECT_STREQ(pair.unit->ev_RxDestPathRejected().at(0).filename.toChar(), "");
    EXPECT_EQ(pair.unit->ev_RxFileTransferCompleted().size(), 0U);
    EXPECT_EQ(pair.unit->ev_RxFileTransferFailed().size(), 1U);
    EXPECT_EQ(countEntries(pair.unitConfig.rxDir), 0U);
    EXPECT_EQ(countEntries(pair.unitConfig.tmpDir), 0U);
}

TEST(EventPayloads, IncompleteFileKeptNamesChannelAndFile) {
    Pair pair;
    pair.unitConfig.rxKeepIncomplete = Keep::KEEP;
    pair.peerConfig.maxPdusPerCycle = 1;
    pair.start();
    const std::string src = pair.src("k.src");
    pair.peerSends(src, pair.scratch.path("k.dst"), Class::CLASS_2, 1);
    pair.steps(4);
    const std::string kept = onlyEntry(pair.unitConfig.tmpDir);
    ASSERT_FALSE(kept.empty());
    ASSERT_EQ(pair.unit->abandonCmd(1, 1, PEER_EID), Fw::CmdResponse::OK);
    pair.unit->cycle();
    ASSERT_EQ(pair.unit->ev_RxIncompleteFileKept().size(), 1U);
    EXPECT_EQ(pair.unit->ev_RxIncompleteFileKept().at(0).channelId, 1U);
    EXPECT_STREQ(pair.unit->ev_RxIncompleteFileKept().at(0).filename.toChar(), kept.c_str());
    EXPECT_TRUE(fileExists(kept));
}

// ----------------------------------------------------------------------
// Channel 1 with values other than those of channel 0 (CFCFDP-029, 037)
// ----------------------------------------------------------------------

TEST(PerChannel, PduLimitIsThatOfTheChannel) {
    Pair pair;
    pair.unitConfig.adjust = [](U8 channel, ChannelParams& params) {
        params.set_max_outgoing_pdus_per_cycle((channel == 1) ? 3 : 1);
    };
    pair.start();
    for (U8 channel = 0; channel < 2; channel++) {
        const std::string src = pair.src("s" + std::to_string(channel), 20000);
        ASSERT_EQ(pair.unit->sendFileCmd(channel, PEER_EID, Class::CLASS_1, Keep::KEEP, src.c_str(),
                                         pair.scratch.path("d" + std::to_string(channel)).c_str()),
                  Fw::CmdResponse::OK);
    }
    pair.steps(5);
    // the first cycle starts the sends
    EXPECT_EQ(countOn(pair.link->fromA, 0), 4U);
    EXPECT_EQ(countOn(pair.link->fromA, 1), 12U);
}

TEST(PerChannel, AckLimitAndTimerAreThoseOfTheChannel) {
    Pair pair;
    pair.unitConfig.adjust = [](U8 channel, ChannelParams& params) {
        params.set_ack_limit((channel == 1) ? 2 : 10);
        params.set_nack_limit((channel == 1) ? 2 : 10);
        params.set_ack_timer((channel == 1) ? 1 : 30);
    };
    pair.start();
    pair.link->filter = unitIsNotHeard();
    for (U8 channel = 0; channel < 2; channel++) {
        const std::string src = pair.src("s" + std::to_string(channel), 500);
        ASSERT_EQ(pair.unit->sendFileCmd(channel, PEER_EID, Class::CLASS_2, Keep::KEEP, src.c_str(),
                                         pair.scratch.path("d").c_str()),
                  Fw::CmdResponse::OK);
    }
    pair.steps(12);
    EXPECT_EQ(pair.unit->telemetry(1).get_faultAckLimit(), 1U);
    EXPECT_EQ(pair.unit->telemetry(0).get_faultAckLimit(), 0U);
    ASSERT_EQ(pair.unit->ev_TxFileTransferFailed().size(), 1U);
    // Metadata, File Data, and the EOF sent ack_limit times in all (first transmission included or not, see below)
    const U32 eofOn1 = [&]() {
        U32 n = 0;
        for (const Pdu& pdu : pair.link->fromA) {
            n += ((pdu.channel == 1) && !PduField::isFileData(pdu) && (PduField::directive(pdu) == PduField::EOF_PDU))
                     ? 1U
                     : 0U;
        }
        return n;
    }();
    const U32 eofOn0 = count(pair.link->fromA, false, PduField::EOF_PDU) - eofOn1;
    EXPECT_EQ(eofOn0, 1U) << "the 30 s timer of channel 0 has not expired";
    EXPECT_GE(eofOn1, 2U);
    EXPECT_LE(eofOn1, 3U);
}

TEST(PerChannel, InactivityTimerIsThatOfTheChannel) {
    Pair pair;
    pair.unitConfig.adjust = [](U8 channel, ChannelParams& params) {
        params.set_inactivity_timer((channel == 1) ? 3 : 100);
    };
    pair.peerConfig.maxPdusPerCycle = 1;
    pair.start();
    const std::string src = pair.src("a.src", 9000);
    pair.peerSends(src, pair.scratch.path("d0"), Class::CLASS_2, 0);
    pair.peerSends(src, pair.scratch.path("d1"), Class::CLASS_2, 1);
    pair.steps(4);
    pair.link->filter = nothingIsHeard();
    pair.steps(10);
    EXPECT_EQ(pair.unit->telemetry(1).get_faultInactivityTimer(), 1U);
    EXPECT_EQ(pair.unit->telemetry(0).get_faultInactivityTimer(), 0U);
    EXPECT_EQ(pair.unit->telemetry(0).get_queueRx(), 1U);
}

TEST(PerChannel, MoveDirIsThatOfTheChannel) {
    Pair pair;
    const std::string moveDir = pair.scratch.mkdir("moved");
    pair.unitConfig.adjust = [&moveDir](U8 channel, ChannelParams& params) {
        params.set_move_dir(Fw::String((channel == 1) ? moveDir.c_str() : ""));
    };
    pair.start();
    const std::string src0 = pair.src("zero.src");
    const std::string src1 = pair.src("one.src");
    ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_1, Keep::DELETE, src0.c_str(),
                                     pair.scratch.path("d0").c_str()),
              Fw::CmdResponse::OK);
    ASSERT_EQ(pair.unit->sendFileCmd(1, PEER_EID, Class::CLASS_1, Keep::DELETE, src1.c_str(),
                                     pair.scratch.path("d1").c_str()),
              Fw::CmdResponse::OK);
    pair.steps(15);
    EXPECT_FALSE(fileExists(src0));
    EXPECT_FALSE(fileExists(src1));
    EXPECT_FALSE(fileExists(moveDir + "/zero.src"));
    EXPECT_TRUE(fileExists(moveDir + "/one.src"));
}

TEST(PerChannel, RxDirIsThatOfTheChannel) {
    Pair pair;
    const std::string rxDir = pair.scratch.mkdir("rx");
    pair.unitConfig.adjust = [&rxDir](U8 channel, ChannelParams& params) {
        params.set_rx_dir(Fw::String((channel == 1) ? rxDir.c_str() : ""));
    };
    pair.start();
    const std::string src = pair.src("a.src", 500);
    // outside the receive directory of channel 1; channel 0 has none
    const std::string dst0 = pair.scratch.path("zero.dst");
    const std::string dst1 = pair.scratch.path("one.dst");
    pair.peerSends(src, dst0, Class::CLASS_1, 0);
    pair.peerSends(src, dst1, Class::CLASS_1, 1);
    pair.steps(15);
    EXPECT_TRUE(sameContent(src, dst0));
    EXPECT_FALSE(fileExists(dst1));
    ASSERT_EQ(pair.unit->ev_RxDestPathRejected().size(), 1U);
    EXPECT_EQ(pair.unit->ev_RxDestPathRejected().at(0).channelId, 1U);
    EXPECT_EQ(pair.unit->ev_RxFileTransferCompleted().size(), 1U);
}

TEST(PerChannel, KeepIncompleteIsThatOfTheChannel) {
    Pair pair;
    pair.peerConfig.maxPdusPerCycle = 1;
    pair.unitConfig.adjust = [](U8 channel, ChannelParams& params) {
        params.set_rx_keep_incomplete((channel == 1) ? Keep::KEEP : Keep::DELETE);
    };
    pair.start();
    const std::string src0 = pair.src("zero.src", 9000);
    const std::string src1 = pair.src("one.src", 9000);
    pair.peer->setNextSequenceNumber(10);
    pair.peerSends(src0, pair.scratch.path("zero.dst"), Class::CLASS_2, 0);
    pair.peerSends(src1, pair.scratch.path("one.dst"), Class::CLASS_2, 1);
    pair.steps(4);
    ASSERT_EQ(countEntries(pair.unitConfig.tmpDir), 2U);
    ASSERT_EQ(pair.unit->abandonCmd(0, 10, PEER_EID), Fw::CmdResponse::OK);
    ASSERT_EQ(pair.unit->abandonCmd(1, 11, PEER_EID), Fw::CmdResponse::OK);
    pair.unit->cycle();
    ASSERT_EQ(pair.unit->ev_RxIncompleteFileKept().size(), 1U);
    EXPECT_EQ(pair.unit->ev_RxIncompleteFileKept().at(0).channelId, 1U);
    EXPECT_EQ(countEntries(pair.unitConfig.tmpDir), 1U);
    EXPECT_TRUE(fileExists(pair.unitConfig.tmpDir + "/" + std::to_string(PEER_EID) + "_11.tmp"));
}

// ----------------------------------------------------------------------
// Telemetry (CFCFDP-020, Table 3)
// ----------------------------------------------------------------------

TEST(TelemetryValues, CounterOfTheEngineThatWrapsIsAccumulated) {
    Pair pair;
    pair.start();
    pair.steps(1);
    ASSERT_EQ(pair.unit->telemetry(1).get_recvDropped(), 0U);
    // the engine counts in 16 bits: 65530, then 10 more, which wraps its counter to 4
    pair.unit->addToEngineDroppedCounter(1, 65530);
    pair.steps(1);
    EXPECT_EQ(pair.unit->telemetry(1).get_recvDropped(), 65530U);
    pair.unit->addToEngineDroppedCounter(1, 10);
    pair.steps(1);
    EXPECT_EQ(pair.unit->telemetry(1).get_recvDropped(), 65540U);
    EXPECT_EQ(pair.unit->telemetry(0).get_recvDropped(), 0U);
}

TEST(TelemetryValues, PlaybackAndPollCountersCountActiveDirectories) {
    Pair pair;
    pair.unitConfig.maxPdusPerCycle = 1;
    pair.start();
    Unit& unit = *pair.unit;
    const std::string srcDir = pair.scratch.mkdir("src");
    const std::string dstDir = pair.scratch.mkdir("dst");
    writeFile(srcDir + "/f", 5000);
    pair.steps(1);
    EXPECT_EQ(unit.telemetry(1).get_playbackCounter(), 0U);
    EXPECT_EQ(unit.telemetry(1).get_pollCounter(), 0U);
    ASSERT_EQ(unit.playbackCmd(1, PEER_EID, Class::CLASS_1, Keep::KEEP, srcDir.c_str(), dstDir.c_str()),
              Fw::CmdResponse::OK);
    pair.steps(2);
    EXPECT_EQ(unit.telemetry(1).get_playbackCounter(), 1U);
    EXPECT_EQ(unit.telemetry(0).get_playbackCounter(), 0U);
    pair.steps(20);
    EXPECT_EQ(unit.telemetry(1).get_playbackCounter(), 0U);

    const std::string pollDir = pair.scratch.mkdir("poll");
    ASSERT_EQ(unit.pollCmd(1, 0, PEER_EID, Class::CLASS_1, 1, pollDir.c_str(), dstDir.c_str()), Fw::CmdResponse::OK);
    writeFile(pollDir + "/g", 5000);
    U32 most = 0;
    for (U32 i = 0; i < 20; i++) {
        pair.steps(1);
        most = FW_MAX(most, unit.telemetry(1).get_pollCounter());
        EXPECT_EQ(unit.telemetry(0).get_pollCounter(), 0U);
    }
    EXPECT_EQ(most, 1U);
    EXPECT_TRUE(fileExists(dstDir + "/g"));
}

TEST(TelemetryValues, DirectoryThatCannotBeReadIsCounted) {
    Pair pair;
    pair.start();
    Unit& unit = *pair.unit;
    const std::string pollDir = pair.scratch.mkdir("poll");
    ASSERT_EQ(unit.pollCmd(1, 0, PEER_EID, Class::CLASS_1, 1, pollDir.c_str(), pair.scratch.path("dst").c_str()),
              Fw::CmdResponse::OK);
    ASSERT_EQ(::rmdir(pollDir.c_str()), 0);
    pair.steps(4);
    EXPECT_GE(unit.telemetry(1).get_faultDirectoryRead(), 1U);
    EXPECT_EQ(unit.telemetry(0).get_faultDirectoryRead(), 0U);
}

TEST(TelemetryValues, NakLimitIsNotCountedApartFromTheAckLimit) {
    Pair pair;
    pair.unitConfig.ackLimit = 2;
    pair.unitConfig.nackLimit = 2;
    pair.unitConfig.ackTimer = 1;
    pair.peerConfig.maxPdusPerCycle = 1;
    pair.start();
    const std::string src = pair.src("a.src", 5000);
    pair.peerSends(src, pair.scratch.path("d"), Class::CLASS_2, 0);
    // File Data is lost: the reception asks for it until the limit
    pair.link->filter = [](LinkDirection d, Pdu& pdu) {
        return (d == LinkDirection::A_TO_B) || !PduField::isFileData(pdu);
    };
    pair.steps(40);
    ASSERT_EQ(pair.unit->ev_RxFileTransferFailed().size(), 1U);
    EXPECT_EQ(pair.unit->telemetry(0).get_faultNakLimit(), 0U);
    EXPECT_GE(pair.unit->telemetry(0).get_sentNakSegmentRequests(), 1U);
}

TEST(TelemetryValues, ParametersAreMirroredOnChange) {
    Pair pair;
    pair.start();
    Unit& unit = *pair.unit;
    unit.clear();
    ASSERT_EQ(unit.setLocalEid(77), Fw::CmdResponse::OK);
    ASSERT_EQ(unit.tlm_PRM_LOCAL_EID().size(), 1U);
    EXPECT_EQ(unit.tlm_PRM_LOCAL_EID().at(0).arg, 77U);
    ASSERT_EQ(unit.setChunkSize(333), Fw::CmdResponse::OK);
    ASSERT_EQ(unit.tlm_PRM_OUTGOING_FILE_CHUNK_SIZE().size(), 1U);
    EXPECT_EQ(unit.tlm_PRM_OUTGOING_FILE_CHUNK_SIZE().at(0).arg, 333U);
    ASSERT_EQ(unit.setRxCrcCalcBytesPerCycle(4444), Fw::CmdResponse::OK);
    ASSERT_EQ(unit.tlm_PRM_RX_CRC_CALC_BYTES_PER_CYCLE().size(), 1U);
    EXPECT_EQ(unit.tlm_PRM_RX_CRC_CALC_BYTES_PER_CYCLE().at(0).arg, 4444U);
    ASSERT_EQ(unit.setPostInactivitySendRetries(9), Fw::CmdResponse::OK);
    ASSERT_EQ(unit.tlm_PRM_POST_INACTIVITY_SEND_RETRIES().size(), 1U);
    EXPECT_EQ(unit.tlm_PRM_POST_INACTIVITY_SEND_RETRIES().at(0).arg, 9U);
    ASSERT_EQ(unit.setFileInDefaults(1, 555, Class::CLASS_1, Keep::KEEP), Fw::CmdResponse::OK);
    ASSERT_EQ(unit.tlm_PRM_FILE_IN_DEFAULT_CHANNEL().size(), 1U);
    EXPECT_EQ(unit.tlm_PRM_FILE_IN_DEFAULT_CHANNEL().at(0).arg, 1U);
    ASSERT_EQ(unit.tlm_PRM_FILE_IN_DEFAULT_DEST_ENTITY_ID().size(), 1U);
    EXPECT_EQ(unit.tlm_PRM_FILE_IN_DEFAULT_DEST_ENTITY_ID().at(0).arg, 555U);
    ASSERT_EQ(unit.tlm_PRM_FILE_IN_DEFAULT_CLASS().size(), 1U);
    EXPECT_EQ(unit.tlm_PRM_FILE_IN_DEFAULT_CLASS().at(0).arg, Class::CLASS_1);
    ASSERT_EQ(unit.tlm_PRM_FILE_IN_DEFAULT_KEEP().size(), 1U);
    EXPECT_EQ(unit.tlm_PRM_FILE_IN_DEFAULT_KEEP().at(0).arg, Keep::KEEP);
    ASSERT_EQ(unit.setFileInDefaultPriority(17), Fw::CmdResponse::OK);
    ASSERT_EQ(unit.tlm_PRM_FILE_IN_DEFAULT_PRIORITY().size(), 1U);
    EXPECT_EQ(unit.tlm_PRM_FILE_IN_DEFAULT_PRIORITY().at(0).arg, 17U);
    NodeConfig changed = pair.unitConfig;
    changed.ackTimer = 7;
    ASSERT_EQ(unit.setChannels(changed), Fw::CmdResponse::OK);
    ASSERT_EQ(unit.tlm_PRM_CHANNEL_CONFIG().size(), 1U);
    EXPECT_EQ(unit.tlm_PRM_CHANNEL_CONFIG().at(0).arg, changed.channels());
    // Setting the same value again does not write it again, nor does a cycle
    ASSERT_EQ(unit.setLocalEid(77), Fw::CmdResponse::OK);
    ASSERT_EQ(unit.setChunkSize(333), Fw::CmdResponse::OK);
    ASSERT_EQ(unit.setChannels(changed), Fw::CmdResponse::OK);
    EXPECT_EQ(unit.tlm_PRM_OUTGOING_FILE_CHUNK_SIZE().size(), 1U);
    pair.steps(3);
    EXPECT_EQ(unit.tlm_PRM_LOCAL_EID().size(), 1U);
    EXPECT_EQ(unit.tlm_PRM_CHANNEL_CONFIG().size(), 1U);
}

TEST(Commands, ResetCountersOfOneChannelLeavesTheOther) {
    Pair pair;
    pair.start();
    for (U8 channel = 0; channel < 2; channel++) {
        // one source file each: a file that is being sent is not opened a second time
        const std::string src = pair.src("s" + std::to_string(channel));
        ASSERT_EQ(pair.unit->sendFileCmd(channel, PEER_EID, Class::CLASS_1, Keep::KEEP, src.c_str(),
                                         pair.scratch.path("x" + std::to_string(channel)).c_str()),
                  Fw::CmdResponse::OK);
    }
    pair.steps(10);
    ASSERT_EQ(pair.unit->telemetry(0).get_sentPdu(), 6U);
    ASSERT_EQ(pair.unit->telemetry(1).get_sentPdu(), 6U);
    ASSERT_EQ(pair.unit->resetCountersCmd(1), Fw::CmdResponse::OK);
    ASSERT_EQ(pair.unit->ev_ResetCounters().size(), 1U);
    EXPECT_EQ(pair.unit->ev_ResetCounters().at(0).channelId, 1U);
    // the command writes the telemetry itself
    EXPECT_EQ(pair.unit->telemetry(1).get_sentPdu(), 0U);
    EXPECT_EQ(pair.unit->telemetry(0).get_sentPdu(), 6U);
    pair.steps(1);
    EXPECT_EQ(pair.unit->telemetry(1).get_sentPdu(), 0U);
    EXPECT_EQ(pair.unit->telemetry(1).get_sentFileDataBytes(), 0U);
    EXPECT_EQ(pair.unit->telemetry(0).get_sentPdu(), 6U);
    EXPECT_EQ(pair.unit->telemetry(0).get_sentFileDataBytes(), 3000U);
    // the counters the shim keeps beside those of the engine: a source file that does not exist
    for (U8 channel = 0; channel < 2; channel++) {
        ASSERT_EQ(pair.unit->sendFileCmd(channel, PEER_EID, Class::CLASS_1, Keep::KEEP, "/nonexistent/a", "x"),
                  Fw::CmdResponse::OK);
    }
    pair.steps(3);
    ASSERT_EQ(pair.unit->telemetry(0).get_faultFileOpen(), 1U);
    ASSERT_EQ(pair.unit->telemetry(1).get_faultFileOpen(), 1U);
    ASSERT_EQ(pair.unit->resetCountersCmd(1), Fw::CmdResponse::OK);
    pair.steps(1);
    EXPECT_EQ(pair.unit->telemetry(0).get_faultFileOpen(), 1U);
    EXPECT_EQ(pair.unit->telemetry(1).get_faultFileOpen(), 0U);
    ASSERT_EQ(pair.unit->sendFileCmd(1, PEER_EID, Class::CLASS_1, Keep::KEEP, "/nonexistent/a", "x"),
              Fw::CmdResponse::OK);
    pair.steps(3);
    EXPECT_EQ(pair.unit->telemetry(1).get_faultFileOpen(), 1U) << "counts from zero again";
}

// ----------------------------------------------------------------------
// Ports
// ----------------------------------------------------------------------

TEST(Ports, ReceivedBufferReturnsOnThePortOfItsChannel) {
    Pair pair;
    pair.start();
    const std::string src = pair.src("a.src");
    const std::string dst = pair.scratch.path("a.dst");
    // Node::receiveRaw checks port, data and size of every returned buffer
    pair.peerSends(src, dst, Class::CLASS_2, 1);
    pair.steps(25);
    EXPECT_TRUE(sameContent(src, dst));
    EXPECT_EQ(pair.unit->m_dataInReturnPort, 1);
    // also a buffer that is dropped
    std::vector<U8> small(1, 0);
    pair.unit->receiveRaw(1, small);
    EXPECT_EQ(pair.unit->m_dataInReturnPort, 1);
    ASSERT_EQ(pair.unit->ev_RxBufferDropped().size(), 1U);
    EXPECT_EQ(pair.unit->ev_RxBufferDropped().at(0).channelId, 1U);
    EXPECT_EQ(pair.unit->ev_RxBufferDropped().at(0).size, 1U);
}

TEST(Output, BuffersExhaustedIsReportedAgainAfterABufferWasGranted) {
    Pair pair;
    pair.unitConfig.maxPdusPerCycle = 1;
    pair.start();
    const std::string src = pair.src("a.src", 90000);
    ASSERT_EQ(
        pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_1, Keep::KEEP, src.c_str(), pair.scratch.path("d").c_str()),
        Fw::CmdResponse::OK);
    pair.unit->failAllocation = true;
    pair.steps(15);
    // throttle of the event is 10
    EXPECT_EQ(pair.unit->n_BuffersExhausted(), 10U);
    pair.unit->failAllocation = false;
    pair.steps(1);
    EXPECT_EQ(pair.link->fromA.size(), 1U);
    pair.unit->failAllocation = true;
    pair.steps(3);
    EXPECT_EQ(pair.unit->n_BuffersExhausted(), 13U);
    pair.unit->failAllocation = false;
}

TEST(Output, EveryPduAsksForABufferOfTheLargestPduAndTheDescriptor) {
    Pair pair;
    pair.start();
    const std::string src = pair.src("a.src", 3000);
    const std::string dst = pair.scratch.path("a.dst");
    ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_2, Keep::KEEP, src.c_str(), dst.c_str()),
              Fw::CmdResponse::OK);
    pair.steps(40);
    ASSERT_EQ(pair.unit->ev_TxFileTransferCompleted().size(), 1U);
    // Metadata, File Data, EOF and the ACK of FIN: PDUs of several sizes
    ASSERT_GE(pair.unit->allocationSizes.size(), 4U);
    for (const FwSizeType size : pair.unit->allocationSizes) {
        EXPECT_EQ(size, MaxPduSize + sizeof(FwPacketDescriptorType));
    }
}

TEST(Output, BufferSmallerThanAskedForIsReturnedAndTheSendContinues) {
    Pair pair;
    pair.unitConfig.maxPdusPerCycle = 1;
    pair.start();
    const std::string src = pair.src("a.src", 5000);
    const std::string dst = pair.scratch.path("a.dst");
    ASSERT_EQ(pair.unit->sendFileCmd(1, PEER_EID, Class::CLASS_2, Keep::KEEP, src.c_str(), dst.c_str()),
              Fw::CmdResponse::OK);
    pair.unit->shortAllocation = true;
    // the send starts in the cycle after its command
    pair.steps(4);
    EXPECT_EQ(pair.unit->n_BuffersExhausted(), 3U);
    EXPECT_EQ(pair.link->fromA.size(), 0U);
    EXPECT_EQ(pair.unit->buffersOutstanding, 0U);
    ASSERT_EQ(pair.unit->deallocatedOn.size(), 3U);
    for (const FwIndexType port : pair.unit->deallocatedOn) {
        EXPECT_EQ(port, 1);
    }
    pair.unit->shortAllocation = false;
    pair.steps(40);
    EXPECT_EQ(pair.unit->ev_TxFileTransferCompleted().size(), 1U);
    EXPECT_TRUE(sameContent(src, dst));
}

TEST(Commands, SendFileBeyondTheCommandedSendsOfAChannelIsRefused) {
    Pair pair;
    pair.start();
    pair.link->filter = unitIsNotHeard();
    const std::string src = pair.src("a.src");
    for (U32 i = 0; i < MaxCommandedPlaybackFilesPerChan; i++) {
        ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_2, Keep::KEEP, src.c_str(),
                                         pair.scratch.path("d").c_str()),
                  Fw::CmdResponse::OK)
            << i;
    }
    pair.unit->clear();
    EXPECT_EQ(
        pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_2, Keep::KEEP, src.c_str(), pair.scratch.path("d").c_str()),
        Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EQ(pair.unit->ev_SendFileInitiateFail().size(), 1U);
    EXPECT_STREQ(pair.unit->ev_SendFileInitiateFail().at(0).sourceFileName.toChar(), src.c_str());
    EXPECT_EQ(pair.unit->ev_TxFileQueued().size(), 0U);
    // the other channel has its own count
    EXPECT_EQ(
        pair.unit->sendFileCmd(1, PEER_EID, Class::CLASS_2, Keep::KEEP, src.c_str(), pair.scratch.path("d").c_str()),
        Fw::CmdResponse::OK);
    // and one that ends makes room
    ASSERT_EQ(pair.unit->abandonCmd(0, 1, UNIT_EID), Fw::CmdResponse::OK);
    EXPECT_EQ(
        pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_2, Keep::KEEP, src.c_str(), pair.scratch.path("d").c_str()),
        Fw::CmdResponse::OK);
}

// A received file is checksummed over several cycles; the inactivity timer does not run out meanwhile
TEST(Parameters, ChecksumOfAReceivedFileMayTakeLongerThanTheInactivityTimer) {
    for (const Class cfdpClass : {Class::CLASS_1, Class::CLASS_2}) {
        Pair pair;
        pair.unitConfig.inactivityTimer = 10;
        pair.start();
        ASSERT_EQ(pair.unit->setRxCrcCalcBytesPerCycle(1024), Fw::CmdResponse::OK);
        // 40 cycles of checksum
        const std::string src = pair.src("a.src", 40000);
        const std::string dst = pair.scratch.path("a.dst");
        pair.peerSends(src, dst, cfdpClass);
        pair.steps(80);
        EXPECT_EQ(pair.unit->ev_RxFileTransferFailed().size(), 0U);
        ASSERT_EQ(pair.unit->ev_RxFileTransferCompleted().size(), 1U);
        EXPECT_TRUE(sameContent(src, dst));
        EXPECT_EQ(pair.unit->telemetry(0).get_faultInactivityTimer(), 0U);
        // the transaction is still recycled
        pair.steps(30);
        EXPECT_EQ(pair.unit->telemetry(0).get_queueRx(), 0U);
    }
}

// ----------------------------------------------------------------------
// Order and class of transfers (CFCFDP-037)
// ----------------------------------------------------------------------

// The engine starts the pending sends of a channel one after the other, in the order of its pending
// queue: a send goes behind the last one of the same or a more urgent priority (lower number).
TEST(Priority, PendingSendsStartInPriorityOrder) {
    Pair pair;
    pair.unitConfig.maxPdusPerCycle = 1;
    pair.start();
    Unit& unit = *pair.unit;
    const char* const names[] = {"blocker", "urgent", "low", "middle", "middle2"};
    const U8 priorities[] = {0, 5, 200, 100, 100};
    for (U32 i = 0; i < 5; i++) {
        const std::string src = pair.src(std::string(names[i]) + ".src", 3000);
        ASSERT_EQ(unit.sendFilePriorityCmd(0, PEER_EID, Class::CLASS_1, priorities[i], src.c_str(),
                                           pair.scratch.path(names[i]).c_str()),
                  Fw::CmdResponse::OK);
        if (i == 0) {
            // the first is under way when the others are queued
            pair.steps(2);
        }
    }
    ASSERT_EQ(unit.ev_TxFileQueued().size(), 5U);
    const U32 first = unit.ev_TxFileQueued().at(0).transactionSeq;
    pair.steps(80);
    EXPECT_EQ(eofOrder(pair.link->fromA, 0), (std::vector<U32>{first, first + 1, first + 3, first + 4, first + 2}));
}

TEST(Priority, PlaybackAndPollFilesTakeTheirPriorityAndClass) {
    for (const bool poll : {false, true}) {
        SCOPED_TRACE(poll);
        Pair pair;
        pair.unitConfig.maxPdusPerCycle = 1;
        pair.start();
        Unit& unit = *pair.unit;
        const std::string srcDir = pair.scratch.mkdir("s");
        const std::string dstDir = pair.scratch.mkdir("d");
        writeFile(srcDir + "/entry", 3000);
        ASSERT_EQ(unit.sendFilePriorityCmd(0, PEER_EID, Class::CLASS_2, 0, pair.src("blocker.src", 6000).c_str(),
                                           pair.scratch.path("blocker").c_str()),
                  Fw::CmdResponse::OK);
        pair.steps(2);
        ASSERT_EQ(unit.sendFilePriorityCmd(0, PEER_EID, Class::CLASS_2, 5, pair.src("urgent.src", 3000).c_str(),
                                           pair.scratch.path("urgent").c_str()),
                  Fw::CmdResponse::OK);
        ASSERT_EQ(unit.sendFilePriorityCmd(0, PEER_EID, Class::CLASS_2, 200, pair.src("low.src", 3000).c_str(),
                                           pair.scratch.path("low").c_str()),
                  Fw::CmdResponse::OK);
        const U32 blocker = unit.ev_TxFileQueued().at(0).transactionSeq;
        const U32 urgent = blocker + 1;
        const U32 low = blocker + 2;
        const U32 entry = blocker + 3;
        // between the two pending commanded sends, and Class 1
        if (poll) {
            ASSERT_EQ(unit.pollCmd(0, 0, PEER_EID, Class::CLASS_1, 1, srcDir.c_str(), dstDir.c_str(), 100),
                      Fw::CmdResponse::OK);
        } else {
            ASSERT_EQ(unit.playbackCmd(0, PEER_EID, Class::CLASS_1, Keep::KEEP, srcDir.c_str(), dstDir.c_str(), 100),
                      Fw::CmdResponse::OK);
        }
        pair.steps(4);
        if (poll) {
            ASSERT_EQ(unit.stopPollCmd(0, 0), Fw::CmdResponse::OK);
        }
        pair.steps(100);
        EXPECT_EQ(eofOrder(pair.link->fromA, 0), (std::vector<U32>{blocker, urgent, entry, low}));
        U32 pdusOfEntry = 0;
        for (const Pdu& pdu : pair.link->fromA) {
            if (seqOf(pdu) == entry) {
                pdusOfEntry++;
                EXPECT_TRUE(unacknowledged(pdu));
            } else {
                EXPECT_FALSE(unacknowledged(pdu));
            }
        }
        EXPECT_GE(pdusOfEntry, 3U);
        EXPECT_TRUE(fileExists(dstDir + "/entry"));
    }
}

// As in CfdpManager, the queue is searched from its end for a send of the same or a more urgent
// priority, and a send more urgent than every pending one finds none and goes last
TEST(Priority, SendMoreUrgentThanEveryPendingOneGoesLast) {
    Pair pair;
    pair.unitConfig.maxPdusPerCycle = 1;
    pair.start();
    Unit& unit = *pair.unit;
    const char* const names[] = {"blocker", "low", "urgent"};
    const U8 priorities[] = {0, 200, 5};
    for (U32 i = 0; i < 3; i++) {
        const std::string src = pair.src(std::string(names[i]) + ".src", 3000);
        ASSERT_EQ(unit.sendFilePriorityCmd(0, PEER_EID, Class::CLASS_1, priorities[i], src.c_str(),
                                           pair.scratch.path(names[i]).c_str()),
                  Fw::CmdResponse::OK);
        if (i == 0) {
            pair.steps(2);
        }
    }
    const U32 first = unit.ev_TxFileQueued().at(0).transactionSeq;
    pair.steps(60);
    EXPECT_EQ(eofOrder(pair.link->fromA, 0), (std::vector<U32>{first, first + 1, first + 2}));
}

TEST(Priority, FileInUsesItsDefaultPriorityAndClass) {
    Pair pair;
    pair.unitConfig.maxPdusPerCycle = 1;
    pair.start();
    Unit& unit = *pair.unit;
    ASSERT_EQ(unit.setFileInDefaults(0, PEER_EID, Class::CLASS_2, Keep::KEEP), Fw::CmdResponse::OK);
    ASSERT_EQ(unit.setFileInDefaultPriority(150), Fw::CmdResponse::OK);
    const std::string src = pair.src("a.src", 3000);
    const std::string srcFileIn = pair.src("filein.src", 3000);
    const std::string srcUrgent = pair.src("urgent.src", 3000);
    const std::string srcLow = pair.src("low.src", 3000);
    ASSERT_EQ(
        unit.sendFilePriorityCmd(0, PEER_EID, Class::CLASS_1, 0, src.c_str(), pair.scratch.path("blocker").c_str()),
        Fw::CmdResponse::OK);
    pair.steps(2);
    ASSERT_EQ(unit.sendFilePriorityCmd(0, PEER_EID, Class::CLASS_1, 100, srcUrgent.c_str(),
                                       pair.scratch.path("urgent").c_str()),
              Fw::CmdResponse::OK);
    ASSERT_EQ(
        unit.sendFilePriorityCmd(0, PEER_EID, Class::CLASS_1, 200, srcLow.c_str(), pair.scratch.path("low").c_str()),
        Fw::CmdResponse::OK);
    ASSERT_EQ(unit.fileIn(srcFileIn.c_str(), pair.scratch.path("viaFileIn").c_str()).get_status(),
              Svc::SendFileStatus::STATUS_OK);
    // a fileIn request starts at the next cycle; its sequence number follows that of the commands
    ASSERT_EQ(unit.ev_TxFileQueued().size(), 3U);
    const U32 blocker = unit.ev_TxFileQueued().at(0).transactionSeq;
    const U32 urgent = blocker + 1;
    const U32 low = blocker + 2;
    const U32 viaFileIn = blocker + 3;
    pair.steps(1);
    ASSERT_EQ(unit.ev_TxFileQueued().size(), 4U);
    EXPECT_EQ(unit.ev_TxFileQueued().at(3).transactionSeq, viaFileIn);
    EXPECT_STREQ(unit.ev_TxFileQueued().at(3).sourceFileName.toChar(), srcFileIn.c_str());
    pair.steps(120);
    // priority 150 places it between the two commanded sends
    EXPECT_EQ(eofOrder(pair.link->fromA, 0), (std::vector<U32>{blocker, urgent, viaFileIn, low}));
    for (const Pdu& pdu : pair.link->fromA) {
        if (seqOf(pdu) == viaFileIn) {
            EXPECT_FALSE(unacknowledged(pdu)) << "FileInDefaultClass is Class 2";
        } else {
            EXPECT_TRUE(unacknowledged(pdu));
        }
    }
    EXPECT_GE(count(pair.link->fromB, false, PduField::ACK), 1U) << "the peer acknowledges the EOF of a Class 2 send";
    ASSERT_EQ(unit.fileDone().size(), 1U);
    EXPECT_EQ(unit.fileDone().at(0).resp.get_status(), Svc::SendFileStatus::STATUS_OK);

    // and Class 1 when the parameter says so
    ASSERT_EQ(unit.setFileInDefaults(0, PEER_EID, Class::CLASS_1, Keep::KEEP), Fw::CmdResponse::OK);
    const size_t before = pair.link->fromA.size();
    ASSERT_EQ(unit.fileIn(src.c_str(), pair.scratch.path("viaFileIn1").c_str()).get_status(),
              Svc::SendFileStatus::STATUS_OK);
    pair.steps(20);
    ASSERT_GT(pair.link->fromA.size(), before);
    for (size_t i = before; i < pair.link->fromA.size(); i++) {
        EXPECT_TRUE(unacknowledged(pair.link->fromA.at(i)));
    }
    EXPECT_EQ(unit.fileDone().size(), 2U);
}

TEST(FileIn, CommandedSendOnTheChannelOfAFileInTransferIsNotReportedOnFileDoneOut) {
    Pair pair;
    pair.unitConfig.maxPdusPerCycle = 1;
    pair.start();
    Unit& unit = *pair.unit;
    ASSERT_EQ(unit.setFileInDefaults(0, PEER_EID, Class::CLASS_2, Keep::KEEP), Fw::CmdResponse::OK);
    const std::string small = pair.src("small.src", 500);
    const std::string big = pair.src("big.src", 6000);
    ASSERT_EQ(unit.sendFileCmd(0, PEER_EID, Class::CLASS_1, Keep::KEEP, small.c_str(),
                               pair.scratch.path("small.dst").c_str()),
              Fw::CmdResponse::OK);
    ASSERT_EQ(unit.fileIn(big.c_str(), pair.scratch.path("big.dst").c_str()).get_status(),
              Svc::SendFileStatus::STATUS_OK);
    ASSERT_TRUE(pair.link->run(15, [&]() { return unit.ev_TxFileTransferCompleted().size() == 1; }));
    EXPECT_STREQ(unit.ev_TxFileTransferCompleted().at(0).srcFile.toChar(), small.c_str());
    EXPECT_EQ(unit.fileDone().size(), 0U) << "the commanded send is not the fileIn transfer";
    ASSERT_TRUE(pair.link->run(60, [&]() { return unit.ev_TxFileTransferCompleted().size() == 2; }));
    EXPECT_EQ(unit.fileDone().size(), 1U);
}

TEST(FileIn, ControlOctetsOfTheSourceNameAreReplacedInEvents) {
    Pair pair;
    pair.start();
    Unit& unit = *pair.unit;
    ASSERT_EQ(unit.setFileInDefaults(0, PEER_EID, Class::CLASS_1, Keep::KEEP), Fw::CmdResponse::OK);
    const std::string src = pair.src(
        "a\x01"
        "b.src",
        300);
    ASSERT_EQ(unit.fileIn(src.c_str(), pair.scratch.path("a.dst").c_str()).get_status(),
              Svc::SendFileStatus::STATUS_OK);
    pair.steps(2);
    ASSERT_EQ(unit.ev_TxFileQueued().size(), 1U);
    std::string expected = src;
    expected.replace(expected.find('\x01'), 1, "?");
    EXPECT_STREQ(unit.ev_TxFileQueued().at(0).sourceFileName.toChar(), expected.c_str());
    // and in the report of a request that is refused
    std::string tooLong(MaxFilePathSize, 'n');
    tooLong[1] = '\x01';
    EXPECT_EQ(unit.fileIn(tooLong.c_str(), pair.scratch.path("d").c_str()).get_status(),
              Svc::SendFileStatus::STATUS_INVALID);
    ASSERT_EQ(unit.ev_SendFileInitiateFail().size(), 1U);
    const std::string reported = unit.ev_SendFileInitiateFail().at(0).sourceFileName.toChar();
    EXPECT_EQ(reported.substr(0, 3), "n?n");
}

TEST(FileIn, FileDoneOutIsForTheFileInTransferOnly) {
    Pair pair;
    pair.unitConfig.maxPdusPerCycle = 1;
    pair.start();
    Unit& unit = *pair.unit;
    ASSERT_EQ(unit.setFileInDefaults(0, PEER_EID, Class::CLASS_2, Keep::KEEP), Fw::CmdResponse::OK);
    const std::string big = pair.src("big.src", 20000);
    const std::string small = pair.src("small.src", 500);
    const Svc::SendFileResponse response = unit.fileIn(big.c_str(), pair.scratch.path("big.dst").c_str());
    ASSERT_EQ(response.get_status(), Svc::SendFileStatus::STATUS_OK);
    pair.steps(2);
    // a commanded send on the other channel ends while the fileIn transfer runs
    ASSERT_EQ(unit.sendFileCmd(1, PEER_EID, Class::CLASS_2, Keep::KEEP, small.c_str(),
                               pair.scratch.path("small.dst").c_str()),
              Fw::CmdResponse::OK);
    ASSERT_TRUE(pair.link->run(15, [&]() { return unit.ev_TxFileTransferCompleted().size() == 1; }));
    EXPECT_EQ(unit.fileDone().size(), 0U) << "the commanded send is not the fileIn transfer";
    ASSERT_TRUE(pair.link->run(60, [&]() { return unit.ev_TxFileTransferCompleted().size() == 2; }));
    ASSERT_EQ(unit.fileDone().size(), 1U);
    EXPECT_EQ(unit.fileDone().at(0).resp.get_status(), Svc::SendFileStatus::STATUS_OK);
    EXPECT_EQ(unit.fileDone().at(0).resp.get_context(), response.get_context());
}

// ----------------------------------------------------------------------
// Sources and destinations
// ----------------------------------------------------------------------

TEST(SourceFile, DirectoryAsSourceFailsTheSend) {
    Pair pair;
    pair.start();
    Unit& unit = *pair.unit;
    const std::string dir = pair.scratch.mkdir("is_a_dir");
    ASSERT_EQ(unit.sendFileCmd(0, PEER_EID, Class::CLASS_2, Keep::DELETE, dir.c_str(), pair.scratch.path("d").c_str()),
              Fw::CmdResponse::OK);
    pair.steps(5);
    ASSERT_EQ(unit.ev_TxFileTransferFailed().size(), 1U);
    EXPECT_STREQ(unit.ev_TxFileTransferFailed().at(0).srcFile.toChar(), dir.c_str());
    EXPECT_EQ(pair.link->fromA.size(), 0U);
    EXPECT_EQ(unit.telemetry(0).get_faultFileOpen(), 1U);
    ASSERT_EQ(unit.fileIn(dir.c_str(), pair.scratch.path("d").c_str()).get_status(), Svc::SendFileStatus::STATUS_OK);
    pair.steps(5);
    EXPECT_EQ(unit.ev_TxFileTransferFailed().size(), 2U);
    ASSERT_EQ(unit.fileDone().size(), 1U);
    EXPECT_EQ(unit.fileDone().at(0).resp.get_status(), Svc::SendFileStatus::STATUS_ERROR);
    EXPECT_EQ(pair.link->fromA.size(), 0U);
    EXPECT_EQ(unit.telemetry(0).get_faultFileOpen(), 2U);
    struct stat info;
    EXPECT_EQ(::stat(dir.c_str(), &info), 0) << "the directory stays";
}

TEST(EntityId, PlaybackAndPollCarryADestinationAbove16Bits) {
    for (const EntityId peerEid : {static_cast<EntityId>(65536), static_cast<EntityId>(1U << 24)}) {
        SCOPED_TRACE(peerEid);
        Pair pair;
        pair.peerConfig.localEid = peerEid;
        pair.start();
        Unit& unit = *pair.unit;
        const std::string srcDir = pair.scratch.mkdir("src");
        const std::string pollDir = pair.scratch.mkdir("poll");
        const std::string dstDir = pair.scratch.mkdir("dst");
        writeFile(srcDir + "/played", 700);
        ASSERT_EQ(unit.playbackCmd(0, peerEid, Class::CLASS_2, Keep::KEEP, srcDir.c_str(), dstDir.c_str()),
                  Fw::CmdResponse::OK);
        ASSERT_EQ(unit.pollCmd(1, 0, peerEid, Class::CLASS_2, 1, pollDir.c_str(), dstDir.c_str()), Fw::CmdResponse::OK);
        writeFile(pollDir + "/polled", 700);
        pair.steps(40);
        ASSERT_GE(pair.link->fromA.size(), 6U);
        for (const Pdu& pdu : pair.link->fromA) {
            EXPECT_EQ(destOf(pdu), peerEid);
        }
        EXPECT_EQ(countOn(pair.link->fromA, 0) > 0, true);
        EXPECT_EQ(countOn(pair.link->fromA, 1) > 0, true);
        EXPECT_TRUE(fileExists(dstDir + "/played"));
        EXPECT_TRUE(fileExists(dstDir + "/polled"));
        ASSERT_EQ(unit.ev_TxFileTransferCompleted().size(), 2U);
        EXPECT_EQ(unit.ev_TxFileTransferCompleted().at(0).destEid, peerEid);
        EXPECT_EQ(unit.ev_TxFileTransferCompleted().at(1).destEid, peerEid);
    }
}

// ----------------------------------------------------------------------
// Failure paths reached from ground input
// ----------------------------------------------------------------------

TEST(FileIn, OverLongNamesAreRefused) {
    Pair pair;
    pair.start();
    Unit& unit = *pair.unit;
    const std::string tooLong(MaxFilePathSize, 'n');
    const std::string longest(MaxFilePathSize - 1, 'n');
    EXPECT_EQ(unit.fileIn(tooLong.c_str(), pair.scratch.path("d").c_str()).get_status(),
              Svc::SendFileStatus::STATUS_INVALID);
    EXPECT_EQ(unit.fileIn("s", tooLong.c_str()).get_status(), Svc::SendFileStatus::STATUS_INVALID);
    ASSERT_EQ(unit.ev_SendFileInitiateFail().size(), 2U);
    EXPECT_STREQ(unit.ev_SendFileInitiateFail().at(0).sourceFileName.toChar(), tooLong.c_str());
    EXPECT_STREQ(unit.ev_SendFileInitiateFail().at(1).sourceFileName.toChar(), "s");
    pair.steps(3);
    EXPECT_EQ(unit.fileDone().size(), 0U);
    EXPECT_EQ(pair.link->fromA.size(), 0U);
    // one octet shorter is a name the request holds
    EXPECT_EQ(unit.fileIn(longest.c_str(), pair.scratch.path("d").c_str()).get_status(),
              Svc::SendFileStatus::STATUS_OK);
    pair.steps(3);
    EXPECT_EQ(unit.fileDone().size(), 1U);
}

TEST(RxPath, DestinationLongerThanAFilePathIsRejected) {
    Pair pair;
    // A command of the peer carries a name of at most 40 octets and the parameter buffer does not hold a
    // long directory, so the length comes from the working directory that a relative rx_dir is resolved from
    // the length that counts is that of the working directory as getcwd gives it, with the symbolic links of
    // the scratch directory resolved (/tmp is one on macOS)
    char realRoot[PATH_MAX];
    ASSERT_NE(::realpath(pair.scratch.root().c_str(), realRoot), nullptr);
    const FwSizeType rootSize = ::strlen(realRoot) + 1;
    ASSERT_LT(rootSize, MaxFilePathSize - 21U);
    const std::string rxDir = pair.scratch.mkdir(std::string(MaxFilePathSize - 21 - rootSize, 'r'));
    char cwd[PATH_MAX];
    ASSERT_NE(::getcwd(cwd, sizeof(cwd)), nullptr);
    ASSERT_EQ(::chdir(rxDir.c_str()), 0);
    struct Restore {
        const char* m_dir;
        ~Restore() { EXPECT_EQ(::chdir(m_dir), 0); }
    } restore{cwd};
    char resolvedRxDir[PATH_MAX];
    ASSERT_NE(::getcwd(resolvedRxDir, sizeof(resolvedRxDir)), nullptr);
    ASSERT_EQ(::strlen(resolvedRxDir), MaxFilePathSize - 21U);
    pair.unitConfig.rxDir = ".";
    pair.start();
    const std::string src = pair.src("a.src");
    // the resolved path of the first is one octet short of the limit, that of the second is at it
    const std::string fits(19, 'f');
    const std::string tooLong(20, 'g');
    pair.peerSends(src, fits, Class::CLASS_1);
    pair.steps(15);
    EXPECT_EQ(pair.unit->ev_RxDestPathRejected().size(), 0U);
    EXPECT_EQ(pair.unit->ev_RxFileTransferCompleted().size(), 1U);
    pair.peerSends(src, tooLong, Class::CLASS_1);
    pair.steps(15);
    ASSERT_EQ(pair.unit->ev_RxDestPathRejected().size(), 1U);
    EXPECT_EQ(pair.unit->ev_RxDestPathRejected().at(0).reason, RxDestPathRejectReason::TOO_LONG);
    EXPECT_EQ(pair.unit->ev_RxDestPathRejected().at(0).channelId, 0U);
    EXPECT_EQ(pair.unit->ev_RxDestPathRejected().at(0).srcEid, PEER_EID);
    EXPECT_EQ(pair.unit->ev_RxFileTransferCompleted().size(), 1U);
    EXPECT_TRUE(sameContent(src, rxDir + "/" + fits));
    EXPECT_EQ(countEntries(rxDir), 1U);
}

TEST(RxPath, DestinationThatDoesNotFitAnOsPathIsRejected) {
    Pair pair;
    // rx_dir resolves to FileNameStringSize - 40 characters: it fits the Os path buffer, and a destination
    // name of the peer (at most 40 octets) can fill what is left of that buffer
    char realRoot[PATH_MAX];
    ASSERT_NE(::realpath(pair.scratch.root().c_str(), realRoot), nullptr);
    const FwSizeType rootSize = ::strlen(realRoot) + 1;
    const FwSizeType rxDirSize = static_cast<FwSizeType>(FileNameStringSize) - 40;
    ASSERT_LT(rootSize, rxDirSize);
    // every destination under it is longer than an engine path, so none is stored
    ASSERT_GE(rxDirSize, static_cast<FwSizeType>(MaxFilePathSize));
    const std::string rxDir = pair.scratch.mkdir(std::string(rxDirSize - rootSize, 'r'));
    char cwd[PATH_MAX];
    ASSERT_NE(::getcwd(cwd, sizeof(cwd)), nullptr);
    ASSERT_EQ(::chdir(rxDir.c_str()), 0);
    struct Restore {
        const char* m_dir;
        ~Restore() { EXPECT_EQ(::chdir(m_dir), 0); }
    } restore{cwd};
    char resolvedRxDir[PATH_MAX];
    ASSERT_NE(::getcwd(resolvedRxDir, sizeof(resolvedRxDir)), nullptr);
    ASSERT_EQ(::strlen(resolvedRxDir), rxDirSize);
    pair.unitConfig.rxDir = ".";
    pair.start();
    const std::string src = pair.src("a.src");
    // rx_dir, "/", the name and the terminator: the first fills the buffer of FileNameStringSize octets and
    // is refused for the length of an engine path, the second does not fit the buffer
    const std::string fits(38, 'f');
    const std::string tooLong(39, 'g');
    pair.peerSends(src, fits, Class::CLASS_1);
    pair.steps(15);
    ASSERT_EQ(pair.unit->ev_RxDestPathRejected().size(), 1U);
    EXPECT_EQ(pair.unit->ev_RxDestPathRejected().at(0).reason, RxDestPathRejectReason::TOO_LONG);
    pair.peerSends(src, tooLong, Class::CLASS_1);
    pair.steps(15);
    ASSERT_EQ(pair.unit->ev_RxDestPathRejected().size(), 2U);
    EXPECT_EQ(pair.unit->ev_RxDestPathRejected().at(1).reason, RxDestPathRejectReason::PATH_UNRESOLVABLE);
    EXPECT_EQ(pair.unit->ev_RxDestPathRejected().at(1).channelId, 0U);
    EXPECT_EQ(pair.unit->ev_RxDestPathRejected().at(1).srcEid, PEER_EID);
    EXPECT_EQ(pair.unit->ev_RxFileTransferCompleted().size(), 0U);
    EXPECT_EQ(countEntries(rxDir), 0U);
}

TEST(RxPath, ReceiveDirectoryThatCannotBeResolvedRejectsTheReception) {
    Pair pair;
    // a relative rx_dir under a working directory so long that the two do not fit a file name
    const FwSizeType rootSize = pair.scratch.root().size() + 1;
    const std::string cwdLong = pair.scratch.mkdir(std::string(230 - rootSize, 'w'));
    ASSERT_EQ(cwdLong.size(), 230U);
    char cwd[PATH_MAX];
    ASSERT_NE(::getcwd(cwd, sizeof(cwd)), nullptr);
    ASSERT_EQ(::chdir(cwdLong.c_str()), 0);
    struct Restore {
        const char* m_dir;
        ~Restore() { EXPECT_EQ(::chdir(m_dir), 0); }
    } restore{cwd};
    pair.unitConfig.rxDir = "relative-receive-directory";
    pair.start();
    const std::string src = pair.src("a.src");
    const std::string dst = pair.scratch.path("a.dst");
    pair.peerSends(src, dst, Class::CLASS_1);
    pair.steps(15);
    ASSERT_EQ(pair.unit->ev_RxDestPathRejected().size(), 1U);
    EXPECT_EQ(pair.unit->ev_RxDestPathRejected().at(0).reason, RxDestPathRejectReason::RX_DIR_UNRESOLVABLE);
    EXPECT_EQ(pair.unit->ev_RxFileTransferCompleted().size(), 0U);
    EXPECT_EQ(pair.unit->ev_RxFileTransferFailed().size(), 1U);
    EXPECT_FALSE(fileExists(dst));
    EXPECT_EQ(countEntries(pair.unitConfig.tmpDir), 0U);
}

TEST(Output, BufferOfASendThatEndsBeforeItsPduIsReturnedOnItsChannel) {
    Pair pair;
    pair.unitConfig.maxPdusPerCycle = 1;
    pair.start();
    Unit& unit = *pair.unit;
    const std::string src = pair.src("a.src", 9000);
    ASSERT_EQ(unit.sendFileCmd(1, PEER_EID, Class::CLASS_1, Keep::KEEP, src.c_str(), pair.scratch.path("d").c_str()),
              Fw::CmdResponse::OK);
    pair.steps(3);
    // the file can no longer be read: the engine has taken a buffer for the File Data PDU it cannot fill
    unit.failOpenFiles();
    unit.deallocatedOn.clear();
    const size_t sent = pair.link->fromA.size();
    pair.steps(3);
    EXPECT_EQ(pair.link->fromA.size(), sent);
    ASSERT_GE(unit.deallocatedOn.size(), 1U);
    for (const FwIndexType port : unit.deallocatedOn) {
        EXPECT_EQ(port, 1);
    }
    EXPECT_EQ(unit.ev_TxFileTransferFailed().size(), 1U);
}

// ----------------------------------------------------------------------
// A transaction that ends while suspended is freed
// ----------------------------------------------------------------------

TEST(Control, SuspendedThenAbandonedSendIsFreed) {
    Pair pair;
    pair.unitConfig.maxPdusPerCycle = 1;
    pair.unitConfig.inactivityTimer = 5;
    pair.start();
    Unit& unit = *pair.unit;
    pair.steps(1);
    const U32 freeAtStart = unit.telemetry(0).get_queueFree();
    const std::string src = pair.src("a.src", 9000);
    ASSERT_EQ(unit.sendFileCmd(0, PEER_EID, Class::CLASS_2, Keep::KEEP, src.c_str(), pair.scratch.path("d").c_str()),
              Fw::CmdResponse::OK);
    const TransactionSeq seq = unit.ev_TxFileQueued().at(0).transactionSeq;
    pair.steps(3);
    pair.link->filter = nothingIsHeard();
    ASSERT_EQ(unit.suspendResumeCmd(0, seq, UNIT_EID, SuspendResume::SUSPEND), Fw::CmdResponse::OK);
    ASSERT_EQ(unit.abandonCmd(0, seq, UNIT_EID), Fw::CmdResponse::OK);
    pair.steps(12);
    EXPECT_EQ(unit.telemetry(0).get_queueTxActive(), 0U);
    EXPECT_EQ(unit.telemetry(0).get_queueFree(), freeAtStart);
}

TEST(Control, SuspendedThenAbandonedReceptionIsFreed) {
    Pair pair;
    pair.peerConfig.maxPdusPerCycle = 1;
    pair.unitConfig.inactivityTimer = 5;
    pair.start();
    Unit& unit = *pair.unit;
    pair.steps(1);
    const U32 freeAtStart = unit.telemetry(0).get_queueFree();
    const std::string src = pair.src("a.src", 9000);
    pair.peerSends(src, pair.scratch.path("d"));
    pair.steps(4);
    pair.link->filter = nothingIsHeard();
    ASSERT_EQ(unit.suspendResumeCmd(0, 1, PEER_EID, SuspendResume::SUSPEND), Fw::CmdResponse::OK);
    ASSERT_EQ(unit.abandonCmd(0, 1, PEER_EID), Fw::CmdResponse::OK);
    pair.steps(12);
    EXPECT_EQ(unit.telemetry(0).get_queueRx(), 0U);
    EXPECT_EQ(unit.telemetry(0).get_queueFree(), freeAtStart);
}

// The engine does not run a suspended transaction, so one the peer cancels waits for RESUME
TEST(Control, SuspendedReceptionCanceledByThePeerIsFreedOnceResumed) {
    Pair pair;
    pair.peerConfig.maxPdusPerCycle = 1;
    pair.unitConfig.inactivityTimer = 5;
    pair.start();
    Unit& unit = *pair.unit;
    pair.steps(1);
    const U32 freeAtStart = unit.telemetry(0).get_queueFree();
    const std::string src = pair.src("a.src", 9000);
    pair.peerSends(src, pair.scratch.path("d"), Class::CLASS_1);
    pair.steps(4);
    ASSERT_EQ(unit.suspendResumeCmd(0, 1, PEER_EID, SuspendResume::SUSPEND), Fw::CmdResponse::OK);
    ASSERT_TRUE(pair.peer->cancel(0, 1, PEER_EID));
    pair.steps(20);
    EXPECT_EQ(unit.telemetry(0).get_queueRx(), 1U);
    ASSERT_EQ(unit.suspendResumeCmd(0, 1, PEER_EID, SuspendResume::RESUME), Fw::CmdResponse::OK);
    pair.steps(20);
    EXPECT_EQ(unit.telemetry(0).get_queueRx(), 0U);
    EXPECT_EQ(unit.telemetry(0).get_queueFree(), freeAtStart);
    EXPECT_EQ(unit.ev_RxFileTransferFailed().size(), 1U);
}

// ----------------------------------------------------------------------
// Abandon of a reception that owes a PDU (CFCFDP-013, CFCFDP-019)
// ----------------------------------------------------------------------

namespace {

//! Hand the unit the Metadata and EOF PDUs of a Class 2 send of the peer, and none of its File Data
void deliverMetadataAndEof(Pair& pair, U32 fileSize) {
    pair.link->filter = [](LinkDirection, Pdu&) { return false; };
    const std::string src = pair.src("a.src", fileSize);
    pair.peerSends(src, pair.scratch.path("a.dst"), Class::CLASS_2);
    pair.steps(12);
    U32 delivered = 0;
    for (const Pdu& pdu : pair.link->fromB) {
        if (!PduField::isFileData(pdu) && ((PduField::directive(pdu) == PduField::METADATA) ||
                                           ((PduField::directive(pdu) == PduField::EOF_PDU) && (delivered == 1)))) {
            pair.unit->receive(pdu);
            delivered++;
        }
    }
    ASSERT_EQ(delivered, 2U);
}

}  // namespace

TEST(Control, AbandonedReceptionThatHasSentItsNakSendsNothingMore) {
    Pair pair;
    pair.peerConfig.maxPdusPerCycle = 1;
    pair.unitConfig.inactivityTimer = 5;
    pair.start();
    deliverMetadataAndEof(pair, 3000);
    // the unit acknowledges the EOF and asks for the File Data
    pair.steps(2);
    ASSERT_GE(count(pair.link->fromA, false, PduField::NAK), 1U);
    const size_t sent = pair.link->fromA.size();
    ASSERT_EQ(pair.unit->abandonCmd(0, 1, PEER_EID), Fw::CmdResponse::OK);
    pair.steps(30);
    EXPECT_EQ(pair.link->fromA.size(), sent);
    EXPECT_EQ(pair.unit->telemetry(0).get_queueRx(), 0U);
    EXPECT_EQ(pair.unit->ev_RxFileTransferFailed().size(), 1U);
    EXPECT_EQ(countEntries(pair.unitConfig.tmpDir), 0U);
}

TEST(Control, AbandonedReceptionThatOwesANakSendsNone) {
    bool owed = false;
    for (U32 before = 0; before <= 3; before++) {
        SCOPED_TRACE(before);
        Pair pair;
        pair.unitConfig.inactivityTimer = 5;
        pair.start();
        deliverMetadataAndEof(pair, 3000);
        // the engine sends one of the ACK of EOF and the NAK a cycle
        pair.steps(before);
        if ((count(pair.link->fromA, false, PduField::ACK) == 0U) ||
            (count(pair.link->fromA, false, PduField::NAK) != 0U)) {
            continue;
        }
        owed = true;
        const size_t sent = pair.link->fromA.size();
        ASSERT_EQ(pair.unit->abandonCmd(0, 1, PEER_EID), Fw::CmdResponse::OK);
        pair.steps(30);
        EXPECT_EQ(pair.link->fromA.size(), sent) << "NAK of the abandoned reception";
        EXPECT_EQ(pair.unit->telemetry(0).get_queueRx(), 0U);
    }
    EXPECT_TRUE(owed) << "no step abandoned a reception between its ACK of EOF and its NAK";
}

TEST(Control, AbandonedReceptionThatOwesAFinSendsNone) {
    U32 abandoned = 0;
    for (U32 before = 3; before <= 10; before++) {
        SCOPED_TRACE(before);
        Pair pair;
        pair.start();
        pair.peerSends(pair.src("a.src", 300), pair.scratch.path("a.dst"));
        pair.steps(before - 3);
        // no buffer for three cycles: what the reception owes stays owed
        pair.unit->failAllocation = true;
        pair.steps(3);
        pair.link->filter = [](LinkDirection d, Pdu&) { return d == LinkDirection::A_TO_B; };
        const size_t sent = pair.link->fromA.size();
        if (pair.unit->abandonCmd(0, 1, PEER_EID) != Fw::CmdResponse::OK) {
            continue;  // the reception has ended
        }
        abandoned++;
        pair.unit->failAllocation = false;
        pair.steps(20);
        EXPECT_EQ(pair.link->fromA.size(), sent) << "PDU of the abandoned reception";
    }
    EXPECT_GT(abandoned, 0U);
}

TEST(Control, AbandonedReceptionThatOwesAnAckOfEofSendsNoPdu) {
    Pair pair;
    pair.unitConfig.inactivityTimer = 5;
    pair.start();
    deliverMetadataAndEof(pair, 100);
    const size_t sent = pair.link->fromA.size();
    // before the cycle that would acknowledge the EOF
    ASSERT_EQ(pair.unit->abandonCmd(0, 1, PEER_EID), Fw::CmdResponse::OK);
    pair.steps(30);
    EXPECT_EQ(pair.link->fromA.size(), sent);
    EXPECT_EQ(pair.unit->telemetry(0).get_queueRx(), 0U);
}

TEST(Control, SuspendedThenAbandonedReceptionsDoNotExhaustTheChannel) {
    Pair pair;
    pair.unitConfig.inactivityTimer = 5;
    pair.start();
    for (U32 seq = 1; seq <= MaxSimultaneousRx; seq++) {
        deliverMetadataAndEof(pair, 3000);
        pair.link->fromB.clear();
        ASSERT_EQ(pair.unit->suspendResumeCmd(0, seq, PEER_EID, SuspendResume::SUSPEND), Fw::CmdResponse::OK);
        ASSERT_EQ(pair.unit->abandonCmd(0, seq, PEER_EID), Fw::CmdResponse::OK);
    }
    pair.steps(30);
    EXPECT_EQ(pair.unit->telemetry(0).get_queueRx(), 0U);
}

// ----------------------------------------------------------------------
// Burst of received buffers beyond the component queue
// ----------------------------------------------------------------------

// Received PDUs leave a quarter of the queue, and no fewer than four messages, to the other ports
static void buffersBeyondTheShareOfTheQueueAreReturnedAndReported(const U32 depth, const U32 share) {
    Pair pair;
    pair.unitConfig.queueDepth = depth;
    pair.start();
    std::vector<U8> data(40, 0);
    // seven beyond the share: the event history of the tester keeps ten
    const U32 total = share + 7;
    pair.unit->clear();
    pair.unit->burst(1, data, total);
    EXPECT_EQ(pair.unit->m_dataInReturned, 0U) << "nothing is returned by the sender's call";
    pair.unit->dispatchAll();
    EXPECT_EQ(pair.unit->m_dataInReturned, total) << "every buffer is returned once";
    // those held for return as those queued: on the port of the channel
    ASSERT_EQ(pair.unit->m_dataInReturnPorts.size(), static_cast<size_t>(total));
    for (const FwIndexType port : pair.unit->m_dataInReturnPorts) {
        EXPECT_EQ(port, 1);
    }
    EXPECT_EQ(pair.unit->m_dataInReturnData, data.data());
    U32 queueFull = 0;
    for (U32 i = 0; i < pair.unit->ev_RxBufferDropped().size(); i++) {
        if (pair.unit->ev_RxBufferDropped().at(i).reason == CfRxDropReason::QUEUE_FULL) {
            EXPECT_EQ(pair.unit->ev_RxBufferDropped().at(i).channelId, 1U);
            EXPECT_EQ(pair.unit->ev_RxBufferDropped().at(i).size, data.size());
            queueFull++;
        }
    }
    EXPECT_EQ(queueFull, total - share);
    // and the unit still receives
    const std::string src = pair.src("a.src");
    const std::string dst = pair.scratch.path("a.dst");
    pair.peerSends(src, dst);
    pair.steps(20);
    EXPECT_TRUE(sameContent(src, dst));
    EXPECT_EQ(pair.unit->m_returnedInDataIn, 0U);
}

TEST(Input, BuffersBeyondTheShareOfTheQueueAreReturnedAndReported) {
    {
        SCOPED_TRACE("the reserve is the four messages");
        buffersBeyondTheShareOfTheQueueAreReturnedAndReported(10, 6);
    }
    {
        SCOPED_TRACE("the reserve is the quarter");
        buffersBeyondTheShareOfTheQueueAreReturnedAndReported(40, 30);
    }
}

TEST(Input, BuffersHeldForReturnAreReturnedByTheCycleWhenNoPduIsQueued) {
    Pair pair;
    pair.start();
    Unit& unit = *pair.unit;
    std::vector<U8> data(40, 0);
    const U32 depth = static_cast<U32>(CfCfdpManagerTester::TEST_INSTANCE_QUEUE_DEPTH);
    unit.clear();
    // messages of another port take the share of the PDUs: every buffer is held for return
    unit.queuePings(depth - 4);
    unit.burst(1, data, 3);
    unit.dispatchAll();
    EXPECT_EQ(unit.pings().size(), static_cast<size_t>(depth - 4));
    EXPECT_EQ(unit.m_dataInReturned, 0U) << "no PDU was queued, and no cycle has run";
    EXPECT_EQ(unit.ev_RxBufferDropped().size(), 0U);
    unit.queueCycle();
    unit.dispatchAll();
    EXPECT_EQ(unit.m_dataInReturned, 3U);
    ASSERT_EQ(unit.m_dataInReturnPorts.size(), 3U);
    ASSERT_EQ(unit.ev_RxBufferDropped().size(), 3U);
    for (U32 i = 0; i < 3; i++) {
        EXPECT_EQ(unit.m_dataInReturnPorts.at(i), 1);
        EXPECT_EQ(unit.ev_RxBufferDropped().at(i).reason, CfRxDropReason::QUEUE_FULL);
        EXPECT_EQ(unit.ev_RxBufferDropped().at(i).channelId, 1U);
    }
    EXPECT_EQ(unit.m_returnedInDataIn, 0U);
}

TEST(Input, BurstOfBuffersLeavesRoomForTheCycleACommandAndAReturnedBuffer) {
    Pair pair;
    pair.start();
    Unit& unit = *pair.unit;
    std::vector<U8> data(40, 0);
    const U32 total = 3 * static_cast<U32>(CfCfdpManagerTester::TEST_INSTANCE_QUEUE_DEPTH);
    unit.clear();
    // nothing is dispatched between the burst and the messages of the other ports
    unit.burst(0, data, total);
    unit.queueCycleCommandAndPing();
    unit.dispatchAll();
    EXPECT_EQ(unit.m_dataInReturned, total) << "every buffer is returned once";
    EXPECT_EQ(unit.m_returnedInDataIn, 0U) << "and none in the context of the sender";
    ASSERT_GT(unit.n_ChannelTelemetry(), 0U) << "the cycle ran";
    ASSERT_EQ(unit.responses().size(), 1U);
    EXPECT_EQ(unit.responses().at(0).response, Fw::CmdResponse::OK);
}

TEST(Input, BuffersBeyondThoseHeldForReturnTakeTheReserveOfTheQueue) {
    Pair pair;
    pair.start();
    Unit& unit = *pair.unit;
    std::vector<U8> data(40, 0);
    const U32 depth = static_cast<U32>(CfCfdpManagerTester::TEST_INSTANCE_QUEUE_DEPTH);
    // the share of the queue, the 32 buffers held for return, and the reserve of the queue
    const U32 total = depth + 32;
    unit.clear();
    unit.burst(1, data, total);
    EXPECT_EQ(unit.m_dataInReturned, 0U);
    unit.dispatchAll();
    EXPECT_EQ(unit.m_dataInReturned, total) << "every buffer is returned once";
    EXPECT_EQ(unit.m_returnedInDataIn, 0U);
    U32 queueFull = 0;
    for (U32 i = 0; i < unit.ev_RxBufferDropped().size(); i++) {
        queueFull += (unit.ev_RxBufferDropped().at(i).reason == CfRxDropReason::QUEUE_FULL) ? 1 : 0;
    }
    EXPECT_EQ(queueFull, 10U) << "the event is throttled";
    // after its 60 seconds the event is reported again
    unit.setTestTime(Fw::Time(TimeBase::TB_NONE, 61, 0));
    unit.clear();
    unit.burst(1, data, depth);
    unit.dispatchAll();
    queueFull = 0;
    for (U32 i = 0; i < unit.ev_RxBufferDropped().size(); i++) {
        queueFull += (unit.ev_RxBufferDropped().at(i).reason == CfRxDropReason::QUEUE_FULL) ? 1 : 0;
    }
    EXPECT_EQ(queueFull, 4U);
}

TEST(Input, BufferBeyondTheQueueAndThoseHeldForReturnAsserts) {
    // the scratch directory is of the test, not of the process that dies
    ScratchDir scratch;
    NodeConfig config;
    config.localEid = UNIT_EID;
    config.tmpDir = scratch.mkdir("tmp");
    EXPECT_DEATH(
        {
            Unit unit(config);
            std::vector<U8> data(40, 0);
            const U32 depth = static_cast<U32>(CfCfdpManagerTester::TEST_INSTANCE_QUEUE_DEPTH);
            unit.burst(1, data, depth + 33);
        },
        // the assertion of pduIn_overflowHook, with the channel and the size of the buffer
        "CfCfdpManager\\.cpp:[0-9]+\" 1 40");
}

TEST(Cleanup, BuffersHeldForReturnAreReturned) {
    Pair pair;
    pair.start();
    Unit& unit = *pair.unit;
    std::vector<U8> data(40, 0);
    const U32 depth = static_cast<U32>(CfCfdpManagerTester::TEST_INSTANCE_QUEUE_DEPTH);
    unit.burst(0, data, depth);
    ASSERT_EQ(unit.m_dataInReturned, 0U);
    unit.component.cleanup();
    EXPECT_EQ(unit.m_dataInReturned, 4U) << "those not queued";
    unit.dispatchAll();
    EXPECT_EQ(unit.m_dataInReturned, depth) << "and those queued, when dispatched";
    // the engine is not ready after cleanup
    const std::string src = pair.src("a.src");
    const std::string dst = pair.scratch.path("a.dst");
    const U32 notReady = unit.n_EngineNotReady();
    EXPECT_EQ(unit.sendFileCmd(0, PEER_EID, Class::CLASS_1, Keep::KEEP, src.c_str(), dst.c_str()),
              Fw::CmdResponse::EXECUTION_ERROR);
    EXPECT_EQ(unit.fileIn(src.c_str(), dst.c_str()).get_status(), Svc::SendFileStatus::STATUS_INVALID);
    EXPECT_EQ(unit.n_EngineNotReady(), notReady + 2);
    pair.link->fromA.clear();
    pair.steps(3);
    EXPECT_TRUE(pair.link->fromA.empty());
    EXPECT_EQ(unit.fileDone().size(), 0U);
}

TEST(Cleanup, EveryRequestOfAFullFileInQueueIsReportedFailed) {
    Pair pair;
    pair.start();
    Unit& unit = *pair.unit;
    const std::string src = pair.src("a.src", 500);
    const U32 depth = static_cast<U32>(pair.unitConfig.fileQueueDepth);
    for (U32 i = 0; i < depth; i++) {
        ASSERT_EQ(unit.fileIn(src.c_str(), pair.scratch.path("d" + std::to_string(i)).c_str()).get_status(),
                  Svc::SendFileStatus::STATUS_OK);
    }
    unit.component.cleanup();
    ASSERT_EQ(unit.fileDone().size(), depth);
    for (U32 i = 0; i < depth; i++) {
        EXPECT_EQ(unit.fileDone().at(i).resp.get_status(), Svc::SendFileStatus::STATUS_ERROR) << i;
    }
}

TEST(Cleanup, FileInRequestsAndTransfersAreReportedFailed) {
    Pair pair;
    pair.unitConfig.maxPdusPerCycle = 1;
    pair.start();
    Unit& unit = *pair.unit;
    ASSERT_EQ(unit.setFileInDefaults(0, PEER_EID, Class::CLASS_2, Keep::KEEP), Fw::CmdResponse::OK);
    const std::string running = pair.src("running.src", 20000);
    const std::string queued = pair.src("queued.src", 500);
    ASSERT_EQ(unit.fileIn(running.c_str(), pair.scratch.path("running.dst").c_str()).get_status(),
              Svc::SendFileStatus::STATUS_OK);
    pair.steps(2);
    ASSERT_EQ(unit.fileIn(queued.c_str(), pair.scratch.path("queued.dst").c_str()).get_status(),
              Svc::SendFileStatus::STATUS_OK);
    ASSERT_EQ(unit.fileDone().size(), 0U);
    // a playback whose directory the engine holds open, beside the source file of the send
    const std::string srcDir = pair.scratch.mkdir("pb");
    for (U32 i = 0; i < 8; i++) {
        writeFile(srcDir + "/f" + std::to_string(i), 3000);
    }
    ASSERT_EQ(unit.playbackCmd(1, PEER_EID, Class::CLASS_2, Keep::KEEP, srcDir.c_str(), pair.scratch.path("d").c_str()),
              Fw::CmdResponse::OK);
    pair.steps(2);
    ASSERT_GE(unit.openDirectories(), 1U);
    // and a request that no cycle has taken off the queue
    const std::string waiting = pair.src("waiting.src", 500);
    const Svc::SendFileResponse accepted = unit.fileIn(waiting.c_str(), pair.scratch.path("waiting.dst").c_str());
    ASSERT_EQ(accepted.get_status(), Svc::SendFileStatus::STATUS_OK);
    const U32 descriptorsOpen = countEntries(OPEN_DESCRIPTORS);
    unit.component.cleanup();
    EXPECT_EQ(unit.openDirectories(), 0U);
    // the source file of the send, one of the playback at least, and the directory are closed
    EXPECT_LE(countEntries(OPEN_DESCRIPTORS) + 3U, descriptorsOpen);
    ASSERT_EQ(unit.fileDone().size(), 3U);
    for (U32 i = 0; i < 3; i++) {
        EXPECT_EQ(unit.fileDone().at(i).resp.get_status(), Svc::SendFileStatus::STATUS_ERROR) << i;
    }
    // and not a second time
    unit.component.cleanup();
    EXPECT_EQ(unit.fileDone().size(), 3U);
}

TEST(MoveDir, TargetThatDoesNotFitAFilePathLeavesTheSourceInPlace) {
    Pair pair;
    // a directory whose path leaves room for "/a" and no more
    std::string moveDir = pair.scratch.path("m");
    ASSERT_EQ(::mkdir(moveDir.c_str(), 0700), 0);
    while (moveDir.size() < (MaxFilePathSize - 4)) {
        const size_t room = (MaxFilePathSize - 4) - moveDir.size();
        moveDir += "/" + std::string(std::min<size_t>(room - 1, 60), 'd');
        ASSERT_EQ(::mkdir(moveDir.c_str(), 0700), 0);
    }
    ASSERT_EQ(moveDir.size(), static_cast<size_t>(MaxFilePathSize - 4));
    // the parameter holds one directory of this length, not two
    pair.unitConfig.adjust = [&moveDir](U8 channel, ChannelParams& params) {
        params.set_move_dir(Fw::String((channel == 0) ? moveDir.c_str() : ""));
    };
    pair.start();
    const std::string first = pair.src("abcdefgh.src");
    const std::string second = pair.src("abcdefgi.src");
    for (const std::string& src : {first, second}) {
        ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_2, Keep::DELETE, src.c_str(),
                                         pair.scratch.path("d").c_str()),
                  Fw::CmdResponse::OK);
        pair.steps(15);
    }
    EXPECT_EQ(pair.unit->ev_TxFileTransferCompleted().size(), 2U);
    EXPECT_EQ(countEntries(moveDir), 0U) << "no file under a shortened name";
    EXPECT_TRUE(fileExists(first));
    EXPECT_TRUE(fileExists(second));
}

// ----------------------------------------------------------------------
// Checksum budget of a cycle
// ----------------------------------------------------------------------

TEST(Parameters, LargestRxCrcCalcBytesPerCycleStillReceives) {
    Pair pair;
    pair.start();
    ASSERT_EQ(pair.unit->setRxCrcCalcBytesPerCycle(0xFFFFFFFFU), Fw::CmdResponse::OK);
    const std::string src = pair.src("a.src", 20000);
    const std::string dst = pair.scratch.path("a.dst");
    pair.peerSends(src, dst);
    pair.steps(40);
    EXPECT_TRUE(sameContent(src, dst));
}

TEST(Parameters, AckTimerAndAckLimitSetTheNakRoundsOfAReception) {
    for (const U32 timer : {1U, 3U}) {
        for (const U8 limit : {static_cast<U8>(2), static_cast<U8>(4)}) {
            SCOPED_TRACE(timer);
            SCOPED_TRACE(static_cast<U32>(limit));
            Pair pair;
            pair.unitConfig.ackTimer = timer;
            pair.unitConfig.ackLimit = limit;
            pair.unitConfig.nackLimit = 10;
            pair.unitConfig.inactivityTimer = 200;
            pair.start();
            // one File Data PDU is lost, and the peer hears no NAK
            auto dropped = std::make_shared<bool>(false);
            pair.link->filter = [dropped](LinkDirection d, Pdu& pdu) {
                if ((d == LinkDirection::B_TO_A) && PduField::isFileData(pdu) && !*dropped) {
                    *dropped = true;
                    return false;
                }
                return !((d == LinkDirection::A_TO_B) && !PduField::isFileData(pdu) &&
                         (PduField::directive(pdu) == PduField::NAK));
            };
            pair.peerSends(pair.src("a.src", 3000), pair.scratch.path("a.dst"));
            std::vector<U32> cycles;
            FwSizeType seen = 0;
            for (U32 i = 0; (i < 60) && (pair.unit->ev_RxFileTransferFailed().size() == 0); i++) {
                pair.steps(1);
                const FwSizeType naks = count(pair.link->fromA, false, PduField::NAK);
                if (naks > seen) {
                    cycles.push_back(i);
                    seen = naks;
                }
            }
            // the engine arms its NAK timer with ack_timer and bounds the rounds with ack_limit (nack_limit,
            // 10 here, has no effect): a NAK every ack_timer + 1 cycles, ack_limit + 1 of them
            ASSERT_EQ(cycles.size(), static_cast<FwSizeType>(limit) + 1U);
            for (FwSizeType n = 1; n < cycles.size(); n++) {
                EXPECT_EQ(cycles[n] - cycles[n - 1], timer + 1U);
            }
            ASSERT_EQ(pair.unit->ev_RxFileTransferFailed().size(), 1U);
            EXPECT_EQ(pair.unit->telemetry(0).get_faultAckLimit(), 1U);
            EXPECT_EQ(pair.unit->telemetry(0).get_faultNakLimit(), 0U);
        }
    }
}

}  // namespace Cfdp
}  // namespace Ccsds
}  // namespace Svc

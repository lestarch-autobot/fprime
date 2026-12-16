// ======================================================================
// \title  BehaviorTests.cpp
// \brief  Unit tests of CfCfdpManager behavior against a CfdpManager peer
// ======================================================================
#include <config/CfCfdpEngineCfg.h>
#include <unistd.h>
#include <Os/FileSystem.hpp>
#include <Svc/Ccsds/CfCfdpManager/test/ut/Pair.hpp>
#include <algorithm>
#include <map>
#include <memory>

namespace Svc {
namespace Ccsds {
namespace Cfdp {

// ----------------------------------------------------------------------
// Transfers, events, telemetry (CFCFDP-001, 002, 020, 021)
// ----------------------------------------------------------------------

TEST(Transfer, SendClass1ReportsCompletionAndCounters) {
    Pair pair;
    pair.start();
    const std::string src = pair.src("a.src");
    const std::string dst = pair.scratch.path("a.dst");
    ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_1, Keep::KEEP, src.c_str(), dst.c_str()),
              Fw::CmdResponse::OK);
    ASSERT_EQ(pair.unit->ev_TxFileQueued().size(), 1U);
    pair.steps(15);
    EXPECT_TRUE(sameContent(src, dst));
    ASSERT_EQ(pair.unit->ev_TxFileTransferCompleted().size(), 1U);
    const auto& done = pair.unit->ev_TxFileTransferCompleted().at(0);
    EXPECT_EQ(done.cfdpClass, Class::CLASS_1);
    EXPECT_EQ(done.srcEid, UNIT_EID);
    EXPECT_EQ(done.destEid, PEER_EID);
    EXPECT_EQ(done.fileSize, 3000U);
    EXPECT_STREQ(done.srcFile.toChar(), src.c_str());
    EXPECT_STREQ(done.destFile.toChar(), dst.c_str());
    EXPECT_EQ(pair.unit->ev_TxFileTransferFailed().size(), 0U);
    const ChannelTelemetry tlm = pair.unit->telemetry(0);
    // Metadata, 4 File Data (981 octets each), EOF
    EXPECT_EQ(tlm.get_sentPdu(), 6U);
    EXPECT_EQ(tlm.get_sentFileDataBytes(), 3000U);
    EXPECT_EQ(tlm.get_queueTxActive(), 0U);
    EXPECT_EQ(pair.unit->telemetry(1).get_sentPdu(), 0U);
    EXPECT_TRUE(fileExists(src)) << "KEEP leaves the source file";
}

TEST(Transfer, SendClass2ReportsCompletionAndCounters) {
    Pair pair;
    pair.start();
    const std::string src = pair.src("a.src");
    const std::string dst = pair.scratch.path("a.dst");
    ASSERT_EQ(pair.unit->sendFileCmd(1, PEER_EID, Class::CLASS_2, Keep::KEEP, src.c_str(), dst.c_str()),
              Fw::CmdResponse::OK);
    pair.steps(25);
    EXPECT_TRUE(sameContent(src, dst));
    ASSERT_EQ(pair.unit->ev_TxFileTransferCompleted().size(), 1U);
    EXPECT_EQ(pair.unit->ev_TxFileTransferCompleted().at(0).cfdpClass, Class::CLASS_2);
    const ChannelTelemetry tlm = pair.unit->telemetry(1);
    // Metadata, 4 File Data, EOF and at least one ACK of FIN; ACK of EOF and at least one FIN received
    EXPECT_GE(tlm.get_sentPdu(), 7U);
    EXPECT_EQ(tlm.get_sentPdu(), pair.link->fromA.size());
    EXPECT_EQ(tlm.get_recvPdu(), pair.link->fromB.size());
    EXPECT_EQ(tlm.get_sentFileDataBytes(), 3000U);
    EXPECT_EQ(pair.unit->telemetry(0).get_sentPdu(), 0U);
    for (const Pdu& pdu : pair.link->fromA) {
        EXPECT_EQ(pdu.channel, 1) << "PDUs leave on the channel of the transaction";
    }
}

TEST(Transfer, ReceiveClass1ReportsCompletionAndCounters) {
    Pair pair;
    pair.start();
    const std::string src = pair.src("a.src");
    const std::string dst = pair.scratch.path("a.dst");
    pair.peerSends(src, dst, Class::CLASS_1);
    pair.steps(15);
    EXPECT_TRUE(sameContent(src, dst));
    ASSERT_EQ(pair.unit->ev_RxFileTransferCompleted().size(), 1U);
    const auto& done = pair.unit->ev_RxFileTransferCompleted().at(0);
    EXPECT_EQ(done.cfdpClass, Class::CLASS_1);
    EXPECT_EQ(done.srcEid, PEER_EID);
    EXPECT_EQ(done.destEid, UNIT_EID);
    EXPECT_EQ(done.fileSize, 3000U);
    EXPECT_STREQ(done.destFile.toChar(), dst.c_str());
    const ChannelTelemetry tlm = pair.unit->telemetry(0);
    EXPECT_EQ(tlm.get_recvPdu(), 6U);
    EXPECT_EQ(tlm.get_recvFileDataBytes(), 3000U);
    EXPECT_EQ(tlm.get_sentPdu(), 0U);
    EXPECT_EQ(countEntries(pair.unitConfig.tmpDir), 0U) << "no temporary file left";
}

TEST(Transfer, ReceiveClass2ReportsCompletionAndCounters) {
    Pair pair;
    pair.start();
    const std::string src = pair.src("a.src");
    const std::string dst = pair.scratch.path("a.dst");
    pair.peerSends(src, dst, Class::CLASS_2);
    pair.steps(25);
    EXPECT_TRUE(sameContent(src, dst));
    ASSERT_EQ(pair.unit->ev_RxFileTransferCompleted().size(), 1U);
    EXPECT_EQ(pair.unit->ev_RxFileTransferCompleted().at(0).cfdpClass, Class::CLASS_2);
    EXPECT_EQ(pair.unit->ev_RxFileTransferFailed().size(), 0U);
    const ChannelTelemetry tlm = pair.unit->telemetry(0);
    EXPECT_EQ(tlm.get_recvPdu(), 7U);
    EXPECT_EQ(tlm.get_sentPdu(), 2U);
    EXPECT_EQ(countEntries(pair.unitConfig.tmpDir), 0U);
}

TEST(Transfer, ZeroLengthAndOneOctetFiles) {
    for (const FwSizeType size : {0U, 1U, 981U, 982U}) {
        SCOPED_TRACE(size);
        Pair pair;
        pair.start();
        const std::string src = pair.src("a.src", size);
        const std::string dst = pair.scratch.path("a.dst");
        ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_2, Keep::KEEP, src.c_str(), dst.c_str()),
                  Fw::CmdResponse::OK);
        pair.steps(25);
        EXPECT_EQ(pair.unit->ev_TxFileTransferCompleted().size(), 1U);
        EXPECT_TRUE(fileExists(dst));
        EXPECT_TRUE(sameContent(src, dst));
    }
}

TEST(Transfer, LossyLinkClass2BothDirections) {
    // every third PDU in each direction is lost; Class 2 recovers
    for (const bool unitSends : {true, false}) {
        SCOPED_TRACE(unitSends);
        Pair pair;
        pair.unitConfig.ackTimer = 2;
        pair.peerConfig.ackTimer = 2;
        pair.start();
        auto n = std::make_shared<U32>(0);
        pair.link->filter = [n](LinkDirection, Pdu&) { return ((*n)++ % 3) != 2; };
        const std::string src = pair.src("a.src", 20000);
        const std::string dst = pair.scratch.path("a.dst");
        if (unitSends) {
            ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_2, Keep::KEEP, src.c_str(), dst.c_str()),
                      Fw::CmdResponse::OK);
        } else {
            pair.peerSends(src, dst);
        }
        pair.steps(120);
        EXPECT_TRUE(sameContent(src, dst));
        EXPECT_EQ(
            unitSends ? pair.unit->ev_TxFileTransferCompleted().size() : pair.unit->ev_RxFileTransferCompleted().size(),
            1U);
        EXPECT_EQ(pair.unit->ev_TxFileTransferFailed().size() + pair.unit->ev_RxFileTransferFailed().size(), 0U);
        if (!unitSends) {
            EXPECT_GT(pair.unit->telemetry(0).get_sentNakSegmentRequests(), 0U);
        } else {
            EXPECT_GT(pair.unit->telemetry(0).get_recvNakSegmentRequests(), 0U);
        }
    }
}

TEST(Transfer, TwoChannelsAtOnceBothDirections) {
    // CFCFDP-005: a send and a reception on each channel at the same time
    Pair pair;
    pair.start();
    std::vector<std::pair<std::string, std::string>> files;
    for (U8 channel = 0; channel < NumChannels; channel++) {
        const std::string tag = std::to_string(channel);
        const std::string txSrc = pair.src("tx" + tag + ".src", 6000 + channel);
        const std::string txDst = pair.scratch.path("tx" + tag + ".dst");
        const std::string rxSrc = pair.src("rx" + tag + ".src", 7000 + channel);
        const std::string rxDst = pair.scratch.path("rx" + tag + ".dst");
        ASSERT_EQ(pair.unit->sendFileCmd(channel, PEER_EID, Class::CLASS_2, Keep::KEEP, txSrc.c_str(), txDst.c_str()),
                  Fw::CmdResponse::OK);
        pair.peerSends(rxSrc, rxDst, Class::CLASS_2, channel);
        files.push_back({txSrc, txDst});
        files.push_back({rxSrc, rxDst});
    }
    pair.steps(3);
    for (U8 channel = 0; channel < NumChannels; channel++) {
        EXPECT_EQ(pair.unit->telemetry(channel).get_queueTxActive(), 1U);
        EXPECT_EQ(pair.unit->telemetry(channel).get_queueRx(), 1U);
    }
    pair.steps(40);
    for (const auto& file : files) {
        EXPECT_TRUE(sameContent(file.first, file.second)) << file.first;
    }
    EXPECT_EQ(pair.unit->ev_TxFileTransferCompleted().size(), static_cast<size_t>(NumChannels));
    EXPECT_EQ(pair.unit->ev_RxFileTransferCompleted().size(), static_cast<size_t>(NumChannels));
}

// ----------------------------------------------------------------------
// Source file disposition (CFCFDP-010)
// ----------------------------------------------------------------------

TEST(SourceFile, DeleteRemovesAndMoveDirMoves) {
    for (const bool withMoveDir : {false, true}) {
        SCOPED_TRACE(withMoveDir);
        Pair pair;
        const std::string moveDir = pair.scratch.mkdir("moved");
        if (withMoveDir) {
            pair.unitConfig.moveDir = moveDir;
        }
        pair.start();
        const std::string src = pair.src("a.src");
        const std::string dst = pair.scratch.path("a.dst");
        ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_2, Keep::DELETE, src.c_str(), dst.c_str()),
                  Fw::CmdResponse::OK);
        pair.steps(25);
        ASSERT_EQ(pair.unit->ev_TxFileTransferCompleted().size(), 1U);
        EXPECT_FALSE(fileExists(src));
        EXPECT_EQ(fileExists(moveDir + "/a.src"), withMoveDir);
        if (withMoveDir) {
            EXPECT_TRUE(sameContent(moveDir + "/a.src", dst));
        }
    }
}

// ----------------------------------------------------------------------
// fileIn (CFCFDP-011, 022)
// ----------------------------------------------------------------------

TEST(FileIn, TransfersAndReportsOnFileDoneOut) {
    Pair pair;
    pair.start();
    const std::string src = pair.src("a.src");
    const std::string dst = pair.scratch.path("a.dst");
    bool exists = false;
    const std::vector<U8> content = readFile(src, exists);
    ASSERT_TRUE(exists);
    const Svc::SendFileResponse response = pair.unit->fileIn(src.c_str(), dst.c_str());
    EXPECT_EQ(response.get_status(), Svc::SendFileStatus::STATUS_OK);
    EXPECT_EQ(response.get_context(), 0U);
    pair.steps(25);
    EXPECT_EQ(readFile(dst, exists), content);
    ASSERT_EQ(pair.unit->fileDone().size(), 1U);
    EXPECT_EQ(pair.unit->fileDone().at(0).resp.get_status(), Svc::SendFileStatus::STATUS_OK);
    EXPECT_EQ(pair.unit->fileDone().at(0).resp.get_context(), 0U);
    EXPECT_EQ(pair.unit->ev_TxFileTransferCompleted().size(), 1U);
    EXPECT_TRUE(fileExists(dst));
    EXPECT_FALSE(fileExists(src)) << "FileInDefaultKeep is DELETE";
}

TEST(FileIn, UsesTheDefaultChannelDestinationAndKeep) {
    Pair pair;
    pair.start();
    const EntityId other = 99;
    ASSERT_EQ(pair.unit->setFileInDefaults(1, other, Class::CLASS_1, Keep::KEEP), Fw::CmdResponse::OK);
    const std::string src = pair.src("a.src", 700);
    ASSERT_EQ(pair.unit->fileIn(src.c_str(), pair.scratch.path("a.dst").c_str()).get_status(),
              Svc::SendFileStatus::STATUS_OK);
    pair.steps(10);
    ASSERT_EQ(pair.unit->ev_TxFileTransferCompleted().size(), 1U);
    EXPECT_EQ(pair.unit->ev_TxFileTransferCompleted().at(0).destEid, other);
    ASSERT_FALSE(pair.link->fromA.empty());
    for (const Pdu& pdu : pair.link->fromA) {
        EXPECT_EQ(pdu.channel, 1U);
        // one-octet entity IDs and sequence numbers: the destination follows them
        ASSERT_EQ(pdu.bytes.at(3), 0);
        EXPECT_EQ(pdu.bytes.at(6), other);
    }
    EXPECT_TRUE(fileExists(src)) << "FileInDefaultKeep is KEEP";
    // the end of a transfer on channel 1 is reported too
    ASSERT_EQ(pair.unit->fileDone().size(), 1U);
    EXPECT_EQ(pair.unit->fileDone().at(0).resp.get_status(), Svc::SendFileStatus::STATUS_OK);
}

TEST(FileIn, RejectsOffsetAndLength) {
    Pair pair;
    pair.start();
    const std::string src = pair.src("a.src");
    EXPECT_EQ(pair.unit->fileIn(src.c_str(), pair.scratch.path("x").c_str(), 1, 0).get_status(),
              Svc::SendFileStatus::STATUS_INVALID);
    EXPECT_EQ(pair.unit->fileIn(src.c_str(), pair.scratch.path("x").c_str(), 0, 1).get_status(),
              Svc::SendFileStatus::STATUS_INVALID);
    EXPECT_EQ(pair.unit->ev_UnsupportedSendFileArguments().size(), 2U);
    pair.steps(5);
    EXPECT_EQ(pair.unit->fileDone().size(), 0U);
    EXPECT_TRUE(pair.link->fromA.empty());
}

TEST(FileIn, QueueFullReturnsError) {
    Pair pair;
    pair.unitConfig.fileQueueDepth = 2;
    pair.start();
    const std::string src = pair.src("a.src", 10);
    EXPECT_EQ(pair.unit->fileIn(src.c_str(), pair.scratch.path("x").c_str()).get_status(),
              Svc::SendFileStatus::STATUS_OK);
    EXPECT_EQ(pair.unit->fileIn(src.c_str(), pair.scratch.path("y").c_str()).get_status(),
              Svc::SendFileStatus::STATUS_OK);
    EXPECT_EQ(pair.unit->fileIn(src.c_str(), pair.scratch.path("z").c_str()).get_status(),
              Svc::SendFileStatus::STATUS_BUSY);
    ASSERT_EQ(pair.unit->ev_SendFileInitiateFail().size(), 1U);
    EXPECT_STREQ(pair.unit->ev_SendFileInitiateFail().at(0).sourceFileName.toChar(), src.c_str());
    // one cycle takes the whole queue off
    pair.unit->cycle();
    EXPECT_EQ(pair.unit->ev_TxFileQueued().size(), 2U);
    EXPECT_EQ(pair.unit->fileIn(src.c_str(), pair.scratch.path("z").c_str()).get_status(),
              Svc::SendFileStatus::STATUS_OK);
}

TEST(FileIn, MissingSourceReportsError) {
    Pair pair;
    pair.start();
    const Svc::SendFileResponse response =
        pair.unit->fileIn(pair.scratch.path("absent").c_str(), pair.scratch.path("x").c_str());
    EXPECT_EQ(response.get_status(), Svc::SendFileStatus::STATUS_OK);
    pair.steps(5);
    ASSERT_EQ(pair.unit->fileDone().size(), 1U);
    EXPECT_EQ(pair.unit->fileDone().at(0).resp.get_status(), Svc::SendFileStatus::STATUS_ERROR);
    EXPECT_EQ(pair.unit->fileDone().at(0).resp.get_context(), 0U);
    ASSERT_EQ(pair.unit->ev_TxFileTransferFailed().size(), 1U);
    // condition code 4: filestore rejection
    EXPECT_EQ(pair.unit->ev_TxFileTransferFailed().at(0).conditionCode, 4);
    EXPECT_TRUE(pair.link->fromA.empty());
}

// ----------------------------------------------------------------------
// Setup failures (run, SDD 3.5)
// ----------------------------------------------------------------------

TEST(SetupFailure, MissingSourceFilesDoNotBlockTheChannel) {
    // more missing files than MaxCommandedPlaybackFilesPerChan, then a good one
    Pair pair;
    pair.start();
    const std::string absent = pair.scratch.path("absent");
    for (U32 i = 0; i < (MaxCommandedPlaybackFilesPerChan * 2); i++) {
        ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_2, Keep::KEEP, absent.c_str(),
                                         pair.scratch.path("x").c_str()),
                  Fw::CmdResponse::OK)
            << i;
        pair.steps(2);
        ASSERT_EQ(pair.unit->ev_TxFileTransferFailed().size(), i + 1) << "one failure event per started send";
    }
    EXPECT_TRUE(pair.link->fromA.empty());
    EXPECT_EQ(pair.unit->telemetry(0).get_faultFileOpen(), MaxCommandedPlaybackFilesPerChan * 2);
    const std::string src = pair.src("a.src");
    const std::string dst = pair.scratch.path("a.dst");
    ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_2, Keep::KEEP, src.c_str(), dst.c_str()),
              Fw::CmdResponse::OK);
    pair.steps(25);
    EXPECT_TRUE(sameContent(src, dst));
    EXPECT_EQ(pair.unit->ev_TxFileTransferCompleted().size(), 1U);
}

// ----------------------------------------------------------------------
// Command validation (CFCFDP-023)
// ----------------------------------------------------------------------

TEST(Commands, RejectOutOfRangeArguments) {
    Pair pair;
    pair.start();
    Unit& unit = *pair.unit;
    const U8 bad = NumChannels;
    EXPECT_EQ(unit.sendFileCmd(bad, PEER_EID, Class::CLASS_1, Keep::KEEP, "a", "b"), Fw::CmdResponse::VALIDATION_ERROR);
    EXPECT_EQ(unit.playbackCmd(bad, PEER_EID, Class::CLASS_1, Keep::KEEP, "a", "b"), Fw::CmdResponse::VALIDATION_ERROR);
    EXPECT_EQ(unit.pollCmd(bad, 0, PEER_EID, Class::CLASS_1, 1, "a", "b"), Fw::CmdResponse::VALIDATION_ERROR);
    EXPECT_EQ(unit.stopPollCmd(bad, 0), Fw::CmdResponse::VALIDATION_ERROR);
    EXPECT_EQ(unit.flowCmd(bad, Flow::FROZEN), Fw::CmdResponse::VALIDATION_ERROR);
    EXPECT_EQ(unit.suspendResumeCmd(bad, 1, 1, SuspendResume::SUSPEND), Fw::CmdResponse::VALIDATION_ERROR);
    EXPECT_EQ(unit.cancelCmd(bad, 1, 1), Fw::CmdResponse::VALIDATION_ERROR);
    EXPECT_EQ(unit.abandonCmd(bad, 1, 1), Fw::CmdResponse::VALIDATION_ERROR);
    EXPECT_EQ(unit.resetCountersCmd(bad), Fw::CmdResponse::VALIDATION_ERROR);
    ASSERT_EQ(unit.ev_InvalidChannel().size(), 9U);
    EXPECT_EQ(unit.ev_InvalidChannel().at(0).channelId, bad);
    // CfdpManager reports NumChannels here, and NumChannels - 1 from ResetCounters
    EXPECT_EQ(unit.ev_InvalidChannel().at(0).maxChannelId, NumChannels);
    EXPECT_EQ(unit.ev_InvalidChannel().at(8).maxChannelId, NumChannels - 1);

    EXPECT_EQ(unit.pollCmd(0, MaxPollingDirPerChan, PEER_EID, Class::CLASS_1, 1, "a", "b"),
              Fw::CmdResponse::VALIDATION_ERROR);
    EXPECT_EQ(unit.stopPollCmd(0, MaxPollingDirPerChan), Fw::CmdResponse::VALIDATION_ERROR);
    ASSERT_EQ(unit.ev_InvalidChannelPoll().size(), 2U);
    EXPECT_EQ(unit.ev_InvalidChannelPoll().at(0).pollId, MaxPollingDirPerChan);
    EXPECT_EQ(unit.ev_InvalidChannelPoll().at(0).maxPollId, MaxPollingDirPerChan);
    EXPECT_EQ(unit.ev_InvalidChannelPoll().at(1).pollId, MaxPollingDirPerChan);
    EXPECT_EQ(unit.ev_InvalidChannelPoll().at(1).maxPollId, MaxPollingDirPerChan);

    EXPECT_EQ(unit.pollCmd(0, 0, PEER_EID, Class::CLASS_1, 0, "a", "b"), Fw::CmdResponse::VALIDATION_ERROR);
    ASSERT_EQ(unit.ev_InvalidPollInterval().size(), 1U);

    pair.steps(3);
    EXPECT_TRUE(pair.link->fromA.empty());
}

TEST(Commands, TransactionCommandsOnUnknownTransaction) {
    Pair pair;
    pair.start();
    Unit& unit = *pair.unit;
    EXPECT_EQ(unit.cancelCmd(0, 9, UNIT_EID), Fw::CmdResponse::EXECUTION_ERROR);
    EXPECT_EQ(unit.abandonCmd(0, 9, UNIT_EID), Fw::CmdResponse::EXECUTION_ERROR);
    EXPECT_EQ(unit.suspendResumeCmd(0, 9, UNIT_EID, SuspendResume::SUSPEND), Fw::CmdResponse::EXECUTION_ERROR);
    EXPECT_EQ(unit.ev_TransactionNotFound().size(), 3U);
    EXPECT_EQ(unit.stopPollCmd(0, 0), Fw::CmdResponse::OK);
    EXPECT_EQ(unit.ev_PollDirNotActive().size(), 1U);
}

TEST(Commands, ResetCountersClearsTelemetry) {
    Pair pair;
    pair.start();
    const std::string src = pair.src("a.src");
    ASSERT_EQ(
        pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_1, Keep::KEEP, src.c_str(), pair.scratch.path("x").c_str()),
        Fw::CmdResponse::OK);
    const std::string src1 = pair.src("b.src");
    ASSERT_EQ(
        pair.unit->sendFileCmd(1, PEER_EID, Class::CLASS_1, Keep::KEEP, src1.c_str(), pair.scratch.path("y").c_str()),
        Fw::CmdResponse::OK);
    pair.steps(10);
    EXPECT_GT(pair.unit->telemetry(0).get_sentPdu(), 0U);
    EXPECT_GT(pair.unit->telemetry(1).get_sentPdu(), 0U);
    // one channel only
    EXPECT_EQ(pair.unit->resetCountersCmd(1), Fw::CmdResponse::OK);
    pair.steps(1);
    EXPECT_GT(pair.unit->telemetry(0).get_sentPdu(), 0U);
    EXPECT_EQ(pair.unit->telemetry(1).get_sentPdu(), 0U);
    pair.unit->clear();
    ASSERT_EQ(
        pair.unit->sendFileCmd(1, PEER_EID, Class::CLASS_1, Keep::KEEP, src1.c_str(), pair.scratch.path("z").c_str()),
        Fw::CmdResponse::OK);
    pair.steps(10);
    EXPECT_GT(pair.unit->telemetry(1).get_sentPdu(), 0U);
    // every channel
    EXPECT_EQ(pair.unit->resetCountersCmd(0xFF), Fw::CmdResponse::OK);
    ASSERT_EQ(pair.unit->ev_ResetCounters().size(), 1U);
    EXPECT_EQ(pair.unit->ev_ResetCounters().at(0).channelId, 0xFF);
    pair.steps(1);
    EXPECT_EQ(pair.unit->telemetry(0).get_sentPdu(), 0U);
    EXPECT_EQ(pair.unit->telemetry(0).get_sentFileDataBytes(), 0U);
    EXPECT_EQ(pair.unit->telemetry(1).get_sentPdu(), 0U);
    EXPECT_EQ(pair.unit->telemetry(1).get_sentFileDataBytes(), 0U);
}

TEST(Ports, PingIsReturned) {
    Pair pair;
    pair.start();
    pair.unit->ping(0xC0FFEE);
    ASSERT_EQ(pair.unit->pings().size(), 1U);
    EXPECT_EQ(pair.unit->pings().at(0).key, 0xC0FFEEU);
}

// ----------------------------------------------------------------------
// Flow, suspend, cancel, abandon (CFCFDP-012, 017, 018, 019)
// ----------------------------------------------------------------------

TEST(Control, FrozenChannelSendsNothing) {
    Pair pair;
    pair.unitConfig.maxPdusPerCycle = 1;
    pair.start();
    const std::string src = pair.src("a.src", 9000);
    const std::string dst = pair.scratch.path("a.dst");
    ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_2, Keep::KEEP, src.c_str(), dst.c_str()),
              Fw::CmdResponse::OK);
    pair.steps(4);
    EXPECT_EQ(pair.unit->flowCmd(0, Flow::FROZEN), Fw::CmdResponse::OK);
    ASSERT_EQ(pair.unit->ev_SetFlowState().size(), 1U);
    const size_t sent = pair.link->fromA.size();
    EXPECT_GT(sent, 0U);
    // the other channel is not frozen
    const std::string otherSrc = pair.src("b.src", 500);
    const std::string other = pair.scratch.path("b.dst");
    ASSERT_EQ(pair.unit->sendFileCmd(1, PEER_EID, Class::CLASS_1, Keep::KEEP, otherSrc.c_str(), other.c_str()),
              Fw::CmdResponse::OK);
    // not so long that the peer gives up the reception on the frozen channel
    pair.steps(10);
    EXPECT_GT(pair.link->fromA.size(), sent);
    for (size_t i = sent; i < pair.link->fromA.size(); i++) {
        EXPECT_EQ(pair.link->fromA.at(i).channel, 1U) << "no PDU on the frozen channel";
    }
    EXPECT_TRUE(sameContent(otherSrc, other));
    ASSERT_EQ(pair.unit->ev_TxFileTransferCompleted().size(), 1U);
    pair.unit->clear();
    EXPECT_EQ(pair.unit->flowCmd(0, Flow::NOT_FROZEN), Fw::CmdResponse::OK);
    pair.steps(30);
    EXPECT_TRUE(sameContent(src, dst));
    EXPECT_EQ(pair.unit->ev_TxFileTransferCompleted().size(), 1U);
}

TEST(Control, SuspendedTransactionSendsNothingUntilResumed) {
    Pair pair;
    pair.unitConfig.maxPdusPerCycle = 1;
    pair.start();
    const std::string src = pair.src("a.src", 9000);
    const std::string dst = pair.scratch.path("a.dst");
    ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_2, Keep::KEEP, src.c_str(), dst.c_str()),
              Fw::CmdResponse::OK);
    const TransactionSeq seq = pair.unit->ev_TxFileQueued().at(0).transactionSeq;
    pair.steps(4);
    EXPECT_EQ(pair.unit->suspendResumeCmd(0, seq, UNIT_EID, SuspendResume::SUSPEND), Fw::CmdResponse::OK);
    EXPECT_EQ(pair.unit->ev_TransactionSuspended().size(), 1U);
    const size_t sent = pair.link->fromA.size();
    pair.steps(10);
    EXPECT_EQ(pair.link->fromA.size(), sent) << "no PDU while suspended";
    EXPECT_EQ(pair.unit->suspendResumeCmd(0, seq, UNIT_EID, SuspendResume::RESUME), Fw::CmdResponse::OK);
    EXPECT_EQ(pair.unit->ev_TransactionResumed().size(), 1U);
    pair.steps(30);
    EXPECT_TRUE(sameContent(src, dst));
    EXPECT_EQ(pair.unit->ev_TxFileTransferCompleted().size(), 1U);
}

TEST(Control, AbandonedPendingSendsAreReleasedOnce) {
    Pair pair;
    pair.unitConfig.maxPdusPerCycle = 1;
    pair.start();
    Unit& u = *pair.unit;
    ASSERT_EQ(u.flowCmd(0, Flow::FROZEN), Fw::CmdResponse::OK);
    for (U32 i = 0; i < 3; i++) {
        ASSERT_EQ(u.sendFileCmd(0, PEER_EID, Class::CLASS_1, Keep::KEEP, pair.src("a.src", 3000).c_str(),
                                pair.scratch.path("a.dst").c_str()),
                  Fw::CmdResponse::OK);
    }
    ASSERT_EQ(u.abandonCmd(0, u.ev_TxFileQueued().at(2).transactionSeq, UNIT_EID), Fw::CmdResponse::OK);
    ASSERT_EQ(u.abandonCmd(0, u.ev_TxFileQueued().at(1).transactionSeq, UNIT_EID), Fw::CmdResponse::OK);
    ASSERT_EQ(u.flowCmd(0, Flow::NOT_FROZEN), Fw::CmdResponse::OK);
    pair.steps(30);
    for (U32 i = 0; i < 3; i++) {
        ASSERT_EQ(u.sendFileCmd(0, PEER_EID, Class::CLASS_1, Keep::KEEP, pair.src("c.src", 300).c_str(),
                                pair.scratch.path("c.dst").c_str()),
                  Fw::CmdResponse::OK);
        pair.steps(12);
    }
    EXPECT_EQ(u.ev_TxFileTransferCompleted().size(), 4U);
    EXPECT_EQ(u.ev_TxFileTransferFailed().size(), 2U);
    EXPECT_EQ(u.telemetry(0).get_queueTxActive() + u.telemetry(0).get_queueTxWaiting(), 0U);
}

TEST(Control, ReceptionWithTheSequenceNumberOfAnAbandonedSendIsReceived) {
    Pair pair;
    pair.unitConfig.maxPdusPerCycle = 1;
    pair.start();
    ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_2, Keep::KEEP, pair.src("a.src", 9000).c_str(),
                                     pair.scratch.path("a.dst").c_str()),
              Fw::CmdResponse::OK);
    const TransactionSeq seq = pair.unit->ev_TxFileQueued().at(0).transactionSeq;
    pair.steps(3);
    ASSERT_EQ(pair.unit->abandonCmd(0, seq, UNIT_EID), Fw::CmdResponse::OK);
    const std::string src = pair.src("r.src", 600);
    const std::string dst = pair.scratch.path("r.dst");
    pair.peerSends(src, dst, Class::CLASS_1);  // the first transaction of the peer: the same number
    pair.steps(1);
    EXPECT_EQ(pair.unit->telemetry(0).get_queueTxActive(), 1U) << "the abandoned send is held";
    pair.steps(12);
    EXPECT_TRUE(sameContent(src, dst));
    ASSERT_EQ(pair.unit->ev_RxFileTransferCompleted().size(), 1U);
    EXPECT_EQ(pair.unit->ev_RxFileTransferCompleted().at(0).seqNum, seq);
}

TEST(Control, AbandonedSendThatOwesAnEofSendsNone) {
    for (const Class::T cls : {Class::CLASS_1, Class::CLASS_2}) {
        U32 abandoned = 0;
        // the send reaches the end of its file in one of these cycles and then has no buffer for its EOF
        for (U32 before = 1; before <= 8; before++) {
            SCOPED_TRACE(cls);
            SCOPED_TRACE(before);
            Pair pair;
            pair.start();
            ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, cls, Keep::KEEP, pair.src("a.src", 3000).c_str(),
                                             pair.scratch.path("a.dst").c_str()),
                      Fw::CmdResponse::OK);
            const TransactionSeq seq = pair.unit->ev_TxFileQueued().at(0).transactionSeq;
            pair.steps(before);
            pair.link->filter = [](LinkDirection d, Pdu&) { return d == LinkDirection::A_TO_B; };
            pair.unit->failAllocation = true;
            for (U32 i = 0; i < 3; i++) {
                pair.unit->cycle();
            }
            if (pair.unit->abandonCmd(0, seq, UNIT_EID) != Fw::CmdResponse::OK) {
                continue;  // the send has ended
            }
            abandoned++;
            pair.unit->failAllocation = false;
            pair.unit->outbox.clear();
            for (U32 i = 0; i < 15; i++) {
                pair.unit->cycle();
            }
            EXPECT_TRUE(pair.unit->outbox.empty()) << "no PDU after abandon";
        }
        EXPECT_GT(abandoned, 0U) << "class " << cls << ": no step abandoned a send";
    }
}

TEST(Control, AbandonedSendThatOwesAnAckOfFinSendsNone) {
    bool owed = false;
    for (U32 before = 6; before <= 9; before++) {
        SCOPED_TRACE(before);
        Pair pair;
        // one PDU a cycle: the ACK of the FIN of the first send waits behind the second send
        pair.unitConfig.maxPdusPerCycle = 1;
        pair.start();
        ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_2, Keep::KEEP, pair.src("a.src", 300).c_str(),
                                         pair.scratch.path("a.dst").c_str()),
                  Fw::CmdResponse::OK);
        const TransactionSeq seq = pair.unit->ev_TxFileQueued().at(0).transactionSeq;
        ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_2, Keep::KEEP, pair.src("b.src", 9000).c_str(),
                                         pair.scratch.path("b.dst").c_str()),
                  Fw::CmdResponse::OK);
        pair.steps(before);
        pair.link->filter = [](LinkDirection d, Pdu&) { return d == LinkDirection::A_TO_B; };
        const FwSizeType sent = pair.link->fromA.size();
        if (pair.unit->abandonCmd(0, seq, UNIT_EID) != Fw::CmdResponse::OK) {
            continue;  // the first send has ended
        }
        pair.steps(40);
        // the second send hears no FIN: an ACK would be that of the abandoned send
        const std::vector<Pdu> after(pair.link->fromA.begin() + static_cast<std::ptrdiff_t>(sent),
                                     pair.link->fromA.end());
        EXPECT_EQ(count(after, false, PduField::ACK), 0U) << "ACK of the abandoned send";
        owed = true;
    }
    EXPECT_TRUE(owed) << "no step abandoned the first send";
}

TEST(Control, EndedSendThatOwesRetransmissionsSendsNoneAndDoesNotHoldTheChannel) {
    // 0, 1: abandoned, the peer has the Metadata or not; 2: canceled
    for (U32 kind = 0; kind < 3; kind++) {
        const bool metadataLost = (kind == 1);
        for (U32 later = 0; later < 2; later++) {
            SCOPED_TRACE(later);
            SCOPED_TRACE(kind);
            Pair pair;
            pair.unitConfig.maxPdusPerCycle = 4;
            pair.start();
            // the peer misses the Metadata or not, and all but the first File Data PDUs
            U32 fileData = 0;
            pair.link->filter = [&fileData, metadataLost](LinkDirection d, Pdu& pdu) {
                if (d != LinkDirection::A_TO_B) {
                    return true;
                }
                if (PduField::isFileData(pdu)) {
                    return ++fileData <= 2U;
                }
                return !(metadataLost && (PduField::directive(pdu) == PduField::METADATA));
            };
            ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_2, Keep::KEEP, pair.src("a.src", 20000).c_str(),
                                             pair.scratch.path("a.dst").c_str()),
                      Fw::CmdResponse::OK);
            const TransactionSeq seq = pair.unit->ev_TxFileQueued().at(0).transactionSeq;
            for (U32 i = 0; (i < 60) && (count(pair.link->fromB, false, PduField::NAK) == 0U); i++) {
                pair.steps(1);
            }
            ASSERT_GT(count(pair.link->fromB, false, PduField::NAK), 0U);
            pair.steps(later);
            // the unit hears nothing more
            pair.link->filter = [](LinkDirection d, Pdu&) { return d == LinkDirection::A_TO_B; };
            const FwSizeType sent = pair.link->fromA.size();
            if (kind == 2) {
                ASSERT_EQ(pair.unit->cancelCmd(0, seq, UNIT_EID), Fw::CmdResponse::OK);
                // the engine closes a canceled send in its cycle
                pair.steps(1);
            } else {
                ASSERT_EQ(pair.unit->abandonCmd(0, seq, UNIT_EID), Fw::CmdResponse::OK);
            }
            const U32 seeks = pair.unit->telemetry(0).get_faultFileSeek();
            const U32 reads = pair.unit->telemetry(0).get_faultFileRead();
            pair.unit->clear();
            ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_1, Keep::KEEP, pair.src("b.src", 300).c_str(),
                                             pair.scratch.path("b.dst").c_str()),
                      Fw::CmdResponse::OK);
            pair.steps(2);
            // the second send is not kept waiting
            EXPECT_GT(pair.link->fromA.size(), sent);
            pair.steps(20);
            // Metadata, File Data and EOF of its 300 octets
            EXPECT_EQ(pair.link->fromA.size(), sent + 3U) << "PDU of the abandoned send";
            EXPECT_EQ(pair.unit->engineErrors(), 0U);
            EXPECT_EQ(pair.unit->telemetry(0).get_faultFileSeek(), seeks);
            EXPECT_EQ(pair.unit->telemetry(0).get_faultFileRead(), reads);
            if ((kind != 0U) || (later != 0U)) {
                continue;
            }
            // the engine gives the chunk list of the ended send, with what the NAK asked for, to the send
            // that follows when the lists of the channel have gone round
            for (U32 i = 0; i < CFCFDP_NUM_TRANSACTIONS / NumChannels + 2; i++) {
                SCOPED_TRACE(i);
                // the peer misses the first File Data PDU and asks for it
                U32 lost = 0;
                pair.link->filter = [&lost](LinkDirection d, Pdu& pdu) {
                    return !((d == LinkDirection::A_TO_B) && PduField::isFileData(pdu) && (++lost == 1U));
                };
                pair.unit->clear();
                ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_2, Keep::KEEP,
                                                 pair.src("c.src", 600).c_str(), pair.scratch.path("c.dst").c_str()),
                          Fw::CmdResponse::OK);
                for (U32 step = 0; (step < 60) && (pair.unit->ev_TxFileTransferCompleted().size() == 0U) &&
                                   (pair.unit->ev_TxFileTransferFailed().size() == 0U);
                     step++) {
                    pair.steps(1);
                }
                ASSERT_EQ(pair.unit->ev_TxFileTransferCompleted().size(), 1U);
                ASSERT_EQ(pair.unit->engineErrors(), 0U);
                ASSERT_EQ(pair.unit->telemetry(0).get_faultFileRead(), reads);
                pair.steps(2 * pair.unitConfig.ackTimer + 2);
            }
        }
    }
}

TEST(RxPath, ChunkListOfAnEarlierReceptionHidesNoGap) {
    // more receptions than a channel has chunk lists: the engine gives the list of the first to the 51st.
    // Two receptions at a time, on the second channel.
    constexpr U32 ROUNDS = CFCFDP_NUM_TRANSACTIONS / NumChannels / 2 + 3;
    Pair pair;
    pair.start();
    for (U32 i = 0; i < ROUNDS; i++) {
        SCOPED_TRACE(i);
        pair.unit->clear();
        pair.peer->forget();
        // the second File Data PDU of each file is lost once
        std::map<std::vector<U8>, U32> fileData;
        pair.link->filter = [&fileData](LinkDirection d, Pdu& pdu) {
            if ((d != LinkDirection::B_TO_A) || !PduField::isFileData(pdu)) {
                return true;
            }
            const std::vector<U8> transaction(
                pdu.bytes.begin() + 4, pdu.bytes.begin() + static_cast<std::ptrdiff_t>(PduField::headerSize(pdu)));
            return ++fileData[transaction] != 2U;
        };
        const std::string src = pair.src("a.src", 6000);
        const std::string dstA = pair.scratch.path("a.dst");
        const std::string dstB = pair.scratch.path("b.dst");
        pair.peerSends(src, dstA, Class::CLASS_2, 1);
        pair.peerSends(src, dstB, Class::CLASS_2, 1);
        for (U32 step = 0; (step < 60) && (pair.unit->ev_RxFileTransferCompleted().size() < 2U); step++) {
            pair.steps(1);
        }
        ASSERT_EQ(fileData.size(), 2U);
        ASSERT_EQ(pair.unit->ev_RxFileTransferFailed().size(), 0U);
        ASSERT_EQ(pair.unit->ev_RxFileTransferCompleted().size(), 2U);
        ASSERT_TRUE(sameContent(src, dstA));
        ASSERT_TRUE(sameContent(src, dstB));
        // until the engine recycles the receptions
        pair.steps(2 * pair.unitConfig.ackTimer + 2);
        ASSERT_EQ(pair.unit->telemetry(1).get_queueRx(), 0U);
    }
    EXPECT_GE(count(pair.link->fromA, false, PduField::NAK), 2U * ROUNDS);
    // Two receptions that start between two cycles take the first two lists of the channel: the PDUs of
    // two sends of the peer are kept back, then given to the unit together, without the second File Data
    // PDU of each
    pair.link->filter = [](LinkDirection, Pdu&) { return false; };
    const size_t before = pair.link->fromB.size();
    const std::string src = pair.src("c.src", 6000);
    pair.peerSends(src, pair.scratch.path("c.dst"), Class::CLASS_2, 1);
    pair.peerSends(src, pair.scratch.path("d.dst"), Class::CLASS_2, 1);
    std::map<std::vector<U8>, std::vector<Pdu>> sends;
    const auto transactionOf = [](const Pdu& pdu) {
        return std::vector<U8>(pdu.bytes.begin() + 4,
                               pdu.bytes.begin() + static_cast<std::ptrdiff_t>(PduField::headerSize(pdu)));
    };
    const auto complete = [](const std::vector<Pdu>& pdus) {
        return std::any_of(pdus.begin(), pdus.end(), [](const Pdu& pdu) {
            return !PduField::isFileData(pdu) && (PduField::directive(pdu) == PduField::EOF_PDU);
        });
    };
    for (U32 step = 0; step < 200; step++) {
        pair.steps(1);
        sends.clear();
        for (size_t i = before; i < pair.link->fromB.size(); i++) {
            sends[transactionOf(pair.link->fromB.at(i))].push_back(pair.link->fromB.at(i));
        }
        if ((sends.size() == 2U) && complete(sends.begin()->second) && complete(sends.rbegin()->second)) {
            break;
        }
    }
    ASSERT_EQ(sends.size(), 2U);
    const size_t sent = pair.link->fromA.size();
    for (const U8 kind : {PduField::METADATA, U8(0), PduField::EOF_PDU}) {
        for (const auto& send : sends) {
            U32 fileData = 0;
            bool given = false;
            for (const Pdu& pdu : send.second) {
                if (PduField::isFileData(pdu) ? ((kind == 0) && (++fileData != 2U))
                                              : ((PduField::directive(pdu) == kind) && !given)) {
                    given = !PduField::isFileData(pdu);
                    pair.unit->receive(pdu);
                }
            }
        }
    }
    pair.steps(4);
    std::map<std::vector<U8>, U32> naks;
    for (size_t i = sent; i < pair.link->fromA.size(); i++) {
        const Pdu& pdu = pair.link->fromA.at(i);
        if (!PduField::isFileData(pdu) && (PduField::directive(pdu) == PduField::NAK)) {
            naks[transactionOf(pdu)]++;
        }
    }
    EXPECT_EQ(naks.size(), 2U) << "each of the two receptions asks for its lost File Data";
}

TEST(Control, AbandonedSendStopsWithoutPdu) {
    Pair pair;
    pair.unitConfig.maxPdusPerCycle = 1;
    pair.start();
    const std::string src = pair.src("a.src", 9000);
    const std::string dst = pair.scratch.path("a.dst");
    ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_2, Keep::KEEP, src.c_str(), dst.c_str()),
              Fw::CmdResponse::OK);
    const TransactionSeq seq = pair.unit->ev_TxFileQueued().at(0).transactionSeq;
    pair.steps(4);
    pair.link->filter = [](LinkDirection d, Pdu&) { return d == LinkDirection::A_TO_B; };
    EXPECT_EQ(pair.unit->abandonCmd(0, seq, UNIT_EID), Fw::CmdResponse::OK);
    EXPECT_EQ(pair.unit->ev_TransactionAbandoned().size(), 1U);
    const size_t sent = pair.link->fromA.size();
    pair.steps(2);
    EXPECT_EQ(pair.link->fromA.size(), sent) << "no PDU after abandon";
    ASSERT_EQ(pair.unit->ev_TxFileTransferFailed().size(), 1U);
    // condition code 15: cancel request received
    EXPECT_EQ(pair.unit->ev_TxFileTransferFailed().at(0).conditionCode, 15);
    EXPECT_EQ(pair.unit->ev_TxFileTransferCompleted().size(), 0U);
    // the engine holds a closed transaction for twice ack_timer, not for inactivity_timer
    ASSERT_GT(pair.unitConfig.inactivityTimer, 2 * pair.unitConfig.ackTimer + 2);
    EXPECT_EQ(pair.unit->telemetry(0).get_queueTxActive(), 1U);
    pair.steps(2 * pair.unitConfig.ackTimer + 2);
    EXPECT_EQ(pair.link->fromA.size(), sent);
    EXPECT_EQ(pair.unit->telemetry(0).get_queueTxActive(), 0U);
    EXPECT_TRUE(fileExists(src));
}

// A ground command may not reach an engine assertion, whatever the state of the transaction
TEST(Control, AbandonOfPendingHeldAndRepeatedTransactions) {
    Pair pair;
    pair.unitConfig.maxPdusPerCycle = 2;
    pair.unitConfig.inactivityTimer = 10;
    pair.start();
    std::string src[3];
    std::string dst[3];
    for (U32 i = 0; i < 3; i++) {
        src[i] = pair.src("s" + std::to_string(i), 20000);
        dst[i] = pair.scratch.path("d" + std::to_string(i));
        ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_2, Keep::KEEP, src[i].c_str(), dst[i].c_str()),
                  Fw::CmdResponse::OK);
    }
    const TransactionSeq first = pair.unit->ev_TxFileQueued().at(0).transactionSeq;
    const TransactionSeq third = pair.unit->ev_TxFileQueued().at(2).transactionSeq;
    pair.steps(2);
    // the third send has not started
    EXPECT_EQ(pair.unit->abandonCmd(0, third, UNIT_EID), Fw::CmdResponse::OK);
    // the first is active: abandon it, then again while the engine holds it
    EXPECT_EQ(pair.unit->abandonCmd(0, first, UNIT_EID), Fw::CmdResponse::OK);
    EXPECT_EQ(pair.unit->abandonCmd(0, first, UNIT_EID), Fw::CmdResponse::EXECUTION_ERROR);
    EXPECT_EQ(pair.unit->cancelCmd(0, first, UNIT_EID), Fw::CmdResponse::EXECUTION_ERROR);
    EXPECT_EQ(pair.unit->suspendResumeCmd(0, first, UNIT_EID, SuspendResume::SUSPEND),
              Fw::CmdResponse::EXECUTION_ERROR);
    EXPECT_EQ(pair.unit->ev_TransactionAbandoned().size(), 2U);
    EXPECT_EQ(pair.unit->ev_TransactionNotFound().size(), 3U);
    EXPECT_EQ(pair.unit->ev_TxFileTransferFailed().size(), 2U);
    pair.steps(60 + pair.unitConfig.inactivityTimer);
    // the second send is delivered, the abandoned ones are not, and every transaction is recycled
    EXPECT_TRUE(sameContent(src[1], dst[1]));
    EXPECT_FALSE(fileExists(dst[2]));
    EXPECT_EQ(pair.unit->ev_TxFileTransferCompleted().size(), 1U);
    EXPECT_EQ(pair.unit->ev_TxFileTransferFailed().size(), 2U);
    EXPECT_EQ(pair.unit->telemetry(0).get_queueTxActive(), 0U);
    // a completed send in its hold period is not found either, and later sends still work
    const std::string src4 = pair.src("s4", 3000);
    const std::string dst4 = pair.scratch.path("d4");
    ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_1, Keep::KEEP, src4.c_str(), dst4.c_str()),
              Fw::CmdResponse::OK);
    const TransactionSeq fourth = pair.unit->ev_TxFileQueued().at(3).transactionSeq;
    for (U32 i = 0; (i < 30) && (pair.unit->ev_TxFileTransferCompleted().size() < 2U); i++) {
        pair.steps(1);
    }
    ASSERT_EQ(pair.unit->ev_TxFileTransferCompleted().size(), 2U);
    EXPECT_EQ(pair.unit->abandonCmd(0, fourth, UNIT_EID), Fw::CmdResponse::EXECUTION_ERROR);
    const std::string src5 = pair.src("s5", 3000);
    const std::string dst5 = pair.scratch.path("d5");
    ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_2, Keep::KEEP, src5.c_str(), dst5.c_str()),
              Fw::CmdResponse::OK);
    pair.steps(40);
    EXPECT_TRUE(sameContent(src4, dst4));
    EXPECT_TRUE(sameContent(src5, dst5));
    EXPECT_EQ(pair.unit->ev_TxFileTransferFailed().size(), 2U);
}

TEST(Control, RepeatedAbandonOfReceptionReportsOneFailure) {
    Pair pair;
    pair.peerConfig.maxPdusPerCycle = 1;
    pair.start();
    const std::string src = pair.src("a.src", 9000);
    pair.peerSends(src, pair.scratch.path("a.dst"));
    pair.steps(4);
    pair.link->filter = [](LinkDirection d, Pdu&) { return d == LinkDirection::A_TO_B; };
    EXPECT_EQ(pair.unit->abandonCmd(0, 1, PEER_EID), Fw::CmdResponse::OK);
    EXPECT_EQ(pair.unit->abandonCmd(0, 1, PEER_EID), Fw::CmdResponse::EXECUTION_ERROR);
    EXPECT_EQ(pair.unit->abandonCmd(0, 1, PEER_EID), Fw::CmdResponse::EXECUTION_ERROR);
    pair.steps(5);
    EXPECT_EQ(pair.unit->ev_RxFileTransferFailed().size(), 1U);
}

TEST(Control, AbandonedReceptionRemovesTemporaryFile) {
    Pair pair;
    pair.peerConfig.maxPdusPerCycle = 1;
    pair.start();
    const std::string src = pair.src("a.src", 9000);
    const std::string dst = pair.scratch.path("a.dst");
    pair.peerSends(src, dst);
    pair.steps(4);
    EXPECT_EQ(countEntries(pair.unitConfig.tmpDir), 1U);
    const size_t sent = pair.link->fromA.size();
    pair.link->filter = [](LinkDirection d, Pdu&) { return d == LinkDirection::A_TO_B; };
    EXPECT_EQ(pair.unit->abandonCmd(0, 1, PEER_EID), Fw::CmdResponse::OK);
    pair.steps(10);
    EXPECT_EQ(pair.link->fromA.size(), sent);
    EXPECT_EQ(countEntries(pair.unitConfig.tmpDir), 0U);
    EXPECT_FALSE(fileExists(dst));
    ASSERT_EQ(pair.unit->ev_RxFileTransferFailed().size(), 1U);
    EXPECT_EQ(pair.unit->ev_RxFileTransferFailed().at(0).conditionCode, 15);
}

TEST(Control, AbandonedTransactionAnswersNoPduOfThePeer) {
    // a reception abandoned before its EOF: the engine would acknowledge each EOF up to the ACK limit
    {
        Pair pair;
        pair.peerConfig.maxPdusPerCycle = 1;
        pair.start();
        pair.peerSends(pair.src("a.src", 6000), pair.scratch.path("a.dst"));
        pair.steps(3);
        // the peer hears nothing and repeats its EOF
        pair.link->filter = [](LinkDirection d, Pdu&) { return d == LinkDirection::B_TO_A; };
        ASSERT_EQ(pair.unit->abandonCmd(0, 1, PEER_EID), Fw::CmdResponse::OK);
        const size_t sent = pair.link->fromA.size();
        pair.unit->clear();
        // held while the peer sends: recycled, the next PDU of the peer would start a new reception
        pair.steps(12);
        ASSERT_GT(12U, 2 * pair.unitConfig.ackTimer + 3);
        EXPECT_EQ(pair.unit->telemetry(0).get_queueRx(), 1U);
        // until the peer gives up
        pair.steps(60);
        EXPECT_GT(count(pair.link->fromB, false, PduField::EOF_PDU), 1U);
        EXPECT_EQ(pair.link->fromA.size(), sent) << "PDU of the abandoned reception";
        EXPECT_EQ(pair.unit->engineErrors(), 0U);
        EXPECT_EQ(pair.unit->telemetry(0).get_faultAckLimit(), 0U);
        EXPECT_GT(pair.unit->telemetry(0).get_recvDropped(), 0U);
        EXPECT_EQ(pair.unit->telemetry(0).get_queueRx(), 0U);
    }
    // a send abandoned after its EOF: the engine would acknowledge the FIN of the peer
    {
        Pair pair;
        pair.start();
        ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_2, Keep::KEEP, pair.src("a.src", 300).c_str(),
                                         pair.scratch.path("a.dst").c_str()),
                  Fw::CmdResponse::OK);
        const TransactionSeq seq = pair.unit->ev_TxFileQueued().at(0).transactionSeq;
        // the FIN of the peer is kept back until the send is abandoned
        std::vector<Pdu> fins;
        pair.link->filter = [&fins](LinkDirection d, Pdu& pdu) {
            if ((d == LinkDirection::B_TO_A) && !PduField::isFileData(pdu) &&
                (PduField::directive(pdu) == PduField::FIN)) {
                fins.push_back(pdu);
                return false;
            }
            return true;
        };
        for (U32 i = 0; (i < 30) && fins.empty(); i++) {
            pair.steps(1);
        }
        ASSERT_FALSE(fins.empty());
        ASSERT_EQ(pair.unit->abandonCmd(0, seq, UNIT_EID), Fw::CmdResponse::OK);
        const size_t sent = pair.link->fromA.size();
        pair.unit->receive(fins.at(0));
        pair.steps(3);
        EXPECT_EQ(pair.link->fromA.size(), sent) << "ACK of the abandoned send";
        // a send that later takes the place of the abandoned one in the engine is not abandoned: held
        // after its end, it acknowledges a FIN the peer repeats
        // once the peer has given up its FIN of the abandoned send
        pair.steps(80);
        const size_t repeated = fins.size();
        pair.steps(20);
        ASSERT_EQ(fins.size(), repeated);
        ASSERT_EQ(pair.unit->telemetry(0).get_queueTxActive(), 0U);
        for (U32 i = 0; i < CFCFDP_NUM_TRANSACTIONS + 2; i++) {
            SCOPED_TRACE(i);
            fins.clear();
            pair.link->filter = [&fins](LinkDirection d, Pdu& pdu) {
                if ((d == LinkDirection::B_TO_A) && !PduField::isFileData(pdu) &&
                    (PduField::directive(pdu) == PduField::FIN)) {
                    fins.push_back(pdu);
                }
                return true;
            };
            pair.unit->clear();
            pair.peer->forget();
            ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_2, Keep::KEEP, pair.src("b.src", 300).c_str(),
                                             pair.scratch.path("b.dst").c_str()),
                      Fw::CmdResponse::OK);
            for (U32 step = 0; (step < 30) && (pair.unit->ev_TxFileTransferCompleted().size() == 0U); step++) {
                pair.steps(1);
            }
            ASSERT_EQ(pair.unit->ev_TxFileTransferCompleted().size(), 1U);
            ASSERT_FALSE(fins.empty());
            // the ACK of the FIN is on the link
            pair.steps(2);
            const FwSizeType acks = count(pair.link->fromA, false, PduField::ACK);
            pair.unit->receive(fins.at(0));
            pair.steps(2);
            ASSERT_EQ(count(pair.link->fromA, false, PduField::ACK), acks + 1U) << "repeated FIN not acknowledged";
        }
    }
}

TEST(Control, CanceledReceptionSendsFin) {
    Pair pair;
    pair.peerConfig.maxPdusPerCycle = 1;
    pair.start();
    const std::string src = pair.src("a.src", 9000);
    const std::string dst = pair.scratch.path("a.dst");
    pair.peerSends(src, dst);
    pair.steps(4);
    EXPECT_EQ(pair.unit->cancelCmd(0, 1, PEER_EID), Fw::CmdResponse::OK);
    EXPECT_EQ(pair.unit->ev_TransactionCanceled().size(), 1U);
    pair.steps(30);
    EXPECT_GE(count(pair.link->fromA, false, PduField::FIN), 1U) << "FIN closes a cancelled reception";
    EXPECT_FALSE(fileExists(dst));
    EXPECT_EQ(countEntries(pair.unitConfig.tmpDir), 0U);
    EXPECT_EQ(pair.unit->ev_RxFileTransferFailed().size(), 1U);
    EXPECT_EQ(pair.unit->ev_RxFileTransferCompleted().size(), 0U);
    EXPECT_EQ(pair.unit->telemetry(0).get_queueRx(), 0U);
}

TEST(Control, CancelOfASuspendedSendEndsIt) {
    for (const Class cfdpClass : {Class::CLASS_1, Class::CLASS_2}) {
        Pair pair;
        pair.unitConfig.maxPdusPerCycle = 1;
        pair.start();
        const std::string src = pair.src("a.src", 9000);
        ASSERT_EQ(
            pair.unit->sendFileCmd(0, PEER_EID, cfdpClass, Keep::KEEP, src.c_str(), pair.scratch.path("a.dst").c_str()),
            Fw::CmdResponse::OK);
        const TransactionSeq seq = pair.unit->ev_TxFileQueued().at(0).transactionSeq;
        pair.steps(4);
        ASSERT_EQ(pair.unit->suspendResumeCmd(0, seq, UNIT_EID, SuspendResume::SUSPEND), Fw::CmdResponse::OK);
        pair.steps(2);
        const U32 dataSent = count(pair.link->fromA, true);
        EXPECT_EQ(pair.unit->cancelCmd(0, seq, UNIT_EID), Fw::CmdResponse::OK);
        pair.steps(5);
        EXPECT_EQ(pair.unit->ev_TxFileTransferFailed().size(), 1U) << "ended without a resume";
        EXPECT_EQ(count(pair.link->fromA, true), dataSent);
        pair.steps(pair.unitConfig.inactivityTimer + 2);
        EXPECT_EQ(pair.unit->telemetry(0).get_queueTxActive(), 0U);
    }
}

TEST(Control, CanceledSendStopsAndReportsFailure) {
    for (const Class cfdpClass : {Class::CLASS_1, Class::CLASS_2}) {
        Pair pair;
        pair.unitConfig.maxPdusPerCycle = 1;
        pair.start();
        const std::string src = pair.src("a.src", 9000);
        const std::string dst = pair.scratch.path("a.dst");
        ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, cfdpClass, Keep::DELETE, src.c_str(), dst.c_str()),
                  Fw::CmdResponse::OK);
        const TransactionSeq seq = pair.unit->ev_TxFileQueued().at(0).transactionSeq;
        pair.steps(4);
        EXPECT_EQ(pair.unit->cancelCmd(0, seq, UNIT_EID), Fw::CmdResponse::OK);
        const U32 dataSent = count(pair.link->fromA, true);
        pair.steps(30);
        EXPECT_EQ(count(pair.link->fromA, true), dataSent) << "no File Data after cancel";
        EXPECT_EQ(pair.unit->ev_TxFileTransferFailed().size(), 1U);
        EXPECT_EQ(pair.unit->ev_TxFileTransferCompleted().size(), 0U);
        EXPECT_TRUE(fileExists(src)) << "a cancelled send keeps its source file";
        pair.steps(pair.unitConfig.inactivityTimer + 2);
        EXPECT_EQ(pair.unit->telemetry(0).get_queueTxActive(), 0U);
    }
}

// ----------------------------------------------------------------------
// Output pacing and buffers (CFCFDP-029, 030)
// ----------------------------------------------------------------------

TEST(Output, AtMostMaxPdusPerCycleOnEachChannel) {
    for (const U32 limit : {0U, 1U, 3U}) {
        SCOPED_TRACE(limit);
        Pair pair;
        pair.unitConfig.maxPdusPerCycle = limit;
        pair.start();
        for (U8 channel = 0; channel < NumChannels; channel++) {
            const std::string src = pair.src("a" + std::to_string(channel), 20000);
            ASSERT_EQ(pair.unit->sendFileCmd(channel, PEER_EID, Class::CLASS_1, Keep::KEEP, src.c_str(),
                                             pair.scratch.path("x").c_str()),
                      Fw::CmdResponse::OK);
        }
        U32 total = 0;
        for (U32 i = 0; i < 12; i++) {
            pair.unit->cycle();
            U32 perChannel[NumChannels] = {};
            for (const Pdu& pdu : pair.unit->outbox) {
                perChannel[pdu.channel]++;
            }
            for (U8 channel = 0; channel < NumChannels; channel++) {
                EXPECT_LE(perChannel[channel], limit);
                total += perChannel[channel];
            }
            pair.unit->outbox.clear();
        }
        if (limit == 0) {
            EXPECT_EQ(total, 0U);
        } else {
            EXPECT_GT(total, 0U);
        }
    }
}

TEST(Output, NoBufferDefersWithoutFailing) {
    Pair pair;
    pair.start();
    const std::string src = pair.src("a.src", 9000);
    const std::string dst = pair.scratch.path("a.dst");
    pair.unit->failAllocation = true;
    ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_2, Keep::KEEP, src.c_str(), dst.c_str()),
              Fw::CmdResponse::OK);
    pair.steps(6);
    EXPECT_TRUE(pair.link->fromA.empty());
    EXPECT_GT(pair.unit->n_BuffersExhausted(), 0U);
    EXPECT_EQ(pair.unit->ev_TxFileTransferFailed().size(), 0U);
    pair.unit->failAllocation = false;
    pair.steps(30);
    EXPECT_TRUE(sameContent(src, dst));
    EXPECT_EQ(pair.unit->ev_TxFileTransferCompleted().size(), 1U);
}

// ----------------------------------------------------------------------
// Admission of received buffers (CFCFDP-028)
// ----------------------------------------------------------------------

namespace {

//! First PDU the peer emits for a Class 2 send to the unit: its Metadata PDU, never delivered
Pdu peerMetadata(Pair& pair) {
    pair.link->filter = [](LinkDirection direction, Pdu&) { return direction == LinkDirection::A_TO_B; };
    const std::string src = pair.src("m.src");
    pair.peerSends(src, pair.scratch.path("m.dst"));
    pair.steps(2);
    EXPECT_GT(pair.link->fromB.size(), 0U);
    Pdu pdu = pair.link->fromB.empty() ? Pdu() : pair.link->fromB.at(0);
    EXPECT_EQ(PduField::directive(pdu), PduField::METADATA);
    return pdu;
}

std::vector<U8> framed(const Pdu& pdu, FwSizeType fill = 0) {
    std::vector<U8> data(sizeof(FwPacketDescriptorType) + pdu.bytes.size() + fill, 0xA5);
    const FwPacketDescriptorType descriptor = Fw::ComPacketType::FW_PACKET_FILE;
    // big-endian in the width of the type, as the framework serializes it
    for (FwSizeType i = 0; i < sizeof(FwPacketDescriptorType); i++) {
        data[sizeof(FwPacketDescriptorType) - 1 - i] =
            static_cast<U8>((static_cast<U64>(descriptor) >> (8 * i)) & 0xFF);
    }
    std::copy(pdu.bytes.begin(), pdu.bytes.end(), data.begin() + sizeof(FwPacketDescriptorType));
    return data;
}

void expectDropped(Pair& pair, std::vector<U8> data, CfRxDropReason::T reason, const char* what) {
    pair.unit->clear();
    pair.unit->receiveRaw(1, data);
    ASSERT_EQ(pair.unit->ev_RxBufferDropped().size(), 1U) << what;
    EXPECT_EQ(pair.unit->ev_RxBufferDropped().at(0).channelId, 1) << what;
    EXPECT_EQ(pair.unit->ev_RxBufferDropped().at(0).reason, reason) << what;
    EXPECT_EQ(pair.unit->ev_RxBufferDropped().at(0).size, data.size()) << what;
    // nothing else is reported: the engine did not see the buffer
    EXPECT_EQ(pair.unit->n_events(), 1U) << what;
    pair.unit->cycle();
    EXPECT_EQ(pair.unit->telemetry(1).get_recvPdu(), 0U) << what;
    EXPECT_EQ(pair.unit->telemetry(1).get_queueRx(), 0U) << what;
    EXPECT_TRUE(pair.unit->outbox.empty()) << what;
}

}  // namespace

TEST(Admission, MalformedBuffersAreDroppedBeforeTheEngine) {
    Pair pair;
    pair.start();
    const Pdu metadata = peerMetadata(pair);
    const std::vector<U8> good = framed(metadata);
    constexpr FwSizeType D = sizeof(FwPacketDescriptorType);
    ASSERT_GE(good.size(), D + 4);

    expectDropped(pair, std::vector<U8>(1, 0), CfRxDropReason::TOO_SHORT, "one octet");
    expectDropped(pair, std::vector<U8>(good.begin(), good.begin() + D + 3), CfRxDropReason::TOO_SHORT,
                  "fixed header cut");
    // the fixed header alone is long enough, and declares more than it holds
    expectDropped(pair, std::vector<U8>(good.begin(), good.begin() + D + 4), CfRxDropReason::LENGTH_MISMATCH,
                  "fixed header only");
    std::vector<U8> data = good;
    data[D - 1] = static_cast<U8>(data[D - 1] + 1);
    expectDropped(pair, data, CfRxDropReason::NOT_FILE_PACKET, "descriptor");
    data = good;
    data[D] = static_cast<U8>(data[D] & 0x1F);
    expectDropped(pair, data, CfRxDropReason::BAD_VERSION, "version 0");
    data = good;
    data[D] = static_cast<U8>(data[D] | 0xE0);
    expectDropped(pair, data, CfRxDropReason::BAD_VERSION, "version 7");
    data = good;
    data[D] = static_cast<U8>(data[D] | 0x02);
    expectDropped(pair, data, CfRxDropReason::CRC_FLAG, "CRC flag");
    data = good;
    data[D] = static_cast<U8>(data[D] | 0x01);
    expectDropped(pair, data, CfRxDropReason::LARGE_FILE_FLAG, "large file flag");
    data = good;
    data[D + 2] = static_cast<U8>(data[D + 2] + 1);
    expectDropped(pair, data, CfRxDropReason::LENGTH_MISMATCH, "data length one more than supplied");
    data = good;
    data.pop_back();
    expectDropped(pair, data, CfRxDropReason::LENGTH_MISMATCH, "last octet missing");
    // RxBufferDropped is limited to 10 in 60 seconds
    pair.unit->setTestTime(Fw::Time(TimeBase::TB_NONE, 100, 0));
    data = good;
    data[D + 3] = static_cast<U8>(data[D + 3] | 0x77);
    expectDropped(pair, data, CfRxDropReason::LENGTH_MISMATCH, "identifier lengths beyond the buffer");
    // header + data field one octet over MaxPduSize, all of it supplied
    const FwSizeType header = PduField::headerSize(metadata);
    const FwSizeType length = MaxPduSize + 1 - header;
    data = good;
    data.resize(D + MaxPduSize + 1, 0);
    data[D + 1] = static_cast<U8>(length >> 8);
    data[D + 2] = static_cast<U8>(length & 0xFF);
    expectDropped(pair, data, CfRxDropReason::TOO_LONG, "MaxPduSize + 1");

    // An entity ID or a sequence number of five octets, all supplied: the engine holds four and drops
    // the PDU itself. Read as four octets, the source would be the local entity and the PDU would be
    // dropped as SOURCE_IS_LOCAL.
    for (const bool longEntityId : {true, false}) {
        SCOPED_TRACE(longEntityId);
        const FwSizeType eidSize = longEntityId ? 5 : 4;
        const FwSizeType seqSize = longEntityId ? 4 : 5;
        std::vector<U8> pdu(4 + (2 * eidSize) + seqSize + 4, 0);
        pdu[0] = 0x20;  // version 1, directive, toward the receiver
        pdu[2] = 4;     // data field length
        pdu[3] = static_cast<U8>(((eidSize - 1) << 4) | (seqSize - 1));
        pdu[4 + eidSize - 1] = static_cast<U8>(UNIT_EID);
        std::vector<U8> buffer(good.begin(), good.begin() + D);
        buffer.insert(buffer.end(), pdu.begin(), pdu.end());
        pair.unit->clear();
        pair.unit->receiveRaw(1, buffer);
        EXPECT_EQ(pair.unit->ev_RxBufferDropped().size(), 0U);
        pair.unit->cycle();
        EXPECT_EQ(pair.unit->telemetry(1).get_queueRx(), 0U);
    }

    // the unchanged PDU is then admitted
    pair.unit->clear();
    data = good;
    pair.unit->receiveRaw(1, data);
    EXPECT_EQ(pair.unit->ev_RxBufferDropped().size(), 0U);
    pair.unit->cycle();
    EXPECT_EQ(pair.unit->telemetry(1).get_recvPdu(), 1U);
    EXPECT_EQ(pair.unit->telemetry(1).get_queueRx(), 1U);
}

TEST(Admission, LargestPduIsAccepted) {
    // File Data PDUs of exactly MaxPduSize: header, 4 octets of offset, data
    FwSizeType header = 0;
    {
        Pair pair;
        pair.start();
        header = PduField::headerSize(peerMetadata(pair));
    }
    const U32 chunk = static_cast<U32>(MaxPduSize - header - 4);
    Pair full;
    full.peerConfig.chunkSize = chunk;
    full.unitConfig.chunkSize = chunk;
    full.start();
    const std::string src = full.src("big.src", 3 * chunk);
    const std::string dst = full.scratch.path("big.dst");
    full.peerSends(src, dst);
    full.steps(20);
    EXPECT_TRUE(sameContent(src, dst));
    U32 largest = 0;
    for (const Pdu& pdu : full.link->fromB) {
        largest = FW_MAX(largest, static_cast<U32>(pdu.bytes.size()));
    }
    EXPECT_EQ(largest, static_cast<U32>(MaxPduSize));
    EXPECT_EQ(full.unit->ev_RxBufferDropped().size(), 0U);
    // and the unit emits PDUs of that size
    const std::string back = full.scratch.path("big.back");
    ASSERT_EQ(full.unit->sendFileCmd(0, PEER_EID, Class::CLASS_2, Keep::KEEP, src.c_str(), back.c_str()),
              Fw::CmdResponse::OK);
    full.steps(20);
    EXPECT_TRUE(sameContent(src, back));
    largest = 0;
    for (const Pdu& pdu : full.link->fromA) {
        largest = FW_MAX(largest, static_cast<U32>(pdu.bytes.size()));
    }
    EXPECT_EQ(largest, static_cast<U32>(MaxPduSize));
}

TEST(Admission, FillOctetsAfterThePduAreIgnored) {
    Pair pair;
    pair.start();
    // every PDU to the unit is carried in a buffer with fill after it
    pair.link->filter = [&pair](LinkDirection direction, Pdu& pdu) {
        if (direction == LinkDirection::B_TO_A) {
            pair.unit->receive(pdu, 1 + (pdu.bytes.size() % 9));
            return false;
        }
        return true;
    };
    const std::string src = pair.src("fill.src", 2500);
    const std::string dst = pair.scratch.path("fill.dst");
    pair.peerSends(src, dst);
    pair.steps(20);
    EXPECT_TRUE(sameContent(src, dst));
    EXPECT_EQ(pair.unit->ev_RxBufferDropped().size(), 0U);
    EXPECT_EQ(pair.unit->ev_RxFileTransferCompleted().size(), 1U);
}

TEST(Admission, TransactionInReceptionIsRejectedOnAnotherChannel) {
    Pair pair;
    pair.peerConfig.maxPdusPerCycle = 1;
    pair.start();
    const std::string src = pair.src("dup.src");
    const std::string dst = pair.scratch.path("dup.dst");
    pair.peerSends(src, dst);
    pair.steps(3);
    ASSERT_GE(pair.link->fromB.size(), 2U);
    ASSERT_EQ(pair.unit->telemetry(0).get_queueRx(), 1U);
    pair.unit->clear();
    // the same Metadata and File Data arrive on channel 1
    for (U32 i = 0; i < 2; i++) {
        Pdu copy = pair.link->fromB.at(i);
        copy.channel = 1;
        pair.unit->receive(copy);
    }
    ASSERT_EQ(pair.unit->ev_RxBufferDropped().size(), 2U);
    EXPECT_EQ(pair.unit->ev_RxBufferDropped().at(0).channelId, 1);
    EXPECT_EQ(pair.unit->ev_RxBufferDropped().at(0).reason, CfRxDropReason::DUPLICATE_TRANSACTION);
    EXPECT_EQ(pair.unit->ev_RxBufferDropped().at(1).reason, CfRxDropReason::DUPLICATE_TRANSACTION);
    pair.unit->cycle();
    EXPECT_EQ(pair.unit->telemetry(1).get_queueRx(), 0U);
    EXPECT_EQ(pair.unit->telemetry(1).get_recvPdu(), 0U);
    // the reception on channel 0 is not disturbed
    pair.steps(25);
    EXPECT_TRUE(sameContent(src, dst));
    EXPECT_EQ(pair.unit->ev_RxFileTransferCompleted().size(), 1U);
    EXPECT_EQ(countEntries(pair.unitConfig.tmpDir), 0U);
}

TEST(Admission, PduOfASenderWithTheLocalEntityAsSourceIsDropped) {
    Pair pair;
    pair.peerConfig.maxPdusPerCycle = 1;
    pair.start();
    pair.link->filter = [](LinkDirection, Pdu&) { return false; };
    const std::string src = pair.src("a.src");
    pair.peerSends(src, pair.scratch.path("a.dst"));
    pair.steps(4);
    ASSERT_GE(pair.link->fromB.size(), 3U);
    pair.unit->clear();
    U32 sent = 0;
    // with the unit as destination entity, and with another: a PDU of a sender is for no send of the unit
    for (const bool otherDestination : {false, true}) {
        for (Pdu pdu : pair.link->fromB) {
            // Metadata, File Data and EOF of a sender that names the unit as the source entity
            const size_t eidSize = static_cast<size_t>((pdu.bytes.at(3) >> 4) & 0x7) + 1;
            const size_t seqSize = static_cast<size_t>(pdu.bytes.at(3) & 0x7) + 1;
            for (size_t i = 0; i < eidSize; i++) {
                pdu.bytes.at(4 + i) = static_cast<U8>(UNIT_EID >> (8 * (eidSize - 1 - i)));
                if (otherDestination) {
                    pdu.bytes.at(4 + eidSize + seqSize + i) = static_cast<U8>(PEER_EID >> (8 * (eidSize - 1 - i)));
                }
            }
            pair.unit->receive(pdu);
            sent++;
        }
    }
    ASSERT_EQ(pair.unit->ev_RxBufferDropped().size(), sent);
    for (U32 i = 0; i < sent; i++) {
        EXPECT_EQ(pair.unit->ev_RxBufferDropped().at(i).reason, CfRxDropReason::SOURCE_IS_LOCAL);
    }
    pair.unit->cycle();
    EXPECT_EQ(pair.unit->telemetry(0).get_queueRx(), 0U);
    EXPECT_EQ(pair.unit->telemetry(0).get_recvPdu(), 0U);
}

TEST(Admission, LocalEntityOfTheCheckIsTheOneTheEngineHolds) {
    Pair pair;
    pair.start();
    pair.link->filter = [](LinkDirection, Pdu&) { return false; };
    pair.peerSends(pair.src("a.src"), pair.scratch.path("a.dst"));
    pair.steps(2);
    ASSERT_GE(pair.link->fromB.size(), 1U);
    Pdu forged = pair.link->fromB.at(0);
    ASSERT_EQ(PduField::directive(forged), PduField::METADATA);
    const size_t eidSize = static_cast<size_t>((forged.bytes.at(3) >> 4) & 0x7) + 1;
    const size_t seqSize = static_cast<size_t>(forged.bytes.at(3) & 0x7) + 1;
    for (size_t i = 0; i < eidSize; i++) {
        const U8 octet = static_cast<U8>(UNIT_EID >> (8 * (eidSize - 1 - i)));
        forged.bytes.at(4 + i) = octet;
        forged.bytes.at(4 + eidSize + seqSize + i) = octet;
    }
    pair.link->fromB.clear();
    pair.unit->clear();
    // LocalEid is set and no cycle has run: the engine still is entity UNIT_EID
    ASSERT_EQ(pair.unit->setLocalEid(77), Fw::CmdResponse::OK);
    pair.unit->receive(forged);
    ASSERT_EQ(pair.unit->ev_RxBufferDropped().size(), 1U);
    EXPECT_EQ(pair.unit->ev_RxBufferDropped().at(0).reason, CfRxDropReason::SOURCE_IS_LOCAL);
    pair.unit->cycle();
    EXPECT_EQ(pair.unit->telemetry(0).get_queueRx(), 0U);
}

TEST(Admission, PduWithTheLocalEntityAsSourceAndDestinationOpensNoReception) {
    for (const bool towardSender : {false, true}) {
        Pair pair;
        pair.start();
        pair.link->filter = [](LinkDirection, Pdu&) { return false; };
        pair.peerSends(pair.src("a.src"), pair.scratch.path("a.dst"));
        pair.steps(2);
        ASSERT_GE(pair.link->fromB.size(), 1U);
        Pdu forged = pair.link->fromB.at(0);
        ASSERT_EQ(PduField::directive(forged), PduField::METADATA);
        // source and destination entity are the unit, with the sequence number of its next send
        const size_t eidSize = static_cast<size_t>((forged.bytes.at(3) >> 4) & 0x7) + 1;
        const size_t seqSize = static_cast<size_t>(forged.bytes.at(3) & 0x7) + 1;
        for (size_t i = 0; i < eidSize; i++) {
            const U8 octet = static_cast<U8>(UNIT_EID >> (8 * (eidSize - 1 - i)));
            forged.bytes.at(4 + i) = octet;
            forged.bytes.at(4 + eidSize + seqSize + i) = octet;
        }
        if (towardSender) {
            // the direction bit is the sender's to set, and the engine does not read it
            forged.bytes.at(0) |= 0x08;
        }
        pair.link->filter = nullptr;
        pair.link->fromB.clear();
        pair.unit->clear();
        pair.unit->receive(forged);
        ASSERT_EQ(pair.unit->ev_RxBufferDropped().size(), 1U) << towardSender;
        EXPECT_EQ(pair.unit->ev_RxBufferDropped().at(0).reason, CfRxDropReason::SOURCE_IS_LOCAL);
        pair.unit->cycle();
        EXPECT_EQ(pair.unit->telemetry(0).get_queueRx(), 0U);
        // the send with that sequence number is not disturbed
        const std::string src = pair.src("b.src");
        const std::string dst = pair.scratch.path("b.dst");
        ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_2, Keep::KEEP, src.c_str(), dst.c_str()),
                  Fw::CmdResponse::OK);
        pair.steps(40);
        EXPECT_EQ(pair.unit->ev_TxFileTransferCompleted().size(), 1U) << towardSender;
        EXPECT_EQ(pair.unit->ev_TxFileTransferFailed().size(), 0U) << towardSender;
        EXPECT_TRUE(sameContent(src, dst));
    }
}

// ----------------------------------------------------------------------
// Received file placement (CFCFDP-024 to 027)
// ----------------------------------------------------------------------

TEST(RxPath, DestinationOutsideRxDirIsRejected) {
    Pair pair;
    pair.unitConfig.rxDir = pair.scratch.mkdir("rx");
    pair.start();
    const std::string src = pair.src("p.src");
    const std::string escapes[] = {"../escape.dst", pair.scratch.path("absolute.dst"), "a/../../escape2.dst"};
    for (const std::string& escape : escapes) {
        pair.unit->clear();
        pair.peerSends(src, escape);
        pair.steps(30);
        ASSERT_EQ(pair.unit->ev_RxDestPathRejected().size(), 1U) << escape;
        EXPECT_EQ(pair.unit->ev_RxDestPathRejected().at(0).reason, RxDestPathRejectReason::OUTSIDE_RX_DIR) << escape;
        EXPECT_EQ(pair.unit->ev_RxFileTransferCompleted().size(), 0U) << escape;
        EXPECT_EQ(pair.unit->ev_RxFileTransferFailed().size(), 1U) << escape;
    }
    EXPECT_FALSE(fileExists(pair.scratch.path("escape.dst")));
    EXPECT_FALSE(fileExists(pair.scratch.path("absolute.dst")));
    EXPECT_FALSE(fileExists(pair.scratch.path("escape2.dst")));
    EXPECT_EQ(countEntries(pair.unitConfig.rxDir), 0U);
    EXPECT_EQ(countEntries(pair.unitConfig.tmpDir), 0U) << "no temporary file is left";

    // relative and contained absolute paths land inside rx_dir
    pair.unit->clear();
    pair.peerSends(src, "inside.dst");
    pair.steps(30);
    EXPECT_TRUE(sameContent(src, pair.unitConfig.rxDir + "/inside.dst"));
    pair.peerSends(src, pair.unitConfig.rxDir + "/x/../in2", Class::CLASS_1);
    pair.steps(30);
    EXPECT_TRUE(sameContent(src, pair.unitConfig.rxDir + "/in2"));
    EXPECT_EQ(pair.unit->ev_RxDestPathRejected().size(), 0U);
    EXPECT_EQ(pair.unit->ev_RxFileTransferCompleted().size(), 2U);
}

TEST(Admission, PduOfAReceiverStartsNoReceptionWhateverItsKind) {
    Pair pair;
    pair.start();
    pair.link->filter = [](LinkDirection, Pdu&) { return false; };
    pair.peerSends(pair.src("a.src", 300), pair.scratch.path("a.dst"));
    pair.steps(3);
    U32 tried = 0;
    for (Pdu pdu : pair.link->fromB) {
        if (PduField::isFileData(pdu) || (PduField::directive(pdu) == PduField::METADATA) ||
            (PduField::directive(pdu) == PduField::EOF_PDU)) {
            pdu.bytes.at(0) |= 0x08;  // toward the file sender
            pair.unit->clear();
            pair.unit->receive(pdu);
            tried++;
            ASSERT_EQ(pair.unit->ev_RxBufferDropped().size(), 1U);
            EXPECT_EQ(pair.unit->ev_RxBufferDropped().at(0).reason, CfRxDropReason::NO_TRANSACTION);
        }
    }
    EXPECT_GE(tried, 3U);
    pair.unit->cycle();
    EXPECT_EQ(pair.unit->telemetry(0).get_queueRx(), 0U);
}

TEST(RxPath, ControlOctetsOfPduFileNamesAreReplacedInEvents) {
    Pair pair;
    pair.unitConfig.rxDir = pair.scratch.mkdir("rx");
    pair.start();
    const std::string src = pair.src("p.src");
    // 0x1F and 0x7F are replaced; a space and ~, the first and last octets kept, are not
    pair.peerSends(src, "../e\x1b[2J\nEVIL\x07\x7f\xc3\x1f ~.dst");
    pair.steps(30);
    ASSERT_EQ(pair.unit->ev_RxDestPathRejected().size(), 1U);
    EXPECT_STREQ(pair.unit->ev_RxDestPathRejected().at(0).filename.toChar(), "../e?[2J?EVIL???? ~.dst");
    ASSERT_EQ(pair.unit->ev_RxFileTransferFailed().size(), 1U);
    EXPECT_STREQ(pair.unit->ev_RxFileTransferFailed().at(0).destFile.toChar(), "../e?[2J?EVIL???? ~.dst");
    // the events of the engine carry the name too
    ASSERT_EQ(pair.unit->ev_CfPduMdRecvdInf().size(), 1U);
    EXPECT_STREQ(pair.unit->ev_CfPduMdRecvdInf().at(0).destFile.toChar(), "../e?[2J?EVIL???? ~.dst");

    // a contained name is stored under its own octets and reported with them replaced
    pair.unit->clear();
    pair.peerSends(src, "in\x01side.dst", Class::CLASS_1);
    pair.steps(30);
    ASSERT_EQ(pair.unit->ev_RxFileTransferCompleted().size(), 1U);
    EXPECT_STREQ(pair.unit->ev_RxFileTransferCompleted().at(0).destFile.toChar(),
                 (pair.unitConfig.rxDir + "/in?side.dst").c_str());
    EXPECT_TRUE(sameContent(src, pair.unitConfig.rxDir + "/in\x01side.dst"));
    // announced under the name it is stored with
    ASSERT_EQ(pair.unit->announced().size(), 1U);
    EXPECT_STREQ(pair.unit->announced().at(0).file_name.toChar(), (pair.unitConfig.rxDir + "/in\x01side.dst").c_str());
}

TEST(RxPath, TemporaryFileThatCannotBeReopenedForTheChecksumFailsTheReceptionOnce) {
    // The engine writes the file and reads it back for the checksum; Os::File is reopened for reading
    Pair pair;
    pair.start();
    bool removed = false;
    const std::string tmpDir = pair.unitConfig.tmpDir;
    pair.link->filter = [&removed, &tmpDir](LinkDirection direction, Pdu& pdu) {
        // before the EOF of the peer arrives the temporary file is taken away
        if ((direction == LinkDirection::B_TO_A) && !PduField::isFileData(pdu) &&
            (PduField::directive(pdu) == PduField::EOF_PDU) && !removed) {
            removed = (countEntries(tmpDir) == 1);
            EXPECT_EQ(::system(("rm -f " + tmpDir + "/*").c_str()), 0);
        }
        return true;
    };
    const std::string src = pair.src("a.src");
    const std::string dst = pair.scratch.path("a.dst");
    pair.peerSends(src, dst, Class::CLASS_2);
    pair.steps(40);
    ASSERT_TRUE(removed);
    EXPECT_EQ(pair.unit->ev_RxFileTransferFailed().size(), 1U);
    EXPECT_EQ(pair.unit->ev_RxFileTransferCompleted().size(), 0U);
    EXPECT_FALSE(fileExists(dst));
    EXPECT_EQ(pair.unit->announced().size(), 0U);
    EXPECT_EQ(pair.unit->openFiles(), 0U);
    // the next reception is not disturbed
    pair.unit->clear();
    pair.peerSends(src, pair.scratch.path("b.dst"), Class::CLASS_2);
    pair.steps(40);
    EXPECT_EQ(pair.unit->ev_RxFileTransferCompleted().size(), 1U);
    EXPECT_TRUE(sameContent(src, pair.scratch.path("b.dst")));
}

TEST(RxPath, IncompleteFileIsKeptWhenConfigured) {
    for (const Keep keep : {Keep::DELETE, Keep::KEEP}) {
        Pair pair;
        pair.unitConfig.rxKeepIncomplete = keep;
        pair.peerConfig.maxPdusPerCycle = 1;
        pair.start();
        const std::string src = pair.src("k.src");
        const std::string dst = pair.scratch.path("k.dst");
        pair.peerSends(src, dst);
        pair.steps(4);
        ASSERT_EQ(countEntries(pair.unitConfig.tmpDir), 1U);
        ASSERT_EQ(pair.unit->abandonCmd(0, 1, PEER_EID), Fw::CmdResponse::OK);
        pair.unit->cycle();
        EXPECT_EQ(countEntries(pair.unitConfig.tmpDir), (keep == Keep::KEEP) ? 1U : 0U);
        EXPECT_EQ(pair.unit->ev_RxIncompleteFileKept().size(), (keep == Keep::KEEP) ? 1U : 0U);
        EXPECT_FALSE(fileExists(dst));
    }
}

TEST(RxPath, AckOfFinAfterAnInactivityFailureOpensNoSecondReception) {
    Pair pair;
    pair.unitConfig.rxKeepIncomplete = Keep::KEEP;
    pair.unitConfig.inactivityTimer = 10;
    pair.start();
    // every EOF of the peer is lost; the peer hears the unit
    pair.link->filter = [](LinkDirection d, Pdu& pdu) {
        return !((d == LinkDirection::B_TO_A) && !PduField::isFileData(pdu) &&
                 (PduField::directive(pdu) == PduField::EOF_PDU));
    };
    const std::string src = pair.src("a.src", 5000);
    const std::string dst = pair.scratch.path("a.dst");
    pair.peerSends(src, dst);
    pair.steps(20);
    ASSERT_EQ(pair.unit->ev_RxFileTransferFailed().size(), 1U);
    ASSERT_EQ(count(pair.link->fromA, false, PduField::FIN), 1U);
    ASSERT_GE(count(pair.link->fromB, false, PduField::ACK), 1U) << "the peer acknowledges the FIN";
    // the ACK is dropped: no second reception, and the file kept is whole
    ASSERT_GE(pair.unit->ev_RxBufferDropped().size(), 1U);
    EXPECT_EQ(pair.unit->ev_RxBufferDropped().at(0).reason, CfRxDropReason::NO_TRANSACTION);
    ASSERT_EQ(pair.unit->ev_RxIncompleteFileKept().size(), 1U);
    ASSERT_EQ(countEntries(pair.unitConfig.tmpDir), 1U);
    pair.steps(60);
    EXPECT_EQ(pair.unit->ev_RxFileTransferFailed().size(), 1U);
    EXPECT_EQ(pair.unit->ev_RxIncompleteFileKept().size(), 1U);
    EXPECT_EQ(count(pair.link->fromA, false, PduField::FIN), 1U) << "one FIN, and the exchange has ended";
    EXPECT_EQ(pair.unit->telemetry(0).get_queueRx(), 0U);
    struct stat kept;
    ASSERT_EQ(::stat((pair.unitConfig.tmpDir + "/" + std::to_string(PEER_EID) + "_1.tmp").c_str(), &kept), 0);
    EXPECT_EQ(kept.st_size, 5000);
    EXPECT_FALSE(fileExists(dst));
}

TEST(Admission, OnlyAPduOfASenderStartsAReception) {
    Pair pair;
    pair.start();
    // a Class 2 exchange in both directions gives one PDU of every kind
    pair.peerSends(pair.src("a.src", 3000), pair.scratch.path("a.dst"));
    ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_2, Keep::KEEP, pair.src("b.src", 3000).c_str(),
                                     pair.scratch.path("b.dst").c_str()),
              Fw::CmdResponse::OK);
    pair.steps(60);
    ASSERT_EQ(pair.unit->telemetry(0).get_queueRx() + pair.unit->telemetry(0).get_queueTxActive(), 0U);
    const std::vector<Pdu> fromPeer = pair.link->fromB;
    pair.link->filter = [](LinkDirection, Pdu&) { return false; };
    U32 starts = 0;
    U32 dropped = 0;
    U8 sequence = 200;
    for (Pdu pdu : fromPeer) {
        // a transaction of the peer that the unit does not know
        ASSERT_EQ(pdu.bytes.at(3), 0);
        pdu.bytes.at(4) = static_cast<U8>(PEER_EID);
        pdu.bytes.at(5) = sequence++;
        pdu.bytes.at(6) = static_cast<U8>(UNIT_EID);
        const bool towardReceiver = (pdu.bytes.at(0) & 0x08) == 0;
        const bool canStart =
            towardReceiver && (PduField::isFileData(pdu) || (PduField::directive(pdu) == PduField::EOF_PDU) ||
                               (PduField::directive(pdu) == PduField::METADATA));
        const U32 pdusBefore = pair.unit->telemetry(0).get_recvPdu();
        pair.unit->clear();
        pair.unit->receive(pdu);
        pair.unit->cycle();
        // the engine counts the PDUs it was given
        EXPECT_EQ(pair.unit->telemetry(0).get_recvPdu() - pdusBefore, canStart ? 1U : 0U);
        if (canStart) {
            starts++;
            EXPECT_EQ(pair.unit->ev_RxBufferDropped().size(), 0U);
        } else {
            dropped++;
            ASSERT_EQ(pair.unit->ev_RxBufferDropped().size(), 1U);
            EXPECT_EQ(pair.unit->ev_RxBufferDropped().at(0).reason, CfRxDropReason::NO_TRANSACTION);
        }
    }
    EXPECT_GE(pair.unit->telemetry(0).get_queueRx(), 1U);
    // Metadata, File Data and EOF of its send; ACK, NAK or FIN of its reception
    EXPECT_GE(starts, 3U);
    EXPECT_GE(dropped, 2U);
    for (U8 seq = 200; seq < sequence; seq++) {
        (void)pair.unit->abandonCmd(0, seq, PEER_EID);
    }
    pair.unit->cycle();
}

// ----------------------------------------------------------------------
// Source files (CFCFDP-016, 043)
// ----------------------------------------------------------------------

TEST(SourceFile, LargerThanTheEngineLimitIsRefused) {
    Pair pair;
    pair.start();
    const std::string src = pair.scratch.path("huge.src");
    // sparse: no storage is used
    ASSERT_EQ(Os::FileSystem::touch(src.c_str()), Os::FileSystem::OP_OK);
    ASSERT_EQ(::truncate(src.c_str(), static_cast<off_t>(0x80000000LL)), 0);
    ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_2, Keep::DELETE, src.c_str(),
                                     pair.scratch.path("huge.dst").c_str()),
              Fw::CmdResponse::OK);
    pair.steps(5);
    ASSERT_EQ(pair.unit->ev_TxFileTooLarge().size(), 1U);
    EXPECT_EQ(pair.unit->ev_TxFileTransferFailed().size(), 1U);
    EXPECT_EQ(pair.unit->telemetry(0).get_faultFileSeek(), 1U);
    EXPECT_EQ(pair.unit->telemetry(0).get_faultFileSizeMismatch(), 0U);
    EXPECT_EQ(pair.link->fromA.size(), 0U) << "no PDU is sent for it";
    EXPECT_TRUE(fileExists(src)) << "a refused source file is not deleted";
    // the channel is free for the next file
    const std::string next = pair.src("next.src");
    const std::string dst = pair.scratch.path("next.dst");
    ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_1, Keep::KEEP, next.c_str(), dst.c_str()),
              Fw::CmdResponse::OK);
    pair.steps(15);
    EXPECT_TRUE(sameContent(next, dst));
}

TEST(SourceFile, OfTheEngineLimitIsStarted) {
    Pair pair;
    pair.start();
    const std::string src = pair.scratch.path("limit.src");
    // sparse: no storage is used
    ASSERT_EQ(Os::FileSystem::touch(src.c_str()), Os::FileSystem::OP_OK);
    ASSERT_EQ(::truncate(src.c_str(), static_cast<off_t>(0x7FFFFFFFLL)), 0);
    ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_1, Keep::KEEP, src.c_str(),
                                     pair.scratch.path("limit.dst").c_str()),
              Fw::CmdResponse::OK);
    pair.steps(3);
    EXPECT_EQ(pair.unit->ev_TxFileTooLarge().size(), 0U);
    EXPECT_GT(pair.link->fromA.size(), 0U) << "its PDUs are sent";
    ASSERT_EQ(pair.unit->cancelCmd(0, pair.unit->ev_TxFileQueued().at(0).transactionSeq, UNIT_EID),
              Fw::CmdResponse::OK);
    pair.steps(3);
}

// ----------------------------------------------------------------------
// Directory playback and polling (CFCFDP-006, 007, 010)
// ----------------------------------------------------------------------

TEST(Directories, PlaybackSendsEveryFileOnce) {
    Pair pair;
    pair.start();
    const std::string srcDir = pair.scratch.mkdir("pb_src");
    const std::string dstDir = pair.scratch.mkdir("pb_dst");
    const char* const names[] = {"one", "two", "three"};
    U32 seed = 1;
    for (const char* name : names) {
        writeFile(srcDir + "/" + name, 500 * seed, seed);
        seed++;
    }
    ASSERT_EQ(pair.unit->playbackCmd(0, PEER_EID, Class::CLASS_2, Keep::KEEP, srcDir.c_str(), dstDir.c_str()),
              Fw::CmdResponse::OK);
    EXPECT_EQ(pair.unit->ev_PlaybackInitiated().size(), 1U);
    pair.steps(60);
    for (const char* name : names) {
        EXPECT_TRUE(sameContent(srcDir + "/" + name, dstDir + "/" + name)) << name;
    }
    EXPECT_EQ(pair.unit->ev_TxFileTransferCompleted().size(), 3U);
    EXPECT_EQ(count(pair.link->fromA, false, PduField::METADATA), 3U);
    EXPECT_EQ(countEntries(srcDir), 3U) << "KEEP leaves the source files";

    // DELETE removes each file once it is sent
    pair.unit->clear();
    ASSERT_EQ(pair.unit->playbackCmd(1, PEER_EID, Class::CLASS_1, Keep::DELETE, srcDir.c_str(), dstDir.c_str()),
              Fw::CmdResponse::OK);
    pair.steps(60);
    EXPECT_EQ(pair.unit->ev_TxFileTransferCompleted().size(), 3U);
    EXPECT_EQ(countEntries(srcDir), 0U);
    EXPECT_EQ(countEntries(dstDir), 3U);
}

TEST(Directories, PlaybackOfMissingDirectoryFails) {
    Pair pair;
    pair.start();
    const std::string missing = pair.scratch.path("no_such_dir");
    EXPECT_EQ(pair.unit->playbackCmd(0, PEER_EID, Class::CLASS_1, Keep::KEEP, missing.c_str(),
                                     pair.scratch.path("x").c_str()),
              Fw::CmdResponse::EXECUTION_ERROR);
    EXPECT_EQ(pair.unit->ev_SendFileInitiateFail().size(), 1U);
    pair.steps(5);
    EXPECT_EQ(pair.link->fromA.size(), 0U);
}

TEST(Directories, PollSendsNewFilesUntilStopped) {
    Pair pair;
    pair.start();
    const std::string srcDir = pair.scratch.mkdir("poll_src");
    const std::string dstDir = pair.scratch.mkdir("poll_dst");
    ASSERT_EQ(pair.unit->pollCmd(0, 1, PEER_EID, Class::CLASS_2, 3, srcDir.c_str(), dstDir.c_str()),
              Fw::CmdResponse::OK);
    EXPECT_EQ(pair.unit->ev_PollDirInitiated().size(), 1U);
    // the same poll cannot be started twice
    EXPECT_EQ(pair.unit->pollCmd(0, 1, PEER_EID, Class::CLASS_2, 3, srcDir.c_str(), dstDir.c_str()),
              Fw::CmdResponse::EXECUTION_ERROR);
    EXPECT_EQ(pair.unit->ev_PollDirBusy().size(), 1U);
    EXPECT_EQ(pair.unit->pollCmd(0, 2, PEER_EID, Class::CLASS_2, 0, srcDir.c_str(), dstDir.c_str()),
              Fw::CmdResponse::VALIDATION_ERROR);
    EXPECT_EQ(pair.unit->ev_InvalidPollInterval().size(), 1U);

    pair.steps(8);
    EXPECT_EQ(pair.link->fromA.size(), 0U) << "an empty directory sends nothing";
    writeFile(srcDir + "/first", 1200, 3);
    const std::vector<U8> firstContent = [&]() {
        bool exists = false;
        return readFile(srcDir + "/first", exists);
    }();
    pair.steps(30);
    bool exists = false;
    EXPECT_EQ(readFile(dstDir + "/first", exists), firstContent);
    EXPECT_TRUE(exists);
    EXPECT_FALSE(fileExists(srcDir + "/first")) << "a polled file is removed once sent";
    writeFile(srcDir + "/second", 700, 4);
    pair.steps(30);
    EXPECT_TRUE(fileExists(dstDir + "/second"));
    EXPECT_EQ(pair.unit->ev_TxFileTransferCompleted().size(), 2U);

    ASSERT_EQ(pair.unit->stopPollCmd(0, 1), Fw::CmdResponse::OK);
    EXPECT_EQ(pair.unit->ev_PollDirStopped().size(), 1U);
    EXPECT_EQ(pair.unit->stopPollCmd(0, 1), Fw::CmdResponse::OK);
    EXPECT_EQ(pair.unit->ev_PollDirNotActive().size(), 1U);
    writeFile(srcDir + "/third", 700, 5);
    const size_t sent = pair.link->fromA.size();
    pair.steps(30);
    EXPECT_EQ(pair.link->fromA.size(), sent);
    EXPECT_TRUE(fileExists(srcDir + "/third"));
}

// ----------------------------------------------------------------------
// Parameters (CFCFDP-037, 038, 041)
// ----------------------------------------------------------------------

TEST(Parameters, UnsupportedSettingsAreReportedOnce) {
    Pair pair;
    pair.unitConfig.nackLimit = static_cast<U8>(pair.unitConfig.ackLimit + 1);
    pair.unitConfig.dequeueEnabled = Fw::Enabled::DISABLED;
    pair.unitConfig.postInactivitySendRetries = 7;
    pair.start();
    pair.steps(3);
    // per channel: nack_limit and dequeue_enabled; once: PostInactivitySendRetries
    ASSERT_EQ(pair.unit->ev_ConfigUnsupported().size(), 2U * NumChannels + 1U);
    U32 nack = 0;
    U32 dequeue = 0;
    U32 retries = 0;
    for (U32 i = 0; i < pair.unit->ev_ConfigUnsupported().size(); i++) {
        const auto& entry = pair.unit->ev_ConfigUnsupported().at(i);
        nack += (entry.field == CfUnsupportedConfig::NACK_LIMIT) ? 1 : 0;
        dequeue += (entry.field == CfUnsupportedConfig::DEQUEUE_ENABLED) ? 1 : 0;
        retries += (entry.field == CfUnsupportedConfig::POST_INACTIVITY_SEND_RETRIES) ? 1 : 0;
    }
    EXPECT_EQ(nack, static_cast<U32>(NumChannels));
    EXPECT_EQ(dequeue, static_cast<U32>(NumChannels));
    EXPECT_EQ(retries, 1U);
    // the transfer still runs
    const std::string src = pair.src("u.src");
    const std::string dst = pair.scratch.path("u.dst");
    ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_2, Keep::KEEP, src.c_str(), dst.c_str()),
              Fw::CmdResponse::OK);
    pair.steps(20);
    EXPECT_TRUE(sameContent(src, dst));

    // setting the same values again does not repeat the report; supported values clear it
    pair.unit->clear();
    ASSERT_EQ(pair.unit->setChannels(pair.unitConfig), Fw::CmdResponse::OK);
    pair.steps(2);
    EXPECT_EQ(pair.unit->ev_ConfigUnsupported().size(), 0U);
    NodeConfig supported = pair.unitConfig;
    supported.nackLimit = supported.ackLimit;
    supported.dequeueEnabled = Fw::Enabled::ENABLED;
    ASSERT_EQ(pair.unit->setChannels(supported), Fw::CmdResponse::OK);
    pair.steps(2);
    ASSERT_EQ(pair.unit->setChannels(pair.unitConfig), Fw::CmdResponse::OK);
    pair.steps(2);
    EXPECT_EQ(pair.unit->ev_ConfigUnsupported().size(), 2U * NumChannels);
}

TEST(Parameters, ChunkSizeChangeAppliesToTheNextFile) {
    Pair pair;
    pair.start();
    const std::string src = pair.src("c.src", 3000);
    ASSERT_EQ(pair.unit->setChunkSize(300), Fw::CmdResponse::OK);
    ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_1, Keep::KEEP, src.c_str(),
                                     pair.scratch.path("c1.dst").c_str()),
              Fw::CmdResponse::OK);
    pair.steps(15);
    EXPECT_EQ(count(pair.link->fromA, true), 10U);
    EXPECT_TRUE(sameContent(src, pair.scratch.path("c1.dst")));
    // zero and over-size values are bounded rather than passed to the engine
    // 65537 cut to 16 bits would be 1: the largest chunk is used instead
    ASSERT_EQ(pair.unit->setChunkSize(65537), Fw::CmdResponse::OK);
    pair.steps(1);
    pair.link->fromA.clear();
    ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_1, Keep::KEEP, src.c_str(),
                                     pair.scratch.path("c2.dst").c_str()),
              Fw::CmdResponse::OK);
    pair.steps(15);
    EXPECT_TRUE(sameContent(src, pair.scratch.path("c2.dst")));
    EXPECT_LE(count(pair.link->fromA, true), 4U);
    for (const Pdu& pdu : pair.link->fromA) {
        EXPECT_LE(pdu.bytes.size(), static_cast<size_t>(MaxPduSize));
    }
    // zero is replaced by one octet per File Data PDU
    ASSERT_EQ(pair.unit->setChunkSize(0), Fw::CmdResponse::OK);
    pair.steps(1);
    pair.link->fromA.clear();
    const std::string tiny = pair.src("tiny.src", 5);
    ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_1, Keep::KEEP, tiny.c_str(),
                                     pair.scratch.path("c3.dst").c_str()),
              Fw::CmdResponse::OK);
    pair.steps(15);
    EXPECT_EQ(count(pair.link->fromA, true), 5U);
    EXPECT_TRUE(sameContent(tiny, pair.scratch.path("c3.dst")));
    EXPECT_EQ(pair.peer->buffersOutstanding, 0U);
}

TEST(Parameters, RxCrcCalcBytesPerCycleIsBoundedForTheEngine) {
    Pair pair;
    pair.start();
    ASSERT_EQ(pair.unit->setRxCrcCalcBytesPerCycle(4444), Fw::CmdResponse::OK);
    pair.steps(1);
    EXPECT_EQ(pair.unit->engineRxCrcBytesPerCycle(), 4444U);
    ASSERT_EQ(pair.unit->setRxCrcCalcBytesPerCycle(1048576), Fw::CmdResponse::OK);
    pair.steps(1);
    EXPECT_EQ(pair.unit->engineRxCrcBytesPerCycle(), 1048576U);
    ASSERT_EQ(pair.unit->setRxCrcCalcBytesPerCycle(1048577), Fw::CmdResponse::OK);
    pair.steps(1);
    EXPECT_EQ(pair.unit->engineRxCrcBytesPerCycle(), 1048576U);
    ASSERT_EQ(pair.unit->setRxCrcCalcBytesPerCycle(0xFFFFFFFFU), Fw::CmdResponse::OK);
    pair.steps(1);
    EXPECT_EQ(pair.unit->engineRxCrcBytesPerCycle(), 1048576U);
}

TEST(EngineEvents, TypeOfTheEngineSelectsTheEvent) {
    Pair pair;
    pair.start();
    Unit& unit = *pair.unit;
    unit.clear();
    // CFE_EVS_EventType: 1 DEBUG, 2 INFORMATION, 3 ERROR, 4 CRITICAL
    unit.engineEvent(11, 1, "debug text");
    unit.engineEvent(12, 2, "information text");
    unit.engineEvent(13, 3, "error text");
    unit.engineEvent(14, 4, "critical text");
    ASSERT_EQ(unit.ev_EngineDebug().size(), 1U);
    EXPECT_EQ(unit.ev_EngineDebug().at(0).cfEventId, 11U);
    EXPECT_STREQ(unit.ev_EngineDebug().at(0).message.toChar(), "debug text");
    ASSERT_EQ(unit.ev_EngineInfo().size(), 1U);
    EXPECT_EQ(unit.ev_EngineInfo().at(0).cfEventId, 12U);
    EXPECT_STREQ(unit.ev_EngineInfo().at(0).message.toChar(), "information text");
    ASSERT_EQ(unit.ev_EngineError().size(), 2U);
    EXPECT_EQ(unit.ev_EngineError().at(0).cfEventId, 13U);
    EXPECT_STREQ(unit.ev_EngineError().at(0).message.toChar(), "error text");
    EXPECT_EQ(unit.ev_EngineError().at(1).cfEventId, 14U);
    EXPECT_STREQ(unit.ev_EngineError().at(1).message.toChar(), "critical text");
}

TEST(EngineEvents, TextLongerThanTheEventHoldsIsCut) {
    Pair pair;
    pair.start();
    Unit& unit = *pair.unit;
    unit.clear();
    const std::string text(400, 'x');
    unit.engineEvent(15, 3, text.c_str());
    ASSERT_EQ(unit.ev_EngineError().size(), 1U);
    // CFCFDP_EVENT_TEXT_SIZE octets with the terminator
    EXPECT_STREQ(unit.ev_EngineError().at(0).message.toChar(), text.substr(0, 159).c_str());
}

TEST(Directories, PollWaitsItsIntervalBetweenReads) {
    Pair pair;
    pair.start();
    const std::string srcDir = pair.scratch.mkdir("ps");
    const std::string dstDir = pair.scratch.mkdir("pd");
    const U32 interval = 10;
    ASSERT_EQ(pair.unit->pollCmd(0, 0, PEER_EID, Class::CLASS_1, interval, srcDir.c_str(), dstDir.c_str()),
              Fw::CmdResponse::OK);
    // cycles at which the Metadata PDU of each of three files is sent; each file is written right
    // after the one before it was read
    std::vector<U32> at;
    writeFile(srcDir + "/f0", 100);
    for (U32 cycle = 0; (cycle < 60) && (at.size() < 3); cycle++) {
        pair.steps(1);
        if (count(pair.link->fromA, false, PduField::METADATA) > at.size()) {
            at.push_back(cycle);
            writeFile(srcDir + "/f" + std::to_string(at.size()), 100);
        }
    }
    ASSERT_EQ(at.size(), 3U);
    for (U32 i = 1; i < 3; i++) {
        EXPECT_GE(at[i] - at[i - 1], interval) << i;
        // the interval starts when the transfer of the file read before has ended
        EXPECT_LE(at[i] - at[i - 1], interval + 10) << i;
    }
    ASSERT_EQ(pair.unit->stopPollCmd(0, 0), Fw::CmdResponse::OK);
}

// ----------------------------------------------------------------------
// Two instances in one process
// ----------------------------------------------------------------------

TEST(Instances, TwoInstancesExchangeBothClassesBothDirections) {
    ScratchDir scratch;
    NodeConfig configA;
    configA.localEid = UNIT_EID;
    configA.tmpDir = scratch.mkdir("a_tmp");
    NodeConfig configB;
    configB.localEid = PEER_EID;
    configB.tmpDir = scratch.mkdir("b_tmp");
    CfCfdpManagerTester nodeA(configA);
    CfCfdpManagerTester nodeB(configB);
    Link link(nodeA, nodeB);

    struct Case {
        Node* sender;
        Node* receiver;
        Class cfdpClass;
        const char* name;
    };
    const Case cases[] = {{&nodeA, &nodeB, Class::CLASS_1, "ab1"},
                          {&nodeA, &nodeB, Class::CLASS_2, "ab2"},
                          {&nodeB, &nodeA, Class::CLASS_1, "ba1"},
                          {&nodeB, &nodeA, Class::CLASS_2, "ba2"}};
    // all four in flight together, so the engine state of each instance is swapped mid-transfer
    for (const Case& c : cases) {
        const std::string src = scratch.path(std::string(c.name) + ".src");
        writeFile(src, 5000);
        ASSERT_TRUE(c.sender->sendFile(0, c.receiver->eid(), c.cfdpClass, Keep::KEEP, src.c_str(),
                                       scratch.path(std::string(c.name) + ".dst").c_str()));
    }
    const bool done = link.run(120, [&]() {
        for (const Case& c : cases) {
            if (!fileExists(scratch.path(std::string(c.name) + ".dst"))) {
                return false;
            }
        }
        return true;
    });
    ASSERT_TRUE(done);
    for (U32 i = 0; i < 10; i++) {
        link.step();
    }
    for (const Case& c : cases) {
        bool srcExists = false;
        bool dstExists = false;
        EXPECT_EQ(readFile(scratch.path(std::string(c.name) + ".dst"), dstExists),
                  readFile(scratch.path(std::string(c.name) + ".src"), srcExists))
            << c.name;
        EXPECT_TRUE(srcExists && dstExists) << c.name;
    }
}

}  // namespace Cfdp
}  // namespace Ccsds
}  // namespace Svc

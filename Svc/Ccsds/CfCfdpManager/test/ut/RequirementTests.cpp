// ======================================================================
// \title  RequirementTests.cpp
// \brief  CfCfdpManager unit tests of limits, failure paths and reporting
// ======================================================================

#include <sys/stat.h>
#include <unistd.h>
#include <Os/FileSystem.hpp>
#include <Svc/Ccsds/CfCfdpManager/FppConstantsAc.hpp>
#include <Svc/Ccsds/CfCfdpManager/test/ut/Pair.hpp>
#include <cstdio>
#include <memory>
#include <vector>

namespace Svc {
namespace Ccsds {
namespace Cfdp {

namespace {

//! A link filter that delivers nothing from the unit
Link::Filter unitIsNotHeard() {
    return [](LinkDirection d, Pdu&) { return d != LinkDirection::A_TO_B; };
}

void makeSparse(const std::string& path) {
    ASSERT_EQ(Os::FileSystem::touch(path.c_str()), Os::FileSystem::OP_OK);
    ASSERT_EQ(::truncate(path.c_str(), static_cast<off_t>(0x80000000LL)), 0);
}

void put32(Pdu& pdu, FwSizeType offset, U32 value) {
    for (FwSizeType i = 0; i < 4; i++) {
        pdu.bytes.at(offset + i) = static_cast<U8>(value >> (24 - (8 * i)));
    }
}

}  // namespace

// ----------------------------------------------------------------------
// Engine events (CFCFDP-040)
// ----------------------------------------------------------------------

TEST(EngineEvents, ForwardedWithIdentifierAndAtMostEightPerCycle) {
    constexpr U32 COMMANDS = 12;
    Pair pair;
    pair.start();
    pair.unit->cycle();
    pair.unit->clear();
    const std::string src = pair.src("a.src", 10);
    // each accepted SendFile raises one engine event, "start class 1 tx of file" (CF_CFDP_S_START_SEND_INF_EID)
    for (U32 i = 0; i < COMMANDS; i++) {
        ASSERT_EQ(pair.unit->sendFileCmd(static_cast<U8>(i % NumChannels), PEER_EID, Class::CLASS_1, Keep::KEEP,
                                         src.c_str(), "x"),
                  Fw::CmdResponse::OK);
    }
    ASSERT_EQ(pair.unit->ev_EngineInfo().size(), static_cast<U32>(EngineEventsPerCycle));
    EXPECT_EQ(pair.unit->ev_EngineError().size(), 0U);
    EXPECT_EQ(pair.unit->ev_EngineEventsSuppressed().size(), 0U);
    for (U32 i = 0; i < pair.unit->ev_EngineInfo().size(); i++) {
        EXPECT_EQ(pair.unit->ev_EngineInfo().at(i).cfEventId, 90U);
        EXPECT_NE(std::string(pair.unit->ev_EngineInfo().at(i).message.toChar()).find("start class 1 tx of file"),
                  std::string::npos);
    }
    // the rest are counted at the start of the next cycle, which has its own eight
    pair.unit->clear();
    pair.unit->cycle();
    ASSERT_EQ(pair.unit->ev_EngineEventsSuppressed().size(), 1U);
    EXPECT_EQ(pair.unit->ev_EngineEventsSuppressed().at(0).count, COMMANDS - EngineEventsPerCycle);
}

TEST(EngineEvents, ErrorsCarryTheEngineIdentifier) {
    Pair pair;
    pair.start();
    ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_1, Keep::KEEP, pair.scratch.path("absent").c_str(), "x"),
              Fw::CmdResponse::OK);
    pair.unit->clear();
    pair.unit->cycle();
    ASSERT_EQ(pair.unit->ev_EngineError().size(), 1U);
    // CF_CFDP_S_OPEN_ERR_EID
    EXPECT_EQ(pair.unit->ev_EngineError().at(0).cfEventId, 95U);
    EXPECT_NE(std::string(pair.unit->ev_EngineError().at(0).message.toChar()).find("failed to open file"),
              std::string::npos);
}

// ----------------------------------------------------------------------
// Timers of zero (CFCFDP-015) and a PDU limit of zero (CFCFDP-029)
// ----------------------------------------------------------------------

TEST(Timers, ZeroAckTimerExpiresOnTheNextCycle) {
    Pair pair;
    pair.unitConfig.ackTimer = 0;
    pair.unitConfig.ackLimit = 3;
    pair.unitConfig.nackLimit = 3;
    pair.start();
    pair.link->filter = unitIsNotHeard();
    const std::string src = pair.src("a.src", 500);
    ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_2, Keep::KEEP, src.c_str(), "a.dst"),
              Fw::CmdResponse::OK);
    for (U32 i = 0; (i < 30) && (pair.unit->ev_TxFileTransferFailed().size() == 0); i++) {
        pair.link->step();
    }
    EXPECT_EQ(pair.unit->ev_TxFileTransferFailed().size(), 1U);
    EXPECT_EQ(pair.unit->telemetry(0).get_faultAckLimit(), 1U);
    // the EOF, then one repeat on each following cycle until the limit
    std::vector<U32> eofSteps;
    for (const Pdu& pdu : pair.link->fromA) {
        if (PduField::directive(pdu) == PduField::EOF_PDU) {
            eofSteps.push_back(pdu.step);
        }
    }
    ASSERT_EQ(eofSteps.size(), 1U + pair.unitConfig.ackLimit);
    for (size_t i = 1; i < eofSteps.size(); i++) {
        EXPECT_EQ(eofSteps[i], eofSteps[i - 1] + 1);
    }
}

TEST(Timers, ZeroInactivityTimerExpiresOnTheNextCycle) {
    Pair pair;
    pair.unitConfig.inactivityTimer = 0;
    pair.start();
    // only the Metadata PDU arrives
    pair.link->filter = [](LinkDirection d, Pdu& pdu) {
        return (d == LinkDirection::A_TO_B) || (PduField::directive(pdu) == PduField::METADATA);
    };
    const std::string src = pair.src("a.src", 500);
    pair.peerSends(src, pair.scratch.path("a.dst"));
    // step 1 delivers the Metadata PDU, which arms the timer
    pair.link->step();
    EXPECT_EQ(pair.unit->telemetry(0).get_faultInactivityTimer(), 0U);
    pair.link->step();
    EXPECT_EQ(pair.unit->telemetry(0).get_faultInactivityTimer(), 1U);
    pair.steps(3);
    EXPECT_EQ(pair.unit->ev_RxFileTransferFailed().size(), 1U);
    EXPECT_EQ(pair.unit->telemetry(0).get_faultInactivityTimer(), 1U);
    EXPECT_FALSE(fileExists(pair.scratch.path("a.dst")));
}

TEST(Output, PduLimitOfZeroSendsNothing) {
    Pair pair;
    pair.unitConfig.maxPdusPerCycle = 0;
    pair.start();
    const std::string src = pair.src("a.src", 500);
    const std::string dst = pair.scratch.path("a.dst");
    ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_1, Keep::KEEP, src.c_str(), dst.c_str()),
              Fw::CmdResponse::OK);
    pair.steps(10);
    EXPECT_TRUE(pair.link->fromA.empty());
    EXPECT_EQ(pair.unit->ev_TxFileTransferFailed().size(), 0U);
    // and the send goes on once the limit is raised
    NodeConfig raised = pair.unitConfig;
    raised.maxPdusPerCycle = 4;
    ASSERT_EQ(pair.unit->setChannels(raised), Fw::CmdResponse::OK);
    pair.steps(10);
    EXPECT_TRUE(sameContent(src, dst));
}

// ----------------------------------------------------------------------
// Directory entries (CFCFDP-014, 016, 045)
// ----------------------------------------------------------------------

TEST(Directories, OverLongEntriesAreSkippedAndReported) {
    for (const bool poll : {false, true}) {
        SCOPED_TRACE(poll);
        Pair pair;
        pair.start();
        // a command string argument holds 39 characters; the destination directory is the longer one
        const std::string srcDir = pair.scratch.mkdir("s");
        const std::string dstDir = pair.scratch.mkdir("ddddddddddddddd");
        ASSERT_LT(dstDir.size(), static_cast<size_t>(FW_CMD_STRING_MAX_SIZE));
        const std::string longForSource(MaxFilePathSize - srcDir.size() - 1, 'a');
        const std::string longForDestination(MaxFilePathSize - dstDir.size() - 1, 'b');
        const std::string longest(MaxFilePathSize - dstDir.size() - 2, 'c');
        ASSERT_LT(srcDir.size() + 1 + longForDestination.size(), static_cast<size_t>(MaxFilePathSize));
        writeFile(srcDir + "/" + longForSource, 100);
        writeFile(srcDir + "/" + longForDestination, 100);
        writeFile(srcDir + "/" + longest, 100);
        if (poll) {
            ASSERT_EQ(pair.unit->pollCmd(0, 0, PEER_EID, Class::CLASS_1, 1, srcDir.c_str(), dstDir.c_str()),
                      Fw::CmdResponse::OK);
        } else {
            ASSERT_EQ(pair.unit->playbackCmd(0, PEER_EID, Class::CLASS_1, Keep::KEEP, srcDir.c_str(), dstDir.c_str()),
                      Fw::CmdResponse::OK);
        }
        pair.steps(20);
        // a poll reports the entry again each interval
        ASSERT_GE(pair.unit->ev_PlaybackSourcePathTooLong().size(), 1U);
        EXPECT_EQ(pair.unit->ev_PlaybackSourcePathTooLong().size() == 1U, !poll);
        EXPECT_EQ(pair.unit->ev_PlaybackSourcePathTooLong().at(0).length, static_cast<FwSizeType>(MaxFilePathSize));
        EXPECT_EQ(pair.unit->ev_PlaybackSourcePathTooLong().at(0).maxLength, static_cast<FwSizeType>(MaxFilePathSize));
        EXPECT_STREQ(pair.unit->ev_PlaybackSourcePathTooLong().at(0).directory.toChar(), srcDir.c_str());
        ASSERT_GE(pair.unit->ev_PlaybackDestinationPathTooLong().size(), 1U);
        EXPECT_EQ(pair.unit->ev_PlaybackDestinationPathTooLong().size() == 1U, !poll);
        EXPECT_EQ(pair.unit->ev_PlaybackDestinationPathTooLong().at(0).length,
                  static_cast<FwSizeType>(MaxFilePathSize));
        EXPECT_STREQ(pair.unit->ev_PlaybackDestinationPathTooLong().at(0).directory.toChar(), dstDir.c_str());
        // the longest entry that fits is sent
        EXPECT_EQ(pair.unit->ev_TxFileTransferCompleted().size(), 1U);
        EXPECT_EQ(pair.unit->ev_TxFileTransferFailed().size(), 0U);
        bool exists = false;
        EXPECT_EQ(readFile(dstDir + "/" + longest, exists).size(), 100U);
        EXPECT_TRUE(exists);
        EXPECT_EQ(countEntries(dstDir), 1U);
        EXPECT_EQ(countEntries(srcDir), poll ? 2U : 3U) << "the skipped entries stay";
    }
}

TEST(Directories, FailedEntryMovesToFailDirOnlyWhenSet) {
    for (const bool withFailDir : {true, false}) {
        for (const bool poll : {false, true}) {
            SCOPED_TRACE(withFailDir);
            SCOPED_TRACE(poll);
            Pair pair;
            const std::string failDir = pair.scratch.mkdir("fail");
            pair.unitConfig.failDir = withFailDir ? failDir : "";
            pair.unitConfig.ackTimer = 1;
            pair.unitConfig.ackLimit = 2;
            pair.unitConfig.nackLimit = 2;
            pair.start();
            pair.link->filter = unitIsNotHeard();
            const std::string srcDir = pair.scratch.mkdir("s");
            writeFile(srcDir + "/a", 100);
            if (poll) {
                ASSERT_EQ(pair.unit->pollCmd(0, 0, PEER_EID, Class::CLASS_2, 1, srcDir.c_str(), "d"),
                          Fw::CmdResponse::OK);
            } else {
                ASSERT_EQ(pair.unit->playbackCmd(0, PEER_EID, Class::CLASS_2, Keep::KEEP, srcDir.c_str(), "d"),
                          Fw::CmdResponse::OK);
            }
            for (U32 i = 0; (i < 40) && (pair.unit->ev_TxFileTransferFailed().size() == 0); i++) {
                pair.link->step();
            }
            pair.steps(3);
            ASSERT_EQ(pair.unit->ev_TxFileTransferFailed().size(), 1U);
            EXPECT_EQ(pair.unit->telemetry(0).get_faultAckLimit(), 1U);
            EXPECT_EQ(fileExists(srcDir + "/a"), !withFailDir);
            EXPECT_EQ(fileExists(failDir + "/a"), withFailDir);
        }
    }
}

TEST(Directories, EntryThatCannotBeOpenedOrIsOpenStaysInPlace) {
    Pair pair;
    const std::string failDir = pair.scratch.mkdir("fail");
    pair.unitConfig.failDir = failDir;
    pair.start();
    pair.link->filter = unitIsNotHeard();
    const std::string srcDir = pair.scratch.mkdir("s");
    writeFile(srcDir + "/locked", 100);
    writeFile(srcDir + "/open", 5000);
    ASSERT_EQ(::chmod((srcDir + "/locked").c_str(), 0), 0);
    // the engine has "open" open for a send of its own
    ASSERT_EQ(pair.unit->sendFileCmd(1, PEER_EID, Class::CLASS_2, Keep::KEEP, (srcDir + "/open").c_str(), "o"),
              Fw::CmdResponse::OK);
    pair.steps(2);
    pair.unit->clear();
    ASSERT_EQ(pair.unit->playbackCmd(0, PEER_EID, Class::CLASS_2, Keep::DELETE, srcDir.c_str(), "d"),
              Fw::CmdResponse::OK);
    pair.steps(6);
    ASSERT_EQ(pair.unit->ev_TxFileTransferFailed().size(), 2U);
    EXPECT_EQ(pair.unit->telemetry(0).get_faultFileOpen(), 2U);
    EXPECT_TRUE(fileExists(srcDir + "/locked"));
    EXPECT_TRUE(fileExists(srcDir + "/open"));
    EXPECT_EQ(countEntries(failDir), 0U);
    EXPECT_EQ(countEntries(srcDir), 2U);
    (void)::chmod((srcDir + "/locked").c_str(), 0600);
}

TEST(SourceFile, TooLargeByFileInPlaybackAndPollStaysInPlace) {
    Pair pair;
    const std::string failDir = pair.scratch.mkdir("fail");
    pair.unitConfig.failDir = failDir;
    pair.start();
    const std::string srcDir = pair.scratch.mkdir("s");
    const std::string huge = srcDir + "/huge";
    makeSparse(huge);

    const Svc::SendFileResponse response = pair.unit->fileIn(huge.c_str(), "h");
    EXPECT_EQ(response.get_status(), Svc::SendFileStatus::STATUS_OK);
    pair.steps(4);
    ASSERT_EQ(pair.unit->fileDone().size(), 1U);
    EXPECT_EQ(pair.unit->fileDone().at(0).resp.get_status(), Svc::SendFileStatus::STATUS_ERROR);
    EXPECT_EQ(pair.unit->fileDone().at(0).resp.get_context(), response.get_context());
    ASSERT_EQ(pair.unit->ev_TxFileTooLarge().size(), 1U);
    EXPECT_EQ(pair.unit->ev_TxFileTooLarge().at(0).fileSize, 0x80000000ULL);
    EXPECT_EQ(pair.unit->ev_TxFileTooLarge().at(0).maxSize, 0x7FFFFFFFULL);
    EXPECT_STREQ(pair.unit->ev_TxFileTooLarge().at(0).filename.toChar(), huge.c_str());
    EXPECT_EQ(pair.unit->ev_TxFileTransferFailed().size(), 1U);

    pair.unit->clear();
    ASSERT_EQ(pair.unit->playbackCmd(0, PEER_EID, Class::CLASS_2, Keep::DELETE, srcDir.c_str(), "d"),
              Fw::CmdResponse::OK);
    pair.steps(4);
    EXPECT_EQ(pair.unit->ev_TxFileTooLarge().size(), 1U);
    EXPECT_EQ(pair.unit->ev_TxFileTransferFailed().size(), 1U);
    EXPECT_EQ(pair.unit->ev_TxFileTransferCompleted().size(), 0U);

    // polled with a file that can be sent, over two intervals
    pair.unit->clear();
    writeFile(srcDir + "/small", 300);
    const std::string dstDir = pair.scratch.mkdir("d");
    ASSERT_EQ(pair.unit->pollCmd(0, 0, PEER_EID, Class::CLASS_2, 4, srcDir.c_str(), dstDir.c_str()),
              Fw::CmdResponse::OK);
    pair.steps(40);
    EXPECT_GE(pair.unit->ev_TxFileTooLarge().size(), 2U) << "refused again each interval";
    EXPECT_EQ(pair.unit->ev_TxFileTooLarge().size(), pair.unit->ev_TxFileTransferFailed().size());
    EXPECT_EQ(pair.unit->ev_TxFileTransferCompleted().size(), 1U);
    EXPECT_TRUE(fileExists(dstDir + "/small"));
    EXPECT_FALSE(fileExists(srcDir + "/small"));
    EXPECT_TRUE(fileExists(huge));
    EXPECT_EQ(countEntries(failDir), 0U);
}

// ----------------------------------------------------------------------
// Receive limits and paths (CFCFDP-024, 027)
// ----------------------------------------------------------------------

TEST(RxLimits, DeclaredAndReceivedSizeAboveTheLimitFailTheReception) {
    for (const bool declared : {true, false}) {
        SCOPED_TRACE(declared);
        Pair pair;
        pair.start();
        pair.link->filter = [declared](LinkDirection d, Pdu& pdu) {
            const FwSizeType header = PduField::headerSize(pdu);
            if (d != LinkDirection::B_TO_A) {
                return true;
            }
            if (declared && (PduField::directive(pdu) == PduField::METADATA)) {
                put32(pdu, header + 2, 0x80000000U);
            } else if (!declared && PduField::isFileData(pdu)) {
                // the last octet of this PDU lands at offset 2^31 - 1
                put32(pdu, header, static_cast<U32>(0x80000000U - (pdu.bytes.size() - header - 4) + 1));
            } else {
                // unchanged
            }
            return true;
        };
        const std::string src = pair.src("a.src", 500);
        const std::string dst = pair.scratch.path("a.dst");
        pair.peerSends(src, dst);
        pair.steps(10);
        ASSERT_EQ(pair.unit->ev_RxFileTransferFailed().size(), 1U);
        // condition codes: 6 file size error, 4 filestore rejection
        EXPECT_EQ(pair.unit->ev_RxFileTransferFailed().at(0).conditionCode, declared ? 6 : 4);
        EXPECT_EQ(pair.unit->ev_RxFileTransferCompleted().size(), 0U);
        EXPECT_FALSE(fileExists(dst));
        EXPECT_EQ(countEntries(pair.unitConfig.tmpDir), 0U);
        if (declared) {
            ASSERT_EQ(pair.unit->ev_RxFileTooLarge().size(), 1U);
            EXPECT_EQ(pair.unit->ev_RxFileTooLarge().at(0).mdSize, 0x80000000U);
            EXPECT_EQ(pair.unit->ev_RxFileTooLarge().at(0).limit, 0x7FFFFFFFU);
        }
    }
}

TEST(RxPath, DestinationOutsideRxDirInMetadataThatArrivesLastIsRejected) {
    Pair pair;
    const std::string rxDir = pair.scratch.mkdir("rx");
    const std::string outside = pair.scratch.mkdir("outside");
    pair.unitConfig.rxDir = rxDir;
    pair.start();
    // the first Metadata PDU is lost; the unit asks for it after the EOF
    auto withheld = std::make_shared<bool>(false);
    pair.link->filter = [withheld](LinkDirection d, Pdu& pdu) {
        if ((d == LinkDirection::B_TO_A) && !*withheld && (PduField::directive(pdu) == PduField::METADATA)) {
            *withheld = true;
            return false;
        }
        return true;
    };
    const std::string src = pair.src("a.src", 3000);
    pair.peerSends(src, outside + "/a.dst");
    pair.steps(4);
    EXPECT_EQ(pair.unit->ev_RxDestPathRejected().size(), 0U);
    EXPECT_EQ(countEntries(pair.unitConfig.tmpDir), 1U) << "the file data is held in a temporary file";
    pair.steps(20);
    ASSERT_EQ(pair.unit->ev_RxDestPathRejected().size(), 1U);
    EXPECT_EQ(pair.unit->ev_RxDestPathRejected().at(0).reason, RxDestPathRejectReason::OUTSIDE_RX_DIR);
    EXPECT_STREQ(pair.unit->ev_RxDestPathRejected().at(0).rxDir.toChar(), rxDir.c_str());
    EXPECT_EQ(pair.unit->ev_RxFileTransferFailed().size(), 1U);
    EXPECT_EQ(pair.unit->ev_RxFileTransferCompleted().size(), 0U);
    EXPECT_EQ(countEntries(outside), 0U);
    EXPECT_EQ(countEntries(rxDir), 0U);
    EXPECT_EQ(countEntries(pair.unitConfig.tmpDir), 0U);
}

// ----------------------------------------------------------------------
// File errors (CFCFDP-043)
// ----------------------------------------------------------------------

TEST(FileErrors, ReadErrorFailsTheSend) {
    Pair pair;
    pair.unitConfig.maxPdusPerCycle = 1;
    pair.start();
    const std::string src = pair.src("a.src", 5000);
    const std::string dst = pair.scratch.path("a.dst");
    ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_2, Keep::KEEP, src.c_str(), dst.c_str()),
              Fw::CmdResponse::OK);
    pair.steps(3);
    pair.unit->failOpenFiles();
    pair.steps(20);
    const ChannelTelemetry t = pair.unit->telemetry(0);
    ASSERT_EQ(pair.unit->ev_TxFileTransferFailed().size(), 1U);
    EXPECT_EQ(t.get_faultFileRead(), 1U);
    EXPECT_EQ(pair.unit->ev_TxFileTransferCompleted().size(), 0U);
    EXPECT_EQ(count(pair.link->fromA, false, PduField::EOF_PDU), 0U) << "no EOF claims the file was sent";
}

TEST(FileErrors, WriteErrorFailsTheReception) {
    Pair pair;
    pair.peerConfig.maxPdusPerCycle = 1;
    pair.start();
    const std::string src = pair.src("a.src", 5000);
    const std::string dst = pair.scratch.path("a.dst");
    pair.peerSends(src, dst);
    pair.steps(3);
    pair.unit->failOpenFiles();
    pair.steps(30);
    const ChannelTelemetry t = pair.unit->telemetry(0);
    ASSERT_EQ(pair.unit->ev_RxFileTransferFailed().size(), 1U);
    EXPECT_EQ(pair.unit->ev_RxFileTransferFailed().at(0).conditionCode, 4);
    EXPECT_EQ(t.get_faultFileWrite(), 1U);
    EXPECT_FALSE(fileExists(dst));
    EXPECT_EQ(countEntries(pair.unitConfig.tmpDir), 0U);
}

TEST(FileErrors, RenameErrorFailsTheReception) {
    Pair pair;
    pair.start();
    const std::string src = pair.src("a.src", 500);
    // the destination is a directory that is not empty
    const std::string dst = pair.scratch.mkdir("a.dst");
    writeFile(dst + "/occupant", 10);
    pair.peerSends(src, dst);
    pair.steps(20);
    const ChannelTelemetry t = pair.unit->telemetry(0);
    ASSERT_EQ(pair.unit->ev_RxFileTransferFailed().size(), 1U);
    EXPECT_EQ(pair.unit->ev_RxFileTransferFailed().at(0).conditionCode, 4);
    EXPECT_EQ(pair.unit->ev_RxFileTransferCompleted().size(), 0U);
    EXPECT_EQ(t.get_faultFileRename(), 1U);
    EXPECT_EQ(countEntries(dst), 1U);
    EXPECT_EQ(countEntries(pair.unitConfig.tmpDir), 0U);
}

TEST(FileErrors, OpenErrorFailsTheReception) {
    Pair pair;
    pair.start();
    ASSERT_EQ(::rmdir(pair.unitConfig.tmpDir.c_str()), 0);
    const std::string src = pair.src("a.src", 500);
    const std::string dst = pair.scratch.path("a.dst");
    pair.peerSends(src, dst);
    pair.steps(20);
    const ChannelTelemetry t = pair.unit->telemetry(0);
    ASSERT_EQ(pair.unit->ev_RxFileTransferFailed().size(), 1U);
    EXPECT_EQ(pair.unit->ev_RxFileTransferFailed().at(0).conditionCode, 4);
    EXPECT_EQ(t.get_faultFileOpen(), 1U);
    EXPECT_FALSE(fileExists(dst));
}

}  // namespace Cfdp
}  // namespace Ccsds
}  // namespace Svc
// ----------------------------------------------------------------------
// Telemetry values (CFCFDP-008)
// ----------------------------------------------------------------------

namespace Svc {
namespace Ccsds {
namespace Cfdp {

namespace {

//! A link filter that loses the n-th File Data PDU in one direction, once
Link::Filter loseFileData(LinkDirection direction, U32 n) {
    auto seen = std::make_shared<U32>(0);
    return [direction, n, seen](LinkDirection d, Pdu& pdu) {
        if ((d != direction) || !PduField::isFileData(pdu)) {
            return true;
        }
        return (*seen)++ != n;
    };
}

//! A link filter that changes one octet of the EOF PDU sent to the unit
Link::Filter corruptEof(FwSizeType offset, U8 mask) {
    return [offset, mask](LinkDirection d, Pdu& pdu) {
        if ((d == LinkDirection::B_TO_A) && (PduField::directive(pdu) == PduField::EOF_PDU)) {
            pdu.bytes.at(PduField::headerSize(pdu) + offset) ^= mask;
        }
        return true;
    };
}

}  // namespace

TEST(TelemetryValues, QueuesCountPendingActiveAndFinishedSends) {
    Pair pair;
    pair.unitConfig.maxPdusPerCycle = 1;
    pair.start();
    pair.unit->cycle();
    ChannelTelemetry t = pair.unit->telemetry(0);
    const U32 all = t.get_queueFree();
    EXPECT_GT(all, 3U);
    EXPECT_EQ(t.get_queueTxActive() + t.get_queueTxWaiting() + t.get_queueRx() + t.get_queueHistory(), 0U);
    for (const char* name : {"a", "b", "c"}) {
        const std::string src = pair.src(name, 2000);
        ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_1, Keep::KEEP, src.c_str(),
                                         pair.scratch.path(std::string(name) + ".dst").c_str()),
                  Fw::CmdResponse::OK);
    }
    pair.unit->cycle();
    t = pair.unit->telemetry(0);
    EXPECT_EQ(t.get_queueFree(), all - 3);
    EXPECT_EQ(t.get_queueTxActive(), 1U);
    EXPECT_EQ(t.get_queueTxWaiting(), 2U);
    EXPECT_EQ(pair.unit->telemetry(1).get_queueFree(), all) << "the other channel is unaffected";
    pair.steps(40);
    t = pair.unit->telemetry(0);
    EXPECT_EQ(pair.unit->ev_TxFileTransferCompleted().size(), 3U);
    EXPECT_EQ(t.get_queueFree(), all);
    EXPECT_EQ(t.get_queueTxActive(), 0U);
    EXPECT_EQ(t.get_queueTxWaiting(), 0U);
    EXPECT_EQ(t.get_queueHistory(), 3U);
    EXPECT_EQ(t.get_sentFileDataBytes(), 6000U);
}

TEST(TelemetryValues, SendWithOneLostFileDataPdu) {
    Pair pair;
    pair.start();
    pair.link->filter = loseFileData(LinkDirection::A_TO_B, 1);
    const std::string src = pair.src("a.src", 5000);
    const std::string dst = pair.scratch.path("a.dst");
    ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_2, Keep::KEEP, src.c_str(), dst.c_str()),
              Fw::CmdResponse::OK);
    pair.steps(40);
    ASSERT_TRUE(sameContent(src, dst));
    const ChannelTelemetry t = pair.unit->telemetry(0);
    const Pdu& first = pair.link->fromA.at(1);
    const U32 pduData = static_cast<U32>(first.bytes.size() - PduField::headerSize(first) - 4);
    // the peer asks once per cycle until the PDU arrives, and each request is answered
    const U32 naks = count(pair.link->fromB, false, PduField::NAK);
    ASSERT_GE(naks, 1U);
    EXPECT_EQ(t.get_recvNakSegmentRequests(), naks);
    EXPECT_EQ(t.get_sentFileDataBytes(), 5000U + (naks * pduData)) << "the file and the lost PDU once per request";
    EXPECT_EQ(count(pair.link->fromA, true, 0), 6U + naks);
    EXPECT_EQ(t.get_sentPdu(), pair.link->fromA.size());
    // ACK of EOF, NAK and FIN, each once unless repeated
    EXPECT_EQ(t.get_recvPdu(), pair.link->fromB.size());
    EXPECT_EQ(t.get_recvErrors() + t.get_recvDropped() + t.get_recvSpurious(), 0U);
    EXPECT_EQ(t.get_recvFileDataBytes(), 0U);
    EXPECT_EQ(t.get_sentNakSegmentRequests(), 0U);
    EXPECT_EQ(t.get_queueHistory(), 1U);
}

TEST(TelemetryValues, ReceptionWithOneLostFileDataPdu) {
    Pair pair;
    pair.start();
    pair.link->filter = loseFileData(LinkDirection::B_TO_A, 1);
    const std::string src = pair.src("a.src", 5000);
    const std::string dst = pair.scratch.path("a.dst");
    pair.peerSends(src, dst);
    pair.steps(3);
    EXPECT_EQ(pair.unit->telemetry(0).get_queueRx(), 1U);
    pair.steps(40);
    ASSERT_TRUE(sameContent(src, dst));
    const ChannelTelemetry t = pair.unit->telemetry(0);
    EXPECT_EQ(t.get_recvFileDataBytes(), 5000U);
    EXPECT_EQ(t.get_sentNakSegmentRequests(), 1U);
    EXPECT_EQ(t.get_recvNakSegmentRequests(), 0U);
    EXPECT_EQ(t.get_sentFileDataBytes(), 0U);
    // every PDU of the peer but the lost one
    EXPECT_EQ(t.get_recvPdu(), pair.link->fromB.size() - 1);
    EXPECT_EQ(t.get_sentPdu(), pair.link->fromA.size());
    EXPECT_EQ(t.get_queueRx(), 0U);
    EXPECT_EQ(t.get_queueHistory(), 1U);
    EXPECT_EQ(
        t.get_faultCrcMismatch() + t.get_faultFileSizeMismatch() + t.get_faultAckLimit() + t.get_faultInactivityTimer(),
        0U);
}

TEST(TelemetryValues, ChecksumAndFileSizeMismatchAreCountedApart) {
    {
        Pair pair;
        pair.start();
        pair.link->filter = corruptEof(2, 0xFF);
        pair.peerSends(pair.src("a.src", 5000), pair.scratch.path("a.dst"));
        pair.steps(40);
        const ChannelTelemetry t = pair.unit->telemetry(0);
        EXPECT_EQ(t.get_faultCrcMismatch(), 1U);
        EXPECT_EQ(t.get_faultFileSizeMismatch(), 0U);
        EXPECT_EQ(pair.unit->ev_RxFileTransferFailed().size(), 1U);
    }
    {
        Pair pair;
        pair.start();
        pair.link->filter = corruptEof(9, 0x01);
        pair.peerSends(pair.src("a.src", 5000), pair.scratch.path("a.dst"));
        pair.steps(40);
        const ChannelTelemetry t = pair.unit->telemetry(0);
        EXPECT_EQ(t.get_faultFileSizeMismatch(), 1U);
        EXPECT_EQ(t.get_faultCrcMismatch(), 0U);
        EXPECT_EQ(pair.unit->ev_RxFileTransferFailed().size(), 1U);
    }
}

TEST(TelemetryValues, CancelFromThePeerIsCounted) {
    Pair pair;
    pair.peerConfig.maxPdusPerCycle = 1;
    pair.start();
    pair.peerSends(pair.src("a.src", 5000), pair.scratch.path("a.dst"));
    pair.steps(3);
    ASSERT_TRUE(pair.peer->cancel(0, 1, PEER_EID));
    pair.steps(40);
    const ChannelTelemetry t = pair.unit->telemetry(0);
    EXPECT_EQ(t.get_recvEofCanceled(), 1U);
    EXPECT_EQ(t.get_sentEofCanceled(), 0U);
    ASSERT_EQ(pair.unit->ev_RxFileTransferFailed().size(), 1U);
    // condition code 15: cancel request received
    EXPECT_EQ(pair.unit->ev_RxFileTransferFailed().at(0).conditionCode, 15);
    EXPECT_LT(t.get_recvFileDataBytes(), 5000U);
}

TEST(TelemetryValues, AckLimitOfAReceptionIsCounted) {
    Pair pair;
    pair.unitConfig.ackLimit = 2;
    pair.unitConfig.ackTimer = 1;
    pair.start();
    // of the File Data PDUs only the first ever arrives
    auto seen = std::make_shared<U32>(0);
    pair.link->filter = [seen](LinkDirection d, Pdu& pdu) {
        if ((d != LinkDirection::B_TO_A) || !PduField::isFileData(pdu)) {
            return true;
        }
        return (*seen)++ == 0;
    };
    pair.peerSends(pair.src("a.src", 5000), pair.scratch.path("a.dst"));
    pair.steps(60);
    const ChannelTelemetry t = pair.unit->telemetry(0);
    EXPECT_EQ(t.get_faultAckLimit(), 1U);
    EXPECT_GE(t.get_sentNakSegmentRequests(), 1U);
    EXPECT_EQ(pair.unit->ev_RxFileTransferFailed().size(), 1U);
    EXPECT_FALSE(fileExists(pair.scratch.path("a.dst")));
}

}  // namespace Cfdp
}  // namespace Ccsds
}  // namespace Svc

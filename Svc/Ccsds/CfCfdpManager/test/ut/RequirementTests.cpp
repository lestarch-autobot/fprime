// ======================================================================
// \title  RequirementTests.cpp
// \brief  CfCfdpManager unit tests of limits, failure paths and reporting
// ======================================================================

#include <sys/stat.h>
#include <unistd.h>
#include <Os/FileSystem.hpp>
#include <Svc/Ccsds/CfCfdpManager/FppConstantsAc.hpp>
#include <Svc/Ccsds/CfCfdpManager/test/ut/Pair.hpp>
extern "C" {
#include <Svc/Ccsds/CfCfdpManager/Shim/CfBridge.h>
}
#include <cstdio>
#include <fstream>
#include <map>
#include <memory>
#include <regex>
#include <sstream>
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

TEST(EngineEvents, AsManyAsTheLimitInOnePeriodAreAllForwarded) {
    Pair pair;
    pair.start();
    pair.unit->cycle();
    pair.unit->clear();
    const std::string src = pair.src("a.src", 10);
    for (U32 i = 0; i < EngineEventsPerCycle; i++) {
        ASSERT_EQ(pair.unit->sendFileCmd(static_cast<U8>(i % NumChannels), PEER_EID, Class::CLASS_1, Keep::KEEP,
                                         src.c_str(), pair.scratch.path("x").c_str()),
                  Fw::CmdResponse::OK);
    }
    EXPECT_EQ(pair.unit->ev_CfCfdpSStartSendInf().size(), static_cast<U32>(EngineEventsPerCycle));
    pair.unit->cycle();
    EXPECT_EQ(pair.unit->ev_EngineEventsSuppressed().size(), 0U);
}

TEST(EngineEvents, OneMoreThanTheLimitInOnePeriodIsCountedSuppressed) {
    Pair pair;
    pair.start();
    pair.unit->cycle();
    pair.unit->clear();
    const std::string src = pair.src("a.src", 10);
    for (U32 i = 0; i < EngineEventsPerCycle + 1U; i++) {
        ASSERT_EQ(pair.unit->sendFileCmd(static_cast<U8>(i % NumChannels), PEER_EID, Class::CLASS_1, Keep::KEEP,
                                         src.c_str(), pair.scratch.path("x").c_str()),
                  Fw::CmdResponse::OK);
    }
    EXPECT_EQ(pair.unit->ev_CfCfdpSStartSendInf().size(), static_cast<U32>(EngineEventsPerCycle));
    pair.unit->clear();
    pair.unit->cycle();
    ASSERT_EQ(pair.unit->ev_EngineEventsSuppressed().size(), 1U);
    EXPECT_EQ(pair.unit->ev_EngineEventsSuppressed().at(0).count, 1U);
}

TEST(EngineEvents, RaisedTypedAndAtMostEightPerCycle) {
    constexpr U32 COMMANDS = 12;
    Pair pair;
    pair.start();
    pair.unit->cycle();
    pair.unit->clear();
    const std::string src = pair.src("a.src", 10);
    // each accepted SendFile raises one engine event, "start class 1 tx of file" (CF_CFDP_S_START_SEND_INF_EID)
    for (U32 i = 0; i < COMMANDS; i++) {
        ASSERT_EQ(pair.unit->sendFileCmd(static_cast<U8>(i % NumChannels), PEER_EID, Class::CLASS_1, Keep::KEEP,
                                         src.c_str(), pair.scratch.path("x").c_str()),
                  Fw::CmdResponse::OK);
    }
    ASSERT_EQ(pair.unit->ev_CfCfdpSStartSendInf().size(), static_cast<U32>(EngineEventsPerCycle));
    EXPECT_EQ(pair.unit->textEngineEvents(), 0U);
    EXPECT_EQ(pair.unit->ev_EngineEventsSuppressed().size(), 0U);
    for (U32 i = 0; i < pair.unit->ev_CfCfdpSStartSendInf().size(); i++) {
        EXPECT_EQ(pair.unit->ev_CfCfdpSStartSendInf().at(i).cfdpClass, 1U);
        EXPECT_EQ(pair.unit->ev_CfCfdpSStartSendInf().at(i).localEid, UNIT_EID);
        EXPECT_EQ(pair.unit->ev_CfCfdpSStartSendInf().at(i).destEid, PEER_EID);
        EXPECT_STREQ(pair.unit->ev_CfCfdpSStartSendInf().at(i).srcFile.toChar(), src.c_str());
    }
    // the rest are counted at the start of the next cycle, which has its own eight
    pair.unit->clear();
    pair.unit->cycle();
    ASSERT_EQ(pair.unit->ev_EngineEventsSuppressed().size(), 1U);
    EXPECT_EQ(pair.unit->ev_EngineEventsSuppressed().at(0).count, COMMANDS - EngineEventsPerCycle);
    for (U32 i = 0; i < 30; i++) {
        pair.unit->cycle();
    }
    pair.unit->clear();
    ASSERT_EQ(
        pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_1, Keep::KEEP, src.c_str(), pair.scratch.path("x").c_str()),
        Fw::CmdResponse::OK);
    EXPECT_EQ(pair.unit->ev_CfCfdpSStartSendInf().size(), 1U) << "the count restarts with a cycle";
    pair.unit->clear();
    pair.unit->cycle();
    EXPECT_EQ(pair.unit->ev_EngineEventsSuppressed().size(), 0U);
}

TEST(EngineEvents, ErrorsCarryTheirArguments) {
    Pair pair;
    pair.start();
    ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_1, Keep::KEEP, pair.scratch.path("absent").c_str(),
                                     pair.scratch.path("x").c_str()),
              Fw::CmdResponse::OK);
    pair.unit->clear();
    pair.unit->cycle();
    // CF_CFDP_S_OPEN_ERR_EID
    ASSERT_EQ(pair.unit->ev_CfCfdpSOpenErr().size(), 1U);
    EXPECT_EQ(pair.unit->ev_CfCfdpSOpenErr().at(0).srcEid, UNIT_EID);
    EXPECT_STREQ(pair.unit->ev_CfCfdpSOpenErr().at(0).srcFile.toChar(), pair.scratch.path("absent").c_str());
    EXPECT_EQ(pair.unit->ev_CfCfdpSOpenErr().at(0).osStatus, -1);
    EXPECT_EQ(pair.unit->textEngineEvents(), 0U);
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
    ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_2, Keep::KEEP, src.c_str(),
                                     pair.scratch.path("a.dst").c_str()),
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
        pair.steps(poll ? 100 : 20);
        // a poll reports the entry again each interval, and no more than 10 times in 60 seconds
        ASSERT_GE(pair.unit->ev_PlaybackSourcePathTooLong().size(), 1U);
        EXPECT_EQ(pair.unit->ev_PlaybackSourcePathTooLong().size(), poll ? 10U : 1U);
        EXPECT_EQ(pair.unit->ev_PlaybackDestinationPathTooLong().size(), poll ? 10U : 1U);
        if (poll) {
            pair.unit->setTestTime(Fw::Time(TimeBase::TB_NONE, 61, 0));
            pair.steps(4);
            EXPECT_GT(pair.unit->ev_PlaybackSourcePathTooLong().size(), 10U);
            EXPECT_GT(pair.unit->ev_PlaybackDestinationPathTooLong().size(), 10U);
        }
        EXPECT_EQ(pair.unit->ev_PlaybackSourcePathTooLong().at(0).length, static_cast<FwSizeType>(MaxFilePathSize));
        EXPECT_EQ(pair.unit->ev_PlaybackSourcePathTooLong().at(0).maxLength,
                  static_cast<FwSizeType>(MaxFilePathSize - 1));
        EXPECT_STREQ(pair.unit->ev_PlaybackSourcePathTooLong().at(0).directory.toChar(), srcDir.c_str());
        EXPECT_STREQ(pair.unit->ev_PlaybackSourcePathTooLong().at(0).entry.toChar(), longForSource.c_str());
        ASSERT_GE(pair.unit->ev_PlaybackDestinationPathTooLong().size(), 1U);
        EXPECT_EQ(pair.unit->ev_PlaybackDestinationPathTooLong().at(0).length,
                  static_cast<FwSizeType>(MaxFilePathSize));
        EXPECT_EQ(pair.unit->ev_PlaybackDestinationPathTooLong().at(0).maxLength,
                  static_cast<FwSizeType>(MaxFilePathSize - 1));
        EXPECT_STREQ(pair.unit->ev_PlaybackDestinationPathTooLong().at(0).directory.toChar(), dstDir.c_str());
        EXPECT_STREQ(pair.unit->ev_PlaybackDestinationPathTooLong().at(0).entry.toChar(), longForDestination.c_str());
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

TEST(Directories, AtMostDirectoryEntriesPerReadAreReadInACycle) {
    constexpr U32 SUBDIRECTORIES = 200;
    for (const bool polled : {false, true}) {
        SCOPED_TRACE(polled);
        Pair pair;
        pair.start();
        const std::string srcDir = pair.scratch.mkdir("s");
        const std::string dstDir = pair.scratch.mkdir("d");
        for (U32 i = 0; i < SUBDIRECTORIES; i++) {
            ASSERT_EQ(::mkdir((srcDir + "/sub" + std::to_string(i)).c_str(), 0700), 0);
        }
        writeFile(srcDir + "/file", 100);
        // a poll deletes the file it has sent
        const std::string copy = pair.scratch.path("copy");
        writeFile(copy, 100);
        ASSERT_TRUE(sameContent(srcDir + "/file", copy));
        if (polled) {
            // the engine pauses a poll directory by other code than a playback directory
            ASSERT_EQ(pair.unit->pollCmd(1, 1, PEER_EID, Class::CLASS_1, 1, srcDir.c_str(), dstDir.c_str()),
                      Fw::CmdResponse::OK);
        } else {
            ASSERT_EQ(pair.unit->playbackCmd(0, PEER_EID, Class::CLASS_1, Keep::KEEP, srcDir.c_str(), dstDir.c_str()),
                      Fw::CmdResponse::OK);
        }
        // 201 entries and ".", "..": four cycles of 64
        U32 cyclesReading = 0;
        U32 entries = 0;
        bool opened = false;
        for (U32 i = 0; (i < 20) && (!opened || (pair.unit->openDirectories() > 0)); i++) {
            pair.link->step();
            const U32 read = pair.unit->directoryEntriesThisCycle();
            EXPECT_LE(read, static_cast<U32>(DirectoryEntriesPerRead));
            entries += read;
            cyclesReading += (read > 0) ? 1 : 0;
            opened = opened || (read > 0);
        }
        ASSERT_TRUE(opened);
        EXPECT_EQ(pair.unit->openDirectories(), 0U);
        EXPECT_GE(entries, SUBDIRECTORIES + 1);
        EXPECT_EQ(cyclesReading, (SUBDIRECTORIES + 3) / DirectoryEntriesPerRead + 1);
        if (polled) {
            ASSERT_EQ(pair.unit->stopPollCmd(1, 1), Fw::CmdResponse::OK);
        }
        pair.steps(5);
        EXPECT_TRUE(sameContent(copy, dstDir + "/file"));
        EXPECT_EQ(pair.unit->ev_TxFileTransferCompleted().size(), 1U);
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
                ASSERT_EQ(pair.unit->pollCmd(0, 0, PEER_EID, Class::CLASS_2, 1, srcDir.c_str(),
                                             pair.scratch.path("d").c_str()),
                          Fw::CmdResponse::OK);
            } else {
                ASSERT_EQ(pair.unit->playbackCmd(0, PEER_EID, Class::CLASS_2, Keep::KEEP, srcDir.c_str(),
                                                 pair.scratch.path("d").c_str()),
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
    // root opens a file of mode 0: the entry that is open is then the only one that fails
    const bool locked = ::geteuid() != 0;
    if (locked) {
        writeFile(srcDir + "/locked", 100);
        ASSERT_EQ(::chmod((srcDir + "/locked").c_str(), 0), 0);
    }
    writeFile(srcDir + "/open", 5000);
    // the engine has "open" open for a send of its own
    ASSERT_EQ(pair.unit->sendFileCmd(1, PEER_EID, Class::CLASS_2, Keep::KEEP, (srcDir + "/open").c_str(),
                                     pair.scratch.path("o").c_str()),
              Fw::CmdResponse::OK);
    pair.steps(2);
    pair.unit->clear();
    ASSERT_EQ(pair.unit->playbackCmd(0, PEER_EID, Class::CLASS_2, Keep::DELETE, srcDir.c_str(),
                                     pair.scratch.path("d").c_str()),
              Fw::CmdResponse::OK);
    pair.steps(6);
    ASSERT_EQ(pair.unit->ev_TxFileTransferFailed().size(), locked ? 2U : 1U);
    EXPECT_EQ(pair.unit->telemetry(0).get_faultFileOpen(), locked ? 2U : 1U);
    EXPECT_EQ(fileExists(srcDir + "/locked"), locked);
    EXPECT_TRUE(fileExists(srcDir + "/open"));
    EXPECT_EQ(countEntries(failDir), 0U);
    EXPECT_EQ(countEntries(srcDir), locked ? 2U : 1U);
    if (locked) {
        (void)::chmod((srcDir + "/locked").c_str(), 0600);
    }
}

TEST(SourceFile, TooLargeByFileInPlaybackAndPollStaysInPlace) {
    Pair pair;
    const std::string failDir = pair.scratch.mkdir("fail");
    pair.unitConfig.failDir = failDir;
    pair.start();
    const std::string srcDir = pair.scratch.mkdir("s");
    // a control octet in the name is replaced in the event
    const std::string huge = srcDir + "/hu\x01ge";
    const std::string hugeInEvents = srcDir + "/hu?ge";
    makeSparse(huge);

    const Svc::SendFileResponse response = pair.unit->fileIn(huge.c_str(), pair.scratch.path("h").c_str());
    EXPECT_EQ(response.get_status(), Svc::SendFileStatus::STATUS_OK);
    pair.steps(4);
    ASSERT_EQ(pair.unit->fileDone().size(), 1U);
    EXPECT_EQ(pair.unit->fileDone().at(0).resp.get_status(), Svc::SendFileStatus::STATUS_ERROR);
    EXPECT_EQ(pair.unit->fileDone().at(0).resp.get_context(), response.get_context());
    ASSERT_EQ(pair.unit->ev_TxFileTooLarge().size(), 1U);
    EXPECT_EQ(pair.unit->ev_TxFileTooLarge().at(0).fileSize, 0x80000000ULL);
    EXPECT_EQ(pair.unit->ev_TxFileTooLarge().at(0).maxSize, 0x7FFFFFFFULL);
    EXPECT_STREQ(pair.unit->ev_TxFileTooLarge().at(0).filename.toChar(), hugeInEvents.c_str());
    // FileInDefaultClass is Class 2; the first transaction of the unit
    EXPECT_EQ(pair.unit->ev_TxFileTooLarge().at(0).cfdpClass, Class::CLASS_2);
    EXPECT_EQ(pair.unit->ev_TxFileTooLarge().at(0).srcEid, UNIT_EID);
    EXPECT_EQ(pair.unit->ev_TxFileTooLarge().at(0).seqNum, 1U);
    EXPECT_EQ(pair.unit->ev_TxFileTransferFailed().size(), 1U);

    pair.unit->clear();
    ASSERT_EQ(pair.unit->playbackCmd(0, PEER_EID, Class::CLASS_2, Keep::DELETE, srcDir.c_str(),
                                     pair.scratch.path("d").c_str()),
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
            if (!declared && !PduField::isFileData(pdu) && (PduField::directive(pdu) == PduField::METADATA)) {
                // no size is declared: the receive limit is what bounds the file
                return false;
            }
            if (declared && (PduField::directive(pdu) == PduField::METADATA)) {
                put32(pdu, header + 2, 0x80000000U);
            } else if (!declared && PduField::isFileData(pdu)) {
                // the PDU ends at position 2^31, one past the receive limit: the first that is refused
                put32(pdu, header, static_cast<U32>(0x80000000U - (pdu.bytes.size() - header - 4)));
            } else {
                // unchanged
            }
            return true;
        };
        const std::string src = pair.src("a.src", 500);
        const std::string dst = pair.scratch.path("a.dst");
        pair.peer->setNextSequenceNumber(77);
        pair.peerSends(src, dst, Class::CLASS_2, 1);
        pair.steps(10);
        ASSERT_EQ(pair.unit->ev_RxFileTransferFailed().size(), 1U);
        // condition code 6, file size error, as CfdpManager: for the declared size, and for the write
        // that would pass the receive limit
        EXPECT_EQ(pair.unit->ev_RxFileTransferFailed().at(0).conditionCode, 6);
        EXPECT_EQ(pair.unit->telemetry(1).get_faultFileSizeMismatch(), 1U);
        if (!declared) {
            EXPECT_EQ(pair.unit->telemetry(1).get_faultFileWrite(), 1U);
            EXPECT_EQ(pair.unit->telemetry(1).get_faultFileSeek(), 0U);
        }
        EXPECT_EQ(pair.unit->ev_RxFileTransferCompleted().size(), 0U);
        EXPECT_FALSE(fileExists(dst));
        EXPECT_EQ(countEntries(pair.unitConfig.tmpDir), 0U);
        if (declared) {
            ASSERT_EQ(pair.unit->ev_RxFileTooLarge().size(), 1U);
            EXPECT_EQ(pair.unit->ev_RxFileTooLarge().at(0).mdSize, 0x80000000U);
            EXPECT_EQ(pair.unit->ev_RxFileTooLarge().at(0).limit, 0x7FFFFFFFU);
            EXPECT_EQ(pair.unit->ev_RxFileTooLarge().at(0).channelId, 1U);
            EXPECT_EQ(pair.unit->ev_RxFileTooLarge().at(0).srcEid, PEER_EID);
            EXPECT_EQ(pair.unit->ev_RxFileTooLarge().at(0).seqNum, 77U);
            EXPECT_EQ(pair.unit->telemetry(1).get_faultFileSizeMismatch(), 1U);
            EXPECT_EQ(pair.unit->telemetry(0).get_faultFileSizeMismatch(), 0U);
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
    pair.peer->setNextSequenceNumber(66);
    pair.peerSends(src, outside + "/a.dst", Class::CLASS_2, 1);
    pair.steps(4);
    EXPECT_EQ(pair.unit->ev_RxDestPathRejected().size(), 0U);
    EXPECT_EQ(countEntries(pair.unitConfig.tmpDir), 1U) << "the file data is held in a temporary file";
    pair.steps(20);
    ASSERT_EQ(pair.unit->ev_RxDestPathRejected().size(), 1U);
    EXPECT_EQ(pair.unit->ev_RxDestPathRejected().at(0).reason, RxDestPathRejectReason::OUTSIDE_RX_DIR);
    EXPECT_STREQ(pair.unit->ev_RxDestPathRejected().at(0).rxDir.toChar(), rxDir.c_str());
    EXPECT_EQ(pair.unit->ev_RxDestPathRejected().at(0).channelId, 1U);
    EXPECT_EQ(pair.unit->ev_RxDestPathRejected().at(0).srcEid, PEER_EID);
    EXPECT_EQ(pair.unit->ev_RxDestPathRejected().at(0).seqNum, 66U);
    EXPECT_STREQ(pair.unit->ev_RxDestPathRejected().at(0).filename.toChar(), (outside + "/a.dst").c_str());
    EXPECT_EQ(pair.unit->ev_RxFileTransferFailed().size(), 1U);
    EXPECT_EQ(pair.unit->ev_RxFileTransferCompleted().size(), 0U);
    EXPECT_EQ(countEntries(outside), 0U);
    EXPECT_EQ(countEntries(rxDir), 0U);
    EXPECT_EQ(countEntries(pair.unitConfig.tmpDir), 0U);
}

TEST(RxPath, ReceiveDirectoryChangedDuringAReceptionIsCheckedAtTheMove) {
    Pair pair;
    const std::string rxA = pair.scratch.mkdir("rxA");
    const std::string rxB = pair.scratch.mkdir("rxB");
    pair.unitConfig.rxDir = rxA;
    pair.peerConfig.maxPdusPerCycle = 1;
    pair.start();
    const std::string src = pair.src("a.src", 3000);
    pair.peer->setNextSequenceNumber(31);
    pair.peerSends(src, rxA + "/a.dst");
    pair.steps(3);
    NodeConfig changed = pair.unitConfig;
    changed.rxDir = rxB;
    ASSERT_EQ(pair.unit->setChannels(changed), Fw::CmdResponse::OK);
    pair.steps(40);
    ASSERT_EQ(pair.unit->ev_RxDestPathRejected().size(), 1U);
    EXPECT_EQ(pair.unit->ev_RxDestPathRejected().at(0).reason, RxDestPathRejectReason::OUTSIDE_RX_DIR);
    EXPECT_EQ(pair.unit->ev_RxDestPathRejected().at(0).seqNum, 31U);
    EXPECT_STREQ(pair.unit->ev_RxDestPathRejected().at(0).filename.toChar(), (rxA + "/a.dst").c_str());
    EXPECT_STREQ(pair.unit->ev_RxDestPathRejected().at(0).rxDir.toChar(), rxB.c_str());
    EXPECT_EQ(pair.unit->ev_RxFileTransferCompleted().size(), 0U);
    ASSERT_EQ(pair.unit->ev_RxFileTransferFailed().size(), 1U);
    EXPECT_EQ(pair.unit->ev_RxFileTransferFailed().at(0).conditionCode, 4);
    EXPECT_EQ(countEntries(rxA), 0U);
    EXPECT_EQ(countEntries(rxB), 0U);
    EXPECT_EQ(countEntries(pair.unitConfig.tmpDir), 0U);
}

// ----------------------------------------------------------------------
// File errors (CFCFDP-043)
// ----------------------------------------------------------------------

TEST(FileErrors, ReadErrorFailsTheSend) {
    // a closed file, and a file cut short by another writer while it is sent
    for (const bool truncate : {false, true}) {
        SCOPED_TRACE(truncate);
        Pair pair;
        // more than one PDU per cycle: the engine must not try the failed read again in the cycle
        pair.unitConfig.maxPdusPerCycle = 4;
        pair.start();
        const std::string src = pair.src("a.src", 30000);
        const std::string dst = pair.scratch.path("a.dst");
        ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_2, Keep::KEEP, src.c_str(), dst.c_str()),
                  Fw::CmdResponse::OK);
        pair.steps(3);
        const U32 dataSent = count(pair.link->fromA, true);
        ASSERT_GT(dataSent, 0U);
        if (truncate) {
            ASSERT_EQ(::truncate(src.c_str(), 100), 0);
        } else {
            pair.unit->failOpenFiles();
        }
        pair.steps(1);
        EXPECT_EQ(pair.unit->telemetry(0).get_faultFileRead(), 1U) << "one read error, tried once";
        EXPECT_EQ(count(pair.link->fromA, true), dataSent);
        pair.steps(20);
        const ChannelTelemetry t = pair.unit->telemetry(0);
        ASSERT_EQ(pair.unit->ev_TxFileTransferFailed().size(), 1U);
        EXPECT_EQ(t.get_faultFileRead(), 1U);
        EXPECT_EQ(pair.unit->ev_TxFileTransferCompleted().size(), 0U);
        EXPECT_EQ(count(pair.link->fromA, false, PduField::EOF_PDU), 0U) << "no EOF claims the file was sent";
        EXPECT_EQ(pair.unit->buffersOutstanding, 0U);
    }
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

TEST(TelemetryValues, PduForAFinishedReceptionIsSpurious) {
    Pair pair;
    pair.start();
    pair.peerSends(pair.src("a.src", 3000), pair.scratch.path("a.dst"), Class::CLASS_1);
    pair.steps(10);
    ASSERT_EQ(pair.unit->ev_RxFileTransferCompleted().size(), 1U);
    ASSERT_EQ(pair.unit->telemetry(0).get_recvSpurious(), 0U);
    Pdu data;
    for (const Pdu& pdu : pair.link->fromB) {
        if (PduField::isFileData(pdu)) {
            data = pdu;
        }
    }
    ASSERT_FALSE(data.bytes.empty());
    pair.unit->receive(data);
    pair.unit->receive(data);
    pair.steps(2);
    const ChannelTelemetry t = pair.unit->telemetry(0);
    EXPECT_EQ(t.get_recvSpurious(), 2U);
    EXPECT_EQ(t.get_recvDropped(), 0U);
    EXPECT_EQ(t.get_recvErrors(), 0U);
    EXPECT_EQ(pair.unit->telemetry(1).get_recvSpurious(), 0U);
}

TEST(TelemetryValues, FileDataForACanceledReceptionIsDropped) {
    Pair pair;
    pair.peerConfig.maxPdusPerCycle = 1;
    pair.start();
    pair.link->filter = unitIsNotHeard();
    pair.peerSends(pair.src("a.src", 9000), pair.scratch.path("a.dst"));
    pair.steps(3);
    ASSERT_EQ(pair.unit->cancelCmd(0, 1, PEER_EID), Fw::CmdResponse::OK);
    const U32 before = count(pair.link->fromB, true);
    pair.steps(3);
    const ChannelTelemetry t = pair.unit->telemetry(0);
    // one File Data PDU per cycle arrives for the reception the unit canceled; the telemetry is that of
    // the last cycle, before the last of them arrived
    EXPECT_EQ(t.get_recvDropped(), count(pair.link->fromB, true) - before - 1U);
    EXPECT_EQ(t.get_recvDropped(), 2U);
    EXPECT_EQ(t.get_recvSpurious(), 0U);
    EXPECT_EQ(t.get_recvErrors(), 0U);
}

TEST(TelemetryValues, EofTooShortToDecodeIsAReceiveError) {
    Pair pair;
    pair.start();
    pair.link->filter = [](LinkDirection d, Pdu& pdu) {
        if ((d == LinkDirection::B_TO_A) && (PduField::directive(pdu) == PduField::EOF_PDU)) {
            // directive code, condition code and three of the four checksum octets
            pdu.bytes.resize(PduField::headerSize(pdu) + 5);
            pdu.bytes[1] = 0;
            pdu.bytes[2] = 5;
        }
        return true;
    };
    pair.peerSends(pair.src("a.src", 3000), pair.scratch.path("a.dst"));
    pair.steps(3);
    const ChannelTelemetry t = pair.unit->telemetry(0);
    EXPECT_EQ(t.get_recvErrors(), count(pair.link->fromB, false, PduField::EOF_PDU));
    EXPECT_GE(t.get_recvErrors(), 1U);
    EXPECT_EQ(t.get_recvDropped(), 0U);
    EXPECT_EQ(t.get_recvSpurious(), 0U);
    EXPECT_EQ(t.get_faultRxEofError(), 0U);
}

TEST(TelemetryValues, EofWithAnErrorConditionIsCountedReceivedAndSent) {
    {
        // received: the EOF of the peer carries condition code 4, filestore rejection
        Pair pair;
        pair.start();
        pair.link->filter = [](LinkDirection d, Pdu& pdu) {
            if ((d == LinkDirection::B_TO_A) && (PduField::directive(pdu) == PduField::EOF_PDU)) {
                pdu.bytes[PduField::headerSize(pdu) + 1] = 0x40;
            }
            return true;
        };
        pair.peerSends(pair.src("a.src", 3000), pair.scratch.path("a.dst"));
        pair.steps(10);
        const ChannelTelemetry t = pair.unit->telemetry(0);
        EXPECT_EQ(t.get_faultRxEofError(), 1U);
        EXPECT_EQ(t.get_recvEofCanceled(), 0U);
        EXPECT_EQ(t.get_faultTxEofError(), 0U);
        ASSERT_EQ(pair.unit->ev_RxFileTransferFailed().size(), 1U);
        EXPECT_EQ(pair.unit->ev_RxFileTransferFailed().at(0).conditionCode, 4);
    }
    // sent: the EOF waits for a buffer while the send is canceled, or ended by a FIN with condition code 4
    for (const bool cancel : {true, false}) {
        SCOPED_TRACE(cancel);
        Pair pair;
        pair.start();
        pair.link->filter = unitIsNotHeard();
        ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_2, Keep::KEEP, pair.src("a.src", 500).c_str(),
                                         pair.scratch.path("x").c_str()),
                  Fw::CmdResponse::OK);
        for (U32 i = 0; (i < 6) && (count(pair.link->fromA, true) < 1U); i++) {
            pair.link->step();
        }
        ASSERT_EQ(count(pair.link->fromA, true), 1U);
        ASSERT_EQ(count(pair.link->fromA, false, PduField::EOF_PDU), 0U);
        pair.unit->failAllocation = true;
        pair.steps(2);
        if (cancel) {
            ASSERT_EQ(pair.unit->cancelCmd(0, 1, UNIT_EID), Fw::CmdResponse::OK);
        } else {
            Pdu fin = pair.link->fromA.at(0);
            const FwSizeType header = PduField::headerSize(fin);
            fin.bytes.resize(header + 2);
            fin.bytes[0] = 0x28;  // file directive, toward the sender, acknowledged mode
            fin.bytes[1] = 0;
            fin.bytes[2] = 2;
            fin.bytes[header] = PduField::FIN;
            fin.bytes[header + 1] = 0x44;  // filestore rejection, delivery incomplete
            pair.unit->receive(fin);
        }
        pair.steps(1);
        pair.unit->failAllocation = false;
        pair.steps(10);
        const ChannelTelemetry t = pair.unit->telemetry(0);
        ASSERT_EQ(count(pair.link->fromA, false, PduField::EOF_PDU), 1U);
        const auto eofAt = std::find_if(pair.link->fromA.begin(), pair.link->fromA.end(), [](const Pdu& pdu) {
            return !PduField::isFileData(pdu) && (PduField::directive(pdu) == PduField::EOF_PDU);
        });
        const Pdu& eof = *eofAt;
        EXPECT_EQ(eof.bytes.at(PduField::headerSize(eof) + 1) >> 4, cancel ? 15 : 4);
        EXPECT_EQ(t.get_sentEofCanceled(), cancel ? 1U : 0U);
        EXPECT_EQ(t.get_faultTxEofError(), cancel ? 0U : 1U);
        EXPECT_EQ(t.get_faultRxEofError(), 0U);
        EXPECT_EQ(pair.unit->ev_TxFileTransferFailed().size(), 1U);
    }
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

// ----------------------------------------------------------------------
// Parameters (CFCFDP-037, 038, 041)
// ----------------------------------------------------------------------

namespace Svc {
namespace Ccsds {
namespace Cfdp {

namespace {

U32 unsupported(Unit& unit, CfUnsupportedConfig::T field, U8 channel) {
    U32 n = 0;
    for (U32 i = 0; i < unit.ev_ConfigUnsupported().size(); i++) {
        const auto& entry = unit.ev_ConfigUnsupported().at(i);
        n += ((entry.field == field) && (entry.channelId == channel)) ? 1 : 0;
    }
    return n;
}

//! Cycles from the EOF of a Class 2 reception of 20 000 octets to the FIN
U32 cyclesFromEofToFin(U32 crcBytesPerCycle) {
    Pair pair;
    pair.start();
    EXPECT_EQ(pair.unit->setRxCrcCalcBytesPerCycle(crcBytesPerCycle), Fw::CmdResponse::OK);
    pair.peerSends(pair.src("a.src", 20000), pair.scratch.path("a.dst"));
    pair.steps(60);
    EXPECT_EQ(pair.unit->ev_RxFileTransferCompleted().size(), 1U);
    U32 eof = 0;
    U32 fin = 0;
    for (const Pdu& pdu : pair.link->fromB) {
        if ((PduField::directive(pdu) == PduField::EOF_PDU) && (eof == 0)) {
            eof = pdu.step;
        }
    }
    for (const Pdu& pdu : pair.link->fromA) {
        if ((PduField::directive(pdu) == PduField::FIN) && (fin == 0)) {
            fin = pdu.step;
        }
    }
    EXPECT_GT(eof, 0U);
    EXPECT_GT(fin, eof);
    return fin - eof;
}

}  // namespace

TEST(Parameters, RxCrcCalcBytesPerCycleSetsTheCyclesToTheFin) {
    const U32 fast = cyclesFromEofToFin(20000);
    const U32 slow = cyclesFromEofToFin(2000);
    const U32 byDefault = cyclesFromEofToFin(0);
    // One cycle for each further part of the file. The engine checksums whole chunks of R2CrcChunkSize:
    // a part is the value rounded up to a multiple of it, 2048 for 2000
    const auto further = [](U32 value) {
        const U32 part = ((value + R2CrcChunkSize - 1) / R2CrcChunkSize) * R2CrcChunkSize;
        return ((20000U + part - 1) / part) - 1;
    };
    EXPECT_EQ(slow - fast, further(2000));
    EXPECT_EQ(further(2000), 9U);
    // values that tell the rounded part from the value itself: 20000 / 4444 and 20000 / 100 are 5 and 200 parts
    EXPECT_EQ(cyclesFromEofToFin(4444) - fast, 3U);
    EXPECT_EQ(cyclesFromEofToFin(100) - fast, 19U);
    EXPECT_EQ(byDefault - fast, ((20000U + R2CrcChunkSize - 1) / R2CrcChunkSize) - 1) << "0 is R2CrcChunkSize";
}

TEST(Parameters, LocalEidChangeAppliesToTheNextCycle) {
    Pair pair;
    pair.start();
    ASSERT_EQ(pair.unit->setLocalEid(77), Fw::CmdResponse::OK);
    const std::string src = pair.src("a.src", 500);
    ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_1, Keep::KEEP, src.c_str(),
                                     pair.scratch.path("a.dst").c_str()),
              Fw::CmdResponse::OK);
    pair.steps(5);
    ASSERT_FALSE(pair.link->fromA.empty());
    for (const Pdu& pdu : pair.link->fromA) {
        // source entity ID: the octet after the fixed header, at the identifier width of these entities
        ASSERT_EQ(pdu.bytes.at(3), 0);
        EXPECT_EQ(pdu.bytes.at(4), 77);
    }
    // a PDU for the old entity ID is no longer accepted
    pair.unit->clear();
    pair.peerSends(src, pair.scratch.path("b.dst"), Class::CLASS_1);
    pair.steps(10);
    EXPECT_EQ(pair.unit->ev_RxFileTransferCompleted().size(), 0U);
    EXPECT_FALSE(fileExists(pair.scratch.path("b.dst")));
}

TEST(Parameters, AckLimitAndTimerChangeApplyToARunningTransaction) {
    Pair pair;
    pair.unitConfig.ackTimer = 100;
    pair.unitConfig.ackLimit = 10;
    pair.start();
    pair.link->filter = unitIsNotHeard();
    const std::string src = pair.src("a.src", 500);
    ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_2, Keep::KEEP, src.c_str(),
                                     pair.scratch.path("a.dst").c_str()),
              Fw::CmdResponse::OK);
    pair.steps(5);
    ASSERT_EQ(count(pair.link->fromA, false, PduField::EOF_PDU), 1U);
    NodeConfig changed = pair.unitConfig;
    changed.ackTimer = 1;
    changed.ackLimit = 2;
    changed.nackLimit = 2;
    ASSERT_EQ(pair.unit->setChannels(changed), Fw::CmdResponse::OK);
    // the timer armed with 100 runs out first; the new limit then ends the send
    pair.steps(110);
    EXPECT_EQ(pair.unit->ev_TxFileTransferFailed().size(), 1U);
    EXPECT_EQ(count(pair.link->fromA, false, PduField::EOF_PDU), 1U + changed.ackLimit);
    EXPECT_EQ(pair.unit->telemetry(0).get_faultAckLimit(), 1U);
}

TEST(Parameters, LoadedAfterConfigureAsInATopology) {
    for (const bool unitSends : {true, false}) {
        SCOPED_TRACE(unitSends);
        Pair pair;
        pair.unitConfig.configureFirst = true;
        pair.unitConfig.rxDir = pair.scratch.mkdir("rx");
        pair.start();
        const std::string src = pair.src("a.src", 3000);
        if (unitSends) {
            const std::string dst = pair.scratch.path("a.dst");
            ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_2, Keep::KEEP, src.c_str(), dst.c_str()),
                      Fw::CmdResponse::OK);
            pair.steps(30);
            ASSERT_EQ(pair.unit->ev_TxFileTransferCompleted().size(), 1U);
            EXPECT_EQ(pair.unit->ev_TxFileTransferCompleted().at(0).srcEid, UNIT_EID);
            EXPECT_TRUE(sameContent(src, dst));
        } else {
            pair.peerSends(src, "a.dst");
            pair.steps(30);
            EXPECT_EQ(pair.unit->ev_RxFileTransferCompleted().size(), 1U);
            EXPECT_TRUE(sameContent(src, pair.unitConfig.rxDir + "/a.dst"));
            EXPECT_EQ(countEntries(pair.unitConfig.tmpDir), 0U) << "the loaded tmp_dir was used and is empty again";
        }
        EXPECT_EQ(pair.unit->ev_ConfigUnsupported().size(), 0U);
    }
}

//! A sequence number for a reception that uses the default temporary directory, /tmp, which other
//! processes share: its temporary file is not that of a deployment or of another run of these tests
TransactionSeq sequenceOfThisProcess() {
    return 0x7E000000U + (static_cast<U32>(::getpid()) & 0xFFFFFFU);
}

TEST(Parameters, EmptyTmpDirIsReplacedByTheDefault) {
    for (const Class cfdpClass : {Class::CLASS_1, Class::CLASS_2}) {
        Pair pair;
        pair.unitConfig.tmpDir = "";
        pair.start();
        pair.steps(2);
        EXPECT_EQ(unsupported(*pair.unit, CfUnsupportedConfig::TMP_DIR, 0), 1U);
        EXPECT_EQ(pair.unit->ev_ConfigUnsupported().size(), 1U);
        const std::string src = pair.src("p.src", 3000);
        const std::string dst = pair.scratch.path("p.dst");
        // /tmp is shared: the temporary file is not created over a name that is already there
        TransactionSeq sequence = sequenceOfThisProcess();
        bool free = false;
        for (U32 i = 0; (i < 100) && !free; i++) {
            const std::string temporary = "/tmp/" + std::to_string(PEER_EID) + "_" + std::to_string(sequence) + ".tmp";
            struct stat present;
            free = (::lstat(temporary.c_str(), &present) != 0);
            sequence += free ? 0 : 0x01000000U;
        }
        ASSERT_TRUE(free) << "no free temporary name in /tmp";
        pair.peer->setNextSequenceNumber(sequence);
        pair.peerSends(src, dst, cfdpClass);
        pair.steps(30);
        EXPECT_EQ(pair.unit->ev_RxFileTransferCompleted().size(), 1U);
        EXPECT_TRUE(sameContent(src, dst));
    }
}

TEST(Parameters, TmpDirAndFailDirOfChannel0ServeEveryChannel) {
    Pair pair;
    const std::string tmp0 = pair.unitConfig.tmpDir;
    pair.unitConfig.tmpDirChannel1 = pair.scratch.mkdir("tmp1");
    pair.unitConfig.failDirChannel1 = pair.scratch.mkdir("fail1");
    pair.peerConfig.maxPdusPerCycle = 1;
    pair.start();
    pair.steps(2);
    EXPECT_EQ(unsupported(*pair.unit, CfUnsupportedConfig::TMP_DIR, 1), 1U);
    EXPECT_EQ(unsupported(*pair.unit, CfUnsupportedConfig::FAIL_DIR, 1), 1U);
    EXPECT_EQ(pair.unit->ev_ConfigUnsupported().size(), 2U);
    // a reception on channel 1 uses the directory of channel 0
    pair.peerSends(pair.src("a.src", 3000), pair.scratch.path("a.dst"), Class::CLASS_2, 1);
    pair.steps(3);
    EXPECT_EQ(countEntries(tmp0), 1U);
    EXPECT_EQ(countEntries(pair.unitConfig.tmpDirChannel1), 0U);
    pair.steps(20);
    EXPECT_EQ(pair.unit->ev_RxFileTransferCompleted().size(), 1U);
}

TEST(Parameters, TmpDirChangeWaitsForTheActiveReception) {
    Pair pair;
    pair.peerConfig.maxPdusPerCycle = 1;
    pair.start();
    const std::string oldTmp = pair.unitConfig.tmpDir;
    const std::string newTmp = pair.scratch.path("tmp-new");
    const std::string src = pair.src("a.src", 5000);
    const std::string dst = pair.scratch.path("a.dst");
    pair.peerSends(src, dst);
    pair.steps(3);
    ASSERT_EQ(countEntries(oldTmp), 1U);
    NodeConfig changed = pair.unitConfig;
    changed.tmpDir = newTmp;
    ASSERT_EQ(pair.unit->setChannels(changed), Fw::CmdResponse::OK);
    pair.steps(2);
    EXPECT_EQ(countEntries(oldTmp), 1U) << "the reception keeps its temporary file";
    EXPECT_FALSE(fileExists(newTmp)) << "not applied yet";
    pair.steps(30);
    ASSERT_EQ(pair.unit->ev_RxFileTransferCompleted().size(), 1U);
    EXPECT_TRUE(sameContent(src, dst));
    EXPECT_EQ(countEntries(oldTmp), 0U);
    // the next reception uses the new directory, which the component creates
    EXPECT_TRUE(fileExists(newTmp)) << "created when the parameter was applied";
    const std::string dst2 = pair.scratch.path("b.dst");
    pair.peerSends(src, dst2);
    pair.steps(3);
    EXPECT_EQ(countEntries(newTmp), 1U);
    EXPECT_EQ(countEntries(oldTmp), 0U);
    pair.steps(30);
    EXPECT_TRUE(sameContent(src, dst2));
    EXPECT_EQ(pair.unit->ev_RxFileTransferFailed().size(), 0U);
}

//! Longest tmp_dir the component takes: its temporary names must fit the engine and the Os layer
const FwSizeType LONGEST_TMP_DIR =
    FW_MIN(static_cast<FwSizeType>(MaxFilePathSize) - 1, static_cast<FwSizeType>(FileNameStringSize)) + 1 - 32;

TEST(Parameters, TmpDirTooLongIsReplacedByTheDefault) {
    Pair pair;
    pair.unitConfig.tmpDir = "/" + std::string(LONGEST_TMP_DIR, 't');
    pair.start();
    pair.steps(2);
    EXPECT_EQ(unsupported(*pair.unit, CfUnsupportedConfig::TMP_DIR, 0), 1U);
    const std::string src = pair.src("a.src", 500);
    const std::string dst = pair.scratch.path("a.dst");
    pair.peer->setNextSequenceNumber(sequenceOfThisProcess());
    pair.peerSends(src, dst);
    pair.steps(20);
    EXPECT_TRUE(sameContent(src, dst));
}

TEST(Parameters, LongestTmpDirIsUsed) {
    Pair pair;
    // one character shorter than the first that is replaced
    const std::string longest =
        pair.scratch.root() + "/" + std::string(LONGEST_TMP_DIR - pair.scratch.root().size() - 1, 'u');
    ASSERT_EQ(longest.size(), static_cast<size_t>(LONGEST_TMP_DIR));
    pair.unitConfig.tmpDir = longest;
    pair.peerConfig.maxPdusPerCycle = 1;
    pair.start();
    pair.steps(2);
    EXPECT_EQ(pair.unit->ev_ConfigUnsupported().size(), 0U);
    const std::string src = pair.src("a.src", 5000);
    const std::string dst = pair.scratch.path("a.dst");
    pair.peerSends(src, dst);
    pair.steps(3);
    EXPECT_EQ(countEntries(longest), 1U) << "the temporary file is in it";
    pair.steps(30);
    EXPECT_TRUE(sameContent(src, dst));
    EXPECT_EQ(countEntries(longest), 0U);
}

TEST(RxPath, FileDataDuringTheChecksumDoesNotDisturbIt) {
    // a File Data PDU of the file again, and one that ends past the file size
    for (const bool past : {false, true}) {
        for (const Class cfdpClass : {Class::CLASS_1, Class::CLASS_2}) {
            SCOPED_TRACE(past);
            SCOPED_TRACE(cfdpClass == Class::CLASS_2);
            Pair pair;
            pair.unitConfig.inactivityTimer = 10;
            pair.peerConfig.maxPdusPerCycle = 100;
            pair.start();
            // the checksum of the file takes 40 cycles
            ASSERT_EQ(pair.unit->setRxCrcCalcBytesPerCycle(1024), Fw::CmdResponse::OK);
            const std::string src = pair.src("a.src", 40000);
            const std::string dst = pair.scratch.path("a.dst");
            pair.peerSends(src, dst, cfdpClass);
            for (U32 i = 0; (i < 10) && (count(pair.link->fromB, false, PduField::EOF_PDU) == 0); i++) {
                pair.steps(1);
            }
            ASSERT_GE(count(pair.link->fromB, false, PduField::EOF_PDU), 1U);
            pair.steps(3);
            ASSERT_EQ(pair.unit->ev_RxFileTransferCompleted().size(), 0U) << "the checksum is under way";
            Pdu data;
            for (const Pdu& pdu : pair.link->fromB) {
                if (PduField::isFileData(pdu)) {
                    data = pdu;
                }
            }
            ASSERT_FALSE(data.bytes.empty());
            if (past) {
                put32(data, PduField::headerSize(data), 100000U);
            }
            const U32 dropped = pair.unit->telemetry(0).get_recvDropped();
            pair.unit->receive(data);
            pair.steps(60);
            EXPECT_EQ(pair.unit->telemetry(0).get_recvDropped(), dropped + 1U);
            EXPECT_EQ(pair.unit->ev_RxFileTransferCompleted().size(), 1U);
            EXPECT_EQ(pair.unit->ev_RxFileTransferFailed().size(), 0U);
            EXPECT_TRUE(sameContent(src, dst));
            pair.steps(pair.unitConfig.ackTimer * 2 + 2);
            EXPECT_EQ(pair.unit->telemetry(0).get_queueRx(), 0U);
            EXPECT_EQ(countEntries(pair.unitConfig.tmpDir), 0U);
        }
    }
}

TEST(RxPath, FileDataAfterTheChecksumIsNotGivenToTheEngine) {
    Pair pair;
    pair.start();
    // the unit's FIN is not acknowledged: the reception waits past its checksum
    pair.link->filter = [](LinkDirection d, Pdu& pdu) {
        return !((d == LinkDirection::B_TO_A) && !PduField::isFileData(pdu) &&
                 (PduField::directive(pdu) == PduField::ACK));
    };
    const std::string src = pair.src("a.src", 3000);
    const std::string dst = pair.scratch.path("a.dst");
    pair.peerSends(src, dst);
    for (U32 i = 0; (i < 20) && (count(pair.link->fromA, false, PduField::FIN) == 0); i++) {
        pair.steps(1);
    }
    ASSERT_GE(count(pair.link->fromA, false, PduField::FIN), 1U);
    ASSERT_EQ(pair.unit->telemetry(0).get_queueRx(), 1U);
    Pdu data;
    for (const Pdu& pdu : pair.link->fromB) {
        if (PduField::isFileData(pdu)) {
            data = pdu;
        }
    }
    ASSERT_FALSE(data.bytes.empty());
    const U32 dropped = pair.unit->telemetry(0).get_recvDropped();
    const U64 octets = pair.unit->telemetry(0).get_recvFileDataBytes();
    pair.unit->receive(data);
    pair.steps(1);
    EXPECT_EQ(pair.unit->telemetry(0).get_recvDropped(), dropped + 1U);
    EXPECT_EQ(pair.unit->telemetry(0).get_recvFileDataBytes(), octets);
    EXPECT_TRUE(sameContent(src, dst));
}

TEST(RxLimits, FileDataPastTheDeclaredSizeFailsTheReception) {
    // far beyond the 3000 octets declared, and within the receive limit; and one octet beyond them
    constexpr U32 FAR = 0x7FFFFF00U - 981U;
    struct Case {
        bool withMetadata;
        U32 offset;
    };
    for (const Case& test : {Case{true, FAR}, Case{true, 3001U}, Case{false, FAR}}) {
        const bool withMetadata = test.withMetadata;
        const U32 offset = test.offset;
        SCOPED_TRACE(withMetadata);
        SCOPED_TRACE(offset);
        Pair pair;
        pair.peerConfig.maxPdusPerCycle = 1;
        pair.unitConfig.rxKeepIncomplete = Keep::KEEP;
        pair.start();
        const std::string src = pair.src("a.src", 3000);
        pair.link->filter = [withMetadata, offset](LinkDirection d, Pdu& pdu) {
            if ((d == LinkDirection::B_TO_A) && PduField::isFileData(pdu)) {
                put32(pdu, PduField::headerSize(pdu), offset);
            }
            return (d != LinkDirection::B_TO_A) || withMetadata || PduField::isFileData(pdu);
        };
        pair.peerSends(src, pair.scratch.path("a.dst"), Class::CLASS_1);
        pair.steps(3);
        const std::string temporary = pair.unitConfig.tmpDir + "/" + std::to_string(PEER_EID) + "_1.tmp";
        struct stat status;
        ASSERT_EQ(::stat(temporary.c_str(), &status), 0);
        if (withMetadata) {
            // as CfdpManager: the temporary file does not grow, and the reception has failed
            EXPECT_EQ(status.st_size, 0);
            pair.steps(3);
            ASSERT_EQ(pair.unit->ev_RxFileTransferFailed().size(), 1U);
            // as CfdpManager: file size error
            EXPECT_EQ(pair.unit->ev_RxFileTransferFailed().at(0).conditionCode, 6);
            EXPECT_EQ(pair.unit->telemetry(0).get_faultFileSizeMismatch(), 1U);
            EXPECT_EQ(pair.unit->telemetry(0).get_faultFileSeek(), 1U);
        } else {
            // no size is declared yet: the receive limit applies
            EXPECT_GT(status.st_size, 0x7FFF0000);
            (void)pair.unit->abandonCmd(0, 1, PEER_EID);
            pair.steps(2);
        }
        (void)::remove(temporary.c_str());
    }
}

TEST(RxPath, AbandonAfterTheFileIsStoredReportsNoKeptFile) {
    Pair pair;
    pair.unitConfig.rxKeepIncomplete = Keep::KEEP;
    pair.start();
    // the ACK of the unit's FIN is lost: the reception waits with its file stored
    pair.link->filter = [](LinkDirection d, Pdu& pdu) {
        return !((d == LinkDirection::B_TO_A) && !PduField::isFileData(pdu) &&
                 (PduField::directive(pdu) == PduField::ACK));
    };
    const std::string src = pair.src("a.src", 3000);
    const std::string dst = pair.scratch.path("a.dst");
    pair.peerSends(src, dst);
    for (U32 i = 0; (i < 20) && !fileExists(dst); i++) {
        pair.steps(1);
    }
    ASSERT_TRUE(sameContent(src, dst));
    ASSERT_EQ(pair.unit->telemetry(0).get_queueRx(), 1U);
    ASSERT_EQ(pair.unit->ev_RxFileTransferCompleted().size(), 0U);
    ASSERT_EQ(pair.unit->abandonCmd(0, 1, PEER_EID), Fw::CmdResponse::OK);
    pair.steps(2);
    // reported failed, as the SDD table of differences says, and no temporary file is said to be kept
    EXPECT_EQ(pair.unit->ev_RxFileTransferFailed().size(), 1U);
    EXPECT_EQ(pair.unit->ev_RxIncompleteFileKept().size(), 0U);
    EXPECT_TRUE(sameContent(src, dst));
    EXPECT_EQ(countEntries(pair.unitConfig.tmpDir), 0U);
}

TEST(EventPayloads, ReceptionThatEndsBeforeANewLocalEidReachesTheEngineReportsTheOld) {
    Pair pair;
    pair.peerConfig.maxPdusPerCycle = 1;
    pair.start();
    pair.peerSends(pair.src("a.src", 9000), pair.scratch.path("a.dst"));
    pair.steps(4);
    ASSERT_EQ(pair.unit->setLocalEid(77), Fw::CmdResponse::OK);
    // no cycle between: the engine still holds, and received for, the old entity ID
    ASSERT_EQ(pair.unit->abandonCmd(0, 1, PEER_EID), Fw::CmdResponse::OK);
    ASSERT_EQ(pair.unit->ev_RxFileTransferFailed().size(), 1U);
    EXPECT_EQ(pair.unit->ev_RxFileTransferFailed().at(0).destEid, UNIT_EID);
}

TEST(RxLimits, ZeroLengthFileIsReceived) {
    // CfdpManager sends no empty file: its one-octet transfer is made one, the checksum of no octets is 0
    for (const Class cfdpClass : {Class::CLASS_1, Class::CLASS_2}) {
        SCOPED_TRACE(cfdpClass == Class::CLASS_2);
        Pair pair;
        pair.start();
        pair.link->filter = [](LinkDirection d, Pdu& pdu) {
            if (d != LinkDirection::B_TO_A) {
                return true;
            }
            if (PduField::isFileData(pdu)) {
                return false;
            }
            const FwSizeType header = PduField::headerSize(pdu);
            if (PduField::directive(pdu) == PduField::METADATA) {
                put32(pdu, header + 2, 0);
            } else if (PduField::directive(pdu) == PduField::EOF_PDU) {
                put32(pdu, header + 2, 0);
                put32(pdu, header + 6, 0);
            } else {
                // unchanged
            }
            return true;
        };
        const std::string dst = pair.scratch.path("empty.dst");
        pair.peerSends(pair.src("one.src", 1), dst, cfdpClass);
        pair.steps(20);
        ASSERT_EQ(pair.unit->ev_RxFileTransferCompleted().size(), 1U);
        EXPECT_EQ(pair.unit->ev_RxFileTransferFailed().size(), 0U);
        bool exists = false;
        EXPECT_TRUE(readFile(dst, exists).empty());
        EXPECT_TRUE(exists);
    }
}

TEST(RxLimits, FileDataInSequencePastTheDeclaredSizeFailsTheReception) {
    Pair pair;
    pair.start();
    // the Metadata PDU declares 2000 octets of the 3000 that follow: the write of the third PDU fails
    pair.link->filter = [](LinkDirection d, Pdu& pdu) {
        if ((d == LinkDirection::B_TO_A) && !PduField::isFileData(pdu) &&
            (PduField::directive(pdu) == PduField::METADATA)) {
            put32(pdu, PduField::headerSize(pdu) + 2, 2000U);
        }
        return true;
    };
    const std::string dst = pair.scratch.path("a.dst");
    pair.peerSends(pair.src("a.src", 3000), dst, Class::CLASS_1, 1);
    pair.steps(15);
    ASSERT_EQ(pair.unit->ev_RxFileTransferFailed().size(), 1U);
    EXPECT_EQ(pair.unit->ev_RxFileTransferFailed().at(0).conditionCode, 6) << "as CfdpManager";
    // counted on the channel of the reception
    EXPECT_EQ(pair.unit->telemetry(1).get_faultFileSizeMismatch(), 1U);
    EXPECT_EQ(pair.unit->telemetry(1).get_faultFileWrite(), 1U);
    EXPECT_EQ(pair.unit->telemetry(0).get_faultFileSizeMismatch(), 0U);
    EXPECT_EQ(pair.unit->ev_RxFileTransferCompleted().size(), 0U);
    EXPECT_FALSE(fileExists(dst));
}

TEST(RxLimits, MetadataThatDeclaresLessThanWasReceivedFailsTheReception) {
    // File Data past the size of the file arrives before the Metadata PDU; and as a control, does not
    // 100000 is far past the 3000 octets of the file; 0 marks the one that ends one octet past them
    for (const U32 pastOffset : {100000U, 0U, 1U}) {
        const bool past = (pastOffset != 1U);
        SCOPED_TRACE(pastOffset);
        Pair pair;
        pair.start();
        auto withheld = std::make_shared<bool>(true);
        pair.link->filter = [withheld](LinkDirection d, Pdu& pdu) {
            return !((d == LinkDirection::B_TO_A) && *withheld && !PduField::isFileData(pdu) &&
                     (PduField::directive(pdu) == PduField::METADATA));
        };
        const std::string src = pair.src("a.src", 3000);
        const std::string dst = pair.scratch.path("a.dst");
        pair.peerSends(src, dst);
        pair.steps(2);
        ASSERT_EQ(pair.unit->telemetry(0).get_queueRx(), 1U);
        if (past) {
            Pdu data;
            for (const Pdu& pdu : pair.link->fromB) {
                if (PduField::isFileData(pdu)) {
                    data = pdu;
                }
            }
            ASSERT_FALSE(data.bytes.empty());
            const U32 length = static_cast<U32>(data.bytes.size() - PduField::headerSize(data) - 4);
            put32(data, PduField::headerSize(data), (pastOffset == 0U) ? (3001U - length) : pastOffset);
            pair.unit->receive(data);
        }
        *withheld = false;
        // a reception on the other channel, with its Metadata first, is not touched
        const std::string other = pair.scratch.path("b.dst");
        pair.peerSends(pair.src("b.src", 2000), other, Class::CLASS_2, 1);
        pair.steps(40);
        if (past) {
            ASSERT_EQ(pair.unit->ev_RxFileTransferFailed().size(), 1U);
            EXPECT_EQ(pair.unit->ev_RxFileTransferFailed().at(0).conditionCode, 6);
            EXPECT_EQ(pair.unit->telemetry(0).get_faultFileSizeMismatch(), 1U);
            EXPECT_FALSE(fileExists(dst));
            EXPECT_EQ(pair.unit->ev_RxFileTransferCompleted().size(), 1U) << "that of the other channel";
        } else {
            // Metadata last, as in reference transfer R12: the file is stored
            EXPECT_EQ(pair.unit->ev_RxFileTransferCompleted().size(), 2U);
            EXPECT_TRUE(sameContent(src, dst));
        }
        EXPECT_EQ(pair.unit->telemetry(1).get_faultFileSizeMismatch(), 0U);
        EXPECT_TRUE(sameContent(pair.scratch.path("b.src"), other));
    }
}

TEST(RxLimits, FileDataAtAnOffsetAboveTheEngineLimitFailsTheReception) {
    Pair pair;
    pair.peerConfig.maxPdusPerCycle = 1;
    pair.start();
    pair.link->filter = [](LinkDirection d, Pdu& pdu) {
        if ((d == LinkDirection::B_TO_A) && PduField::isFileData(pdu)) {
            put32(pdu, PduField::headerSize(pdu), 0x90000000U);
        }
        return true;
    };
    pair.peerSends(pair.src("a.src", 3000), pair.scratch.path("a.dst"), Class::CLASS_2, 1);
    pair.steps(8);
    ASSERT_EQ(pair.unit->ev_RxFileTransferFailed().size(), 1U);
    EXPECT_EQ(pair.unit->ev_RxFileTransferFailed().at(0).conditionCode, 6);
    EXPECT_EQ(pair.unit->telemetry(1).get_faultFileSizeMismatch(), 1U);
    EXPECT_EQ(pair.unit->telemetry(1).get_faultFileSeek(), 1U);
    EXPECT_EQ(pair.unit->telemetry(0).get_faultFileSizeMismatch(), 0U);
}

TEST(RxLimits, SizeFaultIsNotCountedForAReceptionThatAlreadyEnded) {
    Pair pair;
    pair.peerConfig.maxPdusPerCycle = 1;
    pair.start();
    auto metadata = std::make_shared<Pdu>();
    pair.link->filter = [metadata](LinkDirection d, Pdu& pdu) {
        if ((d == LinkDirection::B_TO_A) && !PduField::isFileData(pdu) &&
            (PduField::directive(pdu) == PduField::METADATA)) {
            *metadata = pdu;
            return false;
        }
        return true;
    };
    pair.peerSends(pair.src("a.src", 3000), pair.scratch.path("a.dst"));
    pair.steps(2);
    ASSERT_FALSE(metadata->bytes.empty());
    Pdu data;
    for (const Pdu& pdu : pair.link->fromB) {
        if (PduField::isFileData(pdu)) {
            data = pdu;
        }
    }
    ASSERT_FALSE(data.bytes.empty());
    put32(data, PduField::headerSize(data), 100000U);
    pair.unit->receive(data);
    // the sender cancels: an EOF PDU with condition code 15, with the header of the Metadata PDU
    const FwSizeType header = PduField::headerSize(*metadata);
    Pdu eof = *metadata;
    eof.bytes.resize(header);
    const U8 body[] = {0x04, 0xF0, 0, 0, 0, 0, 0, 0, 0, 0};
    eof.bytes.insert(eof.bytes.end(), body, body + sizeof(body));
    eof.bytes[1] = 0;
    eof.bytes[2] = sizeof(body);
    pair.unit->receive(eof);
    // the Metadata PDU arrives before the next cycle and declares less than was received: the
    // reception keeps the reason it has, and no size fault is counted
    pair.unit->receive(*metadata);
    pair.link->filter = [](LinkDirection d, Pdu&) { return d != LinkDirection::B_TO_A; };
    pair.steps(40);
    ASSERT_EQ(pair.unit->ev_RxFileTransferFailed().size(), 1U);
    EXPECT_EQ(pair.unit->ev_RxFileTransferFailed().at(0).conditionCode, 15);
    EXPECT_EQ(pair.unit->telemetry(0).get_faultFileSizeMismatch(), 0U);
}

TEST(RxLimits, LargestDeclaredSizeIsNotRefused) {
    Pair pair;
    pair.start();
    pair.link->filter = [](LinkDirection d, Pdu& pdu) {
        if ((d == LinkDirection::B_TO_A) && (PduField::directive(pdu) == PduField::METADATA)) {
            put32(pdu, PduField::headerSize(pdu) + 2, 0x7FFFFFFFU);
        }
        return true;
    };
    pair.peerSends(pair.src("a.src", 500), pair.scratch.path("a.dst"), Class::CLASS_1);
    pair.steps(3);
    EXPECT_EQ(pair.unit->ev_RxFileTooLarge().size(), 0U);
    EXPECT_EQ(pair.unit->telemetry(0).get_faultFileSizeMismatch(), 0U);
    EXPECT_GT(pair.unit->telemetry(0).get_recvFileDataBytes(), 0U) << "the reception goes on";
    (void)pair.unit->abandonCmd(0, 1, PEER_EID);
    pair.steps(2);
}

TEST(Directories, PollStoppedDuringItsScanClosesTheDirectoryAndIsBusyUntilItsTransfersEnd) {
    Pair pair;
    pair.unitConfig.maxPdusPerCycle = 1;
    pair.start();
    Unit& unit = *pair.unit;
    const std::string first = pair.scratch.mkdir("p1");
    const std::string second = pair.scratch.mkdir("p2");
    const std::string dstDir = pair.scratch.mkdir("pd");
    // more files than the engine starts from one directory at a time: it keeps the directory open
    const U32 files = NumTransactionsPerPlayback + 3;
    for (U32 i = 0; i < files; i++) {
        writeFile(first + "/f" + std::to_string(i), 3000);
    }
    ASSERT_EQ(unit.pollCmd(0, 0, PEER_EID, Class::CLASS_1, 1, first.c_str(), dstDir.c_str()), Fw::CmdResponse::OK);
    pair.steps(4);
    ASSERT_EQ(unit.openDirectories(), 1U);
    ASSERT_EQ(unit.stopPollCmd(0, 0), Fw::CmdResponse::OK);
    EXPECT_EQ(unit.openDirectories(), 0U);
    // its transfers still run: the slot cannot be started again
    writeFile(second + "/g", 500);
    EXPECT_EQ(unit.pollCmd(0, 0, PEER_EID, Class::CLASS_1, 1, second.c_str(), dstDir.c_str()),
              Fw::CmdResponse::EXECUTION_ERROR);
    EXPECT_EQ(unit.ev_PollDirBusy().size(), 1U);
    pair.steps(60);
    const U32 sentOfFirst = static_cast<U32>(unit.ev_TxFileTransferCompleted().size());
    EXPECT_GE(sentOfFirst, 1U);
    EXPECT_LE(sentOfFirst, static_cast<U32>(NumTransactionsPerPlayback));
    EXPECT_EQ(countEntries(first), files - sentOfFirst) << "the files not started stay";
    // free again, and only the files of the second directory are sent
    unit.clear();
    ASSERT_EQ(unit.pollCmd(0, 0, PEER_EID, Class::CLASS_1, 1, second.c_str(), dstDir.c_str()), Fw::CmdResponse::OK);
    pair.steps(20);
    ASSERT_EQ(unit.ev_TxFileTransferCompleted().size(), 1U);
    EXPECT_STREQ(unit.ev_TxFileTransferCompleted().at(0).srcFile.toChar(), (second + "/g").c_str());
    EXPECT_EQ(countEntries(first), files - sentOfFirst);
    ASSERT_EQ(unit.stopPollCmd(0, 0), Fw::CmdResponse::OK);
    pair.steps(pair.unitConfig.ackTimer * 2 + 3);
    EXPECT_EQ(unit.openDirectories(), 0U);
    // no directory slot is left in use
    for (U32 i = 0; i < MaxCommandedPlaybackDirectoriesPerChan; i++) {
        const std::string empty = pair.scratch.mkdir("e" + std::to_string(i));
        EXPECT_EQ(unit.playbackCmd(0, PEER_EID, Class::CLASS_1, Keep::KEEP, empty.c_str(), dstDir.c_str()),
                  Fw::CmdResponse::OK)
            << i;
    }
    pair.steps(5);
}

TEST(Parameters, FileInDefaultChannelOutOfRangeFailsTheRequest) {
    Pair pair;
    pair.start();
    ASSERT_EQ(pair.unit->setFileInDefaults(NumChannels, PEER_EID, Class::CLASS_1, Keep::KEEP), Fw::CmdResponse::OK);
    const std::string src = pair.src("a.src", 500);
    const Svc::SendFileResponse response = pair.unit->fileIn(src.c_str(), pair.scratch.path("a.dst").c_str());
    pair.steps(5);
    EXPECT_EQ(response.get_status(), Svc::SendFileStatus::STATUS_OK)
        << "queued; the parameter is read when it is taken";
    ASSERT_EQ(pair.unit->fileDone().size(), 1U);
    EXPECT_EQ(pair.unit->fileDone().at(0).resp.get_status(), Svc::SendFileStatus::STATUS_INVALID);
    ASSERT_EQ(pair.unit->ev_InvalidChannel().size(), 1U);
    EXPECT_EQ(pair.unit->ev_InvalidChannel().at(0).channelId, NumChannels);
    EXPECT_EQ(pair.unit->ev_InvalidChannel().at(0).maxChannelId, NumChannels);
    EXPECT_TRUE(pair.link->fromA.empty());
}

// ----------------------------------------------------------------------
// Seek error (CFCFDP-043)
// ----------------------------------------------------------------------

TEST(FileErrors, SeekErrorFailsTheSend) {
    Pair pair;
    pair.start();
    pair.link->filter = loseFileData(LinkDirection::A_TO_B, 1);
    const std::string src = pair.src("a.src", 5000);
    ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_2, Keep::KEEP, src.c_str(),
                                     pair.scratch.path("a.dst").c_str()),
              Fw::CmdResponse::OK);
    // the file is sent in the first cycle; the NAK then asks for a segment before the file position
    for (U32 i = 0; (i < 5) && (count(pair.link->fromA, true) < 6U); i++) {
        pair.link->step();
    }
    ASSERT_EQ(count(pair.link->fromA, true), 6U);
    ASSERT_EQ(count(pair.link->fromB, false, PduField::NAK), 0U);
    pair.unit->failOpenFiles();
    pair.steps(30);
    const ChannelTelemetry t = pair.unit->telemetry(0);
    // the retransmission fails once and fails the send, not at every PDU of every cycle until the peer gives up
    ASSERT_EQ(pair.unit->ev_TxFileTransferFailed().size(), 1U);
    EXPECT_EQ(pair.unit->ev_TxFileTransferFailed().at(0).conditionCode, 22) << "read failure";
    EXPECT_EQ(t.get_faultFileSeek(), 1U);
    EXPECT_GT(count(pair.link->fromB, false, PduField::NAK), 1U);
    EXPECT_EQ(pair.unit->ev_TxFileTransferCompleted().size(), 0U);
    EXPECT_EQ(count(pair.link->fromA, true), 6U) << "no File Data after the error";
}

// ----------------------------------------------------------------------
// Engine storage (CFCFDP-046)
// ----------------------------------------------------------------------

TEST(EngineStorage, FitsTheDesignBound) {
    const size_t size = CfBridge_StorageSize();
    ::testing::Test::RecordProperty("engineStorageOctets", std::to_string(size));
    std::printf("[   INFO   ] engine storage %zu octets\n", size);
    // CFCFDP-046 is for the default configuration; the storage grows with each channel
    if (NumChannels == 2) {
        EXPECT_LE(size, 512U * 1024U);
#if defined(__x86_64__) && defined(__linux__)
        // the figure the SDD gives for the default configuration
        EXPECT_EQ(size, 355296U);
#endif
    }
}

// ----------------------------------------------------------------------
// Ground dictionary (CFCFDP-035, 036)
// ----------------------------------------------------------------------

namespace {

struct EventModel {
    std::string name;
    std::string arguments;
    std::string severity;
    std::string format;
    I64 id = -1;
};

std::string squeezed(const std::string& text) {
    std::string out;
    for (const char c : text) {
        if ((c != ' ') && (c != '\t') && (c != '\n') && (c != '\\')) {
            out.push_back(c);
        }
    }
    return out;
}

//! The event definitions of an .fppi file, in order, without annotations
std::vector<EventModel> eventsOf(const std::string& path) {
    std::ifstream in(path);
    EXPECT_TRUE(in.good()) << path;
    std::string text;
    std::string line;
    while (std::getline(in, line)) {
        // a format string holds no '@' and no '#' in either file
        const size_t comment = line.find_first_of("@#");
        text += line.substr(0, comment) + "\n";
    }
    std::vector<EventModel> events;
    size_t at = 0;
    while ((at = text.find("event ", at)) != std::string::npos) {
        if ((at != 0) && (text[at - 1] != '\n')) {
            at += 6;
            continue;
        }
        size_t end = text.find("\nevent ", at);
        end = (end == std::string::npos) ? text.size() : end;
        const std::string block = text.substr(at, end - at);
        EventModel event;
        const size_t nameEnd = block.find_first_of("( ", 6);
        event.name = block.substr(6, nameEnd - 6);
        const size_t severity = block.find("severity ");
        const size_t open = block.find('(');
        if ((open != std::string::npos) && (open < severity)) {
            event.arguments = squeezed(block.substr(open, block.find(')', open) - open + 1));
        }
        const size_t severityEnd = block.find_first_of("\\\n", severity);
        event.severity = squeezed(block.substr(severity + 9, severityEnd - severity - 9));
        const size_t format = block.find("format \"");
        event.format = block.substr(format + 8, block.find('"', format + 8) - format - 8);
        const size_t id = block.find(" id ");
        if (id != std::string::npos) {
            event.id = std::stol(block.substr(id + 4), nullptr, 0);
        }
        events.push_back(event);
        at = end;
    }
    return events;
}

std::string componentDir() {
    const std::string file(__FILE__);
    return file.substr(0, file.rfind("/test/ut/"));
}

}  // namespace

TEST(Dictionary, RetainedEventsEqualThoseOfCfdpManager) {
    const std::vector<EventModel> reference = eventsOf(componentDir() + "/../CfdpManager/Events.fppi");
    const std::vector<EventModel> own = eventsOf(componentDir() + "/Events.fppi");
    ASSERT_EQ(reference.size(), 84U);
    U32 retained = 0;
    for (const EventModel& event : own) {
        SCOPED_TRACE(event.name);
        ASSERT_GE(event.id, 0) << "every event states its identifier";
        if (event.id >= 0x80) {
            continue;
        }
        retained++;
        // CfdpManager numbers its events by position
        ASSERT_LT(static_cast<size_t>(event.id), reference.size());
        const EventModel& same = reference[static_cast<size_t>(event.id)];
        EXPECT_EQ(same.id, -1);
        EXPECT_EQ(event.name, same.name);
        EXPECT_EQ(event.arguments, same.arguments);
        EXPECT_EQ(event.severity, same.severity);
        EXPECT_EQ(event.format, same.format);
    }
    EXPECT_EQ(retained, 28U);
}

TEST(Dictionary, CommandsAndTelemetryAreTheModelOfCfdpManager) {
    std::ifstream in(componentDir() + "/CfCfdpManager.fpp");
    ASSERT_TRUE(in.good());
    std::stringstream text;
    text << in.rdbuf();
    const std::string model = text.str();
    for (const char* shared : {"Commands.fppi", "Telemetry.fppi"}) {
        EXPECT_NE(model.find(std::string("include \"../CfdpManager/") + shared + "\""), std::string::npos) << shared;
    }
    // the parameters are the component's own file (next test)
    EXPECT_NE(model.find("include \"Parameters.fppi\""), std::string::npos);
    // and defines none of its own
    std::stringstream lines(model);
    std::string line;
    while (std::getline(lines, line)) {
        line = line.substr(0, line.find_first_of("@#"));
        EXPECT_EQ(line.find(" command "), std::string::npos) << line;
        const size_t param = line.find("param ");
        EXPECT_TRUE((param == std::string::npos) || (line.find(" port ", param) != std::string::npos)) << line;
        const size_t telemetry = line.find("telemetry ");
        EXPECT_TRUE((telemetry == std::string::npos) || (line.find(" port ", telemetry) != std::string::npos)) << line;
    }
}

namespace {

//! A parameter of a model file: name, type and the first line of its default
struct ParamModel {
    std::string name;
    std::string type;
    std::string defaultValue;
};

std::vector<ParamModel> paramsOf(const std::string& path) {
    std::vector<ParamModel> params;
    std::ifstream in(path);
    EXPECT_TRUE(in.good()) << path;
    std::string line;
    const std::regex declaration("^param ([A-Za-z0-9_]+): ([A-Za-z0-9_.]+) *\\\\?$");
    const std::regex defaultLine("^ *default (.*?) *\\\\?$");
    std::smatch match;
    while (std::getline(in, line)) {
        if (std::regex_match(line, match, declaration)) {
            params.push_back({match[1], match[2], ""});
        } else if (!params.empty() && params.back().defaultValue.empty() &&
                   std::regex_match(line, match, defaultLine)) {
            params.back().defaultValue = match[1];
        } else {
            // a comment, or a later line of a default
        }
    }
    return params;
}

}  // namespace

// The parameter identifiers follow the order of the model: the parameters of CfdpManager come first, in
// its order, with its types and defaults. ChannelConfig takes its default from the configuration
// (ParameterDefaults.ChannelConfigDefaultEqualsCfdpManagers compares the values).
TEST(Dictionary, ParametersAreThoseOfCfdpManagerThenChannelPeers) {
    const std::vector<ParamModel> reference = paramsOf(componentDir() + "/../CfdpManager/Parameters.fppi");
    const std::vector<ParamModel> own = paramsOf(componentDir() + "/Parameters.fppi");
    ASSERT_EQ(reference.size(), 10U);
    ASSERT_EQ(own.size(), reference.size() + 1);
    for (size_t i = 0; i < reference.size(); i++) {
        SCOPED_TRACE(reference[i].name);
        EXPECT_EQ(own[i].name, reference[i].name);
        EXPECT_EQ(own[i].type, reference[i].type);
        ASSERT_FALSE(reference[i].defaultValue.empty());
        if (reference[i].name == "ChannelConfig") {
            EXPECT_EQ(own[i].defaultValue, "Cfdp.CfDefaultChannelConfig");
        } else {
            EXPECT_EQ(own[i].defaultValue, reference[i].defaultValue);
        }
    }
    EXPECT_EQ(own.back().name, "ChannelPeers");
    EXPECT_EQ(own.back().type, "Cfdp.CfChannelPeers");
}

}  // namespace Cfdp
}  // namespace Ccsds
}  // namespace Svc

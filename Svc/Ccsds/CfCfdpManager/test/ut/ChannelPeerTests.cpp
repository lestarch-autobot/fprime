// ======================================================================
// \title  ChannelPeerTests.cpp
// \brief  Announcement of received files (CFCFDP-048), channels bound to a remote entity (CFCFDP-049)
//         and the parameter defaults for any number of channels (CFCFDP-050)
// ======================================================================
#include <Svc/Ccsds/CfCfdpManager/test/ut/Pair.hpp>

namespace Svc {
namespace Ccsds {
namespace Cfdp {

namespace {

constexpr EntityId OTHER_EID = 101;

}  // namespace

// ----------------------------------------------------------------------
// fileAnnounce
// ----------------------------------------------------------------------

TEST(FileAnnounce, EachStoredFileIsAnnouncedOnceWithItsDestination) {
    Pair pair;
    pair.start();
    const std::string src = pair.src("a.src");
    const std::string dst1 = pair.scratch.path("one.dst");
    const std::string dst2 = pair.scratch.path("two.dst");
    pair.peerSends(src, dst1, Class::CLASS_1);
    pair.peerSends(src, dst2, Class::CLASS_2);
    for (U32 i = 0; (i < 40) && (pair.unit->ev_RxFileTransferCompleted().size() < 2); i++) {
        // nothing is announced before its file is stored under the destination name
        for (U32 n = 0; n < pair.unit->announced().size(); n++) {
            EXPECT_TRUE(fileExists(pair.unit->announced().at(n).file_name.toChar()));
        }
        pair.link->step();
    }
    pair.steps(20);
    ASSERT_EQ(pair.unit->ev_RxFileTransferCompleted().size(), 2U);
    ASSERT_EQ(pair.unit->announced().size(), 2U);
    std::vector<std::string> names;
    for (U32 n = 0; n < 2; n++) {
        names.push_back(pair.unit->announced().at(n).file_name.toChar());
    }
    std::sort(names.begin(), names.end());
    EXPECT_EQ(names.at(0), dst1);
    EXPECT_EQ(names.at(1), dst2);
    EXPECT_TRUE(sameContent(src, dst1));
    EXPECT_TRUE(sameContent(src, dst2));
}

TEST(FileAnnounce, AFailedReceptionAndASentFileAreNotAnnounced) {
    Pair pair;
    pair.start();
    const std::string src = pair.src("a.src");
    // received whole, and not stored: its destination directory does not exist
    pair.peerSends(src, pair.scratch.path("none/lost.dst"), Class::CLASS_1);
    ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_2, Keep::KEEP, src.c_str(),
                                     pair.scratch.path("sent.dst").c_str()),
              Fw::CmdResponse::OK);
    pair.steps(40);
    ASSERT_EQ(pair.unit->ev_RxFileTransferFailed().size(), 1U);
    ASSERT_EQ(pair.unit->ev_TxFileTransferCompleted().size(), 1U);
    EXPECT_EQ(pair.unit->announced().size(), 0U);
}

TEST(FileAnnounce, AStoredFileIsAnnouncedAlsoWhenItsReceptionEndsAsFailed) {
    // A Class 2 reception stores its file before it sends the FIN. Abandoned while it waits for the ACK
    // of that FIN it is reported as failed (SDD section 7), and its file stays stored.
    Pair pair;
    pair.unitConfig.ackTimer = 10;
    pair.start();
    pair.link->filter = [](LinkDirection direction, Pdu& pdu) {
        return !((direction == LinkDirection::A_TO_B) && !PduField::isFileData(pdu) &&
                 (PduField::directive(pdu) == PduField::FIN));
    };
    const std::string src = pair.src("a.src");
    const std::string dst = pair.scratch.path("a.dst");
    pair.peerSends(src, dst, Class::CLASS_2);
    for (U32 i = 0; (i < 30) && !fileExists(dst); i++) {
        EXPECT_EQ(pair.unit->announced().size(), 0U);
        pair.link->step();
    }
    ASSERT_TRUE(sameContent(src, dst));
    ASSERT_EQ(pair.unit->announced().size(), 1U);
    EXPECT_STREQ(pair.unit->announced().at(0).file_name.toChar(), dst.c_str());
    ASSERT_EQ(pair.unit->ev_RxFileTransferCompleted().size(), 0U);
    ASSERT_EQ(pair.unit->abandonCmd(0, 1, PEER_EID), Fw::CmdResponse::OK);
    pair.steps(30);
    EXPECT_EQ(pair.unit->ev_RxFileTransferFailed().size(), 1U);
    EXPECT_EQ(pair.unit->ev_RxFileTransferCompleted().size(), 0U);
    // once, and the file is still there
    EXPECT_EQ(pair.unit->announced().size(), 1U);
    EXPECT_TRUE(sameContent(src, dst));
}

TEST(FileAnnounce, ASentFileMovedToMoveDirOrFailDirIsNotAnnounced) {
    // the engine moves these files with the function it stores a received file with
    Pair pair;
    const std::string moveDir = pair.scratch.mkdir("moved");
    const std::string failDir = pair.scratch.mkdir("failed");
    pair.unitConfig.moveDir = moveDir;
    pair.unitConfig.failDir = failDir;
    pair.unitConfig.ackLimit = 1;
    pair.unitConfig.ackTimer = 1;
    pair.start();
    const std::string src = pair.src("a.src");
    ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_1, Keep::DELETE, src.c_str(),
                                     pair.scratch.path("a.dst").c_str()),
              Fw::CmdResponse::OK);
    pair.steps(15);
    ASSERT_EQ(pair.unit->ev_TxFileTransferCompleted().size(), 1U);
    EXPECT_TRUE(fileExists(moveDir + "/a.src"));
    // a polled Class 2 file that no peer answers ends at the ACK limit and goes to fail_dir
    pair.link->filter = [](LinkDirection, Pdu&) { return false; };
    const std::string pollDir = pair.scratch.mkdir("poll");
    writeFile(pollDir + "/p", 300);
    ASSERT_EQ(pair.unit->pollCmd(1, 0, PEER_EID, Class::CLASS_2, 1, pollDir.c_str(), "/d"), Fw::CmdResponse::OK);
    for (U32 i = 0; (i < 60) && !fileExists(failDir + "/p"); i++) {
        pair.link->step();
    }
    EXPECT_TRUE(fileExists(failDir + "/p"));
    EXPECT_EQ(pair.unit->announced().size(), 0U);
}

TEST(FileAnnounce, PortMayBeLeftUnconnected) {
    // a topology wired for CfdpManager has no connection for it
    Pair pair;
    pair.unitConfig.connectFileAnnounce = false;
    pair.start();
    const std::string src = pair.src("a.src");
    const std::string dst = pair.scratch.path("a.dst");
    pair.peerSends(src, dst, Class::CLASS_2);
    pair.steps(30);
    EXPECT_EQ(pair.unit->ev_RxFileTransferCompleted().size(), 1U);
    EXPECT_TRUE(sameContent(src, dst));
    EXPECT_EQ(pair.unit->announced().size(), 0U);
}

// ----------------------------------------------------------------------
// Channels bound to a remote entity
// ----------------------------------------------------------------------

TEST(ChannelPeers, BindingIsPerChannel) {
    // the last channel bound, the others not
    const U8 last = NumChannels - 1;
    Pair pair;
    pair.unitConfig.boundPeers[last] = OTHER_EID;
    pair.start();
    const std::string src = pair.src("a.src");
    EXPECT_EQ(pair.unit->sendFileCmd(last, PEER_EID, Class::CLASS_1, Keep::KEEP, src.c_str(),
                                     pair.scratch.path("a.dst").c_str()),
              Fw::CmdResponse::VALIDATION_ERROR);
    ASSERT_EQ(pair.unit->ev_ChannelEntityMismatch().size(), 1U);
    EXPECT_EQ(pair.unit->ev_ChannelEntityMismatch().at(0).channelId, last);
    EXPECT_EQ(pair.unit->ev_ChannelEntityMismatch().at(0).boundEid, OTHER_EID);
    pair.peerSends(src, pair.scratch.path("b.dst"), Class::CLASS_1, last);
    pair.steps(10);
    ASSERT_GT(pair.unit->ev_RxBufferDropped().size(), 0U);
    for (U32 i = 0; i < pair.unit->ev_RxBufferDropped().size(); i++) {
        EXPECT_EQ(pair.unit->ev_RxBufferDropped().at(i).channelId, last);
        EXPECT_EQ(pair.unit->ev_RxBufferDropped().at(i).reason, CfRxDropReason::OTHER_ENTITY);
    }
    EXPECT_FALSE(fileExists(pair.scratch.path("b.dst")));
    if (NumChannels > 1) {
        // channel 0 is not bound
        pair.peerSends(src, pair.scratch.path("c.dst"), Class::CLASS_1, 0);
        const size_t dropped = pair.unit->ev_RxBufferDropped().size();
        pair.steps(15);
        EXPECT_EQ(pair.unit->ev_RxBufferDropped().size(), dropped);
        EXPECT_TRUE(sameContent(src, pair.scratch.path("c.dst")));
    }
}

TEST(ChannelPeers, BoundChannelRefusesASendToAnotherEntity) {
    Pair pair;
    pair.unitConfig.boundPeers[0] = PEER_EID;
    pair.start();
    const std::string src = pair.src("a.src");
    const std::string srcDir = pair.scratch.mkdir("s");
    const std::string dst = pair.scratch.path("a.dst");

    EXPECT_EQ(pair.unit->sendFileCmd(0, OTHER_EID, Class::CLASS_1, Keep::KEEP, src.c_str(), dst.c_str()),
              Fw::CmdResponse::VALIDATION_ERROR);
    EXPECT_EQ(pair.unit->playbackCmd(0, OTHER_EID, Class::CLASS_1, Keep::KEEP, srcDir.c_str(), "/d"),
              Fw::CmdResponse::VALIDATION_ERROR);
    EXPECT_EQ(pair.unit->pollCmd(0, 0, OTHER_EID, Class::CLASS_1, 1, srcDir.c_str(), "/d"),
              Fw::CmdResponse::VALIDATION_ERROR);
    ASSERT_EQ(pair.unit->ev_ChannelEntityMismatch().size(), 3U);
    for (U32 i = 0; i < 3; i++) {
        EXPECT_EQ(pair.unit->ev_ChannelEntityMismatch().at(i).channelId, 0U);
        EXPECT_EQ(pair.unit->ev_ChannelEntityMismatch().at(i).boundEid, PEER_EID);
        EXPECT_EQ(pair.unit->ev_ChannelEntityMismatch().at(i).destEid, OTHER_EID);
    }
    // nothing was queued, started or polled
    EXPECT_EQ(pair.unit->ev_TxFileQueued().size(), 0U);
    EXPECT_EQ(pair.unit->ev_PlaybackInitiated().size(), 0U);
    EXPECT_EQ(pair.unit->ev_PollDirInitiated().size(), 0U);
    pair.steps(5);
    EXPECT_EQ(pair.link->fromA.size(), 0U);

    // the bound entity on the bound channel, and any entity on a channel that is not bound
    EXPECT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_1, Keep::KEEP, src.c_str(), dst.c_str()),
              Fw::CmdResponse::OK);
    EXPECT_EQ(pair.unit->sendFileCmd(1, OTHER_EID, Class::CLASS_1, Keep::KEEP, src.c_str(), dst.c_str()),
              Fw::CmdResponse::OK);
    EXPECT_EQ(pair.unit->playbackCmd(0, PEER_EID, Class::CLASS_1, Keep::KEEP, srcDir.c_str(), "/d"),
              Fw::CmdResponse::OK);
    EXPECT_EQ(pair.unit->pollCmd(0, 0, PEER_EID, Class::CLASS_1, 1, srcDir.c_str(), "/d"), Fw::CmdResponse::OK);
    EXPECT_EQ(pair.unit->ev_ChannelEntityMismatch().size(), 3U);
    pair.steps(10);
    EXPECT_TRUE(sameContent(src, dst));
}

TEST(ChannelPeers, BoundChannelRefusesAFileInRequestForAnotherEntity) {
    Pair pair;
    pair.unitConfig.boundPeers[0] = PEER_EID;
    pair.start();
    const std::string src = pair.src("a.src");
    const std::string dst = pair.scratch.path("a.dst");
    // FileInDefaultDestEntityId is the bound entity
    EXPECT_EQ(pair.unit->fileIn(src.c_str(), dst.c_str()).get_status(), Svc::SendFileStatus::STATUS_OK);
    pair.steps(20);
    ASSERT_EQ(pair.unit->fileDone().size(), 1U);
    EXPECT_EQ(pair.unit->fileDone().at(0).resp.get_status(), Svc::SendFileStatus::STATUS_OK);
    // FileInDefaultKeep is DELETE: the source is gone
    EXPECT_TRUE(fileExists(dst));
    const std::string src2 = pair.src("b.src");

    ASSERT_EQ(pair.unit->setFileInDefaults(0, OTHER_EID, Class::CLASS_2, Keep::KEEP), Fw::CmdResponse::OK);
    EXPECT_EQ(pair.unit->fileIn(src2.c_str(), pair.scratch.path("b.dst").c_str()).get_status(),
              Svc::SendFileStatus::STATUS_OK);
    const FwSizeType pdusBefore = pair.link->fromA.size();
    pair.steps(5);
    ASSERT_EQ(pair.unit->fileDone().size(), 2U);
    EXPECT_EQ(pair.unit->fileDone().at(1).resp.get_status(), Svc::SendFileStatus::STATUS_INVALID);
    ASSERT_EQ(pair.unit->ev_ChannelEntityMismatch().size(), 1U);
    EXPECT_EQ(pair.unit->ev_ChannelEntityMismatch().at(0).destEid, OTHER_EID);
    EXPECT_EQ(pair.link->fromA.size(), pdusBefore);
}

TEST(ChannelPeers, BoundChannelDropsThePdusOfAnotherEntity) {
    Pair pair;
    pair.unitConfig.boundPeers[0] = OTHER_EID;
    pair.start();
    const std::string src = pair.src("a.src", 500);
    const std::string dst = pair.scratch.path("a.dst");
    pair.peerSends(src, dst, Class::CLASS_1);
    pair.steps(15);
    // Metadata, File Data and EOF of entity 100 on a channel bound to entity 101
    ASSERT_EQ(pair.unit->ev_RxBufferDropped().size(), 3U);
    for (U32 i = 0; i < 3; i++) {
        EXPECT_EQ(pair.unit->ev_RxBufferDropped().at(i).channelId, 0U);
        EXPECT_EQ(pair.unit->ev_RxBufferDropped().at(i).reason, CfRxDropReason::OTHER_ENTITY);
    }
    EXPECT_EQ(pair.unit->telemetry(0).get_queueRx(), 0U);
    EXPECT_FALSE(fileExists(dst));
    EXPECT_EQ(pair.unit->announced().size(), 0U);

    // on a channel that is not bound, and on the channel once it is bound to the sender
    pair.peerSends(src, pair.scratch.path("b.dst"), Class::CLASS_1, 1);
    ASSERT_EQ(pair.unit->setPeers({{0, PEER_EID}}), Fw::CmdResponse::OK);
    pair.peerSends(src, pair.scratch.path("c.dst"), Class::CLASS_1);
    pair.steps(15);
    EXPECT_EQ(pair.unit->ev_RxBufferDropped().size(), 3U);
    EXPECT_TRUE(sameContent(src, pair.scratch.path("b.dst")));
    EXPECT_TRUE(sameContent(src, pair.scratch.path("c.dst")));
}

TEST(ChannelPeers, BoundChannelDropsTheAnswersOfAnotherEntityToItsSend) {
    Pair pair;
    pair.unitConfig.boundPeers[0] = PEER_EID;
    pair.unitConfig.ackLimit = 2;
    pair.unitConfig.ackTimer = 1;
    pair.start();
    const std::string src = pair.src("a.src", 500);
    ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_2, Keep::KEEP, src.c_str(),
                                     pair.scratch.path("a.dst").c_str()),
              Fw::CmdResponse::OK);
    // the send starts: its first PDUs are sent, and not yet carried to the peer
    for (U32 i = 0; (i < 5) && pair.unit->outbox.empty(); i++) {
        pair.unit->cycle();
    }
    ASSERT_FALSE(pair.unit->outbox.empty());
    // the channel is bound to another entity before the peer answers: its ACK and FIN name entity 100
    // as their destination, the remote entity of a PDU of a file receiver
    ASSERT_EQ(pair.unit->setPeers({{0, OTHER_EID}}), Fw::CmdResponse::OK);
    pair.steps(20);
    ASSERT_GT(pair.link->fromB.size(), 0U);
    EXPECT_EQ(pair.unit->ev_RxBufferDropped().size(), pair.link->fromB.size());
    for (U32 i = 0; i < pair.unit->ev_RxBufferDropped().size(); i++) {
        EXPECT_EQ(pair.unit->ev_RxBufferDropped().at(i).reason, CfRxDropReason::OTHER_ENTITY);
    }
    // the send ends as one that was never answered
    EXPECT_EQ(pair.unit->ev_TxFileTransferCompleted().size(), 0U);
    EXPECT_EQ(pair.unit->ev_TxFileTransferFailed().size(), 1U);
}

TEST(ChannelPeers, BindingStopsThePollPlaybackAndWaitingSendToAnotherEntity) {
    // the first channel and the last, the other of the two staying unbound
    for (const U8 bound : {static_cast<U8>(0), static_cast<U8>(NumChannels - 1)}) {
        SCOPED_TRACE(static_cast<U32>(bound));
        const U8 free = (bound == 0) ? static_cast<U8>(NumChannels - 1) : static_cast<U8>(0);
        Pair pair;
        pair.start();
        const std::string src = pair.src("a.src");
        const std::string pollDir = pair.scratch.mkdir("poll");
        const std::string playDir = pair.scratch.mkdir("play");
        const std::string dstDir = pair.scratch.mkdir("dst");
        for (U32 i = 0; i < 6; i++) {
            writeFile(playDir + "/f" + std::to_string(i), 400);
        }
        // accepted while the channel is not bound; no cycle has run, so nothing has started
        ASSERT_EQ(pair.unit->pollCmd(bound, 0, PEER_EID, Class::CLASS_1, 1, pollDir.c_str(), dstDir.c_str()),
                  Fw::CmdResponse::OK);
        ASSERT_EQ(pair.unit->playbackCmd(bound, PEER_EID, Class::CLASS_1, Keep::KEEP, playDir.c_str(), dstDir.c_str()),
                  Fw::CmdResponse::OK);
        ASSERT_EQ(pair.unit->sendFileCmd(bound, PEER_EID, Class::CLASS_1, Keep::KEEP, src.c_str(),
                                         pair.scratch.path("a.dst").c_str()),
                  Fw::CmdResponse::OK);
        // a send on a channel that stays unbound goes on
        ASSERT_EQ(pair.unit->sendFileCmd(free, PEER_EID, Class::CLASS_1, Keep::KEEP, src.c_str(),
                                         pair.scratch.path("b.dst").c_str()),
                  Fw::CmdResponse::OK);
        ASSERT_EQ(pair.unit->setPeers({{bound, OTHER_EID}}), Fw::CmdResponse::OK);
        pair.steps(3);
        writeFile(pollDir + "/late", 400);
        pair.steps(12);

        // one event for the poll, one for the playback, one for the waiting send
        ASSERT_EQ(pair.unit->ev_ChannelEntityMismatch().size(), 3U);
        for (U32 i = 0; i < 3; i++) {
            EXPECT_EQ(pair.unit->ev_ChannelEntityMismatch().at(i).channelId, bound);
            EXPECT_EQ(pair.unit->ev_ChannelEntityMismatch().at(i).boundEid, OTHER_EID);
            EXPECT_EQ(pair.unit->ev_ChannelEntityMismatch().at(i).destEid, PEER_EID);
        }
        // nothing left the bound channel: every PDU sent is of the send of the other channel
        ASSERT_EQ(pair.unit->ev_TxFileTransferCompleted().size(), 1U);
        EXPECT_TRUE(sameContent(src, pair.scratch.path("b.dst")));
        EXPECT_FALSE(fileExists(pair.scratch.path("a.dst")));
        EXPECT_FALSE(fileExists(dstDir + "/late"));
        EXPECT_FALSE(fileExists(dstDir + "/f0"));
        EXPECT_EQ(pair.unit->telemetry(bound).get_sentPdu(), 0U);
        // the waiting send is reported once, as failed
        ASSERT_EQ(pair.unit->ev_TxFileTransferFailed().size(), 1U);
        EXPECT_TRUE(fileExists(pollDir + "/late"));

        // the poll slot and the playback slots are free again, and work once the binding allows the entity
        ASSERT_EQ(pair.unit->setPeers({{bound, PEER_EID}}), Fw::CmdResponse::OK);
        ASSERT_EQ(pair.unit->pollCmd(bound, 0, PEER_EID, Class::CLASS_1, 1, pollDir.c_str(), dstDir.c_str()),
                  Fw::CmdResponse::OK);
        for (U32 i = 0; i < MaxCommandedPlaybackDirectoriesPerChan; i++) {
            ASSERT_EQ(
                pair.unit->playbackCmd(bound, PEER_EID, Class::CLASS_1, Keep::KEEP, playDir.c_str(), dstDir.c_str()),
                Fw::CmdResponse::OK);
        }
        pair.steps(40);
        EXPECT_EQ(pair.unit->ev_ChannelEntityMismatch().size(), 3U);
        EXPECT_TRUE(fileExists(dstDir + "/late"));
        EXPECT_TRUE(fileExists(dstDir + "/f5"));
    }
}

TEST(ChannelPeers, BindingStopsAPlaybackInProgress) {
    // an entity that differs from the peer above its low 16 bits only
    const EntityId other = PEER_EID + 65536;
    Pair pair;
    pair.unitConfig.maxPdusPerCycle = 1;
    pair.start();
    const std::string playDir = pair.scratch.mkdir("play");
    const std::string dstDir = pair.scratch.mkdir("dst");
    const U32 files = 3 * NumTransactionsPerPlayback;
    for (U32 i = 0; i < files; i++) {
        writeFile(playDir + "/f" + std::to_string(i), 400);
    }
    ASSERT_EQ(pair.unit->playbackCmd(0, PEER_EID, Class::CLASS_1, Keep::KEEP, playDir.c_str(), dstDir.c_str()),
              Fw::CmdResponse::OK);
    // the engine has started the first files of the directory
    pair.steps(3);
    ASSERT_GT(pair.link->fromA.size(), 0U);
    ASSERT_EQ(pair.unit->setPeers({{0, other}}), Fw::CmdResponse::OK);
    pair.steps(60);
    // the playback, and each of its files that still waited
    ASSERT_GE(pair.unit->ev_ChannelEntityMismatch().size(), 1U);
    ASSERT_LE(pair.unit->ev_ChannelEntityMismatch().size(), 1U + NumTransactionsPerPlayback);
    for (U32 i = 0; i < pair.unit->ev_ChannelEntityMismatch().size(); i++) {
        EXPECT_EQ(pair.unit->ev_ChannelEntityMismatch().at(i).boundEid, other);
        EXPECT_EQ(pair.unit->ev_ChannelEntityMismatch().at(i).destEid, PEER_EID);
    }
    // only files the engine had started before the binding ended; the rest of the directory was not read
    const size_t ended = pair.unit->ev_TxFileTransferCompleted().size() + pair.unit->ev_TxFileTransferFailed().size();
    EXPECT_LE(ended, static_cast<size_t>(NumTransactionsPerPlayback));
    EXPECT_EQ(pair.unit->telemetry(0).get_queueTxActive(), 0U);
    const size_t sent = pair.link->fromA.size();
    pair.steps(10);
    EXPECT_EQ(pair.link->fromA.size(), sent);
    EXPECT_EQ(pair.unit->openDirectories(), 0U) << "the directory of the stopped playback is closed";

    // Each slot is free and starts clean: a playback of another directory sends its own files only
    ASSERT_EQ(pair.unit->setPeers({}), Fw::CmdResponse::OK);
    const std::string nextDir = pair.scratch.mkdir("next");
    const std::string nextDst = pair.scratch.mkdir("nextdst");
    writeFile(nextDir + "/g0", 400);
    pair.unit->clear();
    for (U32 i = 0; i < MaxCommandedPlaybackDirectoriesPerChan; i++) {
        ASSERT_EQ(pair.unit->playbackCmd(0, PEER_EID, Class::CLASS_1, Keep::KEEP, nextDir.c_str(), nextDst.c_str()),
                  Fw::CmdResponse::OK);
        pair.steps(30);
    }
    // not the entry name the stopped playback had read last, joined to the new directory
    EXPECT_EQ(pair.unit->ev_TxFileTransferFailed().size(), 0U);
    EXPECT_EQ(pair.unit->ev_TxFileTransferCompleted().size(),
              static_cast<size_t>(MaxCommandedPlaybackDirectoriesPerChan));
    EXPECT_EQ(countEntries(nextDst), 1U);
    EXPECT_TRUE(fileExists(nextDst + "/g0"));
}

TEST(ChannelPeers, BindingStopsASendMadeActiveThatHasSentNothing) {
    // The engine moves a send from the pending queue to the active one whether or not it can send. Why it
    // sends nothing: suspended, no buffer for its Metadata PDU, or a PDU budget of zero. A send of an
    // empty file is past its data sub-state before its Metadata PDU is sent.
    enum class Cause { SUSPENDED, NO_BUFFER, NO_BUDGET };
    for (const Cause cause : {Cause::SUSPENDED, Cause::NO_BUFFER, Cause::NO_BUDGET}) {
        for (const FwSizeType size : {static_cast<FwSizeType>(3000), static_cast<FwSizeType>(0)}) {
            for (const Class cfdpClass : {Class::CLASS_1, Class::CLASS_2}) {
                SCOPED_TRACE(static_cast<U32>(cause));
                SCOPED_TRACE(size);
                SCOPED_TRACE(static_cast<U32>(cfdpClass));
                Pair pair;
                if (cause == Cause::NO_BUDGET) {
                    pair.unitConfig.maxPdusPerCycle = 0;
                }
                pair.start();
                const std::string src = pair.src("a.src", size);
                const std::string dst = pair.scratch.path("a.dst");
                ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, cfdpClass, Keep::KEEP, src.c_str(), dst.c_str()),
                          Fw::CmdResponse::OK);
                const TransactionSeq seq = pair.unit->ev_TxFileQueued().at(0).transactionSeq;
                if (cause == Cause::SUSPENDED) {
                    ASSERT_EQ(pair.unit->suspendResumeCmd(0, seq, UNIT_EID, SuspendResume::SUSPEND),
                              Fw::CmdResponse::OK);
                }
                pair.unit->failAllocation = (cause == Cause::NO_BUFFER);
                pair.steps(3);
                ASSERT_EQ(pair.link->fromA.size(), 0U);
                ASSERT_EQ(pair.unit->telemetry(0).get_queueTxActive(), 1U);
                ASSERT_EQ(pair.unit->setPeers({{0, OTHER_EID}}), Fw::CmdResponse::OK);
                pair.unit->failAllocation = false;
                if (cause == Cause::NO_BUDGET) {
                    NodeConfig budget = pair.unitConfig;
                    budget.maxPdusPerCycle = 64;
                    ASSERT_EQ(pair.unit->setChannels(budget), Fw::CmdResponse::OK);
                }
                pair.steps(2);
                ASSERT_EQ(pair.unit->ev_ChannelEntityMismatch().size(), 1U);
                EXPECT_EQ(pair.unit->ev_ChannelEntityMismatch().at(0).destEid, PEER_EID);
                EXPECT_EQ(pair.unit->ev_TxFileTransferFailed().size(), 1U);
                if (cause == Cause::SUSPENDED) {
                    EXPECT_EQ(pair.unit->suspendResumeCmd(0, seq, UNIT_EID, SuspendResume::RESUME),
                              Fw::CmdResponse::EXECUTION_ERROR);
                }
                pair.steps(15);
                EXPECT_EQ(pair.link->fromA.size(), 0U);
                EXPECT_FALSE(fileExists(dst));
                EXPECT_EQ(pair.unit->ev_ChannelEntityMismatch().size(), 1U);
                EXPECT_EQ(pair.unit->ev_TxFileTransferCompleted().size(), 0U);
                EXPECT_EQ(pair.unit->telemetry(0).get_queueTxActive(), 0U);
                EXPECT_EQ(pair.unit->openFiles(), 0U);
            }
        }
    }
}

TEST(ChannelPeers, BindingLeavesASendThatHasOnlySentItsMetadataAndIsAskedForItAgain) {
    // An empty file: Metadata and EOF are sent, and a NAK asks for the Metadata again. The engine is
    // then in the state of a send that has sent nothing but for what the bridge recorded.
    Pair pair;
    pair.unitConfig.ackTimer = 30;
    pair.start();
    pair.link->filter = [](LinkDirection, Pdu&) { return false; };
    const std::string src = pair.src("a.src", 0);
    ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_2, Keep::KEEP, src.c_str(),
                                     pair.scratch.path("a.dst").c_str()),
              Fw::CmdResponse::OK);
    const TransactionSeq seq = pair.unit->ev_TxFileQueued().at(0).transactionSeq;
    pair.steps(4);
    ASSERT_EQ(pair.link->fromA.size(), 2U);
    // NAK of PEER_EID with scope 0 to 0 and the segment request 0 to 0, which asks for the Metadata
    Pdu nak;
    nak.channel = 0;
    nak.bytes = {0x28,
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
    pair.unit->failAllocation = true;
    pair.unit->receive(nak);
    pair.steps(2);
    ASSERT_EQ(pair.unit->setPeers({{0, OTHER_EID}}), Fw::CmdResponse::OK);
    pair.steps(3);
    EXPECT_EQ(pair.unit->ev_ChannelEntityMismatch().size(), 0U) << "it has sent PDUs: it is not stopped";
    EXPECT_EQ(pair.unit->ev_TxFileTransferFailed().size(), 0U);
    EXPECT_EQ(pair.unit->telemetry(0).get_queueTxActive(), 1U);
    pair.unit->failAllocation = false;
}

TEST(ChannelPeers, BindingLeavesASendThatHasSentAPduToGoOn) {
    Pair pair;
    pair.unitConfig.maxPdusPerCycle = 1;
    pair.start();
    const std::string src = pair.src("a.src");
    const std::string dst = pair.scratch.path("a.dst");
    ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_1, Keep::KEEP, src.c_str(), dst.c_str()),
              Fw::CmdResponse::OK);
    // its Metadata PDU is sent
    for (U32 i = 0; (i < 5) && pair.link->fromA.empty(); i++) {
        pair.link->step();
    }
    ASSERT_EQ(pair.link->fromA.size(), 1U);
    ASSERT_EQ(pair.unit->setPeers({{0, OTHER_EID}}), Fw::CmdResponse::OK);
    pair.steps(20);
    EXPECT_EQ(pair.unit->ev_ChannelEntityMismatch().size(), 0U);
    EXPECT_EQ(pair.unit->ev_TxFileTransferCompleted().size(), 1U);
    EXPECT_TRUE(sameContent(src, dst));
}

TEST(ChannelPeers, BindingAbandonsTheWaitingSendNotAReceptionWithItsNumbers) {
    Pair pair;
    pair.start();
    // the first PDU of the peer arrives, then nothing
    U32 passed = 0;
    pair.link->filter = [&passed](LinkDirection d, Pdu&) { return (d == LinkDirection::B_TO_A) && (passed++ == 0); };
    const std::string src = pair.src("a.src", 5000);
    pair.peerSends(src, pair.scratch.path("rx.dst"), Class::CLASS_2);
    pair.steps(3);
    // a reception with source entity PEER_EID and sequence number 1
    ASSERT_EQ(pair.unit->telemetry(0).get_queueRx(), 1U);
    // the unit takes the entity ID of the peer: its first send has the numbers of that reception
    ASSERT_EQ(pair.unit->setLocalEid(PEER_EID), Fw::CmdResponse::OK);
    pair.steps(1);
    const std::string tx = pair.src("tx.src", 500);
    ASSERT_EQ(pair.unit->sendFileCmd(0, OTHER_EID, Class::CLASS_1, Keep::KEEP, tx.c_str(),
                                     pair.scratch.path("tx.dst").c_str()),
              Fw::CmdResponse::OK);
    ASSERT_EQ(pair.unit->setPeers({{0, 55}}), Fw::CmdResponse::OK);
    const size_t before = pair.link->fromA.size();
    pair.steps(10);
    EXPECT_EQ(pair.link->fromA.size(), before) << "the send to the other entity did not start";
    EXPECT_EQ(pair.unit->ev_ChannelEntityMismatch().size(), 1U);
    EXPECT_EQ(pair.unit->ev_TxFileTransferFailed().size(), 1U);
    EXPECT_EQ(pair.unit->ev_RxFileTransferFailed().size(), 0U) << "the reception goes on";
}

TEST(ChannelPeers, BindingFreesThePlaybackSlotsOfAFrozenChannel) {
    // The engine does not visit the playbacks of a frozen channel
    for (const bool filesWait : {false, true}) {
        SCOPED_TRACE(filesWait);
        Pair pair;
        pair.start();
        const std::string playDir = pair.scratch.mkdir("play");
        for (U32 i = 0; i < 4; i++) {
            writeFile(playDir + "/f" + std::to_string(i), 100);
        }
        U32 expected = MaxCommandedPlaybackDirectoriesPerChan;
        if (filesWait) {
            // the first playback reads its directory to the end; its 4 files wait for a buffer
            pair.unit->failAllocation = true;
            ASSERT_EQ(pair.unit->playbackCmd(0, PEER_EID, Class::CLASS_1, Keep::KEEP, playDir.c_str(), "/d"),
                      Fw::CmdResponse::OK);
            pair.steps(1);
            ASSERT_EQ(pair.unit->openDirectories(), 0U);
            expected = 4 + (MaxCommandedPlaybackDirectoriesPerChan - 1);
        }
        ASSERT_EQ(pair.unit->flowCmd(0, Flow::FROZEN), Fw::CmdResponse::OK);
        for (U32 i = filesWait ? 1 : 0; i < MaxCommandedPlaybackDirectoriesPerChan; i++) {
            ASSERT_EQ(pair.unit->playbackCmd(0, PEER_EID, Class::CLASS_1, Keep::KEEP, playDir.c_str(), "/d"),
                      Fw::CmdResponse::OK);
        }
        ASSERT_EQ(pair.unit->setPeers({{0, OTHER_EID}}), Fw::CmdResponse::OK);
        pair.steps(3);
        EXPECT_EQ(pair.unit->ev_ChannelEntityMismatch().size(), static_cast<size_t>(expected));
        EXPECT_EQ(pair.unit->openDirectories(), 0U);
        EXPECT_EQ(pair.link->fromA.size(), 0U);
        // the slots are free while the channel is still frozen
        for (U32 i = 0; i < MaxCommandedPlaybackDirectoriesPerChan; i++) {
            EXPECT_EQ(pair.unit->playbackCmd(0, OTHER_EID, Class::CLASS_1, Keep::KEEP, playDir.c_str(), "/d"),
                      Fw::CmdResponse::OK);
        }
        pair.unit->failAllocation = false;
    }
}

TEST(ChannelPeers, DropReasonOfAPduThatFailsTwoChecksIsTheFirstOfTable4) {
    Pair pair;
    pair.unitConfig.boundPeers[0] = OTHER_EID;
    pair.start();
    pair.link->filter = [](LinkDirection, Pdu&) { return false; };
    pair.peerSends(pair.src("a.src"), pair.scratch.path("a.dst"));
    pair.steps(2);
    ASSERT_GE(pair.link->fromB.size(), 1U);
    // a Metadata PDU of a sender that names the unit as its source: not of the bound entity either
    Pdu forged = pair.link->fromB.at(0);
    ASSERT_EQ(PduField::directive(forged), PduField::METADATA);
    const size_t eidSize = static_cast<size_t>((forged.bytes.at(3) >> 4) & 0x7) + 1;
    for (size_t i = 0; i < eidSize; i++) {
        forged.bytes.at(4 + i) = static_cast<U8>(UNIT_EID >> (8 * (eidSize - 1 - i)));
    }
    pair.unit->clear();
    pair.unit->receive(forged);
    ASSERT_EQ(pair.unit->ev_RxBufferDropped().size(), 1U);
    EXPECT_EQ(pair.unit->ev_RxBufferDropped().at(0).reason, CfRxDropReason::SOURCE_IS_LOCAL);
    // of another entity only
    pair.unit->receive(pair.link->fromB.at(0));
    ASSERT_EQ(pair.unit->ev_RxBufferDropped().size(), 2U);
    EXPECT_EQ(pair.unit->ev_RxBufferDropped().at(1).reason, CfRxDropReason::OTHER_ENTITY);

    // A FIN for a send that waits, on a channel bound to another entity than the one it goes to. The
    // send was accepted on channel 1 while that channel was not bound; no cycle runs after the binding.
    const std::string src = pair.src("b.src");
    ASSERT_EQ(pair.unit->sendFileCmd(1, PEER_EID, Class::CLASS_2, Keep::KEEP, src.c_str(),
                                     pair.scratch.path("b.dst").c_str()),
              Fw::CmdResponse::OK);
    const TransactionSeq seq = pair.unit->ev_TxFileQueued().at(0).transactionSeq;
    ASSERT_EQ(pair.unit->setPeers({{0, OTHER_EID}, {1, OTHER_EID}}), Fw::CmdResponse::OK);
    Pdu finished;
    finished.channel = 1;
    // FIN of PEER_EID, a file receiver, for transaction `seq` of UNIT_EID
    finished.bytes = {
        0x28, 0x00, 0x02, 0x00, static_cast<U8>(UNIT_EID), static_cast<U8>(seq), static_cast<U8>(PEER_EID), 0x05, 0x02};
    pair.unit->receive(finished);
    ASSERT_EQ(pair.unit->ev_RxBufferDropped().size(), 3U);
    EXPECT_EQ(pair.unit->ev_RxBufferDropped().at(2).reason, CfRxDropReason::SEND_NOT_STARTED);
}

TEST(ChannelPeers, PduOfAReceptionInProgressIsOfItsEntityWhateverItsDirectionSays) {
    // The engine gives a PDU to the transaction it holds without reading its direction or destination
    for (const U8 channel : {static_cast<U8>(0), static_cast<U8>(NumChannels - 1)}) {
        SCOPED_TRACE(static_cast<U32>(channel));
        Pair pair;
        pair.peerConfig.maxPdusPerCycle = 1;
        pair.start();
        pair.link->filter = [](LinkDirection, Pdu&) { return false; };
        const std::string src = pair.src("a.src", 2500);
        const std::string dst = pair.scratch.path("a.dst");
        pair.peerSends(src, dst, Class::CLASS_1, channel);
        pair.steps(8);
        const std::vector<Pdu> pdus = pair.link->fromB;
        ASSERT_GE(pdus.size(), 4U);
        // the reception starts, then its channel is bound to another entity
        pair.unit->receive(pdus.at(0));
        ASSERT_EQ(pair.unit->setPeers({{channel, OTHER_EID}}), Fw::CmdResponse::OK);
        pair.unit->clear();
        for (size_t n = 1; n < pdus.size(); n++) {
            // marked as a PDU of a file receiver whose remote entity, the destination, is the bound one
            Pdu forged = pdus.at(n);
            const size_t eidSize = static_cast<size_t>((forged.bytes.at(3) >> 4) & 0x7) + 1;
            const size_t seqSize = static_cast<size_t>(forged.bytes.at(3) & 0x7) + 1;
            forged.bytes.at(0) |= 0x08;
            for (size_t i = 0; i < eidSize; i++) {
                forged.bytes.at(4 + eidSize + seqSize + i) = static_cast<U8>(OTHER_EID >> (8 * (eidSize - 1 - i)));
            }
            pair.unit->receive(forged);
        }
        pair.steps(20);
        ASSERT_EQ(pair.unit->ev_RxBufferDropped().size(), pdus.size() - 1);
        for (U32 i = 0; i < pair.unit->ev_RxBufferDropped().size(); i++) {
            EXPECT_EQ(pair.unit->ev_RxBufferDropped().at(i).reason, CfRxDropReason::OTHER_ENTITY);
            EXPECT_EQ(pair.unit->ev_RxBufferDropped().at(i).channelId, channel);
        }
        EXPECT_FALSE(fileExists(dst));
        EXPECT_EQ(pair.unit->announced().size(), 0U);
        EXPECT_EQ(pair.unit->ev_RxFileTransferCompleted().size(), 0U);
    }
}

TEST(ChannelPeers, PduForASendInProgressIsOfItsEntityWhateverItsDestinationSays) {
    Pair pair;
    pair.unitConfig.maxPdusPerCycle = 1;
    pair.start();
    pair.link->filter = [](LinkDirection, Pdu&) { return false; };
    const std::string src = pair.src("a.src", 5000);
    ASSERT_EQ(pair.unit->sendFileCmd(0, PEER_EID, Class::CLASS_2, Keep::KEEP, src.c_str(),
                                     pair.scratch.path("a.dst").c_str()),
              Fw::CmdResponse::OK);
    const TransactionSeq seq = pair.unit->ev_TxFileQueued().at(0).transactionSeq;
    pair.steps(4);
    ASSERT_GT(pair.link->fromA.size(), 0U);
    ASSERT_EQ(pair.unit->setPeers({{0, OTHER_EID}}), Fw::CmdResponse::OK);
    pair.unit->clear();
    // A FIN for that send, of a file receiver, that names the bound entity as its destination: the
    // send is with PEER_EID
    Pdu finished;
    finished.channel = 0;
    finished.bytes = {
        0x28, 0x00, 0x02, 0x00, static_cast<U8>(UNIT_EID), static_cast<U8>(seq), static_cast<U8>(OTHER_EID),
        0x05, 0x02};
    pair.unit->receive(finished);
    ASSERT_EQ(pair.unit->ev_RxBufferDropped().size(), 1U);
    EXPECT_EQ(pair.unit->ev_RxBufferDropped().at(0).reason, CfRxDropReason::OTHER_ENTITY);
    pair.steps(3);
    // the send was not ended by it
    EXPECT_EQ(pair.unit->ev_TxFileTransferCompleted().size(), 0U);
    EXPECT_EQ(pair.unit->ev_TxFileTransferFailed().size(), 0U);
    EXPECT_EQ(pair.unit->telemetry(0).get_queueTxActive(), 1U);

    // With no transaction held the remote entity is taken from the direction: a FIN, of a file receiver,
    // for an unknown transaction is of its destination entity
    pair.unit->clear();
    Pdu unknown = finished;
    unknown.bytes.at(5) = static_cast<U8>(seq + 50);
    pair.unit->receive(unknown);
    unknown.bytes.at(6) = static_cast<U8>(PEER_EID);
    pair.unit->receive(unknown);
    ASSERT_EQ(pair.unit->ev_RxBufferDropped().size(), 2U);
    EXPECT_EQ(pair.unit->ev_RxBufferDropped().at(0).reason, CfRxDropReason::NO_TRANSACTION);
    EXPECT_EQ(pair.unit->ev_RxBufferDropped().at(1).reason, CfRxDropReason::OTHER_ENTITY);
}

TEST(ChannelPeers, DefaultBindsNoChannel) {
    NodeConfig config;
    config.setChannelPeers = false;
    {
        Unit unit(config);
        const CfChannelPeers peers = unit.channelPeersParameter();
        for (U8 i = 0; i < NumChannels; i++) {
            EXPECT_EQ(peers[i].get_bound(), Fw::Enabled::DISABLED) << "channel " << static_cast<U32>(i);
        }
    }
    // with the default, any entity is sent to and received from, on every channel
    Pair pair;
    pair.unitConfig.setChannelPeers = false;
    pair.start();
    const std::string src = pair.src("a.src");
    for (U8 channel = 0; channel < NumChannels; channel++) {
        const std::string tag = std::to_string(channel);
        // a source of its own: the engine sends a file it has open once
        const std::string txSrc = pair.src("tx" + tag + ".src");
        EXPECT_EQ(pair.unit->sendFileCmd(channel, PEER_EID, Class::CLASS_1, Keep::KEEP, txSrc.c_str(),
                                         pair.scratch.path("tx" + tag).c_str()),
                  Fw::CmdResponse::OK);
        pair.peerSends(src, pair.scratch.path("rx" + tag), Class::CLASS_1, channel);
    }
    pair.steps(20);
    EXPECT_EQ(pair.unit->ev_ChannelEntityMismatch().size(), 0U);
    EXPECT_EQ(pair.unit->ev_RxBufferDropped().size(), 0U);
    for (U8 channel = 0; channel < NumChannels; channel++) {
        EXPECT_TRUE(sameContent(src, pair.scratch.path("tx" + std::to_string(channel))));
        EXPECT_TRUE(sameContent(src, pair.scratch.path("rx" + std::to_string(channel))));
    }
}

// ----------------------------------------------------------------------
// Parameter defaults
// ----------------------------------------------------------------------

TEST(ParameterDefaults, ChannelConfigDefaultEqualsCfdpManagers) {
    NodeConfig config;
    config.setChannelConfig = false;
    Unit unit(config);
    CfdpManagerTester old(config);
    const ChannelArrayParams mine = unit.channelConfigParameter();
    const ChannelArrayParams theirs = old.channelConfigParameter();
    for (U8 i = 0; i < NumChannels; i++) {
        EXPECT_EQ(mine[i], theirs[i]) << "channel " << static_cast<U32>(i);
    }
    // not the zero value of the type
    EXPECT_EQ(mine[0].get_ack_timer(), 2U);
    EXPECT_EQ(mine[NumChannels - 1].get_inactivity_timer(), 120U);
}

}  // namespace Cfdp
}  // namespace Ccsds
}  // namespace Svc

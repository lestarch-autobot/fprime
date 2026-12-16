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

// ----------------------------------------------------------------------
// Channels bound to a remote entity
// ----------------------------------------------------------------------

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

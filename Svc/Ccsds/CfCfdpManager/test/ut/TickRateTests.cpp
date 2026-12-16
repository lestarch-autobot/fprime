// ======================================================================
// \title  TickRateTests.cpp
// \brief  The run port at 1, 10 and 100 cycles a second (CFCFDP-047): times stay in seconds
// ======================================================================
#include <Fw/Types/MallocAllocator.hpp>
#include <Svc/Ccsds/CfCfdpManager/test/ut/Pair.hpp>
#include <memory>

namespace Svc {
namespace Ccsds {
namespace Cfdp {

namespace {

constexpr EntityId A_EID = 42;
constexpr EntityId B_EID = 43;

//! Two CfCfdpManager instances on one link, both run at the same rate
struct Two {
    ScratchDir scratch;
    NodeConfig configA;
    NodeConfig configB;
    std::unique_ptr<Unit> a;
    std::unique_ptr<Unit> b;
    std::unique_ptr<Link> link;

    explicit Two(U32 ticksPerSecond) {
        configA.localEid = A_EID;
        configA.tmpDir = scratch.mkdir("a_tmp");
        configA.ticksPerSecond = ticksPerSecond;
        configB.localEid = B_EID;
        configB.tmpDir = scratch.mkdir("b_tmp");
        configB.ticksPerSecond = ticksPerSecond;
    }

    void start() {
        a.reset(new Unit(configA));
        b.reset(new Unit(configB));
        link.reset(new Link(*a, *b));
    }

    std::string src(const std::string& name, FwSizeType size = 3000) {
        const std::string path = scratch.path(name);
        writeFile(path, size);
        return path;
    }
};

//! Steps on which A emitted a PDU with the given directive
std::vector<U32> stepsOf(const std::vector<Pdu>& pdus, U8 directive) {
    std::vector<U32> steps;
    for (const Pdu& pdu : pdus) {
        if (!PduField::isFileData(pdu) && (PduField::directive(pdu) == directive)) {
            steps.push_back(pdu.step);
        }
    }
    return steps;
}

class TickRate : public ::testing::TestWithParam<U32> {};

}  // namespace

// Each time below is a number of seconds times the rate, plus a number of cycles that does not depend
// on the rate: the cycles the engine takes for its own steps. A wrong rate in the engine changes the
// first term, so the equalities hold at one rate only by the right conversion.

TEST_P(TickRate, TransfersCompleteInBothClassesAndDirections) {
    const U32 rate = GetParam();
    Two two(rate);
    two.start();
    struct Case {
        Unit* sender;
        EntityId dest;
        Class cfdpClass;
        const char* name;
    };
    const Case cases[] = {{two.a.get(), B_EID, Class::CLASS_1, "ab1"},
                          {two.a.get(), B_EID, Class::CLASS_2, "ab2"},
                          {two.b.get(), A_EID, Class::CLASS_1, "ba1"},
                          {two.b.get(), A_EID, Class::CLASS_2, "ba2"}};
    for (const Case& c : cases) {
        const std::string src = two.src(std::string(c.name) + ".src", 5000);
        ASSERT_EQ(c.sender->sendFileCmd(0, c.dest, c.cfdpClass, Keep::KEEP, src.c_str(),
                                        two.scratch.path(std::string(c.name) + ".dst").c_str()),
                  Fw::CmdResponse::OK);
    }
    // the transfers take a number of cycles, not of seconds: no timer runs out in a transfer without loss
    for (U32 i = 0; i < 40; i++) {
        two.link->step();
    }
    for (const Case& c : cases) {
        EXPECT_TRUE(
            sameContent(two.scratch.path(std::string(c.name) + ".src"), two.scratch.path(std::string(c.name) + ".dst")))
            << c.name;
    }
    EXPECT_EQ(two.a->ev_TxFileTransferCompleted().size(), 2U);
    EXPECT_EQ(two.b->ev_TxFileTransferCompleted().size(), 2U);
    EXPECT_EQ(two.a->ev_RxFileTransferCompleted().size(), 2U);
    EXPECT_EQ(two.b->ev_RxFileTransferCompleted().size(), 2U);
    EXPECT_EQ(two.a->ev_TxFileTransferFailed().size() + two.a->ev_RxFileTransferFailed().size(), 0U);
    EXPECT_EQ(two.b->ev_TxFileTransferFailed().size() + two.b->ev_RxFileTransferFailed().size(), 0U);
}

TEST_P(TickRate, AckTimerIsInSeconds) {
    const U32 rate = GetParam();
    Two two(rate);
    two.configA.ackTimer = 2;
    two.configA.ackLimit = 3;
    two.start();
    // A is not heard: its EOF is never acknowledged
    two.link->filter = [](LinkDirection d, Pdu&) { return d != LinkDirection::A_TO_B; };
    const std::string src = two.src("a.src", 500);
    ASSERT_EQ(two.a->sendFileCmd(0, B_EID, Class::CLASS_2, Keep::KEEP, src.c_str(), two.scratch.path("a.dst").c_str()),
              Fw::CmdResponse::OK);
    for (U32 i = 0; (i < ((10 * rate) + 20)) && (two.a->ev_TxFileTransferFailed().size() == 0); i++) {
        two.link->step();
    }
    ASSERT_EQ(two.a->ev_TxFileTransferFailed().size(), 1U);
    const std::vector<U32> eofs = stepsOf(two.link->fromA, PduField::EOF_PDU);
    ASSERT_EQ(eofs.size(), 1U + two.configA.ackLimit);
    for (size_t i = 1; i < eofs.size(); i++) {
        // the timer of 2 seconds, and the cycle that sends the EOF again
        EXPECT_EQ(eofs[i] - eofs[i - 1], (2 * rate) + 1) << "EOF " << i;
    }
}

TEST_P(TickRate, InactivityTimerIsInSeconds) {
    const U32 rate = GetParam();
    Two two(rate);
    two.configB.inactivityTimer = 3;
    two.start();
    // only the Metadata PDU arrives
    U32 passed = 0;
    two.link->filter = [&passed](LinkDirection d, Pdu&) { return (d == LinkDirection::A_TO_B) && (passed++ == 0); };
    const std::string src = two.src("a.src", 5000);
    ASSERT_EQ(two.a->sendFileCmd(0, B_EID, Class::CLASS_2, Keep::KEEP, src.c_str(), two.scratch.path("a.dst").c_str()),
              Fw::CmdResponse::OK);
    U32 steps = 0;
    for (; (steps < ((5 * rate) + 20)) && (two.b->ev_RxFileTransferFailed().size() == 0); steps++) {
        two.link->step();
    }
    ASSERT_EQ(two.b->ev_RxFileTransferFailed().size(), 1U);
    ASSERT_EQ(two.link->fromA.at(0).step, 1U);
    // 3 seconds after the Metadata PDU, and the cycles the engine takes to end the reception
    EXPECT_EQ(steps, (3 * rate) + 5);
}

TEST_P(TickRate, FinishedReceptionIsHeldTwiceTheAckTimerInSeconds) {
    const U32 rate = GetParam();
    Two two(rate);
    two.configB.ackTimer = 2;
    two.start();
    const std::string src = two.src("a.src", 500);
    const std::string dst = two.scratch.path("a.dst");
    ASSERT_EQ(two.a->sendFileCmd(0, B_EID, Class::CLASS_1, Keep::KEEP, src.c_str(), dst.c_str()), Fw::CmdResponse::OK);
    U32 stored = 0;
    U32 freed = 0;
    bool held = false;
    for (U32 step = 1; (step <= ((6 * rate) + 20)) && (freed == 0); step++) {
        two.link->step();
        if ((stored == 0) && fileExists(dst)) {
            stored = step;
        }
        const U32 receptions = two.b->telemetry(0).get_queueRx();
        held = held || (receptions > 0);
        if (held && (receptions == 0)) {
            freed = step;
        }
    }
    const std::vector<U32> eofs = stepsOf(two.link->fromA, PduField::EOF_PDU);
    ASSERT_EQ(eofs.size(), 1U);
    // the engine stores the file in the same number of cycles at any rate
    EXPECT_EQ(stored - eofs[0], 6U);
    // and frees the reception 2 * ack_timer seconds after it ended (SDD section 7: 2 * ack_timer seconds
    // and the cycles of the engine's steps)
    EXPECT_EQ(freed - eofs[0], (4 * rate) + 7);
    EXPECT_TRUE(sameContent(src, dst));
}

TEST_P(TickRate, PollIntervalIsInSeconds) {
    const U32 rate = GetParam();
    Two two(rate);
    two.start();
    const std::string dir = two.scratch.mkdir("poll");
    writeFile(dir + "/f1", 100);
    ASSERT_EQ(two.a->pollCmd(0, 0, B_EID, Class::CLASS_1, 2, dir.c_str(), two.scratch.mkdir("out").c_str()),
              Fw::CmdResponse::OK);
    bool added = false;
    for (U32 i = 0; (i < ((6 * rate) + 30)) && (stepsOf(two.link->fromA, PduField::METADATA).size() < 2); i++) {
        two.link->step();
        if (!added && (stepsOf(two.link->fromA, PduField::METADATA).size() == 1)) {
            // found by the poll after the one that sent the first file
            writeFile(dir + "/f2", 100);
            added = true;
        }
    }
    const std::vector<U32> metadata = stepsOf(two.link->fromA, PduField::METADATA);
    ASSERT_EQ(metadata.size(), 2U);
    // the first poll is one interval of 2 seconds after the command, the next one interval after the
    // directory of the first was closed
    EXPECT_EQ(metadata[0], (2 * rate) + 4);
    EXPECT_EQ(metadata[1] - metadata[0], (2 * rate) + 8);
}

TEST_P(TickRate, Class1FilesAtOneASecondAreStored) {
    const U32 rate = GetParam();
    Two two(rate);
    two.configB.ackTimer = 2;
    two.start();
    const U32 files = 20;
    const std::string src = two.src("a.src", 300);
    for (U32 i = 0; i < files; i++) {
        ASSERT_EQ(two.a->sendFileCmd(0, B_EID, Class::CLASS_1, Keep::KEEP, src.c_str(),
                                     two.scratch.path("f" + std::to_string(i)).c_str()),
                  Fw::CmdResponse::OK);
        for (U32 step = 0; step < rate; step++) {
            two.link->step();
        }
        // the histories of the testers hold 1000 entries, and telemetry is written every cycle
        two.a->clear();
        two.b->clear();
    }
    for (U32 step = 0; step < ((5 * rate) + 20); step++) {
        two.link->step();
    }
    U32 stored = 0;
    for (U32 i = 0; i < files; i++) {
        stored += sameContent(src, two.scratch.path("f" + std::to_string(i))) ? 1 : 0;
    }
    // A reception holds one of the MaxSimultaneousRx (5) places for 2 * ack_timer seconds and 6 cycles:
    // 10 seconds at one cycle a second, where one file a second fills the places and files are lost,
    // and 4.6 and 4.06 seconds at 10 and 100, where it does not (SDD section 7)
    if (rate == 1) {
        EXPECT_LT(stored, files);
    } else {
        EXPECT_EQ(stored, files);
    }
}

INSTANTIATE_TEST_SUITE_P(Rates, TickRate, ::testing::Values(1U, 10U, 100U));

// The engine counts a timer in 32 bits of cycles: seconds that do not fit are limited, not wrapped
TEST(TickRateLimits, TimerLongerThanTheEngineCountsIsLimited) {
    const U32 rate = 100;
    Two two(rate);
    // times the rate this is 4 cycles more than 2^32: unlimited, the timer would run out after 4 cycles
    two.configA.ackTimer = 42949673;
    two.configA.ackLimit = 3;
    two.start();
    two.link->filter = [](LinkDirection d, Pdu&) { return d != LinkDirection::A_TO_B; };
    const std::string src = two.src("a.src", 500);
    ASSERT_EQ(two.a->sendFileCmd(0, B_EID, Class::CLASS_2, Keep::KEEP, src.c_str(), two.scratch.path("a.dst").c_str()),
              Fw::CmdResponse::OK);
    for (U32 i = 0; i < 300; i++) {
        two.link->step();
    }
    EXPECT_EQ(stepsOf(two.link->fromA, PduField::EOF_PDU).size(), 1U) << "the EOF is not sent again";
    EXPECT_EQ(two.a->ev_TxFileTransferFailed().size(), 0U);
}

TEST(TickRateLimits, AckTimerIsLimitedToHalfSoThatTheHoldOfTwiceItFits) {
    const U32 rate = 100;
    Two two(rate);
    // fits the count itself; twice it, the hold of a finished transaction, is 104 cycles more than 2^32
    two.configA.ackTimer = 21474837;
    two.start();
    const std::string src = two.src("a.src", 500);
    ASSERT_EQ(two.b->sendFileCmd(0, A_EID, Class::CLASS_1, Keep::KEEP, src.c_str(), two.scratch.path("a.dst").c_str()),
              Fw::CmdResponse::OK);
    for (U32 i = 0; i < 400; i++) {
        two.link->step();
    }
    ASSERT_EQ(two.a->ev_RxFileTransferCompleted().size(), 1U);
    EXPECT_EQ(two.a->telemetry(0).get_queueRx(), 1U) << "the finished reception is still held after 104 cycles";
}

TEST(TickRateLimits, InactivityTimerLongerThanTheEngineCountsIsLimited) {
    const U32 rate = 100;
    Two two(rate);
    // times the rate this is 4 cycles more than 2^32
    two.configA.inactivityTimer = 42949673;
    two.start();
    // the Metadata PDU arrives, then nothing
    two.link->filter = [](LinkDirection d, Pdu& pdu) {
        return (d == LinkDirection::A_TO_B) ||
               (!PduField::isFileData(pdu) && (PduField::directive(pdu) == PduField::METADATA));
    };
    const std::string src = two.src("a.src", 500);
    ASSERT_EQ(two.b->sendFileCmd(0, A_EID, Class::CLASS_2, Keep::KEEP, src.c_str(), two.scratch.path("a.dst").c_str()),
              Fw::CmdResponse::OK);
    for (U32 i = 0; i < 300; i++) {
        two.link->step();
    }
    EXPECT_EQ(two.a->telemetry(0).get_queueRx(), 1U);
    EXPECT_EQ(two.a->ev_RxFileTransferFailed().size(), 0U) << "the reception does not time out after 4 cycles";
}

TEST(TickRateLimits, PollIntervalLongerThanTheEngineCountsIsLimited) {
    const U32 rate = 100;
    Two two(rate);
    two.start();
    const std::string dir = two.scratch.mkdir("poll");
    writeFile(dir + "/f1", 100);
    ASSERT_EQ(two.a->pollCmd(0, 0, B_EID, Class::CLASS_1, 42949673, dir.c_str(), two.scratch.mkdir("out").c_str()),
              Fw::CmdResponse::OK);
    for (U32 i = 0; i < 300; i++) {
        two.link->step();
    }
    EXPECT_EQ(two.link->fromA.size(), 0U) << "the directory is not polled after 4 cycles";
}

TEST(TickRateLimits, RateOfZeroAsserts) {
    EXPECT_DEATH(
        {
            Fw::MallocAllocator allocator;
            CfCfdpManager component("noRate");
            component.init(10, 8);
            component.configure(allocator, 2, 0, 0);
        },
        "CfCfdpManager\\.cpp:[0-9]+");
}

}  // namespace Cfdp
}  // namespace Ccsds
}  // namespace Svc

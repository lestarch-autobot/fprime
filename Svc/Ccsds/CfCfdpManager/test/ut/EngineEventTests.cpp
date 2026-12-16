// ======================================================================
// \title  EngineEventTests.cpp
// \brief  Engine events raised as typed F Prime events (CFCFDP-051): the reading of the engine's
//         argument list, the fallback to a text event, and events the engine raises in a transfer.
//         EngineEventCases.cpp, generated, has one test per engine event.
// ======================================================================
#include <Svc/Ccsds/CfCfdpManager/EngineEventArgs.hpp>
#include <Svc/Ccsds/CfCfdpManager/FppConstantsAc.hpp>
#include <Svc/Ccsds/CfCfdpManager/test/ut/Pair.hpp>
#include <cstdarg>
#include <limits>

namespace Svc {
namespace Ccsds {
namespace Cfdp {

namespace {

//! parse() on the arguments given
bool parseArgs(EngineEventArgs& args, const char* spec, ...) {
    va_list list;
    va_start(list, spec);
    const bool parsed = args.parse(spec, list);
    va_end(list);
    return parsed;
}

}  // namespace

TEST(EngineEventArgs, ReadsEachConversionTheEngineUses) {
    EngineEventArgs args;
    ASSERT_TRUE(parseArgs(args, "a %d b %u c %x d %ld e %lu f %lx g %08lx h %02x i", -5, 6U, 0xABU,
                          std::numeric_limits<long>::min(), std::numeric_limits<unsigned long>::max(), 0x1234UL,
                          0xFFFFFFFFUL, 0x7FU));
    ASSERT_EQ(args.count(), EngineEventArgs::MAX_ARGS);
    EXPECT_EQ(args.integer(0), -5);
    EXPECT_EQ(args.integer(1), 6);
    EXPECT_EQ(args.integer(2), 0xAB);
    EXPECT_EQ(args.integer(3), static_cast<I64>(std::numeric_limits<long>::min()));
    EXPECT_EQ(static_cast<U64>(args.integer(4)), static_cast<U64>(std::numeric_limits<unsigned long>::max()));
    EXPECT_EQ(args.integer(5), 0x1234);
    EXPECT_EQ(args.integer(6), 0xFFFFFFFFLL);
    EXPECT_EQ(args.integer(7), 0x7F);
    // a second reading starts again
    ASSERT_TRUE(parseArgs(args, "%d", 9));
    ASSERT_EQ(args.count(), 1U);
    EXPECT_EQ(args.integer(0), 9);
}

TEST(EngineEventArgs, ReadsStringsWithAndWithoutPrecision) {
    EngineEventArgs args;
    ASSERT_TRUE(
        parseArgs(args, "%s|%.*s|%.*s|%s", "whole", 2, "cut", -1, "negative", static_cast<const char*>(nullptr)));
    ASSERT_EQ(args.count(), 4U);
    EXPECT_STREQ(args.text(0).toChar(), "whole");
    EXPECT_STREQ(args.text(1).toChar(), "cu");
    EXPECT_STREQ(args.text(2).toChar(), "") << "a negative precision takes nothing";
    EXPECT_STREQ(args.text(3).toChar(), "") << "a null string is empty";
}

TEST(EngineEventArgs, StringIsCutAndMadePrintable) {
    const std::string longText(300, 'y');
    EngineEventArgs args;
    ASSERT_TRUE(parseArgs(args, "%s %s", longText.c_str(), "a\x01\x7f\xc3 ~b"));
    EXPECT_EQ(std::string(args.text(0).toChar()), longText.substr(0, EngineEventArgs::MAX_TEXT_SIZE));
    EXPECT_STREQ(args.text(1).toChar(), "a??? ~b");
}

TEST(EngineEventArgs, RefusesWhatItDoesNotRead) {
    EngineEventArgs args;
    // conversions the engine does not use
    EXPECT_FALSE(parseArgs(args, "%f", 1.0));
    EXPECT_FALSE(parseArgs(args, "%c", 'a'));
    EXPECT_FALSE(parseArgs(args, "100%%"));
    EXPECT_FALSE(parseArgs(args, "%ls", L"wide"));
    EXPECT_FALSE(parseArgs(args, "%.*d", 3, 4));
    EXPECT_FALSE(parseArgs(args, "%lld", 1LL));
    EXPECT_FALSE(parseArgs(args, "ends in %"));
    // one argument more than it holds
    EXPECT_FALSE(parseArgs(args, "%d%d%d%d%d%d%d%d%d", 1, 2, 3, 4, 5, 6, 7, 8, 9));
    // a text that does not end within MAX_SPEC_SIZE
    const std::string longSpec(EngineEventArgs::MAX_SPEC_SIZE, 'z');
    EXPECT_FALSE(parseArgs(args, longSpec.c_str()));
    const std::string fits(EngineEventArgs::MAX_SPEC_SIZE - 1, 'z');
    EXPECT_TRUE(parseArgs(args, fits.c_str()));
    EXPECT_EQ(args.count(), 0U);
}

TEST(EngineEventArgs, AccessorsAssertOnTheWrongKindAndIndex) {
    EngineEventArgs args;
    ASSERT_TRUE(parseArgs(args, "%d %s", 1, "s"));
    EXPECT_DEATH(static_cast<void>(args.integer(1)), "EngineEventArgs\\.cpp:[0-9]+");
    EXPECT_DEATH(static_cast<void>(args.text(0)), "EngineEventArgs\\.cpp:[0-9]+");
    EXPECT_DEATH(static_cast<void>(args.integer(2)), "EngineEventArgs\\.cpp:[0-9]+");
    EXPECT_DEATH(static_cast<void>(args.text(2)), "EngineEventArgs\\.cpp:[0-9]+");
}

// ----------------------------------------------------------------------
// The choice between the typed event and the text event
// ----------------------------------------------------------------------

TEST(EngineEvents, KnownIdentifierWithAnotherTextIsForwardedAsText) {
    // The text says what the arguments are: an identifier raised with a text other than the one the
    // typed event was generated from is not read as that event
    Unit unit{NodeConfig()};
    unit.clear();
    // CF_CFDP_R_CRC_ERR_EID with a text of another tag
    unit.raiseEngineEvent(74U, 3U, "CF R%d(%lu:%lu): CRC mismatch, file %s", 2, 100UL, 7UL, "f");
    EXPECT_EQ(unit.ev_CfCfdpRCrcErr().size(), 0U);
    ASSERT_EQ(unit.ev_EngineError().size(), 1U);
    EXPECT_EQ(unit.ev_EngineError().at(0).cfEventId, 74U);
    EXPECT_STREQ(unit.ev_EngineError().at(0).message.toChar(), "CF R2(100:7): CRC mismatch, file f");
}

TEST(EngineEvents, UnknownIdentifierIsForwardedAsTextBySeverity) {
    Unit unit{NodeConfig()};
    unit.clear();
    unit.raiseEngineEvent(999U, 1U, "debug %d", 1);
    unit.raiseEngineEvent(999U, 2U, "information %d", 2);
    unit.raiseEngineEvent(999U, 3U, "error %d", 3);
    ASSERT_EQ(unit.ev_EngineDebug().size(), 1U);
    EXPECT_STREQ(unit.ev_EngineDebug().at(0).message.toChar(), "debug 1");
    ASSERT_EQ(unit.ev_EngineInfo().size(), 1U);
    EXPECT_STREQ(unit.ev_EngineInfo().at(0).message.toChar(), "information 2");
    ASSERT_EQ(unit.ev_EngineError().size(), 1U);
    EXPECT_STREQ(unit.ev_EngineError().at(0).message.toChar(), "error 3");
}

TEST(EngineEvents, TypedEventsCountAgainstTheBudgetOfACycle) {
    Unit unit{NodeConfig()};
    unit.cycle();
    unit.clear();
    for (U32 i = 0; i < EngineEventsPerCycle + 3; i++) {
        unit.raiseEngineEvent(74U, 3U, "CF R%d(%lu:%lu): CRC mismatch for R trans. got 0x%08lx expected 0x%08lx", 2,
                              100UL, static_cast<unsigned long>(i), 1UL, 2UL);
    }
    EXPECT_EQ(unit.ev_CfCfdpRCrcErr().size(), static_cast<size_t>(EngineEventsPerCycle));
    unit.cycle();
    ASSERT_EQ(unit.ev_EngineEventsSuppressed().size(), 1U);
    EXPECT_EQ(unit.ev_EngineEventsSuppressed().at(0).count, 3U);
}

// ----------------------------------------------------------------------
// Events the engine raises itself
// ----------------------------------------------------------------------

TEST(EngineEvents, AReceptionRaisesTheTypedEventsOfTheEngine) {
    Pair pair;
    pair.start();
    const std::string src = pair.src("a.src");
    const std::string dst = pair.scratch.path("a.dst");
    pair.peerSends(src, dst, Class::CLASS_2);
    pair.steps(30);
    ASSERT_TRUE(sameContent(src, dst));
    // Metadata received, the temporary file, and the file kept under its destination
    ASSERT_EQ(pair.unit->ev_CfPduMdRecvdInf().size(), 1U);
    EXPECT_EQ(pair.unit->ev_CfPduMdRecvdInf().at(0).cfdpClass, 2U);
    EXPECT_EQ(pair.unit->ev_CfPduMdRecvdInf().at(0).srcEid, PEER_EID);
    EXPECT_EQ(pair.unit->ev_CfPduMdRecvdInf().at(0).seqNum, 1U);
    EXPECT_STREQ(pair.unit->ev_CfPduMdRecvdInf().at(0).srcFile.toChar(), src.c_str());
    EXPECT_STREQ(pair.unit->ev_CfPduMdRecvdInf().at(0).destFile.toChar(), dst.c_str());
    ASSERT_EQ(pair.unit->ev_CfCfdpRFileRetained().size(), 1U);
    EXPECT_STREQ(pair.unit->ev_CfCfdpRFileRetained().at(0).moveDest.toChar(), dst.c_str());
    // every event of the engine in this transfer has a typed event
    EXPECT_EQ(pair.unit->textEngineEvents(), 0U);
}

TEST(EngineEvents, AChecksumFailureRaisesItsTypedEventWithBothChecksums) {
    Pair pair;
    pair.start();
    // one octet of the first File Data PDU is changed on the link
    bool changed = false;
    pair.link->filter = [&changed](LinkDirection direction, Pdu& pdu) {
        if ((direction == LinkDirection::B_TO_A) && PduField::isFileData(pdu) && !changed) {
            pdu.bytes.back() ^= 0xFF;
            changed = true;
        }
        return true;
    };
    pair.peerSends(pair.src("a.src"), pair.scratch.path("a.dst"), Class::CLASS_1);
    pair.steps(30);
    ASSERT_TRUE(changed);
    ASSERT_EQ(pair.unit->ev_CfCfdpRCrcErr().size(), 1U);
    EXPECT_EQ(pair.unit->ev_CfCfdpRCrcErr().at(0).cfdpClass, 1U);
    EXPECT_EQ(pair.unit->ev_CfCfdpRCrcErr().at(0).srcEid, PEER_EID);
    EXPECT_NE(pair.unit->ev_CfCfdpRCrcErr().at(0).eofCrc, pair.unit->ev_CfCfdpRCrcErr().at(0).computedCrc);
    EXPECT_EQ(pair.unit->textEngineEvents(), 0U);
}

}  // namespace Cfdp
}  // namespace Ccsds
}  // namespace Svc

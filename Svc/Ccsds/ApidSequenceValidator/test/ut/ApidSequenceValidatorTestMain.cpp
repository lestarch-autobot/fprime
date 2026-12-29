// ======================================================================
// \title  ApidSequenceValidatorTestMain.cpp
// \brief  cpp file for ApidSequenceValidator component test main function
// ======================================================================

#include "Fw/Test/UnitTest.hpp"
#include "STest/Random/Random.hpp"
#include "Svc/Ccsds/ApidSequenceValidator/test/ut/ApidSequenceValidatorTester.hpp"
#include "Svc/Ccsds/Utils/SequenceCount.hpp"

using Svc::Ccsds::ApidSequenceValidatorTester;

TEST(ApidSequenceValidator, FirstCountAccepted) {
    REQUIREMENT("REQ-ApidSequenceValidator-002");
    ApidSequenceValidatorTester tester;
    tester.testFirstCountAccepted();
}

TEST(ApidSequenceValidator, InOrderCounts) {
    REQUIREMENT("REQ-ApidSequenceValidator-003");
    REQUIREMENT("REQ-ApidSequenceValidator-004");
    ApidSequenceValidatorTester tester;
    tester.testInOrderCounts();
}

TEST(ApidSequenceValidator, WrapAt16384) {
    REQUIREMENT("REQ-ApidSequenceValidator-004");
    ApidSequenceValidatorTester tester;
    tester.testWrapAt16384();
}

TEST(ApidSequenceValidator, MismatchEvent) {
    REQUIREMENT("REQ-ApidSequenceValidator-004");
    REQUIREMENT("REQ-ApidSequenceValidator-005");
    ApidSequenceValidatorTester tester;
    tester.testMismatchEvent();
}

TEST(ApidSequenceValidator, EventThrottle) {
    REQUIREMENT("REQ-ApidSequenceValidator-006");
    ApidSequenceValidatorTester tester;
    tester.testEventThrottle();
}

TEST(ApidSequenceValidator, ThrottleClearedByMatch) {
    REQUIREMENT("REQ-ApidSequenceValidator-006");
    ApidSequenceValidatorTester tester;
    tester.testThrottleClearedByMatch();
}

TEST(ApidSequenceValidator, ReportingCommand) {
    REQUIREMENT("REQ-ApidSequenceValidator-015");
    REQUIREMENT("REQ-ApidSequenceValidator-017");
    REQUIREMENT("REQ-ApidSequenceValidator-018");
    REQUIREMENT("REQ-ApidSequenceValidator-019");
    ApidSequenceValidatorTester tester;
    tester.testReportingCommand();
}

TEST(ApidSequenceValidator, ReportingDisabled) {
    REQUIREMENT("REQ-ApidSequenceValidator-015");
    REQUIREMENT("REQ-ApidSequenceValidator-016");
    ApidSequenceValidatorTester tester;
    tester.testReportingDisabled();
}

TEST(ApidSequenceValidator, ApidIndependence) {
    REQUIREMENT("REQ-ApidSequenceValidator-001");
    REQUIREMENT("REQ-ApidSequenceValidator-007");
    ApidSequenceValidatorTester tester;
    tester.testApidIndependence();
}

TEST(ApidSequenceValidator, LowFourteenBits) {
    REQUIREMENT("REQ-ApidSequenceValidator-008");
    ApidSequenceValidatorTester tester;
    tester.testLowFourteenBits();
}

TEST(ApidSequenceValidator, IgnoredApids) {
    REQUIREMENT("REQ-ApidSequenceValidator-009");
    ApidSequenceValidatorTester tester;
    tester.testIgnoredApids();
}

TEST(ApidSequenceValidator, InvalidApidDiscarded) {
    REQUIREMENT("REQ-ApidSequenceValidator-010");
    ApidSequenceValidatorTester tester;
    tester.testInvalidApidDiscarded();
}

TEST(ApidSequenceValidator, ConcurrentApids) {
    REQUIREMENT("REQ-ApidSequenceValidator-011");
    ApidSequenceValidatorTester tester;
    tester.testConcurrentApids();
}

TEST(ApidSequenceValidator, PacketNameAsCount) {
    REQUIREMENT("REQ-ApidSequenceValidator-005");
    ApidSequenceValidatorTester tester;
    tester.testPacketNameAsCount();
}

TEST(ApidSequenceValidator, MismatchCountTelemetry) {
    REQUIREMENT("REQ-ApidSequenceValidator-014");
    ApidSequenceValidatorTester tester;
    tester.testMismatchCountTelemetry();
}

TEST(ApidSequenceValidator, MismatchCountSaturates) {
    REQUIREMENT("REQ-ApidSequenceValidator-014");
    ApidSequenceValidatorTester tester;
    tester.testMismatchCountSaturates();
}

TEST(ApidSequenceValidator, ThrottleWhileDisabled) {
    REQUIREMENT("REQ-ApidSequenceValidator-006");
    REQUIREMENT("REQ-ApidSequenceValidator-016");
    ApidSequenceValidatorTester tester;
    tester.testThrottleWhileDisabled();
}

TEST(ApidSequenceValidator, RandomSequences) {
    REQUIREMENT("REQ-ApidSequenceValidator-001");
    REQUIREMENT("REQ-ApidSequenceValidator-002");
    REQUIREMENT("REQ-ApidSequenceValidator-003");
    REQUIREMENT("REQ-ApidSequenceValidator-004");
    REQUIREMENT("REQ-ApidSequenceValidator-005");
    REQUIREMENT("REQ-ApidSequenceValidator-006");
    REQUIREMENT("REQ-ApidSequenceValidator-007");
    REQUIREMENT("REQ-ApidSequenceValidator-014");
    REQUIREMENT("REQ-ApidSequenceValidator-016");
    ApidSequenceValidatorTester tester;
    tester.testRandomSequences();
}

TEST(SequenceCount, SequenceCountNext) {
    REQUIREMENT("REQ-ApidSequenceValidator-004");
    using Svc::Ccsds::Utils::SequenceCount::next;
    ASSERT_EQ(Svc::Ccsds::Utils::SequenceCount::MODULUS, 16384U);
    ASSERT_EQ(next(0), 1);
    ASSERT_EQ(next(1), 2);
    ASSERT_EQ(next(16382), 16383);
    ASSERT_EQ(next(16383), 0);
    for (U32 count = 0; count < 16383; count++) {
        ASSERT_EQ(next(static_cast<U16>(count)), count + 1);
    }
    // Bits above the field are ignored
    ASSERT_EQ(next(16384), 1);
    ASSERT_EQ(next(0xFFFF), 0);
}

int main(int argc, char** argv) {
    STest::Random::seed();
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}

// ======================================================================
// \title  ApidSequenceGeneratorTestMain.cpp
// \brief  cpp file for ApidSequenceGenerator component test main function
// ======================================================================

#include "Fw/Test/UnitTest.hpp"
#include "STest/Random/Random.hpp"
#include "Svc/Ccsds/ApidSequenceGenerator/test/ut/ApidSequenceGeneratorTester.hpp"

using Svc::Ccsds::ApidSequenceGeneratorTester;

TEST(ApidSequenceGenerator, FirstCountZero) {
    REQUIREMENT("REQ-ApidSequenceGenerator-001");
    ApidSequenceGeneratorTester tester;
    tester.testFirstCountZero();
}

TEST(ApidSequenceGenerator, Increment) {
    REQUIREMENT("REQ-ApidSequenceGenerator-002");
    ApidSequenceGeneratorTester tester;
    tester.testIncrement();
}

TEST(ApidSequenceGenerator, WrapAt16384) {
    REQUIREMENT("REQ-ApidSequenceGenerator-002");
    REQUIREMENT("REQ-ApidSequenceGenerator-008");
    ApidSequenceGeneratorTester tester;
    tester.testWrapAt16384();
}

TEST(ApidSequenceGenerator, ApidIndependence) {
    REQUIREMENT("REQ-ApidSequenceGenerator-003");
    REQUIREMENT("REQ-ApidSequenceGenerator-008");
    ApidSequenceGeneratorTester tester;
    tester.testApidIndependence();
}

TEST(ApidSequenceGenerator, AllApids) {
    REQUIREMENT("REQ-ApidSequenceGenerator-004");
    ApidSequenceGeneratorTester tester;
    tester.testAllApids();
}

TEST(ApidSequenceGenerator, InvalidApidAsserts) {
    REQUIREMENT("REQ-ApidSequenceGenerator-005");
    ApidSequenceGeneratorTester tester;
    tester.testInvalidApidAsserts();
}

TEST(ApidSequenceGenerator, ConcurrentRequests) {
    REQUIREMENT("REQ-ApidSequenceGenerator-006");
    ApidSequenceGeneratorTester tester;
    tester.testConcurrentRequests();
}

TEST(ApidSequenceGenerator, ArgumentUnused) {
    REQUIREMENT("REQ-ApidSequenceGenerator-002");
    ApidSequenceGeneratorTester tester;
    tester.testArgumentUnused();
}

TEST(ApidSequenceGenerator, RandomRequests) {
    REQUIREMENT("REQ-ApidSequenceGenerator-001");
    REQUIREMENT("REQ-ApidSequenceGenerator-002");
    REQUIREMENT("REQ-ApidSequenceGenerator-003");
    REQUIREMENT("REQ-ApidSequenceGenerator-004");
    REQUIREMENT("REQ-ApidSequenceGenerator-008");
    ApidSequenceGeneratorTester tester;
    tester.testRandomRequests();
}

int main(int argc, char** argv) {
    STest::Random::seed();
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}

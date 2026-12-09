// ======================================================================
// \title  ApidSequenceTesterTestMain.cpp
// \brief  cpp file for ApidSequenceTester component test main function
// ======================================================================

#include "ApidSequenceTesterTester.hpp"

using Ref::ApidSequenceTesterTester;

TEST(ApidSequenceTester, ValidateSequence) {
    ApidSequenceTesterTester tester;
    tester.testValidateSequence();
}

TEST(ApidSequenceTester, ValidateRawWrap) {
    ApidSequenceTesterTester tester;
    tester.testValidateRawWrap();
}

TEST(ApidSequenceTester, ValidateStep) {
    ApidSequenceTesterTester tester;
    tester.testValidateStep();
}

TEST(ApidSequenceTester, ValidateZeroLength) {
    ApidSequenceTesterTester tester;
    tester.testValidateZeroLength();
}

TEST(ApidSequenceTester, RequestConsecutive) {
    ApidSequenceTesterTester tester;
    tester.testRequestConsecutive();
}

TEST(ApidSequenceTester, RequestWrap) {
    ApidSequenceTesterTester tester;
    tester.testRequestWrap();
}

TEST(ApidSequenceTester, RequestBreaks) {
    ApidSequenceTesterTester tester;
    tester.testRequestBreaks();
}

TEST(ApidSequenceTester, RequestZeroLength) {
    ApidSequenceTesterTester tester;
    tester.testRequestZeroLength();
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}

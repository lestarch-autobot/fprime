// ======================================================================
// \title  ComRetryTestMain.cpp
// \author valdaarhun
// \brief  cpp file for ComRetry test main function
// ======================================================================

#include "ComRetryTester.hpp"
#include "Fw/Test/UnitTest.hpp"

// Requirement: SVC-COMRETRY-005
TEST(Nominal, NullBuffer) {
    REQUIREMENT("SVC-COMRETRY-005");
    Svc::ComRetryTester tester;
    tester.testNullBuffer();
}

// Requirement: SVC-COMRETRY-001, SVC-COMRETRY-002, SVC-COMRETRY-007, SVC-COMRETRY-008
TEST(Nominal, Send) {
    REQUIREMENT("SVC-COMRETRY-001");
    REQUIREMENT("SVC-COMRETRY-002");
    REQUIREMENT("SVC-COMRETRY-007");
    REQUIREMENT("SVC-COMRETRY-008");
    Svc::ComRetryTester tester;
    tester.testBufferSend();
}

// Requirement: SVC-COMRETRY-003, SVC-COMRETRY-004
TEST(Nominal, Retry) {
    REQUIREMENT("SVC-COMRETRY-003");
    REQUIREMENT("SVC-COMRETRY-004");
    REQUIREMENT("SVC-COMRETRY-006");
    Svc::ComRetryTester tester;
    tester.testBufferRetry();
}

// Requirement: SVC-COMRETRY-004, SVC-COMRETRY-007, SVC-COMRETRY-008
TEST(Nominal, RetryTillFailure) {
    REQUIREMENT("SVC-COMRETRY-004");
    REQUIREMENT("SVC-COMRETRY-006");
    REQUIREMENT("SVC-COMRETRY-007");
    REQUIREMENT("SVC-COMRETRY-008");
    Svc::ComRetryTester tester;
    tester.testBufferRetryTillFailure();
}

// Requirement: SVC-COMRETRY-009, SVC-COMRETRY-010
TEST(Active, InputsQueued) {
    Svc::ComRetryTester tester;
    tester.testInputsQueued();
}

// Requirement: SVC-COMRETRY-004, SVC-COMRETRY-010, SVC-COMRETRY-011, SVC-COMRETRY-012
TEST(Active, SynchronousAdapterRetry) {
    Svc::ComRetryTester tester;
    tester.testSynchronousAdapterRetry();
}

// Requirement: SVC-COMRETRY-007, SVC-COMRETRY-008, SVC-COMRETRY-011
TEST(Active, SynchronousAdapterExhaustion) {
    Svc::ComRetryTester tester;
    tester.testSynchronousAdapterExhaustion();
}

// Requirement: SVC-COMRETRY-013
TEST(Active, Ping) {
    Svc::ComRetryTester tester;
    tester.testPing();
}

// Requirement: SVC-COMRETRY-012
TEST(OffNominal, QueueFullAsserts) {
    Svc::ComRetryTester tester;
    tester.testQueueFullAsserts();
}

// Requirement: SVC-COMRETRY-013
TEST(OffNominal, PingDroppedWhenFull) {
    Svc::ComRetryTester tester;
    tester.testPingDroppedWhenFull();
}

// Requirement: SVC-COMRETRY-006, SVC-COMRETRY-007, SVC-COMRETRY-008
TEST(Nominal, NoRetries) {
    Svc::ComRetryTester tester;
    tester.testNoRetries();
}

// Requirement: SVC-COMRETRY-014
TEST(OffNominal, QueueDepthCheck) {
    Svc::ComRetryTester tester;
    tester.testQueueDepthCheck();
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}

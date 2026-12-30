// ======================================================================
// \title  MonitoredCounterTestMain.cpp
// \author mstarch
// \brief  cpp file for MonitoredCounter component test main function
// ======================================================================

#include "Fw/Test/UnitTest.hpp"
#include "MonitoredCounterTester.hpp"

TEST(Nominal, Counting) {
    COMMENT("Cycles below the threshold count without monitor errors");
    FaultReference::MonitoredCounterTester tester;
    tester.testCounting();
}

TEST(Nominal, Fault) {
    COMMENT("Count above the threshold turns the monitor YELLOW then RED, reporting COUNTER_HIGH once");
    FaultReference::MonitoredCounterTester tester;
    tester.testFault();
}

TEST(Nominal, ResetRecovers) {
    COMMENT("RESET_COUNT clears the count, the monitor recovers, and a new excursion reports again");
    FaultReference::MonitoredCounterTester tester;
    tester.testResetRecovers();
}

TEST(OffNominal, DefaultDisabled) {
    COMMENT("Monitoring starts disabled so a deployment without response sequences does not fault on its own");
    FaultReference::MonitoredCounterTester tester;
    tester.testDefaultDisabled();
}

TEST(OffNominal, MonitoringDisabled) {
    COMMENT("Disabled monitoring turns the monitor BLACK and suspends error counting");
    FaultReference::MonitoredCounterTester tester;
    tester.testMonitoringDisabled();
}

TEST(Nominal, Parameters) {
    COMMENT("Thresholds follow the parameters");
    FaultReference::MonitoredCounterTester tester;
    tester.testParameters();
}

TEST(Nominal, InjectFatal) {
    COMMENT("INJECT_FATAL responds OK and raises the FATAL event");
    FaultReference::MonitoredCounterTester tester;
    tester.testInjectFatal();
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}

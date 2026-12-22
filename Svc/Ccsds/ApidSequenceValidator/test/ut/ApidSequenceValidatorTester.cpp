// ======================================================================
// \title  ApidSequenceValidatorTester.cpp
// \brief  cpp file for ApidSequenceValidator component test harness implementation class
// ======================================================================

#include "ApidSequenceValidatorTester.hpp"
#include <atomic>
#include <limits>
#include <map>
#include <thread>
#include "STest/Pick/Pick.hpp"

namespace Svc {

namespace Ccsds {

constexpr U32 ApidSequenceValidatorTester::THROTTLE;

// ----------------------------------------------------------------------
// Construction and destruction
// ----------------------------------------------------------------------

ApidSequenceValidatorTester ::ApidSequenceValidatorTester()
    : ApidSequenceValidatorGTestBase("ApidSequenceValidatorTester", ApidSequenceValidatorTester::MAX_HISTORY_SIZE),
      VALIDATED_APIDS(CcsdsTestUtils::getApids(true, true)),
      component("ApidSequenceValidator") {
    this->initComponents();
    this->connectPorts();
}

ApidSequenceValidatorTester ::~ApidSequenceValidatorTester() {}

// ----------------------------------------------------------------------
// Helper functions
// ----------------------------------------------------------------------

U16 ApidSequenceValidatorTester ::validate(ComCfg::Apid::T apid, U16 count) {
    return this->invoke_to_validateApidSeqCountIn(0, apid, count);
}

void ApidSequenceValidatorTester ::setReporting(Fw::Enabled::T enabled) {
    this->clearHistory();
    this->m_cmdSeq++;
    this->sendCmd_SET_REPORTING(0, this->m_cmdSeq, enabled);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, ApidSequenceValidator::OPCODE_SET_REPORTING, this->m_cmdSeq, Fw::CmdResponse::OK);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_ReportingSet_SIZE(1);
    ASSERT_EVENTS_ReportingSet(0, enabled);
    ASSERT_EQ(this->component.m_reporting, enabled);
    // The command's own event is not a mismatch event: the tests count those from here
    this->clearEvents();
}

void ApidSequenceValidatorTester ::assertMismatchEvents(U32 count) {
    ASSERT_EVENTS_SIZE(count);
    ASSERT_EVENTS_SequenceCountMismatch_SIZE(count);
}

void ApidSequenceValidatorTester ::assertExpected(ComCfg::Apid::T apid, U16 expected) {
    U16 held = 0;
    ASSERT_EQ(this->component.m_expectedCounts.find(apid, held), Fw::Success::SUCCESS) << "APID " << apid;
    ASSERT_EQ(held, expected) << "APID " << apid;
}

void ApidSequenceValidatorTester ::assertLastTelemetry(FwSizeType mismatchCount, Fw::Enabled::T reporting) {
    ASSERT_GT(this->tlmHistory_MismatchCount->size(), 0U);
    ASSERT_TLM_MismatchCount(this->tlmHistory_MismatchCount->size() - 1, mismatchCount);
    ASSERT_GT(this->tlmHistory_ReportingEnabled->size(), 0U);
    ASSERT_TLM_ReportingEnabled(this->tlmHistory_ReportingEnabled->size() - 1, reporting);
}

// ----------------------------------------------------------------------
// Tests
// ----------------------------------------------------------------------

void ApidSequenceValidatorTester ::testFirstCountAccepted() {
    U16 count = 7;
    for (FwSizeType index = 0; index < VALIDATED_APIDS.size; index++) {
        const ComCfg::Apid::T apid = VALIDATED_APIDS.apids[index];
        ASSERT_EQ(this->validate(apid, count), count);
        this->assertExpected(apid, static_cast<U16>(count + 1));
        count = static_cast<U16>(count + 1000);
    }
    this->assertMismatchEvents(0);
    ASSERT_EQ(this->component.m_mismatchCount, 0U);
}

void ApidSequenceValidatorTester ::testInOrderCounts() {
    for (U16 count = 40; count < 140; count++) {
        ASSERT_EQ(this->validate(ComCfg::Apid::FW_PACKET_COMMAND, count), count);
        this->assertExpected(ComCfg::Apid::FW_PACKET_COMMAND, static_cast<U16>(count + 1));
    }
    this->assertMismatchEvents(0);
    ASSERT_EQ(this->component.m_mismatchCount, 0U);
}

void ApidSequenceValidatorTester ::testWrapAt16384() {
    this->validate(ComCfg::Apid::FW_PACKET_FILE, 16382);
    this->assertExpected(ComCfg::Apid::FW_PACKET_FILE, 16383);
    this->validate(ComCfg::Apid::FW_PACKET_FILE, 16383);
    this->assertExpected(ComCfg::Apid::FW_PACKET_FILE, 0);
    this->validate(ComCfg::Apid::FW_PACKET_FILE, 0);
    this->assertExpected(ComCfg::Apid::FW_PACKET_FILE, 1);
    this->assertMismatchEvents(0);
    // A count other than 0 after 16383 is a mismatch against 0
    this->validate(ComCfg::Apid::FW_PACKET_DP, 16383);
    this->validate(ComCfg::Apid::FW_PACKET_DP, 1);
    this->assertMismatchEvents(1);
    ASSERT_EVENTS_SequenceCountMismatch(0, ComCfg::Apid::FW_PACKET_DP, 1, 0);
}

void ApidSequenceValidatorTester ::testMismatchEvent() {
    this->validate(ComCfg::Apid::FW_PACKET_FILE, 7);
    this->validate(ComCfg::Apid::FW_PACKET_FILE, 8);
    // Dropped packet: 9 never arrives
    this->validate(ComCfg::Apid::FW_PACKET_FILE, 10);
    this->assertMismatchEvents(1);
    ASSERT_EVENTS_SequenceCountMismatch(0, ComCfg::Apid::FW_PACKET_FILE, 10, 9);
    // Resynchronised to the received count
    this->assertExpected(ComCfg::Apid::FW_PACKET_FILE, 11);
    this->validate(ComCfg::Apid::FW_PACKET_FILE, 11);
    this->assertMismatchEvents(1);
    // Repeated packet
    this->validate(ComCfg::Apid::FW_PACKET_FILE, 11);
    this->assertMismatchEvents(2);
    ASSERT_EVENTS_SequenceCountMismatch(1, ComCfg::Apid::FW_PACKET_FILE, 11, 12);
    // Reordered packet: lower than expected
    this->validate(ComCfg::Apid::FW_PACKET_FILE, 12);
    this->validate(ComCfg::Apid::FW_PACKET_FILE, 3);
    this->assertMismatchEvents(3);
    ASSERT_EVENTS_SequenceCountMismatch(2, ComCfg::Apid::FW_PACKET_FILE, 3, 13);
    this->assertExpected(ComCfg::Apid::FW_PACKET_FILE, 4);
    ASSERT_EQ(this->component.m_mismatchCount, 3U);
}

void ApidSequenceValidatorTester ::testEventThrottle() {
    // First counts: accepted, and they hold expected counts 1, 1, 1
    this->validate(ComCfg::Apid::FW_PACKET_COMMAND, 0);
    this->validate(ComCfg::Apid::FW_PACKET_FILE, 0);
    this->validate(ComCfg::Apid::FW_PACKET_HAND, 0);
    // Five mismatches over two APIDs, with no match between them
    this->validate(ComCfg::Apid::FW_PACKET_COMMAND, 10);
    this->validate(ComCfg::Apid::FW_PACKET_FILE, 20);
    this->validate(ComCfg::Apid::FW_PACKET_COMMAND, 30);
    this->validate(ComCfg::Apid::FW_PACKET_FILE, 40);
    this->validate(ComCfg::Apid::FW_PACKET_COMMAND, 50);
    this->assertMismatchEvents(THROTTLE);
    ASSERT_EVENTS_SequenceCountMismatch(4, ComCfg::Apid::FW_PACKET_COMMAND, 50, 31);
    // The sixth, on a third APID, is throttled
    this->validate(ComCfg::Apid::FW_PACKET_HAND, 60);
    this->assertMismatchEvents(THROTTLE);
    // The first count of an APID is not a match: the throttle stays
    this->validate(ComCfg::Apid::FW_PACKET_PARAM, 0);
    this->validate(ComCfg::Apid::FW_PACKET_HAND, 70);
    this->validate(ComCfg::Apid::FW_PACKET_COMMAND, 80);
    this->assertMismatchEvents(THROTTLE);
    // Throttled mismatches are counted and still move the expected count
    ASSERT_EQ(this->component.m_mismatchCount, 8U);
    this->assertExpected(ComCfg::Apid::FW_PACKET_HAND, 71);
    this->assertLastTelemetry(8, Fw::Enabled::ENABLED);
}

void ApidSequenceValidatorTester ::testThrottleClearedByMatch() {
    this->validate(ComCfg::Apid::FW_PACKET_FILE, 0);
    this->validate(ComCfg::Apid::FW_PACKET_COMMAND, 0);
    for (U16 count = 100; count < 800; count = static_cast<U16>(count + 100)) {
        this->validate(ComCfg::Apid::FW_PACKET_FILE, count);  // seven mismatches
    }
    this->assertMismatchEvents(THROTTLE);
    // A match on another APID clears the throttle
    this->validate(ComCfg::Apid::FW_PACKET_COMMAND, 1);
    this->clearHistory();
    for (U16 count = 1000; count < 1700; count = static_cast<U16>(count + 100)) {
        this->validate(ComCfg::Apid::FW_PACKET_FILE, count);  // seven more
    }
    this->assertMismatchEvents(THROTTLE);
    ASSERT_EVENTS_SequenceCountMismatch(0, ComCfg::Apid::FW_PACKET_FILE, 1000, 701);
    // A match on the same APID clears it too
    this->validate(ComCfg::Apid::FW_PACKET_FILE, 1601);
    this->clearHistory();
    // Mismatches that alternate with matches are never throttled
    U16 command = 2;
    for (U16 count = 2000; count < 4000; count = static_cast<U16>(count + 100)) {
        this->validate(ComCfg::Apid::FW_PACKET_FILE, count);
        this->validate(ComCfg::Apid::FW_PACKET_COMMAND, command);
        command++;
    }
    this->assertMismatchEvents(20);
    ASSERT_EQ(this->component.m_mismatchCount, 34U);
}

void ApidSequenceValidatorTester ::testReportingCommand() {
    // Enabled at startup, before any command
    ASSERT_EQ(this->component.m_reporting, Fw::Enabled::ENABLED);
    this->validate(ComCfg::Apid::FW_PACKET_COMMAND, 0);
    this->assertLastTelemetry(0, Fw::Enabled::ENABLED);
    this->validate(ComCfg::Apid::FW_PACKET_COMMAND, 5);
    this->assertMismatchEvents(1);

    this->setReporting(Fw::Enabled::DISABLED);
    ASSERT_TLM_ReportingEnabled_SIZE(1);
    ASSERT_TLM_ReportingEnabled(0, Fw::Enabled::DISABLED);
    // Repeating the command changes nothing and still responds
    this->setReporting(Fw::Enabled::DISABLED);
    ASSERT_TLM_SIZE(0);

    this->setReporting(Fw::Enabled::ENABLED);
    ASSERT_TLM_ReportingEnabled_SIZE(1);
    ASSERT_TLM_ReportingEnabled(0, Fw::Enabled::ENABLED);
    // The command touched neither the count nor the expected counts
    ASSERT_EQ(this->component.m_mismatchCount, 1U);
    this->assertExpected(ComCfg::Apid::FW_PACKET_COMMAND, 6);
}

void ApidSequenceValidatorTester ::testReportingDisabled() {
    this->validate(ComCfg::Apid::FW_PACKET_TELEM, 200);
    this->setReporting(Fw::Enabled::DISABLED);
    this->validate(ComCfg::Apid::FW_PACKET_TELEM, 210);  // mismatch against 201
    this->validate(ComCfg::Apid::FW_PACKET_TELEM, 300);  // mismatch against 211
    this->assertMismatchEvents(0);
    ASSERT_EQ(this->component.m_mismatchCount, 2U);
    this->assertExpected(ComCfg::Apid::FW_PACKET_TELEM, 301);
    this->assertLastTelemetry(2, Fw::Enabled::DISABLED);
    // Seven more: none uses the throttle
    for (U16 count = 400; count < 1100; count = static_cast<U16>(count + 100)) {
        this->validate(ComCfg::Apid::FW_PACKET_TELEM, count);
    }
    this->assertMismatchEvents(0);
    ASSERT_EQ(this->component.m_mismatchCount, 9U);

    this->setReporting(Fw::Enabled::ENABLED);
    // The count received while disabled was tracked: 1001 is in order
    this->validate(ComCfg::Apid::FW_PACKET_TELEM, 1001);
    this->assertMismatchEvents(0);
    // The event is back, and the throttle was not used up while disabled
    for (U16 count = 2000; count < 2500; count = static_cast<U16>(count + 100)) {
        this->validate(ComCfg::Apid::FW_PACKET_TELEM, count);
    }
    this->assertMismatchEvents(THROTTLE);
    ASSERT_EVENTS_SequenceCountMismatch(0, ComCfg::Apid::FW_PACKET_TELEM, 2000, 1002);
    this->assertLastTelemetry(14, Fw::Enabled::ENABLED);
}

void ApidSequenceValidatorTester ::testApidIndependence() {
    // Every validated member holds its own expected count at once
    U16 count = 100;
    for (FwSizeType index = 0; index < VALIDATED_APIDS.size; index++) {
        const ComCfg::Apid::T apid = VALIDATED_APIDS.apids[index];
        this->validate(apid, count);
        count = static_cast<U16>(count + 100);
    }
    ASSERT_EQ(VALIDATED_APIDS.size, static_cast<FwSizeType>(ComCfg::Apid::NUM_CONSTANTS - 2));
    ASSERT_EQ(this->component.m_expectedCounts.getSize(), VALIDATED_APIDS.size);
    count = 101;
    for (FwSizeType index = 0; index < VALIDATED_APIDS.size; index++) {
        const ComCfg::Apid::T apid = VALIDATED_APIDS.apids[index];
        this->assertExpected(apid, count);
        count = static_cast<U16>(count + 100);
    }
    // A gap on one APID is reported for it alone and moves only its expected count
    this->validate(ComCfg::Apid::FW_PACKET_COMMAND, 5000);
    this->assertMismatchEvents(1);
    ASSERT_EVENTS_SequenceCountMismatch(0, ComCfg::Apid::FW_PACKET_COMMAND, 5000, 101);
    count = 101;
    for (FwSizeType index = 0; index < VALIDATED_APIDS.size; index++) {
        const ComCfg::Apid::T apid = VALIDATED_APIDS.apids[index];
        this->assertExpected(apid, (apid == ComCfg::Apid::FW_PACKET_COMMAND) ? static_cast<U16>(5001) : count);
        count = static_cast<U16>(count + 100);
    }
    // Every other APID is still in order
    count = 101;
    for (FwSizeType index = 0; index < VALIDATED_APIDS.size; index++) {
        const ComCfg::Apid::T apid = VALIDATED_APIDS.apids[index];
        if (apid != ComCfg::Apid::FW_PACKET_COMMAND) {
            this->validate(apid, count);
        }
        count = static_cast<U16>(count + 100);
    }
    this->assertMismatchEvents(1);
}

void ApidSequenceValidatorTester ::testLowFourteenBits() {
    // Raw 16382, 16383, 16384 (low bits 0), 32769 (low bits 1): in order once masked
    ASSERT_EQ(this->validate(ComCfg::Apid::FW_PACKET_DP, 16382), 16382);
    ASSERT_EQ(this->validate(ComCfg::Apid::FW_PACKET_DP, 16383), 16383);
    ASSERT_EQ(this->validate(ComCfg::Apid::FW_PACKET_DP, 16384), 0);
    ASSERT_EQ(this->validate(ComCfg::Apid::FW_PACKET_DP, 32769), 1);
    ASSERT_EQ(this->validate(ComCfg::Apid::FW_PACKET_DP, 0xC002), 2);
    this->assertMismatchEvents(0);
    // The event carries the masked value
    ASSERT_EQ(this->validate(ComCfg::Apid::FW_PACKET_DP, 0xFFFF), 16383);
    this->assertMismatchEvents(1);
    ASSERT_EVENTS_SequenceCountMismatch(0, ComCfg::Apid::FW_PACKET_DP, 16383, 3);
    this->assertExpected(ComCfg::Apid::FW_PACKET_DP, 0);
}

void ApidSequenceValidatorTester ::testIgnoredApids() {
    const ComCfg::Apid::T ignored[] = {ComCfg::Apid::SPP_IDLE_PACKET, ComCfg::Apid::INVALID_UNINITIALIZED};
    for (const ComCfg::Apid::T apid : ignored) {
        // Repeated and out-of-order counts; the port still returns the low 14 bits
        ASSERT_EQ(this->validate(apid, 0), 0);
        ASSERT_EQ(this->validate(apid, 0), 0);
        ASSERT_EQ(this->validate(apid, 16391), 7);
        ASSERT_EQ(this->validate(apid, 3), 3);
    }
    this->assertMismatchEvents(0);
    ASSERT_TLM_SIZE(0);
    ASSERT_EQ(this->component.m_mismatchCount, 0U);
    ASSERT_EQ(this->component.m_expectedCounts.getSize(), 0U);
    // An ignored count is not a match: it does not clear the throttle
    this->validate(ComCfg::Apid::FW_PACKET_FILE, 0);
    for (U16 count = 100; count < 600; count = static_cast<U16>(count + 100)) {
        this->validate(ComCfg::Apid::FW_PACKET_FILE, count);
    }
    this->assertMismatchEvents(THROTTLE);
    for (const ComCfg::Apid::T apid : ignored) {
        this->validate(apid, 0);
    }
    this->validate(ComCfg::Apid::FW_PACKET_FILE, 700);
    this->assertMismatchEvents(THROTTLE);
}

void ApidSequenceValidatorTester ::testInvalidApidDiscarded() {
    // A known APID is in sequence and five mismatches have used up the throttle
    this->validate(ComCfg::Apid::FW_PACKET_COMMAND, 4);
    for (U16 i = 0; i < THROTTLE; i++) {
        this->validate(ComCfg::Apid::FW_PACKET_FILE, static_cast<U16>(100 * (i + 1)));
    }
    this->validate(ComCfg::Apid::FW_PACKET_FILE, 700);
    this->clearHistory();
    for (FwSizeType i = 0; i < CcsdsTestUtils::NUM_NON_MEMBER_APIDS; i++) {
        const ComCfg::Apid apid = CcsdsTestUtils::getNonMemberApid(i);
        ASSERT_FALSE(apid.isValid());
        // Repeated and out-of-order counts; the port still returns the low 14 bits
        ASSERT_EQ(this->invoke_to_validateApidSeqCountIn(0, apid, 0), 0);
        ASSERT_EQ(this->invoke_to_validateApidSeqCountIn(0, apid, 16391), 7);
        ASSERT_EQ(this->invoke_to_validateApidSeqCountIn(0, apid, 3), 3);
    }
    this->assertMismatchEvents(0);
    ASSERT_TLM_SIZE(0);
    ASSERT_EQ(this->component.m_mismatchCount, static_cast<FwSizeType>(THROTTLE));
    ASSERT_EQ(this->component.m_expectedCounts.getSize(), 2U);
    this->assertExpected(ComCfg::Apid::FW_PACKET_COMMAND, 5);
    this->assertExpected(ComCfg::Apid::FW_PACKET_FILE, 701);
    // A discarded count is not a match: the throttle is still in force
    this->validate(ComCfg::Apid::FW_PACKET_FILE, 900);
    this->assertMismatchEvents(0);
    // The known APID is validated as before
    this->validate(ComCfg::Apid::FW_PACKET_COMMAND, 5);
    this->validate(ComCfg::Apid::FW_PACKET_FILE, 800);
    this->assertMismatchEvents(1);
    ASSERT_EVENTS_SequenceCountMismatch(0, ComCfg::Apid::FW_PACKET_FILE, 800, 901);
}

void ApidSequenceValidatorTester ::testConcurrentApids() {
    static constexpr U16 COUNTS = 20000;  // crosses the wrap once
    // First counts from this thread: both channels are written once here, so the threads below,
    // which cause no mismatch, produce no test-harness output
    this->validate(ComCfg::Apid::FW_PACKET_COMMAND, 0);
    this->validate(ComCfg::Apid::FW_PACKET_FILE, 9000);
    auto worker = [this](ComCfg::Apid::T apid, U16 first) {
        for (U16 i = 1; i <= COUNTS; i++) {
            this->invoke_to_validateApidSeqCountIn(0, apid, static_cast<U16>((first + i) % 16384));
        }
    };
    std::thread threadA(worker, ComCfg::Apid::FW_PACKET_COMMAND, static_cast<U16>(0));
    std::thread threadB(worker, ComCfg::Apid::FW_PACKET_FILE, static_cast<U16>(9000));
    threadA.join();
    threadB.join();
    // Each in-order stream was checked against its own APID's expected count
    this->assertMismatchEvents(0);
    ASSERT_EQ(this->component.m_mismatchCount, 0U);
    this->assertExpected(ComCfg::Apid::FW_PACKET_COMMAND, static_cast<U16>((COUNTS + 1) % 16384));
    this->assertExpected(ComCfg::Apid::FW_PACKET_FILE, static_cast<U16>((9000 + COUNTS + 1) % 16384));
    // Concurrent mismatches on different APIDs: the shared mismatch count loses none
    static constexpr U16 MISMATCHES = 45;  // 2 * MISMATCHES telemetry writes fit in MAX_HISTORY_SIZE
    this->setReporting(Fw::Enabled::DISABLED);
    std::atomic<bool> go(false);
    auto mismatcher = [this, &go](ComCfg::Apid::T apid) {
        while (!go.load()) {
        }
        for (U16 i = 1; i <= MISMATCHES; i++) {
            this->invoke_to_validateApidSeqCountIn(0, apid, static_cast<U16>(100 * i));
        }
    };
    std::thread threadC(mismatcher, ComCfg::Apid::FW_PACKET_HAND);
    std::thread threadD(mismatcher, ComCfg::Apid::FW_PACKET_PARAM);
    this->invoke_to_validateApidSeqCountIn(0, ComCfg::Apid::FW_PACKET_HAND, 0);
    this->invoke_to_validateApidSeqCountIn(0, ComCfg::Apid::FW_PACKET_PARAM, 0);
    go.store(true);
    threadC.join();
    threadD.join();
    this->assertMismatchEvents(0);
    ASSERT_EQ(this->component.m_mismatchCount, 2U * MISMATCHES);
    ASSERT_TLM_MismatchCount_SIZE(2U * MISMATCHES);
    this->assertExpected(ComCfg::Apid::FW_PACKET_HAND, static_cast<U16>(100 * MISMATCHES + 1));
    this->assertExpected(ComCfg::Apid::FW_PACKET_PARAM, static_cast<U16>(100 * MISMATCHES + 1));
}

void ApidSequenceValidatorTester ::testPacketNameAsCount() {
    // Bit patterns a ground system might use as Packet Names: none is special
    const U16 names[] = {0x0000, 0x3FFF, 0x2AAA, 0x1555, 0x0001, 0x3FFE, 0x2000};
    this->validate(ComCfg::Apid::FW_PACKET_COMMAND, 0x1234);
    U32 mismatches = 0;
    U16 expected = 0x1235;
    for (const U16 name : names) {
        this->validate(ComCfg::Apid::FW_PACKET_COMMAND, name);
        mismatches++;  // no name follows the previous one
        ASSERT_NE(name, expected);
        expected = static_cast<U16>((name + 1) % 16384);
        ASSERT_EQ(this->component.m_mismatchCount, mismatches);
        this->assertExpected(ComCfg::Apid::FW_PACKET_COMMAND, expected);
    }
    this->assertMismatchEvents(THROTTLE);
    // A repeated name is a mismatch as well
    this->validate(ComCfg::Apid::FW_PACKET_COMMAND, 0x2000);
    ASSERT_EQ(this->component.m_mismatchCount, mismatches + 1);
}

void ApidSequenceValidatorTester ::testMismatchCountTelemetry() {
    ASSERT_TLM_SIZE(0);
    // Written by the first validated count, before any mismatch
    this->validate(ComCfg::Apid::FW_PACKET_COMMAND, 0);
    ASSERT_TLM_MismatchCount_SIZE(1);
    ASSERT_TLM_MismatchCount(0, 0);
    ASSERT_TLM_ReportingEnabled_SIZE(1);
    ASSERT_TLM_ReportingEnabled(0, Fw::Enabled::ENABLED);
    // In-order counts do not change it (update on change)
    this->validate(ComCfg::Apid::FW_PACKET_COMMAND, 1);
    ASSERT_TLM_SIZE(2);
    // Every mismatch is counted, the throttled ones included
    for (U32 i = 1; i <= 8; i++) {
        this->validate(ComCfg::Apid::FW_PACKET_COMMAND, static_cast<U16>(100 * i));
        ASSERT_TLM_MismatchCount_SIZE(1 + i);
        ASSERT_TLM_MismatchCount(i, i);
    }
    this->assertMismatchEvents(THROTTLE);
}

void ApidSequenceValidatorTester ::testMismatchCountSaturates() {
    const FwSizeType max = std::numeric_limits<FwSizeType>::max();
    this->component.m_mismatchCount = max - 1;
    this->validate(ComCfg::Apid::FW_PACKET_COMMAND, 0);
    this->validate(ComCfg::Apid::FW_PACKET_COMMAND, 10);
    ASSERT_EQ(this->component.m_mismatchCount, max);
    this->validate(ComCfg::Apid::FW_PACKET_COMMAND, 20);
    this->validate(ComCfg::Apid::FW_PACKET_COMMAND, 30);
    ASSERT_EQ(this->component.m_mismatchCount, max);
    this->assertLastTelemetry(max, Fw::Enabled::ENABLED);
    // Still reported as events at the maximum
    this->assertMismatchEvents(3);
}

void ApidSequenceValidatorTester ::testThrottleWhileDisabled() {
    this->validate(ComCfg::Apid::FW_PACKET_FILE, 0);
    this->validate(ComCfg::Apid::FW_PACKET_COMMAND, 0);
    for (U16 count = 100; count < 600; count = static_cast<U16>(count + 100)) {
        this->validate(ComCfg::Apid::FW_PACKET_FILE, count);
    }
    this->assertMismatchEvents(THROTTLE);
    // SET_REPORTING itself leaves the throttle as it is: still throttled after off and on
    this->setReporting(Fw::Enabled::DISABLED);
    this->setReporting(Fw::Enabled::ENABLED);
    this->validate(ComCfg::Apid::FW_PACKET_FILE, 700);
    this->assertMismatchEvents(0);
    // A match while disabled clears the throttle
    this->setReporting(Fw::Enabled::DISABLED);
    this->validate(ComCfg::Apid::FW_PACKET_COMMAND, 1);
    this->setReporting(Fw::Enabled::ENABLED);
    this->validate(ComCfg::Apid::FW_PACKET_FILE, 800);
    this->assertMismatchEvents(1);
    ASSERT_EVENTS_SequenceCountMismatch(0, ComCfg::Apid::FW_PACKET_FILE, 800, 701);
}

void ApidSequenceValidatorTester ::testRandomSequences() {
    // Reference model, written with the literal 16384 and not the helper under test
    std::map<ComCfg::Apid::T, U32> expected;  // absent: no count received yet
    U32 mismatches = 0;
    U32 throttle = 0;
    bool reporting = true;
    for (U32 step = 0; step < 20000; step++) {
        this->clearHistory();
        const U32 choice = STest::Pick::startLength(0, 100);
        if (choice < 2) {
            reporting = (STest::Pick::startLength(0, 2) == 1);
            this->setReporting(reporting ? Fw::Enabled::ENABLED : Fw::Enabled::DISABLED);
            continue;
        }
        const ComCfg::Apid::T apid =
            VALIDATED_APIDS.apids[STest::Pick::startLength(0, static_cast<U32>(VALIDATED_APIDS.size))];
        const bool known = expected.count(apid) != 0;
        // Mostly in order, sometimes anything at all, with bits above the field set at random
        U32 low = known ? expected[apid] : STest::Pick::startLength(0, 16384);
        if (choice < 40) {
            low = STest::Pick::startLength(0, 16384);
        }
        const U16 raw = static_cast<U16>(low | (STest::Pick::startLength(0, 4) << 14));
        ASSERT_EQ(this->validate(apid, raw), low) << "step " << step;
        bool event = false;
        if (known) {
            if (low == expected[apid]) {
                throttle = 0;
            } else {
                mismatches++;
                if (reporting && (throttle < THROTTLE)) {
                    event = true;
                    throttle++;
                }
            }
        }
        if (event) {
            this->assertMismatchEvents(1);
            ASSERT_EVENTS_SequenceCountMismatch(0, apid, static_cast<U16>(low), static_cast<U16>(expected[apid]));
        } else {
            this->assertMismatchEvents(0);
        }
        expected[apid] = (low + 1) % 16384;
        ASSERT_EQ(this->component.m_mismatchCount, mismatches) << "step " << step;
        this->assertExpected(apid, static_cast<U16>(expected[apid]));
    }
}

}  // namespace Ccsds

}  // namespace Svc

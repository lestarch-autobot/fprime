// ======================================================================
// \title  ApidSequenceGeneratorTester.cpp
// \brief  cpp file for ApidSequenceGenerator component test harness implementation class
// ======================================================================

#include "ApidSequenceGeneratorTester.hpp"
#include <algorithm>
#include <map>
#include <thread>
#include <vector>
#include "STest/Pick/Pick.hpp"

namespace Svc {

namespace Ccsds {

constexpr U32 ApidSequenceGeneratorTester::MODULUS;

const ComCfg::Apid::T ApidSequenceGeneratorTester::ALL_APIDS[ComCfg::Apid::NUM_CONSTANTS] = {
    ComCfg::Apid::FW_PACKET_COMMAND, ComCfg::Apid::FW_PACKET_TELEM,          ComCfg::Apid::FW_PACKET_LOG,
    ComCfg::Apid::FW_PACKET_FILE,    ComCfg::Apid::FW_PACKET_PACKETIZED_TLM, ComCfg::Apid::FW_PACKET_DP,
    ComCfg::Apid::FW_PACKET_IDLE,    ComCfg::Apid::FW_PACKET_PARAM,          ComCfg::Apid::FW_PACKET_HAND,
    ComCfg::Apid::FW_PACKET_UNKNOWN, ComCfg::Apid::SPP_IDLE_PACKET,          ComCfg::Apid::INVALID_UNINITIALIZED};

// ----------------------------------------------------------------------
// Construction and destruction
// ----------------------------------------------------------------------

ApidSequenceGeneratorTester ::ApidSequenceGeneratorTester()
    : ApidSequenceGeneratorGTestBase("ApidSequenceGeneratorTester", ApidSequenceGeneratorTester::MAX_HISTORY_SIZE),
      component("ApidSequenceGenerator") {
    this->initComponents();
    this->connectPorts();
}

ApidSequenceGeneratorTester ::~ApidSequenceGeneratorTester() {}

// ----------------------------------------------------------------------
// Helper functions
// ----------------------------------------------------------------------

U16 ApidSequenceGeneratorTester ::request(ComCfg::Apid::T apid, U16 argument) {
    return this->invoke_to_getApidSeqCountIn(0, apid, argument);
}

// ----------------------------------------------------------------------
// Tests
// ----------------------------------------------------------------------

void ApidSequenceGeneratorTester ::testFirstCountZero() {
    for (const ComCfg::Apid::T apid : ALL_APIDS) {
        ASSERT_EQ(this->request(apid), 0) << "APID " << apid;
    }
}

void ApidSequenceGeneratorTester ::testIncrement() {
    for (U16 expected = 0; expected < 100; expected++) {
        ASSERT_EQ(this->request(ComCfg::Apid::FW_PACKET_TELEM), expected);
    }
}

void ApidSequenceGeneratorTester ::testWrapAt16384() {
    for (U32 i = 0; i < 2 * MODULUS + 3; i++) {
        const U16 count = this->request(ComCfg::Apid::FW_PACKET_LOG);
        ASSERT_LE(count, 16383);
        ASSERT_EQ(count, i % MODULUS);
    }
    // The boundary itself, from the component's own state
    this->component.m_nextCounts.insert(ComCfg::Apid::FW_PACKET_DP, 16383);
    ASSERT_EQ(this->request(ComCfg::Apid::FW_PACKET_DP), 16383);
    ASSERT_EQ(this->request(ComCfg::Apid::FW_PACKET_DP), 0);
    ASSERT_EQ(this->request(ComCfg::Apid::FW_PACKET_DP), 1);
}

void ApidSequenceGeneratorTester ::testApidIndependence() {
    for (U16 i = 0; i < 7; i++) {
        ASSERT_EQ(this->request(ComCfg::Apid::FW_PACKET_FILE), i);
    }
    ASSERT_EQ(this->request(ComCfg::Apid::FW_PACKET_TELEM), 0);
    for (U16 i = 0; i < 50; i++) {
        ASSERT_EQ(this->request(ComCfg::Apid::FW_PACKET_LOG), i);
    }
    // Neither APID moved while the other one was requested
    ASSERT_EQ(this->request(ComCfg::Apid::FW_PACKET_FILE), 7);
    ASSERT_EQ(this->request(ComCfg::Apid::FW_PACKET_TELEM), 1);
}

void ApidSequenceGeneratorTester ::testAllApids() {
    // Give every member, reserved ones included, a different number of requests
    U16 requests = 1;
    for (const ComCfg::Apid::T apid : ALL_APIDS) {
        for (U16 i = 0; i < requests; i++) {
            ASSERT_EQ(this->request(apid), i);
        }
        requests++;
    }
    ASSERT_EQ(this->component.m_nextCounts.getSize(), static_cast<FwSizeType>(ComCfg::Apid::NUM_CONSTANTS));
    // Each still holds its own count
    requests = 1;
    for (const ComCfg::Apid::T apid : ALL_APIDS) {
        ASSERT_EQ(this->request(apid), requests) << "APID " << apid;
        requests++;
    }
}

void ApidSequenceGeneratorTester ::testInvalidApidAsserts() {
    // The enum's own constructors assert on a non-member, so the value is set on the object directly
    const ComCfg::Apid::T nonMembers[] = {static_cast<ComCfg::Apid::T>(0x0900), static_cast<ComCfg::Apid::T>(0x0008)};
    for (const ComCfg::Apid::T value : nonMembers) {
        ComCfg::Apid apid;
        apid.e = value;
        ASSERT_FALSE(apid.isValid());
        ASSERT_DEATH_IF_SUPPORTED(this->invoke_to_getApidSeqCountIn(0, apid, 0), "ApidSequenceGenerator.cpp");
    }
}

void ApidSequenceGeneratorTester ::testConcurrentRequests() {
    static constexpr U32 PER_THREAD = 6000;  // 2 * PER_THREAD stays below MODULUS: no count repeats
    std::vector<U16> first;
    std::vector<U16> second;
    first.reserve(PER_THREAD);
    second.reserve(PER_THREAD);
    auto worker = [this](std::vector<U16>& out) {
        for (U32 i = 0; i < PER_THREAD; i++) {
            out.push_back(this->invoke_to_getApidSeqCountIn(0, ComCfg::Apid::FW_PACKET_TELEM, 0));
        }
    };
    std::thread threadA(worker, std::ref(first));
    std::thread threadB(worker, std::ref(second));
    threadA.join();
    threadB.join();
    // Each thread saw strictly increasing counts
    ASSERT_TRUE(std::is_sorted(first.begin(), first.end()));
    ASSERT_TRUE(std::is_sorted(second.begin(), second.end()));
    // Together the counts are 0 .. 2 * PER_THREAD - 1, each exactly once
    std::vector<U16> all(first);
    all.insert(all.end(), second.begin(), second.end());
    std::sort(all.begin(), all.end());
    ASSERT_EQ(all.size(), 2 * PER_THREAD);
    for (U32 i = 0; i < all.size(); i++) {
        ASSERT_EQ(all[i], i);
    }
}

void ApidSequenceGeneratorTester ::testArgumentUnused() {
    ASSERT_EQ(this->request(ComCfg::Apid::FW_PACKET_HAND, 0), 0);
    ASSERT_EQ(this->request(ComCfg::Apid::FW_PACKET_HAND, 9000), 1);
    ASSERT_EQ(this->request(ComCfg::Apid::FW_PACKET_HAND, 0xFFFF), 2);
    ASSERT_EQ(this->request(ComCfg::Apid::FW_PACKET_HAND, 2), 3);
}

void ApidSequenceGeneratorTester ::testRandomRequests() {
    std::map<ComCfg::Apid::T, U32> model;  // absent: next count is 0
    // Start two APIDs near the wrap so the random walk crosses it
    this->component.m_nextCounts.insert(ComCfg::Apid::FW_PACKET_TELEM, 16300);
    model[ComCfg::Apid::FW_PACKET_TELEM] = 16300;
    this->component.m_nextCounts.insert(ComCfg::Apid::SPP_IDLE_PACKET, 16383);
    model[ComCfg::Apid::SPP_IDLE_PACKET] = 16383;
    for (U32 step = 0; step < 20000; step++) {
        const ComCfg::Apid::T apid = ALL_APIDS[STest::Pick::startLength(0, ComCfg::Apid::NUM_CONSTANTS)];
        const U16 argument = static_cast<U16>(STest::Pick::lowerUpper(0, 0xFFFF));
        const U32 expected = model[apid];
        ASSERT_EQ(this->request(apid, argument), expected) << "step " << step << " APID " << apid;
        model[apid] = (expected + 1) % 16384;
    }
}

}  // namespace Ccsds

}  // namespace Svc

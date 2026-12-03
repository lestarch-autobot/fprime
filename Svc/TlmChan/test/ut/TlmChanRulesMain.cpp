// ======================================================================
// \title  TlmChanRulesMain.cpp
// \brief  Black-box, rules-based tests for TlmChan (random rule dispatch)
// ======================================================================

#include <gtest/gtest.h>
#include <Fw/Test/UnitTest.hpp>
#include "STest/Random/Random.hpp"
#include "TlmChanRulesTester.hpp"

namespace {
constexpr U32 RANDOM_STEPS = 5000;
}

TEST(TlmChanRules, RandomConnected) {
    COMMENT("Random dispatch of the Chan rules against a shadow model, PktSend connected");
    REQUIREMENT("TLC-001");
    REQUIREMENT("TLC-002");
    REQUIREMENT("TLC-003");
    REQUIREMENT("TLC-004");
    REQUIREMENT("TLC-005");
    REQUIREMENT("TLC-006");
    STest::Random::seed();
    Svc::TlmChanRulesTester tester;
    tester.runRandomScenario(RANDOM_STEPS);
}

TEST(TlmChanRules, RandomPktSendDisconnected) {
    COMMENT("Random dispatch of the Chan rules with PktSend unconnected: Run must not downlink or lose values");
    REQUIREMENT("TLC-001");
    REQUIREMENT("TLC-002");
    STest::Random::seed();
    Svc::TlmChanRulesTester tester(false);
    tester.runRandomScenario(RANDOM_STEPS);
}

// ======================================================================
// \title  VersionRulesTester.cpp
// \brief  Black-box, rules-based test harness for Svc::Version
// ======================================================================

#include "VersionRulesTester.hpp"

#include <Fw/Test/UnitTest.hpp>
#include <algorithm>
#include "STest/Random/Random.hpp"
#include "STest/Scenario/BoundedScenario.hpp"
#include "STest/Scenario/RandomScenario.hpp"
#include "versions/version.hpp"

namespace Svc {

namespace {
constexpr U32 RULES_MAX_HISTORY = 100;
constexpr FwEnumStoreType RULES_INSTANCE = 0;
}  // namespace

constexpr FwOpcodeType VersionRulesTester::OPCODE_ENABLE;
constexpr FwOpcodeType VersionRulesTester::OPCODE_VERSION;
constexpr U32 VersionRulesTester::NUM_SLOTS;
constexpr U32 VersionRulesTester::NUM_LIBRARY_CHANNELS;

// ----------------------------------------------------------------------
// Construction and destruction
// ----------------------------------------------------------------------

VersionRulesTester::VersionRulesTester(bool enable)
    : VersionGTestBase("VersionRulesTester", RULES_MAX_HISTORY),
      component("Version"),
      m_enabled(enable),
      m_nextCmdSeq(0),
      m_nextValue(0) {
    this->init();
    this->component.init(RULES_INSTANCE);

    this->connect_to_cmdIn(0, this->component.get_cmdIn_InputPort(0));
    this->component.set_cmdRegOut_OutputPort(0, this->get_from_cmdRegOut(0));
    this->component.set_cmdResponseOut_OutputPort(0, this->get_from_cmdResponseOut(0));
    this->component.set_logOut_OutputPort(0, this->get_from_logOut(0));
#if FW_ENABLE_TEXT_LOGGING == 1
    this->component.set_logTextOut_OutputPort(0, this->get_from_logTextOut(0));
#endif
    this->component.set_timeCaller_OutputPort(0, this->get_from_timeCaller(0));
    this->component.set_tlmOut_OutputPort(0, this->get_from_tlmOut(0));
    this->connect_to_getVersion(0, this->component.get_getVersion_InputPort(0));
    this->connect_to_schedIn(0, this->component.get_schedIn_InputPort(0));
    this->connect_to_setVersion(0, this->component.get_setVersion_InputPort(0));

    this->component.config(enable);
}

VersionRulesTester::~VersionRulesTester() {}

// ----------------------------------------------------------------------
// Helpers
// ----------------------------------------------------------------------

void VersionRulesTester::setCustom(U32 slot) {
    ASSERT_LT(slot, NUM_SLOTS);
    this->clearHistory();
    const Svc::VersionCfg::VersionEnum id(static_cast<Svc::VersionCfg::VersionEnum::T>(slot));
    Fw::String value;
    value.format("ver-%" PRIu32 "-%" PRIu32, slot, this->m_nextValue++);
    Svc::VersionStatus status = ((this->m_nextValue % 2) == 0) ? Svc::VersionStatus::OK : Svc::VersionStatus::FAILURE;
    this->m_slots[slot].set = true;
    this->m_slots[slot].value = value.toChar();
    this->m_slots[slot].status = status;

    this->invoke_to_setVersion(0, id, value, status);

    // A set always produces the event; the channel is written only when verbosity is enabled
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_CustomVersions_SIZE(1);
    ASSERT_EVENTS_CustomVersions(0, id, value.toChar());
    if (this->m_enabled) {
        ASSERT_TLM_SIZE(1);
        this->checkCustomTlm(slot);
    } else {
        ASSERT_TLM_SIZE(0);
    }
    ASSERT_CMD_RESPONSE_SIZE(0);
}

void VersionRulesTester::requestVersion(Svc::VersionType type) {
    this->clearHistory();
    const U32 cmdSeq = this->m_nextCmdSeq++;
    this->sendCmd_VERSION(0, cmdSeq, type);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, OPCODE_VERSION, cmdSeq, Fw::CmdResponse::OK);

    Expect expect;
    switch (type.e) {
        case Svc::VersionType::PROJECT:
            this->expectProject(expect, true);
            break;
        case Svc::VersionType::FRAMEWORK:
            this->expectFramework(expect, true);
            break;
        case Svc::VersionType::LIBRARY:
            this->expectLibrary(expect, true);
            break;
        case Svc::VersionType::CUSTOM:
            this->expectCustomAll(expect, true);
            break;
        case Svc::VersionType::ALL:
            this->expectProject(expect, true);
            this->expectFramework(expect, true);
            this->expectLibrary(expect, true);
            this->expectCustomAll(expect, true);
            break;
        default:
            FAIL() << "Unexpected version type " << type.e;
    }
    ASSERT_EVENTS_SIZE(expect.events);
    ASSERT_TLM_SIZE(expect.tlm);
}

void VersionRulesTester::expectFramework(Expect& expect, bool event) {
    ASSERT_EVENTS_FrameworkVersion_SIZE(event ? 1 : 0);
    if (event) {
        ASSERT_EVENTS_FrameworkVersion(0, Project::Version::FRAMEWORK_VERSION);
        expect.events++;
    }
    ASSERT_TLM_FrameworkVersion_SIZE(1);
    ASSERT_TLM_FrameworkVersion(0, Project::Version::FRAMEWORK_VERSION);
    expect.tlm++;
}

void VersionRulesTester::expectProject(Expect& expect, bool event) {
    ASSERT_EVENTS_ProjectVersion_SIZE(event ? 1 : 0);
    if (event) {
        ASSERT_EVENTS_ProjectVersion(0, Project::Version::PROJECT_VERSION);
        expect.events++;
    }
    ASSERT_TLM_ProjectVersion_SIZE(1);
    ASSERT_TLM_ProjectVersion(0, Project::Version::PROJECT_VERSION);
    expect.tlm++;
}

void VersionRulesTester::expectLibrary(Expect& expect, bool event) {
    const U32 count = static_cast<U32>(Project::Version::LIBRARY_VERSIONS_COUNT);
    // Every library version gets an event, but only the first ten have a channel
    ASSERT_EVENTS_LibraryVersions_SIZE(event ? count : 0);
    for (U32 i = 0; i < count; i++) {
        if (event) {
            ASSERT_EVENTS_LibraryVersions(i, Project::Version::LIBRARY_VERSIONS[i]);
            expect.events++;
        }
        if (i < NUM_LIBRARY_CHANNELS) {
            this->checkLibraryTlm(i);
            expect.tlm++;
        }
    }
}

void VersionRulesTester::expectCustomAll(Expect& expect, bool event) {
    U32 populated = 0;
    for (U32 slot = 0; slot < NUM_SLOTS; slot++) {
        if (!this->m_slots[slot].set) {
            continue;
        }
        if (event) {
            const Svc::VersionCfg::VersionEnum id(static_cast<Svc::VersionCfg::VersionEnum::T>(slot));
            ASSERT_EVENTS_CustomVersions(populated, id, this->m_slots[slot].value.c_str());
            expect.events++;
        }
        if (this->m_enabled) {
            this->checkCustomTlm(slot);
            expect.tlm++;
        }
        populated++;
    }
    ASSERT_EVENTS_CustomVersions_SIZE(event ? populated : 0);
}

// Expands to the check of one numbered telemetry channel
#define VERSION_RULES_TLM_CASE(PREFIX, SLOT, CHANNEL, VALUE) \
    case SLOT:                                               \
        ASSERT_TLM_##PREFIX##CHANNEL##_SIZE(1);              \
        ASSERT_TLM_##PREFIX##CHANNEL(0, VALUE);              \
        break;

void VersionRulesTester::checkCustomTlm(U32 slot) {
    ASSERT_LT(slot, NUM_SLOTS);
    const Svc::CustomVersionDb expected(
        Svc::VersionCfg::VersionEnum(static_cast<Svc::VersionCfg::VersionEnum::T>(slot)),
        Fw::String(this->m_slots[slot].value.c_str()), this->m_slots[slot].status);
    // Enumerator N is reported on channel CustomVersion(N+1)
    switch (slot) {
        VERSION_RULES_TLM_CASE(CustomVersion, 0, 01, expected)
        VERSION_RULES_TLM_CASE(CustomVersion, 1, 02, expected)
        VERSION_RULES_TLM_CASE(CustomVersion, 2, 03, expected)
        VERSION_RULES_TLM_CASE(CustomVersion, 3, 04, expected)
        VERSION_RULES_TLM_CASE(CustomVersion, 4, 05, expected)
        VERSION_RULES_TLM_CASE(CustomVersion, 5, 06, expected)
        VERSION_RULES_TLM_CASE(CustomVersion, 6, 07, expected)
        VERSION_RULES_TLM_CASE(CustomVersion, 7, 08, expected)
        VERSION_RULES_TLM_CASE(CustomVersion, 8, 09, expected)
        VERSION_RULES_TLM_CASE(CustomVersion, 9, 10, expected)
        VERSION_RULES_TLM_CASE(CustomVersion, 10, 11, expected)
        VERSION_RULES_TLM_CASE(CustomVersion, 11, 12, expected)
        VERSION_RULES_TLM_CASE(CustomVersion, 12, 13, expected)
        VERSION_RULES_TLM_CASE(CustomVersion, 13, 14, expected)
        VERSION_RULES_TLM_CASE(CustomVersion, 14, 15, expected)
        VERSION_RULES_TLM_CASE(CustomVersion, 15, 16, expected)
        VERSION_RULES_TLM_CASE(CustomVersion, 16, 17, expected)
        VERSION_RULES_TLM_CASE(CustomVersion, 17, 18, expected)
        VERSION_RULES_TLM_CASE(CustomVersion, 18, 19, expected)
        VERSION_RULES_TLM_CASE(CustomVersion, 19, 20, expected)
        VERSION_RULES_TLM_CASE(CustomVersion, 20, 21, expected)
        VERSION_RULES_TLM_CASE(CustomVersion, 21, 22, expected)
        VERSION_RULES_TLM_CASE(CustomVersion, 22, 23, expected)
        VERSION_RULES_TLM_CASE(CustomVersion, 23, 24, expected)
        VERSION_RULES_TLM_CASE(CustomVersion, 24, 25, expected)
        VERSION_RULES_TLM_CASE(CustomVersion, 25, 26, expected)
        VERSION_RULES_TLM_CASE(CustomVersion, 26, 27, expected)
        VERSION_RULES_TLM_CASE(CustomVersion, 27, 28, expected)
        VERSION_RULES_TLM_CASE(CustomVersion, 28, 29, expected)
        VERSION_RULES_TLM_CASE(CustomVersion, 29, 30, expected)
        VERSION_RULES_TLM_CASE(CustomVersion, 30, 31, expected)
        VERSION_RULES_TLM_CASE(CustomVersion, 31, 32, expected)
        default:
            FAIL() << "No telemetry channel for custom slot " << slot;
    }
}

void VersionRulesTester::checkLibraryTlm(U32 index) {
    const char* const expected = Project::Version::LIBRARY_VERSIONS[index];
    switch (index) {
        VERSION_RULES_TLM_CASE(LibraryVersion, 0, 01, expected)
        VERSION_RULES_TLM_CASE(LibraryVersion, 1, 02, expected)
        VERSION_RULES_TLM_CASE(LibraryVersion, 2, 03, expected)
        VERSION_RULES_TLM_CASE(LibraryVersion, 3, 04, expected)
        VERSION_RULES_TLM_CASE(LibraryVersion, 4, 05, expected)
        VERSION_RULES_TLM_CASE(LibraryVersion, 5, 06, expected)
        VERSION_RULES_TLM_CASE(LibraryVersion, 6, 07, expected)
        VERSION_RULES_TLM_CASE(LibraryVersion, 7, 08, expected)
        VERSION_RULES_TLM_CASE(LibraryVersion, 8, 09, expected)
        VERSION_RULES_TLM_CASE(LibraryVersion, 9, 10, expected)
        default:
            FAIL() << "No telemetry channel for library version " << index;
    }
}

void VersionRulesTester::runRandomScenario(U32 steps) {
    Versions__Start start;
    Versions__SetCustom setCustomRule;
    Versions__GetCustom getCustom;
    Versions__EnableCmd enableCmd;
    Versions__VersionCmd versionCmd;
    Versions__Sched sched;
    STest::Rule<VersionRulesTester>* rules[] = {&start, &setCustomRule, &getCustom, &enableCmd, &versionCmd, &sched};
    STest::RandomScenario<VersionRulesTester> random("Random Versions rules", rules, FW_NUM_ARRAY_ELEMENTS(rules));
    STest::BoundedScenario<VersionRulesTester> bounded("Bounded random Versions rules", random, steps);
    const U32 applied = bounded.run(*this);
    ASSERT_EQ(steps, applied);
}

void VersionRulesTester::runAllSlots() {
    for (U32 slot = 0; slot < NUM_SLOTS; slot++) {
        this->setCustom(slot);
    }
    this->requestVersion(Svc::VersionType::CUSTOM);
    this->requestVersion(Svc::VersionType::ALL);
    this->requestVersion(Svc::VersionType::LIBRARY);
    this->requestVersion(Svc::VersionType::FRAMEWORK);
    this->requestVersion(Svc::VersionType::PROJECT);
}

}  // namespace Svc

// ----------------------------------------------------------------------
// Tests
// ----------------------------------------------------------------------

namespace {
constexpr U32 RANDOM_STEPS = 2000;

void traceRequirements() {
    REQUIREMENT("SVC-VERSION-001");
    REQUIREMENT("SVC-VERSION-002");
    REQUIREMENT("SVC-VERSION-003");
    REQUIREMENT("SVC-VERSION-004");
    REQUIREMENT("SVC-VERSION-005");
    REQUIREMENT("SVC-VERSION-006");
    REQUIREMENT("SVC-VERSION-007");
    REQUIREMENT("SVC-VERSION-008");
    REQUIREMENT("SVC-VERSION-009");
    REQUIREMENT("SVC-VERSION-010");
    REQUIREMENT("SVC-VERSION-011");
    REQUIREMENT("SVC-VERSION-012");
    REQUIREMENT("SVC-VERSION-013");
    REQUIREMENT("SVC-VERSION-014");
    REQUIREMENT("SVC-VERSION-015");
    REQUIREMENT("SVC-VERSION-016");
}
}  // namespace

TEST(VersionRules, RandomStartEnabled) {
    COMMENT("Random dispatch of the Versions rules against a shadow model, verbosity enabled at start-up");
    traceRequirements();
    STest::Random::seed();
    Svc::VersionRulesTester tester(true);
    tester.runRandomScenario(RANDOM_STEPS);
}

TEST(VersionRules, RandomStartDisabled) {
    COMMENT("Random dispatch of the Versions rules against a shadow model, verbosity disabled at start-up");
    traceRequirements();
    STest::Random::seed();
    Svc::VersionRulesTester tester(false);
    tester.runRandomScenario(RANDOM_STEPS);
}

TEST(VersionRules, AllCustomSlots) {
    COMMENT("Populate every configured custom slot, then request each version type");
    REQUIREMENT("SVC-VERSION-008");
    REQUIREMENT("SVC-VERSION-013");
    REQUIREMENT("SVC-VERSION-014");
    Svc::VersionRulesTester tester(true);
    tester.runAllSlots();
}

// ======================================================================
// \title  VersionRulesTester.hpp
// \brief  Black-box, rules-based test harness for Svc::Version
//
// This tester drives Version exclusively through its commands, ports and
// public configuration calls, and checks only what leaves the component
// (events, telemetry, command responses, port return values). It is
// deliberately NOT a friend of Version and never reads component internals.
// Expected results come from a shadow model of the custom version table.
// ======================================================================

#ifndef SVC_VERSION_RULES_TESTER_HPP
#define SVC_VERSION_RULES_TESTER_HPP

#include <string>

#include "Svc/Version/Version.hpp"
#include "TestUtils/RuleBasedTesting.hpp"
#include "VersionGTestBase.hpp"

namespace Svc {

class VersionRulesTester : public VersionGTestBase {
  public:
    //! Construct the tester
    //! \param enable: start-up verbosity passed to Version::config
    explicit VersionRulesTester(bool enable);

    ~VersionRulesTester();

  public:
    // ----------------------------------------------------------------------
    // Rules (group: Versions)
    // ----------------------------------------------------------------------

    //! Emit the start-up versions
    FW_RBT_DEFINE_RULE(VersionRulesTester, Versions, Start);

    //! Set a custom version through the setVersion port
    FW_RBT_DEFINE_RULE(VersionRulesTester, Versions, SetCustom);

    //! Read a custom version through the getVersion port
    FW_RBT_DEFINE_RULE(VersionRulesTester, Versions, GetCustom);

    //! ENABLE command
    FW_RBT_DEFINE_RULE(VersionRulesTester, Versions, EnableCmd);

    //! VERSION command with a random version type
    FW_RBT_DEFINE_RULE(VersionRulesTester, Versions, VersionCmd);

    //! Periodic re-emission through schedIn
    FW_RBT_DEFINE_RULE(VersionRulesTester, Versions, Sched);

  public:
    //! Apply the Versions rules in a random order
    void runRandomScenario(U32 steps);

    //! Set every custom slot, then request every version type
    void runAllSlots();

  private:
    // Command opcodes as declared in Version.fpp (the component's own constants are not public)
    static constexpr FwOpcodeType OPCODE_ENABLE = 0;
    static constexpr FwOpcodeType OPCODE_VERSION = 1;

    //! Number of custom version slots in the configured VersionEnum
    static constexpr U32 NUM_SLOTS = Svc::VersionCfg::VersionEnum::NUM_CONSTANTS;

    //! Number of library version telemetry channels
    static constexpr U32 NUM_LIBRARY_CHANNELS = 10;

    //! Expected content of one custom version slot
    struct Slot {
        bool set = false;
        std::string value;
        Svc::VersionStatus status = Svc::VersionStatus::FAILURE;
    };

    //! Running expectation for one checked response
    struct Expect {
        U32 events = 0;
        U32 tlm = 0;
        U32 libraryEvents = 0;
    };

    // ----------------------------------------------------------------------
    // Helpers
    // ----------------------------------------------------------------------

    //! Set one custom slot through the port and check the outputs
    void setCustom(U32 slot);

    //! Send VERSION and check the outputs
    void requestVersion(Svc::VersionType type);

    //! Check framework version outputs
    void expectFramework(Expect& expect, bool event);

    //! Check project version outputs
    void expectProject(Expect& expect, bool event);

    //! Check library version outputs
    void expectLibrary(Expect& expect, bool event);

    //! Check outputs for every populated custom slot
    void expectCustomAll(Expect& expect, bool event);

    //! Check the telemetry written for one custom slot (first entry on its channel)
    void checkCustomTlm(U32 slot);

    //! Check the telemetry written for one library version (first entry on its channel)
    void checkLibraryTlm(U32 index);

  private:
    Version component;        //!< The component under test
    bool m_enabled;           //!< Expected verbosity
    Slot m_slots[NUM_SLOTS];  //!< Shadow custom version table
    U32 m_nextCmdSeq;         //!< Command sequence number generator
    U32 m_nextValue;          //!< Generator for distinct version strings
};

}  // namespace Svc

#endif

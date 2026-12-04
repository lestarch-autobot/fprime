// ======================================================================
// \title  PassiveRateGroupRulesTester.hpp
// \brief  Black-box, rules-based test harness for PassiveRateGroup
//
// This tester drives PassiveRateGroup exclusively through its CycleIn
// port, its command and its public configure calls, and checks only what
// leaves the component (member port calls, telemetry, command responses).
// It is deliberately NOT a friend of PassiveRateGroup and never reads
// component internals. Cycle times come from the real clock, so the
// shadow model checks them for consistency instead of exact values.
// ======================================================================

#ifndef SVC_PASSIVERATEGROUP_RULES_TESTER_HPP
#define SVC_PASSIVERATEGROUP_RULES_TESTER_HPP

#include <vector>

#include "PassiveRateGroupGTestBase.hpp"
#include "Svc/PassiveRateGroup/PassiveRateGroup.hpp"
#include "TestUtils/RuleBasedTesting.hpp"

namespace Svc {

class PassiveRateGroupRulesTester : public PassiveRateGroupGTestBase {
  public:
    //! Construct the tester
    //! \param connectEvery: connect every Nth member port (1 connects all of them)
    explicit PassiveRateGroupRulesTester(FwIndexType connectEvery = 1);

    ~PassiveRateGroupRulesTester();

  public:
    // ----------------------------------------------------------------------
    // Rules (group: Group)
    // ----------------------------------------------------------------------

    //! Run one cycle
    FW_RBT_DEFINE_RULE(PassiveRateGroupRulesTester, Group, Cycle);

    //! CLEAR_STATISTICS command
    FW_RBT_DEFINE_RULE(PassiveRateGroupRulesTester, Group, ClearStatistics);

    //! Configure new contexts with the array interface
    FW_RBT_DEFINE_RULE(PassiveRateGroupRulesTester, Group, Configure);

    //! Configure new contexts with the deprecated pointer interface
    FW_RBT_DEFINE_RULE(PassiveRateGroupRulesTester, Group, ConfigureDeprecated);

  public:
    //! Apply the Group rules in a random order
    void runRandomScenario(U32 steps);

  private:
    //! Number of member ports
    static constexpr FwIndexType NUM_PORTS = PassiveRateGroup::CONNECTION_COUNT_MAX;

    //! Command opcode as declared in PassiveRateGroup.fpp (the component's own constant is not public)
    static constexpr FwOpcodeType OPCODE_CLEAR_STATISTICS = 0;

    // ----------------------------------------------------------------------
    // Handlers for typed from ports
    // ----------------------------------------------------------------------

    void from_RateGroupMemberOut_handler(FwIndexType portNum, U32 context) override;

    // ----------------------------------------------------------------------
    // Helpers
    // ----------------------------------------------------------------------

    //! Whether member port is connected
    bool isConnected(FwIndexType port) const;

    //! Pick new random contexts into the shadow model
    void pickContexts();

    //! Check the telemetry written by configure and reset the reported values
    void checkConfigureTelemetry();

  private:
    PassiveRateGroup component;                    //!< The component under test
    const FwIndexType m_connectEvery;              //!< Every Nth member port is connected
    U32 m_contexts[NUM_PORTS];                     //!< Shadow contexts
    U32 m_cycles;                                  //!< Expected cycle count
    U32 m_max;                                     //!< Expected maximum cycle time since the last clear
    U32 m_maxReported;                             //!< Last MaxCycleTime written to telemetry
    U32 m_portHwm[NUM_PORTS];                      //!< Expected per-port high water marks since the last clear
    PassiveRateGroup_CycleTime m_portHwmReported;  //!< Last PortCycleTimeHWM written to telemetry
    U32 m_nextCmdSeq;                              //!< Command sequence number generator
    std::vector<FwIndexType> m_calledPorts;        //!< Member ports called in the current cycle
};

}  // namespace Svc

#endif

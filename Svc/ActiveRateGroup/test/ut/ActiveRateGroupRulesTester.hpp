// ======================================================================
// \title  ActiveRateGroupRulesTester.hpp
// \brief  Black-box, rules-based test harness for ActiveRateGroup
//
// This tester drives ActiveRateGroup exclusively through its input ports
// and public configure calls, and checks only what leaves the component
// (member port calls, events, telemetry, ping responses). It is
// deliberately NOT a friend of ActiveRateGroup and never reads component
// internals. Queued messages are dispatched one at a time on the test
// thread; a cycle slip is produced the way it happens in flight, by a new
// CycleIn arriving while the members of the current cycle are running.
// ======================================================================

#ifndef SVC_ACTIVERATEGROUP_RULES_TESTER_HPP
#define SVC_ACTIVERATEGROUP_RULES_TESTER_HPP

#include <deque>
#include <vector>

#include "ActiveRateGroupGTestBase.hpp"
#include "Svc/ActiveRateGroup/ActiveRateGroup.hpp"
#include "TestUtils/RuleBasedTesting.hpp"

namespace Svc {

class ActiveRateGroupRulesTester : public ActiveRateGroupGTestBase {
  public:
    //! Construct the tester
    //! \param connectEvery: connect every Nth member port (1 connects all of them)
    explicit ActiveRateGroupRulesTester(FwIndexType connectEvery = 1);

    ~ActiveRateGroupRulesTester();

  public:
    // ----------------------------------------------------------------------
    // Rules (group: Group)
    // ----------------------------------------------------------------------

    //! Queue a cycle
    FW_RBT_DEFINE_RULE(ActiveRateGroupRulesTester, Group, QueueCycle);

    //! Queue a ping
    FW_RBT_DEFINE_RULE(ActiveRateGroupRulesTester, Group, QueuePing);

    //! Dispatch the next queued message; a cycle completes on time
    FW_RBT_DEFINE_RULE(ActiveRateGroupRulesTester, Group, Dispatch);

    //! Dispatch a cycle during which the next cycle arrives (cycle slip)
    FW_RBT_DEFINE_RULE(ActiveRateGroupRulesTester, Group, DispatchSlip);

    //! Fill the queue until messages are dropped
    FW_RBT_DEFINE_RULE(ActiveRateGroupRulesTester, Group, Overflow);

    //! Configure new contexts with the array interface
    FW_RBT_DEFINE_RULE(ActiveRateGroupRulesTester, Group, Configure);

    //! Configure new contexts with the deprecated pointer interface
    FW_RBT_DEFINE_RULE(ActiveRateGroupRulesTester, Group, ConfigureDeprecated);

  public:
    //! Apply the Group rules in a random order
    void runRandomScenario(U32 steps);

  private:
    //! Number of member ports
    static constexpr FwIndexType NUM_PORTS = ActiveRateGroup::CONNECTION_COUNT_MAX;

    //! Queue depth given to the component
    static constexpr FwSizeType QUEUE_DEPTH = 10;

    //! One message expected in the component queue
    struct Message {
        bool isCycle;  //!< Cycle (true) or ping (false)
        U32 key;       //!< Ping key
    };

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

    //! Send a cycle to the component and update the shadow queue
    void sendCycle();

    //! Send a ping to the component and update the shadow queue
    void sendPing();

    //! Dispatch the message at the head of the queue and check its outputs
    //! \param slip: for a cycle, deliver the next cycle while the members run
    void dispatchHead(bool slip);

  private:
    ActiveRateGroup component;               //!< The component under test
    const FwIndexType m_connectEvery;        //!< Every Nth member port is connected
    U32 m_contexts[NUM_PORTS];               //!< Shadow contexts
    std::deque<Message> m_queue;             //!< Shadow of the component queue
    U32 m_cycles;                            //!< Cycles completed
    U32 m_slips;                             //!< Expected cycle slips
    U32 m_throttle;                          //!< Expected slip-event throttle count
    U32 m_max;                               //!< Expected maximum cycle time
    bool m_maxWritten;                       //!< RgMaxTime has been written at least once
    bool m_slipDuringCycle;                  //!< Deliver a cycle from inside the member call
    bool m_slipDelivered;                    //!< The in-cycle delivery happened
    std::vector<FwIndexType> m_calledPorts;  //!< Member ports called in the current cycle
};

}  // namespace Svc

#endif

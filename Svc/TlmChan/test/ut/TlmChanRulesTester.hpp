// ======================================================================
// \title  TlmChanRulesTester.hpp
// \brief  Black-box, rules-based test harness for TlmChan
//
// This tester drives TlmChan exclusively through its ports (TlmRecv, TlmGet,
// Run, pingIn) and checks only what leaves the component (TlmGet results,
// PktSend packets, pingOut, events). It is deliberately NOT a friend of
// TlmChan and never reads component internals. Expected results come from a
// shadow model of the documented double-buffered telemetry store.
// ======================================================================

#ifndef SVC_TLMCHAN_RULES_TESTER_HPP
#define SVC_TLMCHAN_RULES_TESTER_HPP

#include <map>
#include <vector>

#include <config/TlmChanImplCfg.hpp>
#include "Svc/TlmChan/TlmChan.hpp"
#include "TestUtils/RuleBasedTesting.hpp"
#include "TlmChanGTestBase.hpp"

namespace Svc {

class TlmChanRulesTester : public TlmChanGTestBase {
  public:
    //! Construct the tester
    //! \param connectPktSend: when false the PktSend output port is left unconnected
    explicit TlmChanRulesTester(bool connectPktSend = true);

    ~TlmChanRulesTester();

  public:
    // ----------------------------------------------------------------------
    // Rules (group: Chan)
    // ----------------------------------------------------------------------

    //! Write a channel that has never been written
    FW_RBT_DEFINE_RULE(TlmChanRulesTester, Chan, RecvNew);

    //! Write a channel that has been written before
    FW_RBT_DEFINE_RULE(TlmChanRulesTester, Chan, RecvExisting);

    //! Read back a channel that has been written before
    FW_RBT_DEFINE_RULE(TlmChanRulesTester, Chan, GetKnown);

    //! Read back a channel that has never been stored
    FW_RBT_DEFINE_RULE(TlmChanRulesTester, Chan, GetUnknown);

    //! Invoke Run and check the downlinked packets
    FW_RBT_DEFINE_RULE(TlmChanRulesTester, Chan, Run);

    //! Ping the component
    FW_RBT_DEFINE_RULE(TlmChanRulesTester, Chan, Ping);

    //! Fill the active store to capacity so the next new channel is dropped
    FW_RBT_DEFINE_RULE(TlmChanRulesTester, Chan, FillStore);

  public:
    //! Apply the Chan rules in a random order
    void runRandomScenario(U32 steps);

  private:
    // ----------------------------------------------------------------------
    // Handlers for typed from ports
    // ----------------------------------------------------------------------

    void from_PktSend_handler(const FwIndexType portNum, Fw::ComBuffer& data, U32 context) override;

    void from_pingOut_handler(const FwIndexType portNum, U32 key) override;

  private:
    // ----------------------------------------------------------------------
    // Shadow model
    // ----------------------------------------------------------------------

    //! One stored channel value
    struct Value {
        Fw::Time time;
        std::vector<U8> data;
        bool updated;
    };

    //! One of the two telemetry stores
    struct Store {
        std::map<FwChanIdType, Value> values;  //!< Stored channels
        std::vector<FwChanIdType> order;       //!< Channel IDs in order of first write
    };

    // ----------------------------------------------------------------------
    // Helpers
    // ----------------------------------------------------------------------

    //! Pick a time tag from a small space so equal, older, newer and incomparable tags all occur
    static Fw::Time pickTime();

    //! Pick a channel ID that has never been written to either store
    FwChanIdType pickUnknownId() const;

    //! Send a random value for a channel through TlmRecv and check the result against the model
    void recv(FwChanIdType id);

    //! Read a channel through TlmGet and check the result against the model
    void get(FwChanIdType id);

    //! Check the packets captured from PktSend against the expected channel sequence
    void checkPackets(const std::vector<FwChanIdType>& expectedIds, const Store& source);

  private:
    TlmChan component;                     //!< The component under test
    const bool m_pktSendConnected;         //!< Whether PktSend is connected
    Store m_stores[2];                     //!< Shadow stores
    U8 m_active;                           //!< Index of the shadow store receiving writes
    std::vector<FwChanIdType> m_known;     //!< Every channel ID stored so far
    U32 m_capCount;                        //!< Expected number of capped Run invocations
    U32 m_dropCount;                       //!< Number of channels dropped because the store was full
    std::vector<Fw::ComBuffer> m_packets;  //!< Packets captured from PktSend
};

}  // namespace Svc

#endif

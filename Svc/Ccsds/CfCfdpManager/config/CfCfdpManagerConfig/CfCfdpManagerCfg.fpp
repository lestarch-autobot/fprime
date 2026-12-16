# ======================================================================
# CfCfdpManagerCfg.fpp
# CfCfdpManager configuration with one element per channel
#
# A project that changes NumChannels (CfdpCfg.fpp) overrides this file, CfdpCfg.hpp
# and CfCfdpEngineCfg.h with it. The FPP check fails when a constant here does not
# have NumChannels elements.
# ======================================================================

module Svc {
    module Ccsds {
        module Cfdp {
            @ Default number of times a channel sends a PDU that awaits an ACK again (EOF, FIN), and of NAK rounds
            constant CfDefaultAckLimit = 10

            @ Default ACK timer of a channel, in seconds
            constant CfDefaultAckTimerSec = 2

            @ Default inactivity timer of a channel, in seconds
            constant CfDefaultInactivityTimerSec = 120

            @ Default largest number of PDUs a channel sends in one cycle
            constant CfDefaultMaxOutgoingPdusPerCycle = 64

            @ Default of the CfCfdpManager ChannelConfig parameter: the values of CfdpManager's default
            constant CfDefaultChannelConfig = [
                {
                    ack_limit = CfDefaultAckLimit,
                    nack_limit = CfDefaultAckLimit,
                    ack_timer = CfDefaultAckTimerSec,
                    inactivity_timer = CfDefaultInactivityTimerSec,
                    dequeue_enabled = Fw.Enabled.ENABLED,
                    move_dir = "",
                    max_outgoing_pdus_per_cycle = CfDefaultMaxOutgoingPdusPerCycle,
                    tmp_dir = "/tmp",
                    fail_dir = "/fail",
                    rx_dir = "",
                    rx_keep_incomplete = Cfdp.Keep.KEEP
                },
                {
                    ack_limit = CfDefaultAckLimit,
                    nack_limit = CfDefaultAckLimit,
                    ack_timer = CfDefaultAckTimerSec,
                    inactivity_timer = CfDefaultInactivityTimerSec,
                    dequeue_enabled = Fw.Enabled.ENABLED,
                    move_dir = "",
                    max_outgoing_pdus_per_cycle = CfDefaultMaxOutgoingPdusPerCycle,
                    tmp_dir = "/tmp",
                    fail_dir = "/fail",
                    rx_dir = "",
                    rx_keep_incomplete = Cfdp.Keep.KEEP
                }
            ]

            @ Default of the CfCfdpManager ChannelPeers parameter: no channel is bound to a remote entity
            constant CfDefaultChannelPeers = [
                { bound = Fw.Enabled.DISABLED, entity = 0 },
                { bound = Fw.Enabled.DISABLED, entity = 0 }
            ]
        }
    }
}

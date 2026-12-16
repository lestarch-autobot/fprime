# ======================================================================
# CfdpManagerCfg.fpp
# CfdpManager configuration that depends on framework types
# ======================================================================

module Svc {
    module Ccsds {
        module Cfdp {
            @ Default number of times a channel retries an ACK-awaited PDU (EOF, FIN)
            constant DefaultAckLimit = 10

            @ Default number of times a channel retries a NAK before giving up
            constant DefaultNackLimit = 10

            @ Default ACK timer of a channel, in seconds
            constant DefaultAckTimer = 2

            @ Default inactivity timer of a channel, in seconds
            constant DefaultInactivityTimer = 120

            @ Default maximum number of PDUs a channel sends per cycle
            constant DefaultMaxOutgoingPdusPerCycle = 64

            @ @brief Default value of the CfdpManager ChannelConfig parameter
            @
            @ @par Description:
            @      The configuration each channel starts with, until the parameter is set.
            @
            @ @par Limits:
            @      Must have exactly NumChannels (CfdpCfg.fpp) elements; the FPP check fails
            @      otherwise.
            constant DefaultChannelConfig = [
                {
                    ack_limit = DefaultAckLimit,
                    nack_limit = DefaultNackLimit,
                    ack_timer = DefaultAckTimer,
                    inactivity_timer = DefaultInactivityTimer,
                    dequeue_enabled = Fw.Enabled.ENABLED,
                    move_dir = "",
                    max_outgoing_pdus_per_cycle = DefaultMaxOutgoingPdusPerCycle,
                    tmp_dir = "/tmp",
                    fail_dir = "/fail",
                    rx_dir = "",
                    rx_keep_incomplete = Cfdp.Keep.KEEP
                },
                {
                    ack_limit = DefaultAckLimit,
                    nack_limit = DefaultNackLimit,
                    ack_timer = DefaultAckTimer,
                    inactivity_timer = DefaultInactivityTimer,
                    dequeue_enabled = Fw.Enabled.ENABLED,
                    move_dir = "",
                    max_outgoing_pdus_per_cycle = DefaultMaxOutgoingPdusPerCycle,
                    tmp_dir = "/tmp",
                    fail_dir = "/fail",
                    rx_dir = "",
                    rx_keep_incomplete = Cfdp.Keep.KEEP
                }
            ]
        }
    }
}

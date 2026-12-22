module Svc {
module Ccsds {
    @ Validates the Packet Sequence Count of received Space Packets, per APID
    passive component ApidSequenceValidator {

        @ Port to validate a received sequence count for a given APID; returns the low 14 bits of that count for every APID
        guarded input port validateApidSeqCountIn: Ccsds.ApidSequenceCount

        @ A received sequence count differed from the expected one: packets were dropped, repeated or reordered
        event SequenceCountMismatch(
            apid: ComCfg.Apid @< APID of the received packet
            received: U16 @< Low 14 bits of the sequence count carried by the received packet (0 to 16383)
            expected: U16 @< Sequence count expected for this APID (0 to 16383)
        ) \
            severity warning low \
            format "Sequence count mismatch for APID {}: packets dropped, repeated or reordered. Received: {} | Expected: {}" \
            throttle 5

        @ A SET_REPORTING command was carried out
        event ReportingSet(
            enabled: Fw.Enabled @< State of mismatch event reporting after the command
        ) \
            severity activity high \
            format "Sequence count mismatch reporting {}"

        @ Mismatches detected since startup, including those with no event; holds at the FwSizeType maximum
        telemetry MismatchCount: FwSizeType update on change

        @ Whether mismatches are reported as SequenceCountMismatch events
        telemetry ReportingEnabled: Fw.Enabled update on change

        @ Enable or disable the SequenceCountMismatch event; mismatches are counted and expected counts tracked either way
        guarded command SET_REPORTING(
            enabled: Fw.Enabled @< ENABLED to report mismatches as events, DISABLED to only count them
        )

        ###############################################################################
        # Standard AC Ports: Required for Channels, Events, Commands, and Parameters  #
        ###############################################################################
        @ Port for requesting the current time
        time get port timeCaller

        @ Port for sending textual representation of events
        text event port logTextOut

        @ Port for sending events to downlink
        event port logOut

        @ Port for sending telemetry channels to downlink
        telemetry port tlmOut

        @ Port for receiving commands
        command recv port cmdIn

        @ Port for registering commands
        command reg port cmdRegOut

        @ Port for sending command responses
        command resp port cmdResponseOut
    }
}
}

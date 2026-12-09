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
            throttle 5 every {seconds = 60}

        @ Mismatches detected since startup, including those the event throttle suppressed; holds at 4294967295
        telemetry MismatchCount: U32 update on change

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
    }
}
}

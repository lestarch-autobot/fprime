module Svc {
module Ccsds {
    @ Validates the Packet Sequence Count of received Space Packets, per APID
    passive component ApidSequenceValidator {

        @ Port to validate a received sequence count for a given APID; returns the low 14 bits of that count
        guarded input port validateApidSeqCountIn: Ccsds.ApidSequenceCount

        @ A received sequence count differed from the expected one: packets were dropped, repeated or reordered
        event SequenceCountMismatch(
            apid: ComCfg.Apid @< APID of the received packet
            received: U16 @< Sequence count carried by the received packet
            expected: U16 @< Sequence count expected for this APID
        ) \
            severity warning low \
            format "Unexpected sequence count for APID {}. Packets may have been dropped. Received: {} | Expected: {}" \
            throttle 5 every {seconds = 60}

        ###############################################################################
        # Standard AC Ports: Required for Channels, Events, Commands, and Parameters  #
        ###############################################################################
        @ Port for requesting the current time
        time get port timeCaller

        @ Port for sending textual representation of events
        text event port logTextOut

        @ Port for sending events to downlink
        event port logOut
    }
}
}

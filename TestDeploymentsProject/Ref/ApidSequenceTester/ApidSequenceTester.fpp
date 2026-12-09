module Ref {

    @ Test harness component: calls the APID sequence count ports on command and reports what they returned
    passive component ApidSequenceTester {

        @ Calls the validation port of the unit under test
        output port validateOut: Svc.Ccsds.ApidSequenceCount

        @ Calls the generation port of the unit under test
        output port requestOut: Svc.Ccsds.ApidSequenceCount

        @ Validate `length` counts first, first + 1, ... on one APID
        sync command VALIDATE(
            apid: ComCfg.Apid @< APID the counts are validated for
            first: U16 @< First count sent, all 16 bits
            length: U16 @< Number of counts sent, 1 or more
        )

        @ Validate `length` counts first, first + step, ... on one APID inside one command
        sync command VALIDATE_STEP(
            apid: ComCfg.Apid @< APID the counts are validated for
            first: U16 @< First count sent, all 16 bits
            step: U16 @< Added to the count after each call, modulo 65536
            length: U16 @< Number of counts sent, 1 or more
        )

        @ Request `length` counts for one APID
        sync command REQUEST(
            apid: ComCfg.Apid @< APID the counts are requested for
            length: U16 @< Number of counts requested, 1 or more
        )

        @ A VALIDATE or VALIDATE_STEP command made all its calls
        event ValidateDone(
            apid: ComCfg.Apid @< APID of the command
            first: U16 @< First count sent
            length: U16 @< Number of counts sent
            lastReturned: U16 @< Value the validation port returned for the last call
        ) \
            severity activity high \
            format "ApidSequenceTester validate done apid {} first {} length {} returned {}"

        @ A command was rejected because its length is 0; no call was made
        event LengthInvalid(
            opCode: FwOpcodeType @< Opcode of the rejected command
        ) \
            severity warning low \
            format "ApidSequenceTester command {} rejected: length is 0"

        @ A REQUEST command made all its calls
        event RequestDone(
            apid: ComCfg.Apid @< APID of the command
            length: U16 @< Number of counts requested
            first: U16 @< First count returned
            last: U16 @< Last count returned
            breaks: U16 @< Returned counts that are not the count before them plus one, modulo 16384
        ) \
            severity activity high \
            format "ApidSequenceTester request done apid {} length {} first {} last {} breaks {}"

        ###############################################################################
        # Standard AC Ports: Required for Channels, Events, Commands, and Parameters  #
        ###############################################################################
        @ Port for requesting the current time
        time get port timeCaller

        @ Port for sending textual representation of events
        text event port logTextOut

        @ Port for sending events to downlink
        event port logOut

        @ Port for receiving commands
        command recv port cmdIn

        @ Port for registering commands
        command reg port cmdRegOut

        @ Port for sending command responses
        command resp port cmdResponseOut

    }

}

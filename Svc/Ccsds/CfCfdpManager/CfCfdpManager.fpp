module Svc {
    module Ccsds {
        module Cfdp {
            @CFDP file transfer built on the unmodified NASA cFS CF engine; drop-in replacement for CfdpManager
    active component CfCfdpManager {
#The command, parameter and telemetry dictionaries are those of CfdpManager, by inclusion
        include "../CfdpManager/Commands.fppi"
        include "Events.fppi"
        include "../CfdpManager/Parameters.fppi"
        include "../CfdpManager/Telemetry.fppi"

#-- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- --
#System ports
#-- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- --

        @ Run port which must be invoked at 1 Hz in order to satisfy CFDP timer logic
        async input port run1Hz: Svc.Sched

        @ Ping in
        async input port pingIn: Svc.Ping drop

        @ Ping out
        output port pingOut: Svc.Ping

#-- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- --
#Output ports : PDUs toward the remote entity
#-- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- --

        @ Port for outputting PDU data
        output port dataOut: [NumChannels] Fw.BufferSend

        @ Buffer that was sent via the dataOut port and is now being returned
        async input port dataReturnIn: [NumChannels] Fw.BufferSend

        @ Port for allocating buffers to hold PDU data
        output port bufferAllocate: [NumChannels] Fw.BufferGet

        @ Port for deallocating buffers allocated for PDU data
        output port bufferDeallocate: [NumChannels] Fw.BufferSend

#-- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- --
#Input ports : PDUs from the remote entity
#-- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- --

        @ Port for input PDU data. The handler only queues the buffer for the component thread, and returns
        @ it when received PDUs already hold their share of the component queue
        guarded input port dataIn: [NumChannels] Fw.BufferSend

        @ A received PDU buffer on its way to the component thread
        internal port pduIn(channel: U8, buffer: Fw.Buffer) hook

        @ Port for returning ownership of Fw::Buffer to the dataIn sender
        output port dataInReturn: [NumChannels] Fw.BufferSend

#-- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- --
#File transfer ports(Svc.FileDownlink compatible)
#-- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- --

        @ File send request port
        guarded input port fileIn: Svc.SendFileRequest

        @ File send complete notification port
        output port fileDoneOut: Svc.SendFileComplete

#-- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- --
#Special ports
#-- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- --

        @ Port for requesting the current time
        time get port timeCaller

        @ Enables command handling
        import Fw.Command

        @ Enables event handling
        import Fw.Event

        @ Enables telemetry channel handling
        import Fw.Channel

        @ Port to return the value of a parameter
        param get port prmGetOut

        @ Port to set the value of a parameter
        param set port prmSetOut
            }
        }
    }
}

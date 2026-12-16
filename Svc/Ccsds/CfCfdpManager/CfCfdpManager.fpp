module Svc {
    module Ccsds {
        module Cfdp {
    @ CFDP file transfer built on the unmodified NASA cFS CF engine; drop-in replacement for CfdpManager
    active component CfCfdpManager {
        # The command and telemetry dictionaries are those of CfdpManager, by inclusion; the parameters are
        # those of CfdpManager and ChannelPeers (Parameters.fppi)
        include "../CfdpManager/Commands.fppi"
        include "Events.fppi"
        include "EngineEvents.fppi"
        include "Parameters.fppi"
        include "../CfdpManager/Telemetry.fppi"

        # ----------------------------------------------------------------------
        # System ports
        # ----------------------------------------------------------------------

        @ Engine cycle. Invoke it at the rate given to configure() as ticks per second, which keeps the
        @ timers of the parameters and commands in seconds
        async input port run: Svc.Sched

        @ Ping in
        async input port pingIn: Svc.Ping drop

        @ Ping out
        output port pingOut: Svc.Ping

        # ----------------------------------------------------------------------
        # Output ports : PDUs toward the remote entity
        # ----------------------------------------------------------------------

        @ Port for outputting PDU data
        output port dataOut: [NumChannels] Fw.BufferSend

        @ Buffer that was sent via the dataOut port and is now being returned
        async input port dataReturnIn: [NumChannels] Fw.BufferSend

        @ Port for allocating buffers to hold PDU data
        output port bufferAllocate: [NumChannels] Fw.BufferGet

        @ Port for deallocating buffers allocated for PDU data
        output port bufferDeallocate: [NumChannels] Fw.BufferSend

        # ----------------------------------------------------------------------
        # Input ports : PDUs from the remote entity
        # ----------------------------------------------------------------------

        @ Port for input PDU data. The handler only queues the buffer for the component thread, which
        @ returns it instead when the component queue already holds its depth less the reserve, counting every port
        guarded input port dataIn: [NumChannels] Fw.BufferSend

        @ A received PDU buffer on its way to the component thread
        internal port pduIn(channel: U8, buffer: Fw.Buffer) hook

        @ Port for returning ownership of Fw::Buffer to the dataIn sender
        output port dataInReturn: [NumChannels] Fw.BufferSend

        # ----------------------------------------------------------------------
        # File transfer ports(Svc.FileDownlink compatible)
        # ----------------------------------------------------------------------

        @ File send request port
        guarded input port fileIn: Svc.SendFileRequest

        @ File send complete notification port
        output port fileDoneOut: Svc.SendFileComplete

        @ Announces the destination path of each file received and stored, as Svc.FileUplink does
        output port fileAnnounce: Svc.FileAnnounce

        # ----------------------------------------------------------------------
        # Special ports
        # ----------------------------------------------------------------------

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

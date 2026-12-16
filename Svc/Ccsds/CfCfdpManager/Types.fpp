module Svc {
module Ccsds {
module Cfdp {

    @ Largest number of CF engine events forwarded as F Prime events between the starts of two cycles (run port)
    constant EngineEventsPerCycle = 8
    @ Largest number of entries of one directory examined in one cycle (run port)
    constant DirectoryEntriesPerRead = 64

    @ Configuration values that CfCfdpManager accepts and the CF engine cannot honor
    enum CfUnsupportedConfig: U8 {
        TMP_DIR = 0 @< tmp_dir differs from channel 0, is empty or is too long: the CF engine has one temporary directory
        FAIL_DIR = 1 @< fail_dir differs from channel 0: the CF engine has one failed-poll directory
        NACK_LIMIT = 2 @< nack_limit differs from ack_limit: the CF engine bounds NAK rounds with ack_limit
        DEQUEUE_ENABLED = 3 @< dequeue_enabled is DISABLED: the CF engine always dequeues pending transfers
        POST_INACTIVITY_SEND_RETRIES = 4 @< PostInactivitySendRetries is not the default: the CF engine has no equivalent
    }

    @ Why a received buffer was dropped before reaching the CF engine
    enum CfRxDropReason: U8 {
        TOO_SHORT = 0 @< Shorter than the packet descriptor plus the fixed PDU header
        NOT_FILE_PACKET = 1 @< Packet descriptor is not FW_PACKET_FILE
        TOO_LONG = 2 @< PDU longer than MaxPduSize
        BAD_VERSION = 3 @< CFDP version field is not 1
        CRC_FLAG = 4 @< PDU CRC flag is set
        LARGE_FILE_FLAG = 5 @< Large-file flag is set
        LENGTH_MISMATCH = 6 @< PDU data length field exceeds the buffer size
        DUPLICATE_TRANSACTION = 7 @< Source entity and sequence number are in reception on another channel
        QUEUE_FULL = 8 @< The component queue held its depth less the reserve kept for the other ports when the buffer arrived
        SOURCE_IS_LOCAL = 9 @< Source entity is the local entity, and the PDU is of a sender or is also addressed to the local entity
        SEND_NOT_STARTED = 10 @< PDU for a send of this component that has sent nothing yet
        NO_TRANSACTION = 11 @< PDU of no transaction on the channel that is not one a reception starts with
        ENGINE_NOT_READY = 12 @< The CF engine is not initialized: configure() has not run, or cleanup() has
        OTHER_ENTITY = 13 @< The remote entity of the PDU is not the entity the channel is bound to (ChannelPeers)
    }

    @ The remote entity of one channel
    struct CfChannelPeer {
        bound: Fw.Enabled @< When enabled, the channel starts sends to, and takes PDUs of, `entity` only
        entity: EntityId @< The remote entity of the channel; read only when bound
    }

    @ The remote entity of each channel
    array CfChannelPeers = [NumChannels] CfChannelPeer

    @ The kind of request refused because the CF engine is not initialized
    enum CfNotReadyRequest: U8 {
        COMMAND = 0 @< A command other than ResetCounters
        RESET_COUNTERS = 1 @< The ResetCounters command
        FILE_IN = 2 @< A fileIn request
    }

}
}
}

module Svc {
module Ccsds {
module Cfdp {

    @ ChannelConfig fields that the CF engine holds once for all channels
    enum CfUnsupportedConfig: U8 {
        TMP_DIR = 0 @< tmp_dir: the CF engine has one temporary directory
        FAIL_DIR = 1 @< fail_dir: the CF engine has one failed-poll directory
    }

    @ Why a received buffer was dropped before reaching the CF engine
    enum CfRxDropReason: U8 {
        TOO_SHORT = 0 @< Shorter than the packet descriptor plus one PDU octet
        NOT_FILE_PACKET = 1 @< Packet descriptor is not FW_PACKET_FILE
        TOO_LONG = 2 @< PDU longer than MaxPduSize
        ENGINE_DISABLED = 3 @< The CF engine is not initialized
    }

}
}
}

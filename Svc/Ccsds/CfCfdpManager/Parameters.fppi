# The parameters of CfdpManager, with the same names, types, defaults and identifiers in the same order,
# and after them the parameter that CfCfdpManager adds. CfdpManager's Parameters.fppi is not included
# because its ChannelConfig default is a literal of two elements in component source, which fixes
# NumChannels at 2.

@ CFDP ID to denote the current node when sending PDUs
param LocalEid: Cfdp.EntityId \
    default 42

@ Maximum number of bytes to put into a file PDU. The default keeps a File Data PDU within
@ MaxPduSize (1001) with 4-byte entity IDs and sequence numbers and 32-bit offsets:
@ 1001 - 16 (header) - 4 (offset) = 981
param OutgoingFileChunkSize: U32 \
    default 981

@ The maximum number of received bytes to calculate a CRC for in a single scheduler cycle
param RxCrcCalcBytesPerCycle: U32 \
    default 65536

@ In CfdpManager, extra scheduler cycles a pending terminal send (EOF or FIN-ACK) is retried after the
@ inactivity timer fires before the transaction is recycled regardless. No effect in CfCfdpManager:
@ a value other than the default is reported with ConfigUnsupported
param PostInactivitySendRetries: U8 \
    default 3

@ Default CFDP channel for fileIn port-initiated file transfers
param FileInDefaultChannel: U8 \
    default 0

@ Default destination entity ID for fileIn port-initiated file transfers
param FileInDefaultDestEntityId: Cfdp.EntityId \
    default 100

@ Default CFDP class for fileIn port-initiated file transfers
param FileInDefaultClass: Cfdp.Class \
    default Cfdp.Class.CLASS_2

@ Default file retention policy for fileIn port-initiated file transfers
param FileInDefaultKeep: Cfdp.Keep \
    default Cfdp.Keep.DELETE

@ Default priority for fileIn port-initiated file transfers
param FileInDefaultPriority: U8 \
    default 0

@ Parameter configuration for an array CFDP channels. The default has one element per channel and is
@ set in the configuration (CfCfdpManagerCfg.fpp)
param ChannelConfig: Cfdp.ChannelArrayParams \
    default Cfdp.CfDefaultChannelConfig

@ The remote entity of each channel. A channel that is bound starts no send to another entity and takes
@ no PDU of one; transfers that have sent a PDU to another entity are not ended. A channel that is not
@ bound takes any entity, as CfdpManager does
param ChannelPeers: Cfdp.CfChannelPeers \
    default Cfdp.CfDefaultChannelPeers

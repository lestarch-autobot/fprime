// ======================================================================
// \title  CfBridge.h
// \brief  C interface between the CfCfdpManager wrapper (C++) and the vendored CF engine (C)
//
// The engine headers are C99 and are not included by C++ code. CfBridge.c is the only
// new file that includes them; the wrapper reaches the engine through the CfBridge_
// functions, and the engine reaches the wrapper through the CfShim_ functions and the
// cFE and OSAL functions of cfe.h.
// ======================================================================
#ifndef SVC_CCSDS_CFCFDPMANAGER_CFBRIDGE_H
#define SVC_CCSDS_CFCFDPMANAGER_CFBRIDGE_H

#include "CfEngineCfg.h"
#include "common_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Value of a channel argument when no channel applies */
#define CFBRIDGE_NO_CHANNEL 0xFF

/* Engine-wide configuration (CF_EngineConfig_t). Strings are copied. */
typedef struct {
    uint32 localEid;
    uint32 rxCrcCalcBytesPerCycle;
    uint16 outgoingFileChunkSize;
    const char* tmpDir;
    const char* failDir;
} CfBridge_EngineConfig;

/* Per-channel configuration (CF_LocalChanConfig_t). Strings are copied. */
typedef struct {
    uint32 ackTimerSec;
    uint32 inactivityTimerSec;
    uint8 ackLimit;
    uint32 maxOutgoingPdusPerCycle;
    const char* moveDir;
} CfBridge_ChannelConfig;

/* Identity of one transaction */
typedef struct {
    uint8 channel;
    bool isTx;
    bool isClass2;
    uint32 seqNum;
    uint32 srcEid;
    uint32 peerEid;
    char srcFile[CFCFDP_MAX_FILE_PATH_SIZE];
    char dstFile[CFCFDP_MAX_FILE_PATH_SIZE];
} CfBridge_TxnInfo;

/* End of one transaction, from the engine's end-of-transaction packet */
typedef struct {
    CfBridge_TxnInfo txn;
    uint32 status;   /* CF_TxnStatus_t; zero is success */
    uint32 fileSize; /* octets */
    bool abandoned;  /* ended by CfBridge_TxnAction with CFBRIDGE_ACTION_ABANDON */
} CfBridge_Eot;

/* What CfBridge_ReceivePdu found */
typedef struct {
    bool metadataNew;     /* this PDU gave an active reception its Metadata; txn and fileSize are set */
    CfBridge_TxnInfo txn; /* the reception */
    uint32 fileSize;      /* octets declared by the Metadata PDU */
} CfBridge_RxResult;

/* Counters and queue lengths of one channel. 16-bit engine counters are widened here. */
typedef struct {
    uint64 recvFileDataBytes;
    uint64 sentFileDataBytes;
    uint32 recvErrors;
    uint32 recvDropped;
    uint32 recvSpurious;
    uint32 recvNakSegmentRequests;
    uint32 recvPdu;
    uint32 recvEofCanceled;
    uint32 sentNakSegmentRequests;
    uint32 sentPdu;
    uint32 sentEofCanceled;
    uint32 faultAckLimit;
    uint32 faultInactivityTimer;
    uint32 faultCrcMismatch;
    uint32 faultFileSizeMismatch;
    uint32 faultFileOpen;
    uint32 faultFileRead;
    uint32 faultFileWrite;
    uint32 faultFileSeek;
    uint32 faultFileRename;
    uint32 faultDirectoryRead;
    uint32 faultRxEofError;
    uint32 faultTxEofError;
    uint16 queueFree;
    uint16 queueTxActive;
    uint16 queueTxWaiting;
    uint16 queueRx;
    uint16 queueHistory;
    uint8 playbackCounter;
    uint8 pollCounter;
} CfBridge_ChannelStats;

typedef enum {
    CFBRIDGE_ACTION_SUSPEND,
    CFBRIDGE_ACTION_RESUME,
    CFBRIDGE_ACTION_CANCEL,
    CFBRIDGE_ACTION_ABANDON
} CfBridge_Action;

// ----------------------------------------------------------------------
// Wrapper to engine. Every function but the first two requires attached storage.
// ----------------------------------------------------------------------

//! Octets of storage the engine and bridge need
size_t CfBridge_StorageSize(void);

//! Attach zeroed storage of CfBridge_StorageSize() octets, or detach with NULL
void CfBridge_Attach(void* storage);

//! Initialize the engine with the given configuration; returns the CF_CFDP_InitEngine status, zero on success
int32 CfBridge_InitEngine(const CfBridge_EngineConfig* engineConfig, const CfBridge_ChannelConfig* channelConfigs);

//! Close every file and directory of the engine and disable it
void CfBridge_DisableEngine(void);

//! Write the configuration. tmpDir is written only while no reception is active; returns false when it was deferred.
bool CfBridge_SetConfig(const CfBridge_EngineConfig* engineConfig, const CfBridge_ChannelConfig* channelConfigs);

//! Run one engine cycle and report setup failures through CfShim_SetupFailed
void CfBridge_Cycle(void);

//! Give one PDU to the engine. pdu is the first PDU octet; size counts PDU octets only.
void CfBridge_ReceivePdu(uint8 channel, const uint8* pdu, size_t size, CfBridge_RxResult* result);

//! Read the source entity, sequence number and destination entity of a PDU; false when the header is short
//! or an entity ID or the sequence number is wider than 32 bits
bool CfBridge_PeekTransaction(const uint8* pdu, size_t size, uint32* srcEid, uint32* seqNum, uint32* destEid);

//! True when a reception of (srcEid, seqNum) is in progress on a channel other than the one given
bool CfBridge_RxActiveOnOtherChannel(uint8 channel, uint32 srcEid, uint32 seqNum);

//! True when (srcEid, seqNum) is a send that waits on the pending queue of `channel`, or of any channel
//! when `srcEid` is the entity ID the engine holds, and has sent nothing
bool CfBridge_TxNotStarted(uint8 channel, uint32 srcEid, uint32 seqNum);

//! True if `path` is the temporary file of an active reception whose Metadata PDU has arrived;
//! `size` is then the file size that PDU declared
bool CfBridge_RxDeclaredSize(const char* path, uint32* size);

//! True if the engine holds a transaction with this source entity and sequence number on the channel
bool CfBridge_TransactionKnown(uint8 channel, uint32 srcEid, uint32 seqNum);

//! The entity ID the engine uses, which a LocalEid parameter set since the last cycle has not reached yet
uint32 CfBridge_LocalEid(void);

//! End the active reception whose temporary file is `path` with file size error, and count it: a write or
//! seek would pass the receive limit or the declared size
void CfBridge_RxPastSizeBound(const char* path);

//! Name of the temporary file of the reception (srcEid, seqNum), in a buffer of CFCFDP_MAX_FILE_PATH_SIZE
void CfBridge_RxTempName(uint8 channel, uint32 srcEid, uint32 seqNum, char* name);

//! End the reception (srcEid, seqNum) with file size error or else filestore rejection
void CfBridge_RejectRx(uint8 channel, uint32 srcEid, uint32 seqNum, bool sizeError);

//! Replace the destination path of the reception (srcEid, seqNum)
void CfBridge_SetRxDestination(uint8 channel, uint32 srcEid, uint32 seqNum, const char* path);

//! Fail the send that reads file fd: the engine does not fail a send whose retransmission cannot
//! seek or read, and would try again every cycle until the peer gives up
void CfBridge_SourceFileFault(uint32 fd);

//! Find the active reception whose temporary file is path
bool CfBridge_FindRxByTempName(const char* path, CfBridge_TxnInfo* info);

//! The engine storage; the engine's CF_AppData names its result. Declared by the engine's cf_app.h.
//! CF_AppData_t* CfCfdp_Shim_AppData(void);

//! The send the engine may start in the current cycle on the channel being cycled
bool CfBridge_CurrentPendingSend(CfBridge_TxnInfo* info);

//! Source and destination directory of the playback or poll that reads directory handle dirId
bool CfBridge_FindPlaybackByDir(uint32 dirId, const char** srcDir, const char** dstDir);

//! Make the engine stop reading the directory of handle dirId for the rest of the cycle
void CfBridge_PausePlaybackByDir(uint32 dirId);

//! Start a file send; returns zero and the sequence number on success
int32 CfBridge_TxFile(uint8 channel,
                      const char* src,
                      const char* dst,
                      bool class2,
                      bool keep,
                      uint8 priority,
                      uint32 destEid,
                      uint32* seqNum);

//! Start a directory playback; returns zero on success
int32 CfBridge_PlaybackDir(uint8 channel,
                           const char* src,
                           const char* dst,
                           bool class2,
                           bool keep,
                           uint8 priority,
                           uint32 destEid);

//! Enable a poll slot; returns false when it is enabled or still has transfers in progress
bool CfBridge_PollStart(uint8 channel,
                        uint8 pollId,
                        const char* src,
                        const char* dst,
                        bool class2,
                        uint8 priority,
                        uint32 destEid,
                        uint32 intervalSec);

//! Disable a poll slot and close its directory; returns false when it is not enabled
bool CfBridge_PollStop(uint8 channel, uint8 pollId);

//! Freeze or thaw a channel
void CfBridge_SetFrozen(uint8 channel, bool frozen);

//! Apply an action to the transaction (seqNum, srcEid) of a channel; returns false when there is none
bool CfBridge_TxnAction(uint8 channel, uint32 seqNum, uint32 srcEid, CfBridge_Action action);

//! Zero the counters of a channel
void CfBridge_ResetCounters(uint8 channel);

//! Read the counters and queue lengths of a channel
void CfBridge_GetChannelStats(uint8 channel, CfBridge_ChannelStats* stats);

// ----------------------------------------------------------------------
// Engine to wrapper, implemented by CfShim.cpp
// ----------------------------------------------------------------------

//! Get a buffer for one outgoing PDU of the channel; returns its first octet or NULL
uint8* CfShim_TxBufferGet(uint8 channel, size_t size);

//! Send the buffer last returned by CfShim_TxBufferGet, with size octets used
void CfShim_TxBufferSend(uint8 channel, size_t size);

//! Give back, unsent, the buffer last returned by CfShim_TxBufferGet, if any
void CfShim_TxBufferRelease(void);

//! A transaction ended
void CfShim_Eot(const CfBridge_Eot* eot);

//! The engine freed a pending send without starting it
void CfShim_SetupFailed(const CfBridge_TxnInfo* info, bool canceled);

//! An engine event; text is terminated and printable
void CfShim_Event(uint16 eventId, uint16 eventType, const char* text);

#ifdef __cplusplus
}
#endif

#endif

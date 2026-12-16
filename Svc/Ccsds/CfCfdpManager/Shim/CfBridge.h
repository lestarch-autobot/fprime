// ======================================================================
// \title  CfBridge.h
// \brief  C interface between the CfCfdpManager wrapper (C++) and the vendored CF engine (C)
//
// The engine headers are C99 and are not included by C++ code. CfBridge.c is the only
// new file of the component that includes them (test/ut/EngineAccess.c does for the unit tests); the wrapper reaches
// the engine through the CfBridge_ functions, and the engine reaches the wrapper through the CfShim_ functions and the
// cFE and OSAL functions of cfe.h.
// ======================================================================
#ifndef SVC_CCSDS_CFCFDPMANAGER_CFBRIDGE_H
#define SVC_CCSDS_CFCFDPMANAGER_CFBRIDGE_H

#include <config/CfCfdpEngineCfg.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Engine-wide configuration (CF_EngineConfig_t). Strings are copied. */
typedef struct {
    uint32_t ticksPerSecond; /* cycles the wrapper runs in a second; the engine counts its timers in cycles */
    uint32_t localEid;
    uint32_t rxCrcCalcBytesPerCycle;
    uint16_t outgoingFileChunkSize;
    const char* tmpDir;
    const char* failDir;
} CfBridge_EngineConfig;

/* Per-channel configuration (CF_LocalChanConfig_t). Strings are copied. */
typedef struct {
    uint32_t ackTimerSec;
    uint32_t inactivityTimerSec;
    uint8_t ackLimit;
    uint32_t maxOutgoingPdusPerCycle;
    const char* moveDir;
} CfBridge_ChannelConfig;

/* Identity of one transaction */
typedef struct {
    uint8_t channel;
    bool isTx;
    bool isClass2;
    uint32_t seqNum;
    uint32_t srcEid;
    uint32_t peerEid;
    char srcFile[CFCFDP_MAX_FILE_PATH_SIZE];
    char dstFile[CFCFDP_MAX_FILE_PATH_SIZE];
} CfBridge_TxnInfo;

/* End of one transaction, from the engine's end-of-transaction packet */
typedef struct {
    CfBridge_TxnInfo txn;
    uint32_t status;   /* CF_TxnStatus_t; zero is success */
    uint32_t fileSize; /* octets */
    bool abandoned;    /* ended by CfBridge_TxnAction with CFBRIDGE_ACTION_ABANDON */
} CfBridge_Eot;

/* What CfBridge_ReceivePdu found */
typedef struct {
    bool metadataNew;     /* this PDU gave an active reception its Metadata; txn and fileSize are set */
    CfBridge_TxnInfo txn; /* the reception */
    uint32_t fileSize;    /* octets declared by the Metadata PDU */
} CfBridge_RxResult;

/* Counters and queue lengths of one channel. 16-bit engine counters are widened here. */
typedef struct {
    uint64_t recvFileDataBytes;
    uint64_t sentFileDataBytes;
    uint32_t recvErrors;
    uint32_t recvDropped;
    uint32_t recvSpurious;
    uint32_t recvNakSegmentRequests;
    uint32_t recvPdu;
    uint32_t recvEofCanceled;
    uint32_t sentNakSegmentRequests;
    uint32_t sentPdu;
    uint32_t sentEofCanceled;
    uint32_t faultAckLimit;
    uint32_t faultInactivityTimer;
    uint32_t faultCrcMismatch;
    uint32_t faultFileSizeMismatch;
    uint32_t faultFileOpen;
    uint32_t faultFileRead;
    uint32_t faultFileWrite;
    uint32_t faultFileSeek;
    uint32_t faultFileRename;
    uint32_t faultDirectoryRead;
    uint32_t faultRxEofError;
    uint32_t faultTxEofError;
    uint16_t queueFree;
    uint16_t queueTxActive;
    uint16_t queueTxWaiting;
    uint16_t queueRx;
    uint16_t queueHistory;
    uint8_t playbackCounter;
    uint8_t pollCounter;
} CfBridge_ChannelStats;

/* Values of Shim/cfe.h that the wrapper returns to the engine and reads from it. Shim/CfShim.cpp, which
 * includes both, fails the build when one differs from cfe.h. */
enum {
    CFSHIM_CFE_SUCCESS = 0,
    CFSHIM_OS_SUCCESS = 0,
    CFSHIM_OS_ERROR = -1,
    CFSHIM_OS_SEEK_SET = 0,
    CFSHIM_OS_SEEK_END = 2,
    CFSHIM_EVS_DEBUG = 1,
    CFSHIM_EVS_INFORMATION = 2
};

typedef enum {
    CFBRIDGE_ACTION_SUSPEND,
    CFBRIDGE_ACTION_RESUME,
    CFBRIDGE_ACTION_CANCEL,
    CFBRIDGE_ACTION_ABANDON
} CfBridge_Action;

// ----------------------------------------------------------------------
// Wrapper to engine. Every function but the first requires an instance in the engine (CfShim_Storage).
// ----------------------------------------------------------------------

//! Octets of storage the engine and bridge need
size_t CfBridge_StorageSize(void);

//! Initialize the engine with the given configuration; returns the CF_CFDP_InitEngine status, zero on success
int32_t CfBridge_InitEngine(const CfBridge_EngineConfig* engineConfig, const CfBridge_ChannelConfig* channelConfigs);

//! Close every file and directory of the engine and disable it
void CfBridge_DisableEngine(void);

//! Write the configuration. tmpDir is written only while no reception is active; returns false when it was deferred.
bool CfBridge_SetConfig(const CfBridge_EngineConfig* engineConfig, const CfBridge_ChannelConfig* channelConfigs);

//! Run one engine cycle and report setup failures through CfShim_SetupFailed
void CfBridge_Cycle(void);

//! Give one PDU to the engine. pdu is the first PDU octet; size counts PDU octets only.
void CfBridge_ReceivePdu(uint8_t channel, const uint8_t* pdu, size_t size, CfBridge_RxResult* result);

//! Read the source entity, sequence number and destination entity of a PDU; false when the header is short
//! or an entity ID or the sequence number is wider than 32 bits
bool CfBridge_PeekTransaction(const uint8_t* pdu, size_t size, uint32_t* srcEid, uint32_t* seqNum, uint32_t* destEid);

//! True when a reception of (srcEid, seqNum) is in progress on a channel other than the one given
bool CfBridge_RxActiveOnOtherChannel(uint8_t channel, uint32_t srcEid, uint32_t seqNum);

//! True when (srcEid, seqNum) is a send that waits on the pending queue of `channel`, or of any channel
//! when `srcEid` is the entity ID the engine holds, and has sent nothing
bool CfBridge_TxNotStarted(uint8_t channel, uint32_t srcEid, uint32_t seqNum);

//! True if `path` is the temporary file of an active reception whose Metadata PDU has arrived;
//! `size` is then the file size that PDU declared
bool CfBridge_RxDeclaredSize(const char* path, uint32_t* size);

//! True if the engine holds a transaction with this source entity and sequence number on the channel
bool CfBridge_TransactionKnown(uint8_t channel, uint32_t srcEid, uint32_t seqNum);

//! The remote entity of the transaction the engine holds with this source entity and sequence number on
//! the channel; false if it holds none
bool CfBridge_TransactionPeer(uint8_t channel, uint32_t srcEid, uint32_t seqNum, uint32_t* peerEid);

//! The entity ID the engine uses, which a LocalEid parameter set since the last cycle has not reached yet
uint32_t CfBridge_LocalEid(void);

//! End the active reception whose temporary file is `path` with file size error, and count it: a write or
//! seek would pass the receive limit or the declared size
void CfBridge_RxPastSizeBound(const char* path);

//! Name of the temporary file of the reception (srcEid, seqNum), in a buffer of CFCFDP_MAX_FILE_PATH_SIZE
void CfBridge_RxTempName(uint8_t channel, uint32_t srcEid, uint32_t seqNum, char* name);

//! End the reception (srcEid, seqNum) with file size error or else filestore rejection
void CfBridge_RejectRx(uint8_t channel, uint32_t srcEid, uint32_t seqNum, bool sizeError);

//! Replace the destination path of the reception (srcEid, seqNum)
void CfBridge_SetRxDestination(uint8_t channel, uint32_t srcEid, uint32_t seqNum, const char* path);

//! Fail the send that reads file fd: the engine does not fail a send whose retransmission cannot
//! seek or read, and would try again every cycle until the peer gives up
void CfBridge_SourceFileFault(uint32_t fd);

//! Find the active reception whose temporary file is path
bool CfBridge_FindRxByTempName(const char* path, CfBridge_TxnInfo* info);

/* CfBridge_AppData(), the engine storage that the engine's CF_AppData names, is declared by the
 * engine's cf_app.h and defined in CfBridge.c. */

//! The send the engine may start in the current cycle on the channel being cycled
bool CfBridge_CurrentPendingSend(CfBridge_TxnInfo* info);

//! Source and destination directory of the playback or poll that reads directory handle dirId
bool CfBridge_FindPlaybackByDir(uint32_t dirId, const char** srcDir, const char** dstDir);

//! Make the engine stop reading the directory of handle dirId for the rest of the cycle
void CfBridge_PausePlaybackByDir(uint32_t dirId);

//! Start a file send; returns zero and the sequence number on success
int32_t CfBridge_TxFile(uint8_t channel,
                        const char* src,
                        const char* dst,
                        bool class2,
                        bool keep,
                        uint8_t priority,
                        uint32_t destEid,
                        uint32_t* seqNum);

//! Start a directory playback; returns zero on success
int32_t CfBridge_PlaybackDir(uint8_t channel,
                             const char* src,
                             const char* dst,
                             bool class2,
                             bool keep,
                             uint8_t priority,
                             uint32_t destEid);

//! Enable a poll slot; returns false when it is enabled or still has transfers in progress
bool CfBridge_PollStart(uint8_t channel,
                        uint8_t pollId,
                        const char* src,
                        const char* dst,
                        bool class2,
                        uint8_t priority,
                        uint32_t destEid,
                        uint32_t intervalSec);

//! Disable a poll slot and close its directory; returns false when it is not enabled
bool CfBridge_PollStop(uint8_t channel, uint8_t pollId);

//! Stop one source of sends of the channel to an entity other than `entity`: a poll slot, the reading of
//! a playback directory, or a send that has sent no PDU, which is abandoned. Returns false when there is
//! none left; `destEid`, the entity it sent to, is valid only when true is returned. Sends that have sent
//! a PDU go on.
bool CfBridge_StopSendToOther(uint8_t channel, uint32_t entity, uint32_t* destEid);

//! Freeze or thaw a channel
void CfBridge_SetFrozen(uint8_t channel, bool frozen);

//! Apply an action to the transaction (seqNum, srcEid) of a channel; returns false when there is none
bool CfBridge_TxnAction(uint8_t channel, uint32_t seqNum, uint32_t srcEid, CfBridge_Action action);

//! Zero the counters of a channel
void CfBridge_ResetCounters(uint8_t channel);

//! Read the counters and queue lengths of a channel
void CfBridge_GetChannelStats(uint8_t channel, CfBridge_ChannelStats* stats);

// ----------------------------------------------------------------------
// Engine to wrapper, implemented by CfShim.cpp
// ----------------------------------------------------------------------

//! Get a buffer for one outgoing PDU of the channel; returns its first octet or NULL
uint8_t* CfShim_TxBufferGet(uint8_t channel, size_t size);

//! Send the buffer last returned by CfShim_TxBufferGet, with size octets used
void CfShim_TxBufferSend(uint8_t channel, size_t size);

//! Give back, unsent, the buffer last returned by CfShim_TxBufferGet, if any
void CfShim_TxBufferRelease(void);

//! A transaction ended
void CfShim_Eot(const CfBridge_Eot* eot);

//! The engine freed a pending send without starting it
void CfShim_SetupFailed(const CfBridge_TxnInfo* info, bool canceled);

//! An engine event, as the printf format of the engine and its arguments
void CfShim_Event(uint16_t eventId, uint16_t eventType, const char* spec, va_list args);

//! Storage of the component instance that is in the engine, CfBridge_StorageSize() octets
void* CfShim_Storage(void);

#ifdef __cplusplus
}
#endif

#endif

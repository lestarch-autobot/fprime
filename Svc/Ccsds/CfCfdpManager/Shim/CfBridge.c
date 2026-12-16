// ======================================================================
// \title  CfBridge.c
// \brief  Bridge between the CfCfdpManager wrapper and the vendored CF engine
//
// Holds what replaces the cFE application shell that is not vendored:
// - the engine's three transport functions (cf_cfdp_sbintf.c),
// - the cFE software-bus, message and event functions the engine calls,
// - the engine calls and field accesses of the command layer (cf_cmd.c).
// The OSAL file and directory functions are in CfShim.cpp.
// ======================================================================
#include <stdarg.h>
#include <stddef.h>
#include <string.h>

#include "CfBridge.h"

/* The engine headers are not edited, so they are read with the engine's warning set. The build takes
 * GCC and Clang only (CMakeLists.txt), and both take these pragmas. */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wconversion"
#pragma GCC diagnostic ignored "-Wsign-conversion"
#pragma GCC diagnostic ignored "-Wpedantic"
#include "cf_app.h"
#include "cf_assert.h"
#include "cf_cfdp.h"
#include "cf_cfdp_sbintf.h"
#include "cf_eventids.h"
#include "cf_utils.h"
#pragma GCC diagnostic pop

CompileTimeAssert(CF_NUM_TRANSACTIONS == CFCFDP_NUM_TRANSACTIONS, CfBridgeTransactionCount);
CompileTimeAssert(CF_NUM_CHANNELS == CFCFDP_NUM_CHANNELS, CfBridgeChannelCount);
CompileTimeAssert(sizeof((const uint8[])CFCFDP_PER_CHANNEL(0)) == CF_NUM_CHANNELS, CfBridgePerChannelCount);
CompileTimeAssert(sizeof(CF_EntityId_t) == sizeof(uint32), CfBridgeEntityIdSize);
CompileTimeAssert(sizeof(CF_TransactionSeq_t) == sizeof(uint32), CfBridgeTransactionSeqSize);
CompileTimeAssert(sizeof(((CF_TxnFilenames_t*)0)->src_filename) == CFCFDP_MAX_FILE_PATH_SIZE, CfBridgeFilenameSize);

/* Octets of the fixed part of a PDU header */
enum { CFBRIDGE_FIXED_HEADER_SIZE = 4 };

/* Counts of the engine, as typed constants for the loops of this file */
static const uint32 CFBRIDGE_NUM_TRANSACTIONS = CF_NUM_TRANSACTIONS;
static const uint32 CFBRIDGE_NUM_TRANSACTIONS_PER_CHANNEL = CF_NUM_TRANSACTIONS_PER_CHANNEL;

/* A send at the head of a channel's pending queue when a cycle starts */
typedef struct {
    bool valid;
    bool eotSeen;
    bool cmdTx;        /* counted in the channel's num_cmd_tx */
    bool canceled;     /* canceled before it started */
    CF_Playback_t* pb; /* playback or poll slot counting it in num_ts, or NULL */
    const CF_Transaction_t* txn;
    CfBridge_TxnInfo info;
} CfBridge_Pending;

/* Counters of a channel that the engine lacks or holds in 16 bits */
typedef struct {
    uint32 recvEofCanceled;
    uint32 sentEofCanceled;
    uint32 faultRxEofError;
    uint32 faultTxEofError;
    uint32 faultFileRename;
    uint32 faultFileSizeMismatch;
    uint32 recvDropped;
    uint32 recvSpurious;
    uint32 faultAckLimit;
    uint32 faultInactivityTimer;
    uint32 faultCrcMismatch;
    uint32 faultFileOpen;
    uint32 faultFileRead;
    uint32 faultFileWrite;
    uint32 faultFileSeek;
    uint32 faultDirectoryRead;
    /* engine values at the last read, to accumulate by difference */
    CF_HkFault_t lastFault;
    uint16 lastDropped;
    uint16 lastSpurious;
} CfBridge_ChannelExtra;

#define CFBRIDGE_NUM_PLAYBACKS \
    (CF_NUM_CHANNELS * (CF_MAX_COMMANDED_PLAYBACK_DIRECTORIES_PER_CHAN + CF_MAX_POLLING_DIR_PER_CHAN))

typedef struct {
    CF_AppData_t app;
    /* The one end-of-transaction packet the engine builds at a time */
    union {
        CFE_SB_Buffer_t buffer;
        CF_EotPacket_t packet;
    } eot;
    CfBridge_Pending pending[CF_NUM_CHANNELS];
    CfBridge_ChannelExtra extra[CF_NUM_CHANNELS];
    uint32 maxOutgoingPdus[CF_NUM_CHANNELS];
    /* Playbacks made to look full for the rest of a cycle, and by how much */
    CF_Playback_t* paused[CFBRIDGE_NUM_PLAYBACKS];
    uint16 pausedBy[CFBRIDGE_NUM_PLAYBACKS];
    uint32 numPaused;
    uint8 currentChannel; /* channel the engine is working on */
    bool inCycle;
    bool abandoning;
    /* Transactions held after an Abandon: they answer no PDU of the peer */
    bool abandoned[CF_NUM_TRANSACTIONS];
    /* The transaction the engine holds a PDU buffer for (CF_CFDP_MsgOutGet), or NULL */
    const CF_Transaction_t* outTxn;
    /* The send of each transaction that has sent a PDU, by its source entity and sequence number: the
     * engine uses a transaction again for another transfer, which has other numbers */
    bool sent[CF_NUM_TRANSACTIONS];
    uint32 sentSrcEid[CF_NUM_TRANSACTIONS];
    uint32 sentSeqNum[CF_NUM_TRANSACTIONS];
} CfBridge_Storage;

// ----------------------------------------------------------------------
// Helpers
// ----------------------------------------------------------------------

/* The storage of the component instance that is in the engine: the wrapper holds it, so that one
 * place, its EngineScope, says which instance the engine and the bridge work for */
static CfBridge_Storage* CfBridge_Get(void) {
    CfBridge_Storage* const storage = (CfBridge_Storage*)CfShim_Storage();
    CF_Assert(storage != NULL);
    return storage;
}

static CF_Channel_t* CfBridge_Channel(uint8 channel) {
    CF_Assert(channel < CF_NUM_CHANNELS);
    return &CfBridge_Get()->app.engine.channels[channel];
}

static uint8 CfBridge_ChannelIndex(const CF_Channel_t* chan) {
    const CF_Channel_t* const channels = CfBridge_Get()->app.engine.channels;
    uint8 index = CF_NUM_CHANNELS;
    for (uint8 i = 0; i < CF_NUM_CHANNELS; i++) {
        if (chan == &channels[i]) {
            index = i;
        }
    }
    CF_Assert(index < CF_NUM_CHANNELS);
    return index;
}

/* The object that holds a list node, as the engine's container_of gives it, by the offset of the node in
 * the object */
static CF_History_t* CfBridge_HistoryOf(CF_CListNode_t* node) {
    CF_Assert(node != NULL);
    return (CF_History_t*)(void*)((uint8*)node - offsetof(CF_History_t, cl_node));
}

static CF_ChunkWrapper_t* CfBridge_ChunkWrapperOf(CF_CListNode_t* node) {
    CF_Assert(node != NULL);
    return (CF_ChunkWrapper_t*)(void*)((uint8*)node - offsetof(CF_ChunkWrapper_t, cl_node));
}

static const CF_Transaction_t* CfBridge_TransactionOf(const CF_CListNode_t* node) {
    CF_Assert(node != NULL);
    return (const CF_Transaction_t*)(const void*)((const uint8*)node - offsetof(CF_Transaction_t, cl_node));
}

static void CfBridge_CopyString(char* dest, const char* src, size_t destSize) {
    CF_Assert(destSize > 0);
    CF_Assert(dest != NULL);
    CF_Assert(src != NULL);
    (void)strncpy(dest, src, destSize - 1);
    dest[destSize - 1] = 0;
}

static void CfBridge_FillInfo(const CF_Transaction_t* txn, CfBridge_TxnInfo* info) {
    const CF_History_t* hist = txn->history;
    CF_Assert(hist != NULL);
    info->channel = CfBridge_ChannelIndex(txn->chan_ptr);
    info->isTx = (hist->dir == CF_Direction_TX);
    info->isClass2 = txn->reliable_mode;
    info->seqNum = hist->seq_num;
    info->srcEid = hist->src_eid;
    info->peerEid = hist->peer_eid;
    CfBridge_CopyString(info->srcFile, hist->fnames.src_filename, sizeof(info->srcFile));
    CfBridge_CopyString(info->dstFile, hist->fnames.dst_filename, sizeof(info->dstFile));
}

static bool CfBridge_IsActiveRx(const CF_Transaction_t* txn) {
    return ((txn->state == CF_TxnState_R1) || (txn->state == CF_TxnState_R2)) && (txn->history != NULL) &&
           (txn->history->dir == CF_Direction_RX);
}

static CF_Transaction_t* CfBridge_FindRx(uint8 channel, uint32 srcEid, uint32 seqNum) {
    CF_Transaction_t* txn = CF_FindTransactionBySequenceNumber(CfBridge_Channel(channel), seqNum, srcEid);
    if ((txn != NULL) && ((txn->history == NULL) || (txn->history->dir != CF_Direction_RX))) {
        txn = NULL;
    }
    return txn;
}

static void CfBridge_ApplyConfig(const CfBridge_EngineConfig* engineConfig,
                                 const CfBridge_ChannelConfig* channelConfigs,
                                 bool writeTmpDir) {
    CfBridge_Storage* s = CfBridge_Get();
    CF_EngineConfig_t* config = &s->app.engine.config;
    CF_Assert(engineConfig != NULL);
    CF_Assert(channelConfigs != NULL);
    CF_Assert(engineConfig->ticksPerSecond > 0);
    config->ticks_per_second = engineConfig->ticksPerSecond;
    config->local_eid = engineConfig->localEid;
    config->rx_crc_calc_bytes_per_wakeup = engineConfig->rxCrcCalcBytesPerCycle;
    config->outgoing_file_chunk_size = engineConfig->outgoingFileChunkSize;
    CfBridge_CopyString(config->fail_dir, engineConfig->failDir, sizeof(config->fail_dir));
    if (writeTmpDir && (strncmp(config->tmp_dir, engineConfig->tmpDir, sizeof(config->tmp_dir)) != 0)) {
        CfBridge_CopyString(config->tmp_dir, engineConfig->tmpDir, sizeof(config->tmp_dir));
        /* as CF_CFDP_InitEngine does for the directory it starts with; it may exist */
        (void)OS_mkdir(config->tmp_dir, 0);
    }
    for (uint8 i = 0; i < CF_NUM_CHANNELS; i++) {
        CF_LocalChanConfig_t* cc = &s->app.engine.channels[i].config;
        cc->ack_timer_s = channelConfigs[i].ackTimerSec;
        /* The engine of this tag reads neither nak_timer_s nor nak_limit: it times and bounds NAK rounds
         * with ack_timer_s and ack_limit. They are set to the same values for a tag that reads them. */
        cc->nak_timer_s = channelConfigs[i].ackTimerSec;
        cc->inactivity_timer_s = channelConfigs[i].inactivityTimerSec;
        cc->ack_limit = channelConfigs[i].ackLimit;
        cc->nak_limit = channelConfigs[i].ackLimit;
        cc->dequeue_enabled = true;
        cc->pipe_depth_input = 1;
        /* The limit is applied by CF_CFDP_MsgOutGet below, where zero sends nothing */
        cc->max_outgoing_messages_per_wakeup = 0;
        cc->rx_max_messages_per_wakeup = 0;
        CfBridge_CopyString(cc->move_dir, channelConfigs[i].moveDir, sizeof(cc->move_dir));
        s->maxOutgoingPdus[i] = channelConfigs[i].maxOutgoingPdusPerCycle;
    }
}

// ----------------------------------------------------------------------
// Storage
// ----------------------------------------------------------------------

size_t CfBridge_StorageSize(void) {
    return sizeof(CfBridge_Storage);
}

CF_AppData_t* CfBridge_AppData(void) {
    return &CfBridge_Get()->app;
}

// ----------------------------------------------------------------------
// Engine life cycle
// ----------------------------------------------------------------------

int32 CfBridge_InitEngine(const CfBridge_EngineConfig* engineConfig, const CfBridge_ChannelConfig* channelConfigs) {
    CfBridge_Storage* s = CfBridge_Get();
    CfBridge_ApplyConfig(engineConfig, channelConfigs, true);
    return CF_CFDP_InitEngine(&s->app.engine);
}

void CfBridge_DisableEngine(void) {
    CfShim_TxBufferRelease();
    CF_CFDP_DisableEngine();
}

bool CfBridge_SetConfig(const CfBridge_EngineConfig* engineConfig, const CfBridge_ChannelConfig* channelConfigs) {
    CfBridge_Storage* s = CfBridge_Get();
    bool rxIdle = true;
    for (uint8 i = 0; i < CF_NUM_CHANNELS; i++) {
        if (s->app.engine.channels[i].stat.q_size[CF_QueueIdx_RX] != 0) {
            rxIdle = false;
        }
    }
    CfBridge_ApplyConfig(engineConfig, channelConfigs, rxIdle);
    /* all is written unless a tmp_dir that differs was withheld */
    return rxIdle ||
           (strncmp(s->app.engine.config.tmp_dir, engineConfig->tmpDir, sizeof(s->app.engine.config.tmp_dir)) == 0);
}

/* CF_FindUnusedTransaction gives a new transaction a history that an earlier transaction used:
 * the first of the free histories, where CF_CFDP_RecycleTransaction puts the history of a
 * transaction without keep_history, or else the oldest kept one. Nothing in the engine clears
 * that history's txn_stat. A history that ended in error then makes CF_CFDP_TxnIsOK false for
 * the new transaction from its start: a send is recycled by CF_CFDP_SetupTxTransaction and a
 * reception drops its File Data PDUs. No more than CF_NUM_TRANSACTIONS_PER_CHANNEL histories
 * leave a queue, from its head, before this runs again: it runs after every cycle, the only place
 * a history returns to a queue, and a channel starts no more than
 * CF_NUM_TRANSACTIONS_PER_CHANNEL transactions between two cycles. Every history of the bound is
 * cleared, for the receptions that start between two cycles (unit tests decide the first
 * MaxSimultaneousRx of them). Inside a cycle a playback or a poll
 * can take the history that a transaction recycled earlier in that cycle has just returned: see
 * CfBridge_ClearPendingStatus. */
static void CfBridge_ClearUnusedHistories(uint8 channel) {
    CF_Assert(channel < CF_NUM_CHANNELS);
    static const CF_QueueIdx_t queues[] = {CF_QueueIdx_HIST_FREE, CF_QueueIdx_HIST};
    for (uint32 q = 0; q < (sizeof(queues) / sizeof(queues[0])); q++) {
        CF_CListNode_t* const head = CfBridge_Channel(channel)->qs[queues[q]];
        CF_CListNode_t* node = head;
        for (uint32 i = 0; (node != NULL) && (i < CFBRIDGE_NUM_TRANSACTIONS_PER_CHANNEL); i++) {
            /* as in a history never used: a reception that ends before its Metadata PDU sets no names */
            CF_History_t* const history = CfBridge_HistoryOf(node);
            history->txn_stat = CF_TxnStatus_NO_ERROR;
            history->fnames.src_filename[0] = 0;
            history->fnames.dst_filename[0] = 0;
            node = (node->next == head) ? NULL : node->next;
        }
    }
}

/* The engine never empties a chunk list: CF_CFDP_RecycleTransaction puts the list of a transaction
 * back on the free list of its channel as it is, and the transaction that takes it next starts with
 * the ranges of the last one. A reception then sees no gap where the earlier file had data, sends no
 * NAK and fails its checksum; a send answers a NAK with ranges an earlier send was asked for. The
 * engine recycles only in its cycle, so emptying the free lists after each cycle covers every list.
 * Receptions that start between two cycles take the first lists, so every list is emptied, not the
 * first one only (unit tests decide the first two; the rest of the walk is the same loop). */
static void CfBridge_ClearUnusedChunks(uint8 channel) {
    CF_Assert(channel < CF_NUM_CHANNELS);
    for (uint8 dir = 0; dir < CF_Direction_NUM; dir++) {
        CF_CListNode_t* const head = CfBridge_Channel(channel)->cs[dir];
        CF_CListNode_t* node = head;
        for (uint32 i = 0; (node != NULL) && (i < CFBRIDGE_NUM_TRANSACTIONS_PER_CHANNEL); i++) {
            CF_ChunkWrapper_t* const wrapper = CfBridge_ChunkWrapperOf(node);
            if (wrapper->chunks.count != 0) {
                CF_ChunkListReset(&wrapper->chunks);
            }
            node = (node->next == head) ? NULL : node->next;
        }
    }
}

/* A playback or a poll starts its sends inside the cycle, after the engine has recycled
 * transactions in it: with no other free history, such a send takes the history of one of them
 * with its status, and CF_CFDP_SetupTxTransaction would recycle it as failed in place of sending
 * the file. A send that waits has a status of its own only when it was canceled. */
static void CfBridge_ClearPendingStatus(void) {
    CfBridge_Storage* s = CfBridge_Get();
    for (uint32 i = 0; i < CFBRIDGE_NUM_TRANSACTIONS; i++) {
        CF_Transaction_t* txn = &s->app.engine.transactions[i];
        if ((txn->flags.com.q_index == CF_QueueIdx_PEND) && (txn->history != NULL) && !txn->flags.com.canceled) {
            txn->history->txn_stat = CF_TxnStatus_NO_ERROR;
        }
    }
}

void CfBridge_Cycle(void) {
    CfBridge_Storage* s = CfBridge_Get();

    /* The engine starts at most the head of each pending queue in one cycle */
    for (uint8 i = 0; i < CF_NUM_CHANNELS; i++) {
        CfBridge_Pending* pending = &s->pending[i];
        const CF_CListNode_t* head = s->app.engine.channels[i].qs[CF_QueueIdx_PEND];
        (void)memset(pending, 0, sizeof(*pending));
        if (head != NULL) {
            const CF_Transaction_t* txn = CfBridge_TransactionOf(head);
            pending->txn = txn;
            pending->cmdTx = txn->flags.tx.cmd_tx;
            pending->canceled = txn->flags.com.canceled;
            pending->pb = txn->pb;
            pending->valid = true;
            CfBridge_FillInfo(txn, &pending->info);
        }
    }

    /* The engine does not run the timer of a suspended transaction, so one that ended while
     * suspended (abandoned, or closed by a PDU of the peer) would hold its transaction for ever */
    for (uint32 i = 0; i < CFBRIDGE_NUM_TRANSACTIONS; i++) {
        CF_Transaction_t* txn = &s->app.engine.transactions[i];
        if (txn->state == CF_TxnState_HOLD) {
            txn->flags.com.suspended = false;
            /* As for the end-of-transaction packet below, which matches the send that ends by channel,
             * sequence number and source entity; this does not depend on that match. Defensive: no unit
             * test but the random one needs it, nor the test of HOLD in that match. */
            if ((txn->history != NULL) && (txn->history->dir == CF_Direction_TX)) {
                txn->flags.tx.send_md = false;
            }
        } else {
            s->abandoned[i] = false;
        }
        /* CF_CFDP_S_Tick_Nak runs for a send that is in error (canceled, ended by the peer) too, in
         * the cycles the engine takes to close it: it would send the File Data that a NAK asked for.
         * For a send that has ended see the end-of-transaction packet below. */
        if ((txn->history != NULL) && (txn->history->dir == CF_Direction_TX) &&
            (((txn->state == CF_TxnState_S1) || (txn->state == CF_TxnState_S2)) && !CF_CFDP_TxnIsOK(txn))) {
            txn->flags.tx.fd_nak_pending = false;
        }
        /* The engine checksums a received file over several cycles, rx_crc_calc_bytes_per_wakeup at a
         * time, and keeps counting the inactivity timer down meanwhile: a file that needs more cycles
         * than the timer would fail although every octet arrived. The entity is not inactive. The
         * three flag terms are defensive: no unit test reaches VALIDATE with one of them set. */
        if (CfBridge_IsActiveRx(txn) && (txn->state_data.sub_state == CF_RxSubState_VALIDATE) &&
            !txn->flags.com.crc_complete && !txn->flags.com.inactivity_fired && !txn->flags.com.suspended &&
            (txn->state_data.cached_pos < txn->fsize)) {
            CF_CFDP_ArmInactTimer(txn);
        }
    }

    s->numPaused = 0;
    s->inCycle = true;
    CF_CFDP_CycleEngine();
    s->inCycle = false;
    CfBridge_ClearPendingStatus();
    /* Transactions of a paused playback that ended in the cycle have been counted down already */
    for (uint32 i = 0; i < s->numPaused; i++) {
        CF_Assert(s->paused[i]->num_ts >= s->pausedBy[i]);
        s->paused[i]->num_ts = (uint16)(s->paused[i]->num_ts - s->pausedBy[i]);
    }
    s->numPaused = 0;
    CfShim_TxBufferRelease();

    /* A recorded send that is gone without an end-of-transaction packet failed its setup:
     * CF_CFDP_SetupTxTransaction recycled it. CF_CFDP_RecycleTransaction does not release the
     * transaction's count against the channel's commanded sends or its playback slot; only
     * CF_CFDP_FinishTransaction does. Release it here so the channel or slot is not blocked. */
    for (uint8 i = 0; i < CF_NUM_CHANNELS; i++) {
        CfBridge_Pending* pending = &s->pending[i];
        if (pending->valid && !pending->eotSeen) {
            const CF_Transaction_t* txn = pending->txn;
            /* the sequence number is compared for a transaction that the same cycle gave to another
             * send; defensive, no unit test makes one */
            const bool alive = (txn->history != NULL) && (txn->history->dir == CF_Direction_TX) &&
                               (txn->history->seq_num == pending->info.seqNum);
            if (!alive) {
                CF_Channel_t* chan = &s->app.engine.channels[i];
                if (pending->cmdTx) {
                    CF_Assert(chan->stat.num_cmd_tx > 0);
                    --chan->stat.num_cmd_tx;
                }
                if (pending->pb != NULL) {
                    CF_Assert(pending->pb->num_ts > 0);
                    --pending->pb->num_ts;
                }
                s->currentChannel = i;
                CfShim_SetupFailed(&pending->info, pending->canceled);
            }
        }
        pending->valid = false;
        CfBridge_ClearUnusedHistories(i);
        CfBridge_ClearUnusedChunks(i);
    }
}

// ----------------------------------------------------------------------
// Reception
// ----------------------------------------------------------------------

bool CfBridge_PeekTransaction(const uint8* pdu, size_t size, uint32* srcEid, uint32* seqNum, uint32* destEid) {
    CF_Assert(pdu != NULL);
    CF_Assert(srcEid != NULL);
    CF_Assert(seqNum != NULL);
    CF_Assert(destEid != NULL);
    /* Defensive: the caller has checked the size against the length the fixed header declares */
    if (size < CFBRIDGE_FIXED_HEADER_SIZE) {
        return false;
    }
    /* CCSDS 727.0-B-5 5.1: octet 3 holds the entity ID and sequence number lengths, each minus one */
    const size_t eidSize = (size_t)((pdu[3] >> 4) & 0x7) + 1;
    const size_t seqSize = (size_t)(pdu[3] & 0x7) + 1;
    if ((eidSize > sizeof(uint32)) || (seqSize > sizeof(uint32)) ||
        (size < (CFBRIDGE_FIXED_HEADER_SIZE + (2 * eidSize) + seqSize))) {
        return false;
    }
    uint32 value = 0;
    for (size_t i = 0; i < eidSize; i++) {
        value = (value << 8) | pdu[CFBRIDGE_FIXED_HEADER_SIZE + i];
    }
    *srcEid = value;
    value = 0;
    for (size_t i = 0; i < seqSize; i++) {
        value = (value << 8) | pdu[CFBRIDGE_FIXED_HEADER_SIZE + eidSize + i];
    }
    *seqNum = value;
    value = 0;
    for (size_t i = 0; i < eidSize; i++) {
        value = (value << 8) | pdu[CFBRIDGE_FIXED_HEADER_SIZE + eidSize + seqSize + i];
    }
    *destEid = value;
    return true;
}

bool CfBridge_RxActiveOnOtherChannel(uint8 channel, uint32 srcEid, uint32 seqNum) {
    CF_Assert(channel < CF_NUM_CHANNELS);
    bool found = false;
    for (uint8 i = 0; i < CF_NUM_CHANNELS; i++) {
        if ((i != channel) && (CfBridge_FindRx(i, srcEid, seqNum) != NULL)) {
            found = true;
        }
    }
    return found;
}

bool CfBridge_TransactionKnown(uint8 channel, uint32 srcEid, uint32 seqNum) {
    CF_Assert(channel < CF_NUM_CHANNELS);
    return CF_FindTransactionBySequenceNumber(CfBridge_Channel(channel), seqNum, srcEid) != NULL;
}

bool CfBridge_TransactionPeer(uint8 channel, uint32 srcEid, uint32 seqNum, uint32* peerEid) {
    CF_Assert(channel < CF_NUM_CHANNELS);
    CF_Assert(peerEid != NULL);
    const CF_Transaction_t* txn = CF_FindTransactionBySequenceNumber(CfBridge_Channel(channel), seqNum, srcEid);
    const bool found = (txn != NULL) && (txn->history != NULL);
    if (found) {
        *peerEid = txn->history->peer_eid;
    }
    return found;
}

uint32 CfBridge_LocalEid(void) {
    return CfBridge_Get()->app.engine.config.local_eid;
}

bool CfBridge_TxNotStarted(uint8 channel, uint32 srcEid, uint32 seqNum) {
    CF_Assert(channel < CF_NUM_CHANNELS);
    const bool local = (srcEid == CfBridge_Get()->app.engine.config.local_eid);
    bool found = false;
    for (uint8 i = 0; i < CF_NUM_CHANNELS; i++) {
        /* The engine gives a PDU to a transaction of its channel. A PDU of the local entity is for no
         * other channel either; one of another entity may start a reception there. */
        const CF_Transaction_t* txn =
            ((i == channel) || local) ? CF_FindTransactionBySequenceNumber(CfBridge_Channel(i), seqNum, srcEid) : NULL;
        if ((txn != NULL) && (txn->history != NULL) && (txn->history->dir == CF_Direction_TX) &&
            (txn->flags.com.q_index == CF_QueueIdx_PEND)) {
            found = true;
        }
    }
    return found;
}

void CfBridge_ReceivePdu(uint8 channel, const uint8* pdu, size_t size, CfBridge_RxResult* result) {
    CF_Assert(channel < CF_NUM_CHANNELS);
    CfBridge_Storage* s = CfBridge_Get();
    CF_Engine_t* engine = &s->app.engine;
    CF_Channel_t* chan = CfBridge_Channel(channel);
    CF_Logical_PduBuffer_t* ph = &engine->in.rx_pdudata;
    uint32 srcEid = 0;
    uint32 seqNum = 0;
    uint32 destEid = 0;
    bool metadataBefore = false;
    CF_Assert(pdu != NULL);
    CF_Assert(result != NULL);
    result->metadataNew = false;

    const bool peeked = CfBridge_PeekTransaction(pdu, size, &srcEid, &seqNum, &destEid);
    if (peeked) {
        const CF_Transaction_t* txn = CfBridge_FindRx(channel, srcEid, seqNum);
        metadataBefore = (txn != NULL) && txn->flags.rx.md_recv;
        /* The engine keeps the position of its checksum where it keeps the end of the last File Data
         * PDU: one that arrives once the file is complete and being checked, such as a repeated PDU,
         * would move the checksum, which then fails or, past the file size, never ends. The file is
         * complete: the PDU is counted as dropped and not given to the engine. */
        if ((txn != NULL) && CfBridge_IsActiveRx(txn) && ((pdu[0] & 0x10) != 0) &&
            (txn->state_data.sub_state >= CF_RxSubState_VALIDATE)) {
            ++s->extra[channel].recvDropped;
            return;
        }
        /* CF_CFDP_RecvHold counts a FIN for a held send and an EOF for a held reception; the engine
         * acknowledges each and holds the transaction longer, up to the ACK limit with its fault. An
         * abandoned transaction sends no PDU: what the peer sends for it is counted as dropped. It
         * holds the transaction longer, as in the engine (CF_CFDP_DispatchRecv): recycled, the next
         * PDU of the peer would start it again as a new reception. The channel is compared so that a
         * PDU with its source entity and sequence number on another channel is left to the engine;
         * defensive, no unit test sends one, nor one for a marked transaction that is not held. */
        for (uint32 i = 0; i < CFBRIDGE_NUM_TRANSACTIONS; i++) {
            CF_Transaction_t* held = &engine->transactions[i];
            if (s->abandoned[i] && (held->state == CF_TxnState_HOLD) && (held->chan_ptr == chan) &&
                (held->history != NULL) && (held->history->seq_num == seqNum) && (held->history->src_eid == srcEid)) {
                CF_CFDP_ArmInactTimer(held);
                ++s->extra[channel].recvDropped;
                return;
            }
        }
    }

    s->currentChannel = channel;
    CF_CFDP_DecodeStart(&engine->in.decode, pdu, ph, 0, size);
    CF_CFDP_ReceivePdu(chan, ph);
    CfShim_TxBufferRelease();

    /* The EOF fields are zero unless a transaction decoded the PDU */
    if ((ph->pdu_header.pdu_type == 0) && (ph->fdirective.directive_code == CF_CFDP_FileDirective_EOF)) {
        if (ph->int_header.eof.cc == CF_CFDP_ConditionCode_CANCEL_REQUEST_RECEIVED) {
            ++s->extra[channel].recvEofCanceled;
        } else if (ph->int_header.eof.cc != CF_CFDP_ConditionCode_NO_ERROR) {
            ++s->extra[channel].faultRxEofError;
        }
    }

    if (peeked) {
        const CF_Transaction_t* txn = CfBridge_FindRx(channel, srcEid, seqNum);
        if ((txn != NULL) && CfBridge_IsActiveRx(txn) && txn->flags.rx.md_recv && !metadataBefore) {
            result->metadataNew = true;
            result->fileSize = txn->fsize;
            CfBridge_FillInfo(txn, &result->txn);
        }
    }
}

void CfBridge_RxTempName(uint8 channel, uint32 srcEid, uint32 seqNum, char* name) {
    CF_Assert(channel < CF_NUM_CHANNELS);
    const CF_Transaction_t* txn = CfBridge_FindRx(channel, srcEid, seqNum);
    CF_Assert(txn != NULL);
    CF_Assert(name != NULL);
    CF_CFDP_GetTempName(txn->history, name, CFCFDP_MAX_FILE_PATH_SIZE);
}

void CfBridge_RejectRx(uint8 channel, uint32 srcEid, uint32 seqNum, bool sizeError) {
    CF_Assert(channel < CF_NUM_CHANNELS);
    CfBridge_Storage* s = CfBridge_Get();
    CF_Transaction_t* txn = CfBridge_FindRx(channel, srcEid, seqNum);
    CF_Assert(txn != NULL);
    /* a reception that has ended for another reason keeps that reason, and is not counted */
    if (sizeError && CF_CFDP_TxnIsOK(txn)) {
        ++s->extra[channel].faultFileSizeMismatch;
    }
    CF_CFDP_SetTxnStatus(txn, sizeError ? CF_TxnStatus_FILE_SIZE_ERROR : CF_TxnStatus_FILESTORE_REJECTION);
}

void CfBridge_SetRxDestination(uint8 channel, uint32 srcEid, uint32 seqNum, const char* path) {
    CF_Assert(channel < CF_NUM_CHANNELS);
    CF_Transaction_t* txn = CfBridge_FindRx(channel, srcEid, seqNum);
    CF_Assert(txn != NULL);
    CF_Assert(path != NULL);
    CfBridge_CopyString(txn->history->fnames.dst_filename, path, sizeof(txn->history->fnames.dst_filename));
}

void CfBridge_SourceFileFault(uint32 fd) {
    CfBridge_Storage* s = CfBridge_Get();
    for (uint32 i = 0; i < CFBRIDGE_NUM_TRANSACTIONS; i++) {
        CF_Transaction_t* txn = &s->app.engine.transactions[i];
        if (((txn->state == CF_TxnState_S1) || (txn->state == CF_TxnState_S2)) && (txn->history != NULL) &&
            (txn->history->dir == CF_Direction_TX) && OS_ObjectIdDefined(txn->fd) && (txn->fd == fd)) {
            /* as the engine does for the first transmission of File Data */
            CF_CFDP_SetTxnStatus(txn, CF_TxnStatus_READ_FAILURE);
            /* the engine repeats a retransmission that sent nothing until the cycle's PDU limit;
             * CfBridge_Cycle clears it too, a cycle later: no unit test tells the two apart */
            txn->flags.tx.fd_nak_pending = false;
            /* and repeats a first transmission while the count of buffers it got rises: the buffer it
             * holds for this File Data PDU is not sent, so it goes back and is not counted */
            if (s->app.engine.out.msg != NULL) {
                CF_Channel_t* chan = CF_GetChannelFromTxn(txn);
                CF_Assert(chan != NULL);
                CfShim_TxBufferRelease();
                s->app.engine.out.msg = NULL;
                if (chan->stat.outgoing_counter > 0) {
                    --chan->stat.outgoing_counter;
                }
            }
        }
    }
}

/* The active reception whose temporary file is `path`, or NULL */
static CF_Transaction_t* CfBridge_RxOfTempName(const char* path) {
    CfBridge_Storage* s = CfBridge_Get();
    char tempName[CFCFDP_MAX_FILE_PATH_SIZE];
    CF_Transaction_t* match = NULL;
    CF_Assert(path != NULL);
    for (uint32 i = 0; (i < CFBRIDGE_NUM_TRANSACTIONS) && (match == NULL); i++) {
        CF_Transaction_t* txn = &s->app.engine.transactions[i];
        if (CfBridge_IsActiveRx(txn)) {
            CF_CFDP_GetTempName(txn->history, tempName, sizeof(tempName));
            if (strncmp(tempName, path, sizeof(tempName)) == 0) {
                match = txn;
            }
        }
    }
    return match;
}

bool CfBridge_RxDeclaredSize(const char* path, uint32* size) {
    CF_Assert(size != NULL);
    const CF_Transaction_t* txn = CfBridge_RxOfTempName(path);
    const bool found = (txn != NULL) && txn->flags.rx.md_recv;
    if (found) {
        *size = txn->fsize;
    }
    return found;
}

void CfBridge_RxPastSizeBound(const char* path) {
    CfBridge_Storage* s = CfBridge_Get();
    CF_Transaction_t* txn = CfBridge_RxOfTempName(path);
    /* the status the engine sets for the failed write or seek comes second and is not taken;
     * the engine makes no second write or seek for a reception that has failed, so no unit
     * test reaches this with one */
    if ((txn != NULL) && CF_CFDP_TxnIsOK(txn)) {
        ++s->extra[CfBridge_ChannelIndex(txn->chan_ptr)].faultFileSizeMismatch;
        CF_CFDP_SetTxnStatus(txn, CF_TxnStatus_FILE_SIZE_ERROR);
    }
}

bool CfBridge_FindRxByTempName(const char* path, CfBridge_TxnInfo* info) {
    CF_Assert(info != NULL);
    const CF_Transaction_t* txn = CfBridge_RxOfTempName(path);
    if (txn != NULL) {
        CfBridge_FillInfo(txn, info);
    }
    return txn != NULL;
}

// ----------------------------------------------------------------------
// Sends, playbacks and polls
// ----------------------------------------------------------------------

bool CfBridge_CurrentPendingSend(CfBridge_TxnInfo* info) {
    CfBridge_Storage* s = CfBridge_Get();
    CF_Assert(info != NULL);
    CF_Assert(s->currentChannel < CF_NUM_CHANNELS);
    const CfBridge_Pending* pending = &s->pending[s->currentChannel];
    /* inCycle is defensive: the shim asks only from calls the engine makes in its cycle */
    if (!s->inCycle || !pending->valid) {
        return false;
    }
    *info = pending->info;
    return true;
}

/* The playback, commanded or of a poll, that has the directory open, or NULL */
static CF_Playback_t* CfBridge_PlaybackOfDir(uint32 dirId) {
    CfBridge_Storage* s = CfBridge_Get();
    CF_Playback_t* match = NULL;
    CF_Assert(s != NULL);
    for (uint8 i = 0; i < CF_NUM_CHANNELS; i++) {
        CF_LocalChanStat_t* stat = &s->app.engine.channels[i].stat;
        for (uint32 j = 0; j < CF_MAX_COMMANDED_PLAYBACK_DIRECTORIES_PER_CHAN; j++) {
            if (stat->playback[j].diropen && (stat->playback[j].dir_id == dirId)) {
                match = &stat->playback[j];
            }
        }
        for (uint32 j = 0; j < CF_MAX_POLLING_DIR_PER_CHAN; j++) {
            if (stat->poll[j].pb.diropen && (stat->poll[j].pb.dir_id == dirId)) {
                match = &stat->poll[j].pb;
            }
        }
    }
    return match;
}

bool CfBridge_FindPlaybackByDir(uint32 dirId, const char** srcDir, const char** dstDir) {
    const CF_Playback_t* match = CfBridge_PlaybackOfDir(dirId);
    CF_Assert(srcDir != NULL);
    CF_Assert(dstDir != NULL);
    if (match == NULL) {
        return false;
    }
    *srcDir = match->fnames.src_filename;
    *dstDir = match->fnames.dst_filename;
    return true;
}

void CfBridge_PausePlaybackByDir(uint32 dirId) {
    CfBridge_Storage* s = CfBridge_Get();
    CF_Playback_t* match = CfBridge_PlaybackOfDir(dirId);
    /* CF_CFDP_ProcessPlaybackDirectory reads on while the playback has fewer than
     * CF_NUM_TRANSACTIONS_PER_PLAYBACK transactions. The count is raised to that limit here and
     * lowered by the same amount when the cycle ends. Outside a cycle nothing would lower it. */
    if ((match != NULL) && s->inCycle && (match->num_ts < CF_NUM_TRANSACTIONS_PER_PLAYBACK) &&
        (s->numPaused < CFBRIDGE_NUM_PLAYBACKS)) {
        s->paused[s->numPaused] = match;
        s->pausedBy[s->numPaused] = (uint16)(CF_NUM_TRANSACTIONS_PER_PLAYBACK - match->num_ts);
        s->numPaused++;
        CF_Assert(s->numPaused <= CFBRIDGE_NUM_PLAYBACKS);
        match->num_ts = CF_NUM_TRANSACTIONS_PER_PLAYBACK;
    }
}

int32 CfBridge_TxFile(uint8 channel,
                      const char* src,
                      const char* dst,
                      bool class2,
                      bool keep,
                      uint8 priority,
                      uint32 destEid,
                      uint32* seqNum) {
    CF_Assert(channel < CF_NUM_CHANNELS);
    CfBridge_Storage* s = CfBridge_Get();
    CF_Assert(src != NULL);
    CF_Assert(dst != NULL);
    CF_Assert(seqNum != NULL);
    const CFE_Status_t status = CF_CFDP_TxFile(src, dst, class2 ? CF_CFDP_Class_2 : CF_CFDP_Class_1, keep ? 1 : 0,
                                               CfBridge_Channel(channel), priority, destEid);
    if (status == CFE_SUCCESS) {
        *seqNum = s->app.engine.seq_num;
    }
    return status;
}

int32 CfBridge_PlaybackDir(uint8 channel,
                           const char* src,
                           const char* dst,
                           bool class2,
                           bool keep,
                           uint8 priority,
                           uint32 destEid) {
    CF_Assert(channel < CF_NUM_CHANNELS);
    CF_Channel_t* chan = CfBridge_Channel(channel);
    CF_Playback_t* slot = NULL;
    CF_Assert(src != NULL);
    CF_Assert(dst != NULL);
    /* The slot CF_CFDP_PlaybackDir will take: the first that is not busy */
    for (uint32 i = 0; (i < CF_MAX_COMMANDED_PLAYBACK_DIRECTORIES_PER_CHAN) && (slot == NULL); i++) {
        if (!chan->stat.playback[i].busy) {
            slot = &chan->stat.playback[i];
        }
    }
    CfBridge_Get()->currentChannel = channel;
    const CFE_Status_t status = CF_CFDP_PlaybackDir(src, dst, class2 ? CF_CFDP_Class_2 : CF_CFDP_Class_1, keep ? 1 : 0,
                                                    chan, priority, (uint16)destEid);
    if ((status == CFE_SUCCESS) && (slot != NULL)) {
        /* CF_CFDP_PlaybackDir takes a 16-bit destination; the slot holds a full entity ID */
        slot->dest_id = destEid;
    }
    return status;
}

bool CfBridge_PollStart(uint8 channel,
                        uint8 pollId,
                        const char* src,
                        const char* dst,
                        bool class2,
                        uint8 priority,
                        uint32 destEid,
                        uint32 intervalSec) {
    CF_Assert(channel < CF_NUM_CHANNELS);
    CF_Channel_t* chan = CfBridge_Channel(channel);
    CF_Assert(pollId < CF_MAX_POLLING_DIR_PER_CHAN);
    CF_Assert(src != NULL);
    CF_Assert(dst != NULL);
    CF_LocalPdConfig_t* pd = &chan->config.polldir[pollId];
    CF_Poll_t* poll = &chan->stat.poll[pollId];
    if (pd->enabled || (poll->pb.num_ts != 0)) {
        return false;
    }
    /* A slot stopped while transfers were in progress is released once they have ended */
    poll->pb.busy = false;
    poll->timer_set = false;
    pd->priority = priority;
    pd->interval_sec = intervalSec;
    pd->cfdp_class = class2 ? CF_CFDP_Class_2 : CF_CFDP_Class_1;
    pd->dest_eid = destEid;
    CfBridge_CopyString(pd->src_dir, src, sizeof(pd->src_dir));
    CfBridge_CopyString(pd->dst_dir, dst, sizeof(pd->dst_dir));
    pd->enabled = true;
    return true;
}

bool CfBridge_PollStop(uint8 channel, uint8 pollId) {
    CF_Assert(channel < CF_NUM_CHANNELS);
    CF_Channel_t* chan = CfBridge_Channel(channel);
    CF_Assert(pollId < CF_MAX_POLLING_DIR_PER_CHAN);
    CF_LocalPdConfig_t* pd = &chan->config.polldir[pollId];
    CF_Poll_t* poll = &chan->stat.poll[pollId];
    if (!pd->enabled) {
        return false;
    }
    pd->enabled = false;
    /* The engine does not visit a disabled slot, so its open directory is closed here.
     * Transfers already started run to their end. */
    if (poll->pb.diropen) {
        (void)OS_DirectoryClose(poll->pb.dir_id);
        poll->pb.diropen = false;
    }
    poll->pb.pending_file[0] = 0;
    poll->timer_set = false;
    /* Defensive: no unit test decides this term */
    if (poll->pb.num_ts == 0) {
        poll->pb.busy = false;
    }
    return true;
}

/* A send of the channel that has sent no PDU: it waits on the pending queue, or the engine has moved it
 * to the active queue and no PDU of it has left (no buffer, or suspended). What it has sent is recorded
 * where a PDU leaves, CF_CFDP_Send, and not read from the state of the engine: a send of an empty file
 * is past its data sub-state before its Metadata PDU is sent. */
static bool CfBridge_SendNotStarted(const CF_Channel_t* chan, const CF_Transaction_t* txn) {
    CF_Assert(chan != NULL);
    CF_Assert(txn != NULL);
    const CfBridge_Storage* s = CfBridge_Get();
    const size_t index = (size_t)(txn - s->app.engine.transactions);
    CF_Assert(index < CFBRIDGE_NUM_TRANSACTIONS);
    const bool isSend = (txn->chan_ptr == chan) && (txn->history != NULL) && (txn->history->dir == CF_Direction_TX);
    const bool waits = (txn->flags.com.q_index == CF_QueueIdx_PEND);
    const bool active = (txn->flags.com.q_index == CF_QueueIdx_TX) &&
                        ((txn->state == CF_TxnState_S1) || (txn->state == CF_TxnState_S2));
    const bool hasSent = isSend && s->sent[index] && (s->sentSrcEid[index] == txn->history->src_eid) &&
                         (s->sentSeqNum[index] == txn->history->seq_num);
    return isSend && (waits || (active && !hasSent));
}

static bool CfBridge_TxnActionOn(uint8 channel, CF_Transaction_t* txn, CfBridge_Action action);

bool CfBridge_StopSendToOther(uint8 channel, uint32 entity, uint32* destEid) {
    CF_Assert(channel < CF_NUM_CHANNELS);
    CF_Assert(destEid != NULL);
    CfBridge_Storage* s = CfBridge_Get();
    CF_Channel_t* chan = CfBridge_Channel(channel);
    bool stopped = false;
    for (uint8 i = 0; (i < CF_MAX_POLLING_DIR_PER_CHAN) && !stopped; i++) {
        if (chan->config.polldir[i].enabled && (chan->config.polldir[i].dest_eid != entity)) {
            stopped = CfBridge_PollStop(channel, i);
            *destEid = chan->config.polldir[i].dest_eid;
        }
    }
    for (uint32 i = 0; (i < CF_MAX_COMMANDED_PLAYBACK_DIRECTORIES_PER_CHAN) && !stopped; i++) {
        CF_Playback_t* pb = &chan->stat.playback[i];
        /* With its directory closed the engine starts no further file of the playback, and frees
         * the slot once the files it has started have ended (CF_CFDP_ProcessPlaybackDirectory) */
        if (pb->busy && pb->diropen && (pb->dest_id != entity)) {
            *destEid = pb->dest_id;
            (void)OS_DirectoryClose(pb->dir_id);
            pb->diropen = false;
            /* Defensive: the engine keeps a name here only when it found no free transaction for it,
             * and would start the next playback of the slot with it. No unit test reaches that state. */
            pb->pending_file[0] = 0;
            /* The engine does not visit the playbacks of a frozen channel: a slot with no file in
             * progress is freed here, as CfBridge_PollStop does */
            if (pb->num_ts == 0) {
                pb->busy = false;
            }
            stopped = true;
        }
    }
    for (uint32 i = 0; (i < CFBRIDGE_NUM_TRANSACTIONS) && !stopped; i++) {
        CF_Transaction_t* txn = &s->app.engine.transactions[i];
        if (CfBridge_SendNotStarted(chan, txn) && (txn->history->peer_eid != entity)) {
            const uint32 peer = txn->history->peer_eid;
            /* The transaction found, not one looked up by its numbers: a reception can have the same.
             * False for a send that is held, which is not one that waits: the search goes on. */
            stopped = CfBridge_TxnActionOn(channel, txn, CFBRIDGE_ACTION_ABANDON);
            if (stopped) {
                *destEid = peer;
            }
        }
    }
    /* A playback whose directory is read to its end and whose last file was abandoned above: the engine
     * frees its slot (CF_CFDP_ProcessPlaybackDirectory), but does not visit the playbacks of a frozen
     * channel */
    for (uint32 i = 0; i < CF_MAX_COMMANDED_PLAYBACK_DIRECTORIES_PER_CHAN; i++) {
        CF_Playback_t* pb = &chan->stat.playback[i];
        if (pb->busy && !pb->diropen && (pb->num_ts == 0)) {
            pb->busy = false;
        }
    }
    return stopped;
}

// ----------------------------------------------------------------------
// Channel and transaction commands
// ----------------------------------------------------------------------

void CfBridge_SetFrozen(uint8 channel, bool frozen) {
    CF_Assert(channel < CF_NUM_CHANNELS);
    CfBridge_Channel(channel)->stat.frozen = frozen;
}

bool CfBridge_TxnAction(uint8 channel, uint32 seqNum, uint32 srcEid, CfBridge_Action action) {
    CF_Assert(channel < CF_NUM_CHANNELS);
    return CfBridge_TxnActionOn(channel, CF_FindTransactionBySequenceNumber(CfBridge_Channel(channel), seqNum, srcEid),
                                action);
}

static bool CfBridge_TxnActionOn(uint8 channel, CF_Transaction_t* txn, CfBridge_Action action) {
    CF_Assert(channel < CF_NUM_CHANNELS);
    CfBridge_Storage* s = CfBridge_Get();
    char tempName[CFCFDP_MAX_FILE_PATH_SIZE];
    bool pending = false;
    if (txn == NULL) {
        return false;
    }
    /* A transaction that has ended is held until its timer recycles it. The engine functions below
     * are not written for one: a second CF_CFDP_FinishTransaction counts the send down twice. It is
     * reported as not found. */
    if ((txn->state == CF_TxnState_HOLD) || (txn->state == CF_TxnState_UNDEF) ||
        (txn->flags.com.q_index == CF_QueueIdx_FREE)) {
        return false;
    }
    pending = (txn->flags.com.q_index == CF_QueueIdx_PEND);
    s->currentChannel = channel;
    switch (action) {
        case CFBRIDGE_ACTION_SUSPEND:
            txn->flags.com.suspended = true;
            break;
        case CFBRIDGE_ACTION_RESUME:
            txn->flags.com.suspended = false;
            break;
        case CFBRIDGE_ACTION_CANCEL:
            /* The engine only sets a flag, and its state machine, which closes the transaction, does
             * not run for a suspended one */
            txn->flags.com.suspended = false;
            CF_CFDP_CancelTransaction(txn);
            break;
        case CFBRIDGE_ACTION_ABANDON:
            /* CF_CFDP_FinishTransaction leaves the temporary file of a reception behind */
            if (CfBridge_IsActiveRx(txn) && txn->flags.rx.tempfile_created) {
                CF_CFDP_GetTempName(txn->history, tempName, sizeof(tempName));
                (void)OS_remove(tempName);
            }
            /* The engine runs the inactivity timer that recycles a closed send only after its
             * data sub-state (CF_CFDP_S_Tick), so a send abandoned in it would hold its
             * transaction for ever. CF_CFDP_S_CheckState leaves the sub-state the same way. */
            if ((txn->history != NULL) && (txn->history->dir == CF_Direction_TX) &&
                (txn->state_data.sub_state == CF_TxSubState_DATA_NORMAL)) {
                txn->state_data.sub_state = CF_TxSubState_COMPLETE;
            }
            /* The engine still runs CF_CFDP_R_Tick_Maintenance for a held reception, and would send the
             * NAK, FIN or ACK of EOF it owes; CF_CFDP_SendNak asserts for a transaction that is held */
            if (CfBridge_IsActiveRx(txn)) {
                txn->flags.rx.send_nak = false;
                txn->flags.rx.send_fin = false;
                txn->flags.rx.eof_ack_count = txn->flags.rx.eof_count;
            }
            /* Likewise CF_CFDP_S_Tick_Maintenance for a held send: the EOF or ACK of FIN it
             * owes (the Metadata and the File Data
             * of a NAK it owes are cleared where its end is reported). */
            if ((txn->history != NULL) && (txn->history->dir == CF_Direction_TX)) {
                txn->flags.tx.send_eof = false;
                txn->flags.tx.fin_ack_count = txn->flags.tx.fin_count;
            }
            /* The engine does not run the timer of a suspended transaction, which recycles it */
            txn->flags.com.suspended = false;
            s->abandoning = true;
            CF_CFDP_FinishTransaction(txn, false);
            s->abandoning = false;
            s->abandoned[txn - s->app.engine.transactions] = (txn->state == CF_TxnState_HOLD);
            /* On the active queue the engine only runs the timer of the held transaction. Left on the
             * pending queue it would become the head that CfBridge_Cycle records, and its count of
             * commanded sends, released here, would be released again when the engine recycles it. */
            if (pending) {
                CF_MoveTransaction(txn, CF_QueueIdx_TX);
            }
            break;
        default:
            CF_Assert(0);
            break;
    }
    return true;
}

void CfBridge_ResetCounters(uint8 channel) {
    CF_Assert(channel < CF_NUM_CHANNELS);
    CfBridge_Storage* s = CfBridge_Get();
    CF_Channel_t* chan = CfBridge_Channel(channel);
    (void)memset(&chan->stat.counters, 0, sizeof(chan->stat.counters));
    (void)memset(&s->extra[channel], 0, sizeof(s->extra[channel]));
}

/* Add the change of a 16-bit engine counter, modulo 2^16, to its 32-bit total */
static void CfBridge_Accumulate(uint32* total, uint16* last, uint16 now) {
    *total += (uint16)(now - *last);
    *last = now;
}

void CfBridge_GetChannelStats(uint8 channel, CfBridge_ChannelStats* stats) {
    CF_Assert(channel < CF_NUM_CHANNELS);
    CfBridge_Storage* s = CfBridge_Get();
    const CF_LocalChanStat_t* stat = &CfBridge_Channel(channel)->stat;
    const CF_HkCounters_t* c = &stat->counters;
    CfBridge_ChannelExtra* x = &s->extra[channel];
    CF_Assert(stats != NULL);

    CfBridge_Accumulate(&x->recvDropped, &x->lastDropped, c->recv.dropped);
    CfBridge_Accumulate(&x->recvSpurious, &x->lastSpurious, c->recv.spurious);
    CfBridge_Accumulate(&x->faultAckLimit, &x->lastFault.ack_limit, c->fault.ack_limit);
    CfBridge_Accumulate(&x->faultInactivityTimer, &x->lastFault.inactivity_timer, c->fault.inactivity_timer);
    CfBridge_Accumulate(&x->faultCrcMismatch, &x->lastFault.crc_mismatch, c->fault.crc_mismatch);
    CfBridge_Accumulate(&x->faultFileOpen, &x->lastFault.file_open, c->fault.file_open);
    CfBridge_Accumulate(&x->faultFileRead, &x->lastFault.file_read, c->fault.file_read);
    CfBridge_Accumulate(&x->faultFileWrite, &x->lastFault.file_write, c->fault.file_write);
    CfBridge_Accumulate(&x->faultFileSeek, &x->lastFault.file_seek, c->fault.file_seek);
    CfBridge_Accumulate(&x->faultDirectoryRead, &x->lastFault.directory_read, c->fault.directory_read);

    stats->recvFileDataBytes = c->recv.file_data_bytes;
    stats->sentFileDataBytes = c->sent.file_data_bytes;
    stats->recvErrors = c->recv.error;
    stats->recvDropped = x->recvDropped;
    stats->recvSpurious = x->recvSpurious;
    stats->recvNakSegmentRequests = c->recv.nak_segment_requests;
    stats->recvPdu = c->recv.pdu;
    stats->recvEofCanceled = x->recvEofCanceled;
    stats->sentNakSegmentRequests = c->sent.nak_segment_requests;
    stats->sentPdu = c->sent.pdu;
    stats->sentEofCanceled = x->sentEofCanceled;
    stats->faultAckLimit = x->faultAckLimit;
    stats->faultInactivityTimer = x->faultInactivityTimer;
    stats->faultCrcMismatch = x->faultCrcMismatch;
    stats->faultFileSizeMismatch = x->faultFileSizeMismatch;
    stats->faultFileOpen = x->faultFileOpen;
    stats->faultFileRead = x->faultFileRead;
    stats->faultFileWrite = x->faultFileWrite;
    stats->faultFileSeek = x->faultFileSeek;
    stats->faultFileRename = x->faultFileRename;
    stats->faultDirectoryRead = x->faultDirectoryRead;
    stats->faultRxEofError = x->faultRxEofError;
    stats->faultTxEofError = x->faultTxEofError;
    stats->queueFree = stat->q_size[CF_QueueIdx_FREE];
    stats->queueTxActive = stat->q_size[CF_QueueIdx_TX];
    stats->queueTxWaiting = stat->q_size[CF_QueueIdx_PEND];
    stats->queueRx = stat->q_size[CF_QueueIdx_RX];
    stats->queueHistory = stat->q_size[CF_QueueIdx_HIST];
    stats->playbackCounter = stat->playback_counter;
    stats->pollCounter = stat->poll_counter;
}

// ----------------------------------------------------------------------
// Engine transport functions, in place of cf_cfdp_sbintf.c
// ----------------------------------------------------------------------

CF_Logical_PduBuffer_t* CF_CFDP_MsgOutGet(const CF_Transaction_t* txn, bool silent) {
    CfBridge_Storage* s = CfBridge_Get();
    CF_Engine_t* engine = &s->app.engine;
    CF_Assert(txn != NULL);
    CF_Channel_t* chan = CF_GetChannelFromTxn(txn);
    CF_Assert(chan != NULL);
    const uint8 channel = CfBridge_ChannelIndex(chan);
    CF_Assert(channel < CF_NUM_CHANNELS);
    CF_Logical_PduBuffer_t* ret = NULL;
    uint8* data = NULL;
    (void)silent; /* the wrapper reports an exhausted buffer pool itself */

    /* A buffer the engine got and did not send goes back */
    CfShim_TxBufferRelease();
    engine->out.msg = NULL;
    s->outTxn = NULL;

    /* As CF_CFDP_MsgOutGet of the cFE application: no buffer for a frozen channel or a suspended
     * transaction. Defensive: the engine asks for none in any unit test. */
    if (!chan->stat.frozen && !txn->flags.com.suspended &&
        (chan->stat.outgoing_counter < s->maxOutgoingPdus[channel])) {
        data = CfShim_TxBufferGet(channel, CF_MAX_PDU_SIZE);
    }
    if (data == NULL) {
        chan->stat.tx_blocked = true;
    } else {
        /* out.msg only marks that a buffer is held; the engine encodes through out.encode */
        engine->out.msg = (CFE_SB_Buffer_t*)(void*)data;
        ++chan->stat.outgoing_counter;
        ret = &engine->out.tx_pdudata;
        s->outTxn = txn;
        CF_CFDP_EncodeStart(&engine->out.encode, data, ret, 0, CF_MAX_PDU_SIZE);
    }
    return ret;
}

void CF_CFDP_Send(CF_Channel_t* chan, const CF_Logical_PduBuffer_t* ph) {
    CfBridge_Storage* s = CfBridge_Get();
    CF_Assert(chan != NULL);
    CF_Assert(ph != NULL);
    const uint8 channel = CfBridge_ChannelIndex(chan);
    CF_Assert(channel < CF_NUM_CHANNELS);
    const size_t size = (size_t)ph->pdu_header.header_encoded_length + ph->pdu_header.data_encoded_length;
    CF_Assert(size <= CF_MAX_PDU_SIZE);

    if ((ph->pdu_header.pdu_type == 0) && (ph->fdirective.directive_code == CF_CFDP_FileDirective_EOF)) {
        if (ph->int_header.eof.cc == CF_CFDP_ConditionCode_CANCEL_REQUEST_RECEIVED) {
            ++s->extra[channel].sentEofCanceled;
        } else if (ph->int_header.eof.cc != CF_CFDP_ConditionCode_NO_ERROR) {
            ++s->extra[channel].faultTxEofError;
        }
    }

    CfShim_TxBufferSend(channel, size);
    ++chan->stat.counters.sent.pdu;
    s->app.engine.out.msg = NULL;
    /* The send this PDU is of has sent a PDU (CfBridge_SendNotStarted) */
    if ((s->outTxn != NULL) && (s->outTxn->history != NULL) && (s->outTxn->history->dir == CF_Direction_TX)) {
        const size_t index = (size_t)(s->outTxn - s->app.engine.transactions);
        CF_Assert(index < CFBRIDGE_NUM_TRANSACTIONS);
        s->sent[index] = true;
        s->sentSrcEid[index] = s->outTxn->history->src_eid;
        s->sentSeqNum[index] = s->outTxn->history->seq_num;
    }
    s->outTxn = NULL;
}

void CF_CFDP_ReceiveMessage(CF_Channel_t* chan) {
    /* PDUs arrive through CfBridge_ReceivePdu. The engine calls this first in each channel's
     * cycle, which tells the bridge the channel that events and file calls belong to. */
    CfBridge_Get()->currentChannel = CfBridge_ChannelIndex(chan);
}

// ----------------------------------------------------------------------
// cFE functions the engine calls
// ----------------------------------------------------------------------

CFE_Status_t CFE_EVS_SendEvent(uint16 EventID, uint16 EventType, const char* Spec, ...) {
    CfBridge_Storage* s = CfBridge_Get();
    const uint8 channel = s->currentChannel;
    va_list args;
    CF_Assert(Spec != NULL);
    CF_Assert(channel < CF_NUM_CHANNELS);
    /* The engine has an event and no counter for these two faults */
    if (EventID == CF_CFDP_R_RENAME_ERR_EID) {
        ++s->extra[channel].faultFileRename;
    } else if (EventID == CF_CFDP_R_SIZE_MISMATCH_ERR_EID) {
        ++s->extra[channel].faultFileSizeMismatch;
    }
    /* The wrapper formats the text, with the F Prime string functions */
    va_start(args, Spec);
    CfShim_Event(EventID, EventType, Spec, args);
    va_end(args);
    return CFE_SUCCESS;
}

CFE_Status_t CFE_ES_WriteToSysLog(const char* Spec, ...) {
    (void)Spec;
    return CFE_SUCCESS;
}

void CFE_ES_PerfLogEntry(uint32 id) {
    (void)id;
}

void CFE_ES_PerfLogExit(uint32 id) {
    (void)id;
}

CFE_Status_t CFE_SB_CreatePipe(CFE_SB_PipeId_t* PipeIdPtr, uint16 Depth, const char* PipeName) {
    (void)Depth;
    (void)PipeName;
    CF_Assert(PipeIdPtr != NULL);
    *PipeIdPtr = 1;
    return CFE_SUCCESS;
}

CFE_Status_t CFE_SB_DeletePipe(CFE_SB_PipeId_t PipeId) {
    (void)PipeId;
    return CFE_SUCCESS;
}

CFE_Status_t CFE_SB_SubscribeLocal(CFE_SB_MsgId_t MsgId, CFE_SB_PipeId_t PipeId, uint16 MsgLim) {
    (void)MsgId;
    (void)PipeId;
    (void)MsgLim;
    return CFE_SUCCESS;
}

CFE_SB_Buffer_t* CFE_SB_AllocateMessageBuffer(size_t MsgSize) {
    CfBridge_Storage* s = CfBridge_Get();
    /* The engine allocates only its end-of-transaction packet here; PDUs use CF_CFDP_MsgOutGet */
    if (MsgSize > sizeof(s->eot)) {
        return NULL;
    }
    (void)memset(&s->eot, 0, sizeof(s->eot));
    return &s->eot.buffer;
}

CFE_Status_t CFE_MSG_Init(CFE_MSG_Message_t* MsgPtr, CFE_SB_MsgId_t MsgId, CFE_MSG_Size_t Size) {
    (void)Size;
    CF_Assert(MsgPtr != NULL);
    MsgPtr->MsgId = MsgId.Value;
    return CFE_SUCCESS;
}

void CFE_SB_TimeStampMsg(CFE_MSG_Message_t* MsgPtr) {
    (void)MsgPtr;
}

CFE_Status_t CFE_SB_TransmitBuffer(CFE_SB_Buffer_t* BufPtr, bool IsOrigination) {
    CfBridge_Storage* s = CfBridge_Get();
    (void)IsOrigination;
    if ((BufPtr != &s->eot.buffer) || (BufPtr->Msg.MsgId != CF_EOT_TLM_MID)) {
        return CFE_SUCCESS;
    }
    const CF_EotPacket_Payload_t* payload = &s->eot.packet.Payload;
    CfBridge_Eot eot;
    (void)memset(&eot, 0, sizeof(eot));
    /* The packet numbers channels from one */
    CF_Assert(payload->channel >= 1);
    CF_Assert(payload->channel <= CF_NUM_CHANNELS);
    eot.txn.channel = (uint8)(payload->channel - 1);
    eot.txn.isTx = (payload->direction == CF_Direction_TX);
    eot.txn.isClass2 = (payload->state == CF_TxnState_S2) || (payload->state == CF_TxnState_R2);
    eot.txn.seqNum = payload->seq_num;
    eot.txn.srcEid = payload->src_eid;
    eot.txn.peerEid = payload->peer_eid;
    CfBridge_CopyString(eot.txn.srcFile, payload->fnames.src_filename, sizeof(eot.txn.srcFile));
    CfBridge_CopyString(eot.txn.dstFile, payload->fnames.dst_filename, sizeof(eot.txn.dstFile));
    eot.status = payload->txn_stat;
    eot.fileSize = payload->fsize;
    eot.abandoned = s->abandoning;

    if (eot.txn.isTx) {
        /* CF_CFDP_FinishTransaction is ending this send. A NAK may have asked it for its Metadata
         * PDU since its last tick; CF_CFDP_S_Tick would then call CF_CFDP_SendMd after the end,
         * which asserts that the send is active. The peer no longer needs the Metadata.
         * The send is not found with CF_FindTransactionBySequenceNumber: after the sequence counter
         * wraps, another send of the channel may have the same number, and that returns the first match,
         * the pending queue first. The send that ends is the one that is neither free nor held and whose
         * file CF_CFDP_FinishTransaction has just closed; a send that waits or has started keeps its
         * Metadata request. Unit tests decide the pending and the closed-file terms; the others are
         * defensive: no state was found in which one of them alone changes the match. */
        CF_Assert(eot.txn.channel < CF_NUM_CHANNELS);
        const CF_Channel_t* chan = CfBridge_Channel(eot.txn.channel);
        CfBridge_Pending* pending = &s->pending[eot.txn.channel];
        const bool headHasNumber = pending->valid && (pending->info.seqNum == eot.txn.seqNum);
        bool ended = false;
        bool headEnded = false;
        for (uint32 i = 0; i < CFBRIDGE_NUM_TRANSACTIONS; i++) {
            CF_Transaction_t* txn = &s->app.engine.transactions[i];
            if ((txn->chan_ptr == chan) && (txn->history != NULL) && (txn->history->dir == CF_Direction_TX) &&
                (txn->history->seq_num == eot.txn.seqNum) && (txn->history->src_eid == eot.txn.srcEid) &&
                (txn->flags.com.q_index != CF_QueueIdx_PEND) && (txn->flags.com.q_index != CF_QueueIdx_FREE) &&
                (txn->state != CF_TxnState_HOLD) && !OS_ObjectIdDefined(txn->fd)) {
                txn->flags.tx.send_md = false;
                /* CF_CFDP_S_Tick_Nak runs for a held send too: it would retry the File Data that a
                 * NAK asked for on the closed file, with a fault count and an engine event for every
                 * try, up to the PDU limit of the channel every cycle */
                txn->flags.tx.fd_nak_pending = false;
                ended = true;
                headEnded = headEnded || (headHasNumber && (txn == pending->txn));
            }
        }
        if (headHasNumber && (headEnded || !ended)) {
            /* The packet is that of the recorded head of the pending queue, not of another send with
             * its sequence number. Defensive: no unit test makes the engine end the head with this
             * packet in the cycle that recorded it. */
            pending->eotSeen = true;
        }
    }
    CfShim_Eot(&eot);
    return CFE_SUCCESS;
}

int32 OS_CountSemGetIdByName(osal_id_t* sem_id, const char* sem_name) {
    (void)sem_id;
    (void)sem_name;
    return OS_ERR_NAME_NOT_FOUND;
}

int32 OS_TaskDelay(uint32 millisecond) {
    (void)millisecond;
    return OS_SUCCESS;
}

size_t OS_strnlen(const char* s, size_t maxlen) {
    size_t length = 0;
    CF_Assert(s != NULL);
    for (; (length < maxlen) && (s[length] != 0); length++) {
    }
    return length;
}

// ======================================================================
// \title  EngineAccess.c
// \brief  Test access to state of the CF engine that no component interface sets
// ======================================================================
#include "cf_app.h"

void CfCfdpTest_SetSequenceNumber(uint32 value);

/* The engine increments the number before it uses it */
void CfCfdpTest_SetSequenceNumber(uint32 value) {
    CF_GetEngine()->seq_num = value;
}

uint32 CfCfdpTest_RxCrcBytesPerCycle(void);

uint32 CfCfdpTest_RxCrcBytesPerCycle(void) {
    return CF_GetEngine()->config.rx_crc_calc_bytes_per_wakeup;
}

void CfCfdpTest_AddToDroppedCounter(uint8 channel, uint16 count);

/* The counter of the engine is 16 bits wide and wraps */
void CfCfdpTest_AddToDroppedCounter(uint8 channel, uint16 count) {
    CF_Engine_t* engine = CF_GetEngine();
    engine->channels[channel].stat.counters.recv.dropped =
        (uint16)(engine->channels[channel].stat.counters.recv.dropped + count);
}

uint32 CfCfdpTest_UnaccountedChunkLists(void);

static CF_CListTraverse_Status_t CfCfdpTest_CountNode(CF_CListNode_t* node, void* context) {
    (void)node;
    ++*(uint32*)context;
    return CF_CLIST_CONT;
}

/* Chunk lists that are neither free nor owned by a transaction */
uint32 CfCfdpTest_UnaccountedChunkLists(void) {
    CF_Engine_t* engine = CF_GetEngine();
    uint32 accounted = 0;
    for (uint32 i = 0; i < CF_NUM_CHANNELS; i++) {
        for (uint8 dir = 0; dir < CF_Direction_NUM; dir++) {
            CF_CList_Traverse(engine->channels[i].cs[dir], CfCfdpTest_CountNode, &accounted);
        }
    }
    for (uint32 i = 0; i < CF_NUM_TRANSACTIONS; i++) {
        accounted += (engine->transactions[i].chunks != NULL) ? 1 : 0;
    }
    return (uint32)(sizeof(engine->chunks) / sizeof(engine->chunks[0])) - accounted;
}

/* CF platform configuration: chunk lists sized from config/CfCfdpEngineCfg.h for every channel. */
#ifndef SVC_CCSDS_CFCFDPMANAGER_SHIM_CF_PLATFORM_CFG_H
#define SVC_CCSDS_CFCFDPMANAGER_SHIM_CF_PLATFORM_CFG_H

#include "cf_internal_cfg.h"
#include "cf_mission_cfg.h"

/* One chunk-list length per channel: the engine uses these as array initializers. CFCFDP_PER_CHANNEL
 * (config/CfCfdpEngineCfg.h) repeats its argument once per channel; CfBridge.c checks the count. */
#define CF_CHANNEL_NUM_RX_CHUNKS_PER_TRANSACTION CFCFDP_PER_CHANNEL(CF_NAK_MAX_SEGMENTS)
#define CF_CHANNEL_NUM_TX_CHUNKS_PER_TRANSACTION CFCFDP_PER_CHANNEL(CF_NAK_MAX_SEGMENTS)

/* Sum of the two lists above */
#define CF_TOTAL_CHUNKS (CF_NAK_MAX_SEGMENTS * 2 * CF_NUM_CHANNELS)

/* Development build revision, as the CF default */
enum { CF_MISSION_REV = 0xFF };

#endif

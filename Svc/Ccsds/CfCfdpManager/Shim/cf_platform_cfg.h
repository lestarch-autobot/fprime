/* CF platform configuration: chunk lists sized from config/CfCfdpEngineCfg.h for every channel. */
#ifndef SVC_CCSDS_CFCFDPMANAGER_SHIM_CF_PLATFORM_CFG_H
#define SVC_CCSDS_CFCFDPMANAGER_SHIM_CF_PLATFORM_CFG_H

#include "cf_internal_cfg.h"
#include "cf_mission_cfg.h"

/* One chunk-list length per channel. The engine uses these as array initializers,
 * so the list must have exactly CF_NUM_CHANNELS entries. */
#if CF_NUM_CHANNELS == 1
#define CFCFDP_PER_CHANNEL(x) {x}
#elif CF_NUM_CHANNELS == 2
#define CFCFDP_PER_CHANNEL(x) {x, x}
#elif CF_NUM_CHANNELS == 3
#define CFCFDP_PER_CHANNEL(x) {x, x, x}
#elif CF_NUM_CHANNELS == 4
#define CFCFDP_PER_CHANNEL(x) {x, x, x, x}
#else
#error CfCfdpManager supports 1 to 4 channels; extend CFCFDP_PER_CHANNEL for more
#endif

#define CF_CHANNEL_NUM_RX_CHUNKS_PER_TRANSACTION CFCFDP_PER_CHANNEL(CF_NAK_MAX_SEGMENTS)
#define CF_CHANNEL_NUM_TX_CHUNKS_PER_TRANSACTION CFCFDP_PER_CHANNEL(CF_NAK_MAX_SEGMENTS)

/* Sum of the two lists above */
#define CF_TOTAL_CHUNKS (CF_NAK_MAX_SEGMENTS * 2 * CF_NUM_CHANNELS)

/* Development build revision, as the CF default */
enum { CF_MISSION_REV = 0xFF };

#endif

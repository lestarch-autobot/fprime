// ======================================================================
// \title  CfCfdpEngineCfg.h
// \brief  Sizes of the CF engine of Svc/Ccsds/CfCfdpManager, equal to the CfdpCfg.fpp constants
//
// The CF engine is C: it reads its sizes from macros and tests some of them in #if, so they cannot
// come from the FPP constants. Each value here must equal the CfdpCfg.fpp constant named beside it;
// CfCfdpManager.cpp checks that with static_assert, so a project that overrides CfdpCfg.fpp
// overrides this header with it.
// ======================================================================
#ifndef CONFIG_CFCFDPENGINECFG_H
#define CONFIG_CFCFDPENGINECFG_H

#define CFCFDP_NUM_CHANNELS 2 /* NumChannels */
/* Its argument once per channel: CFCFDP_NUM_CHANNELS entries, which CfBridge.c checks at compile time */
#define CFCFDP_PER_CHANNEL(x) {x, x}
#define CFCFDP_MAX_FILE_PATH_SIZE 200                        /* MaxFilePathSize */
#define CFCFDP_MAX_PDU_SIZE 1001                             /* MaxPduSize */
#define CFCFDP_NAK_MAX_SEGMENTS 58                           /* NakMaxSegments */
#define CFCFDP_R2_CRC_CHUNK_SIZE 1024                        /* R2CrcChunkSize */
#define CFCFDP_MAX_SIMULTANEOUS_RX 5                         /* MaxSimultaneousRx */
#define CFCFDP_MAX_COMMANDED_PLAYBACK_FILES_PER_CHAN 10      /* MaxCommandedPlaybackFilesPerChan */
#define CFCFDP_MAX_COMMANDED_PLAYBACK_DIRECTORIES_PER_CHAN 2 /* MaxCommandedPlaybackDirectoriesPerChan */
#define CFCFDP_MAX_POLLING_DIR_PER_CHAN 5                    /* MaxPollingDirPerChan */
#define CFCFDP_NUM_TRANSACTIONS_PER_PLAYBACK 5               /* NumTransactionsPerPlayback */
#define CFCFDP_NUM_HISTORIES_PER_CHANNEL 256                 /* NumHistoriesPerChannel */

/* Longest directory entry name. The engine bounds every joined path by its buffer size, MaxFilePathSize.
 * With the name as long as the path the engine's CF_FILENAME_MAX_PATH is 0, and the precision it gives
 * the directory part of a joined name (CF_FILENAME_MAX_PATH - 1) is negative, which C takes as none: the
 * size of the buffer and the length checks of the wrapper bound these names. */
#define CFCFDP_MAX_FILE_NAME_SIZE CFCFDP_MAX_FILE_PATH_SIZE

/* Transactions and directory slots of the engine, for the shim's file and directory tables.
 * CfBridge.c checks the first against the engine's CF_NUM_TRANSACTIONS. */
#define CFCFDP_NUM_TRANSACTIONS                                                                                       \
    (CFCFDP_NUM_CHANNELS * (CFCFDP_MAX_COMMANDED_PLAYBACK_FILES_PER_CHAN + CFCFDP_MAX_SIMULTANEOUS_RX +               \
                            ((CFCFDP_MAX_POLLING_DIR_PER_CHAN + CFCFDP_MAX_COMMANDED_PLAYBACK_DIRECTORIES_PER_CHAN) * \
                             CFCFDP_NUM_TRANSACTIONS_PER_PLAYBACK)))
#define CFCFDP_NUM_DIRECTORIES \
    (CFCFDP_NUM_CHANNELS * (CFCFDP_MAX_POLLING_DIR_PER_CHAN + CFCFDP_MAX_COMMANDED_PLAYBACK_DIRECTORIES_PER_CHAN))

/* Octets of an engine event text forwarded as an F Prime event, terminator included */
#define CFCFDP_EVENT_TEXT_SIZE 160

#endif

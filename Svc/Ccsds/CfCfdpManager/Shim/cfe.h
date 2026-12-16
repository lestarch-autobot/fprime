/* Shim for cfe.h: the cFE and OSAL declarations the vendored CF engine uses.
 * The functions are implemented by CfBridge.c and CfShim.cpp on F Prime services. */
#ifndef SVC_CCSDS_CFCFDPMANAGER_SHIM_CFE_H
#define SVC_CCSDS_CFCFDPMANAGER_SHIM_CFE_H

#include <config/CfCfdpEngineCfg.h>
#include <stdio.h>
#include <string.h>
#include "common_types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef int32 CFE_Status_t;

/* Status values of the cFE and OSAL calls, as enumeration constants: the engine uses none of the
 * constants of this header in the preprocessor */
enum { CFE_SUCCESS = 0, CFE_STATUS_VALIDATION_FAILURE = -2 };
enum { OS_SUCCESS = 0, OS_ERROR = -1, OS_ERR_NAME_NOT_FOUND = -17 };

enum { OS_MAX_API_NAME = 20, OS_QUEUE_MAX_DEPTH = 50 };
#define OS_MAX_FILE_NAME CFCFDP_MAX_FILE_NAME_SIZE
#define OS_MAX_PATH_LEN CFCFDP_MAX_FILE_PATH_SIZE
#define CFE_MISSION_MAX_PATH_LEN CFCFDP_MAX_FILE_PATH_SIZE
#define CFE_MISSION_MAX_FILE_LEN CFCFDP_MAX_FILE_NAME_SIZE

#ifdef __cplusplus
#define OS_OBJECT_ID_UNDEFINED (static_cast<osal_id_t>(0))
#else
#define OS_OBJECT_ID_UNDEFINED ((osal_id_t)0)
#endif
#define OS_ObjectIdDefined(id) ((id) != OS_OBJECT_ID_UNDEFINED)
#define OS_ObjectIdToInteger(id) ((unsigned long)(id))

enum { OS_SEEK_SET = 0, OS_SEEK_CUR = 1, OS_SEEK_END = 2 };
enum { OS_READ_ONLY = 0, OS_WRITE_ONLY = 1, OS_READ_WRITE = 2 };
enum { OS_FILE_FLAG_NONE = 0, OS_FILE_FLAG_CREATE = 1, OS_FILE_FLAG_TRUNCATE = 2 };

typedef struct {
    char FileName[OS_MAX_FILE_NAME];
} os_dirent_t;
#define OS_DIRENTRY_NAME(x) ((x).FileName)

typedef enum {
    CFE_EVS_EventType_DEBUG = 1,
    CFE_EVS_EventType_INFORMATION,
    CFE_EVS_EventType_ERROR,
    CFE_EVS_EventType_CRITICAL
} CFE_EVS_EventType_Enum_t;

typedef uint32 CFE_SB_MsgId_Atom_t;
typedef struct {
    CFE_SB_MsgId_Atom_t Value;
} CFE_SB_MsgId_t;
typedef uint32 CFE_SB_PipeId_t;
typedef int16 CFE_TBL_Handle_t;
typedef size_t CFE_MSG_Size_t;
#define CFE_SB_INVALID_PIPE ((CFE_SB_PipeId_t)0)

/* A software-bus message header. It records the message identifier so the shim can tell
 * the end-of-transaction packet, the only software-bus message it acts on. */
typedef struct {
    CFE_SB_MsgId_Atom_t MsgId;
} CFE_MSG_Message_t;
typedef struct {
    CFE_MSG_Message_t Msg;
} CFE_MSG_CommandHeader_t;
typedef struct {
    CFE_MSG_Message_t Msg;
} CFE_MSG_TelemetryHeader_t;
typedef union {
    CFE_MSG_Message_t Msg;
    int64 LongInt;
    long double LongDouble;
} CFE_SB_Buffer_t;
#define CFE_MSG_PTR(shdr) (&((shdr).Msg))

#define CFE_PLATFORM_CMD_TOPICID_TO_MIDV(t) (0x1800 | (t))
#define CFE_PLATFORM_TLM_TOPICID_TO_MIDV(t) (0x0800 | (t))

static inline CFE_SB_MsgId_t CFE_SB_ValueToMsgId(CFE_SB_MsgId_Atom_t v) {
    CFE_SB_MsgId_t r;
    r.Value = v;
    return r;
}

/* The engine's debug trace is not forwarded */
#define OS_printf(...) ((void)0)

CFE_Status_t CFE_EVS_SendEvent(uint16 EventID, uint16 EventType, const char* Spec, ...)
    __attribute__((format(printf, 3, 4)));
CFE_Status_t CFE_ES_WriteToSysLog(const char* Spec, ...) __attribute__((format(printf, 1, 2)));
void CFE_ES_PerfLogEntry(uint32 id);
void CFE_ES_PerfLogExit(uint32 id);

CFE_Status_t CFE_SB_CreatePipe(CFE_SB_PipeId_t* PipeIdPtr, uint16 Depth, const char* PipeName);
CFE_Status_t CFE_SB_DeletePipe(CFE_SB_PipeId_t PipeId);
CFE_Status_t CFE_SB_SubscribeLocal(CFE_SB_MsgId_t MsgId, CFE_SB_PipeId_t PipeId, uint16 MsgLim);
CFE_SB_Buffer_t* CFE_SB_AllocateMessageBuffer(size_t MsgSize);
CFE_Status_t CFE_SB_TransmitBuffer(CFE_SB_Buffer_t* BufPtr, bool IsOrigination);
void CFE_SB_TimeStampMsg(CFE_MSG_Message_t* MsgPtr);
CFE_Status_t CFE_MSG_Init(CFE_MSG_Message_t* MsgPtr, CFE_SB_MsgId_t MsgId, CFE_MSG_Size_t Size);

int32 OS_CountSemGetIdByName(osal_id_t* sem_id, const char* sem_name);
int32 OS_TaskDelay(uint32 millisecond);

int32 OS_OpenCreate(osal_id_t* filedes, const char* path, int32 flags, int32 access_mode);
int32 OS_close(osal_id_t filedes);
int32 OS_read(osal_id_t filedes, void* buffer, size_t nbytes);
int32 OS_write(osal_id_t filedes, const void* buffer, size_t nbytes);
int32 OS_lseek(osal_id_t filedes, int32 offset, uint32 whence);
int32 OS_remove(const char* path);
int32 OS_mv(const char* src, const char* dest);
int32 OS_mkdir(const char* path, uint32 access);
int32 OS_FileOpenCheck(const char* Filename);
int32 OS_DirectoryOpen(osal_id_t* dir_id, const char* path);
int32 OS_DirectoryClose(osal_id_t dir_id);
int32 OS_DirectoryRead(osal_id_t dir_id, os_dirent_t* dirent);
size_t OS_strnlen(const char* s, size_t maxlen);

#ifdef __cplusplus
}
#endif

#endif

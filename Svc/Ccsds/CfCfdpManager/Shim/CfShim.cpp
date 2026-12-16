// ======================================================================
// \title  CfShim.cpp
// \brief  OSAL functions and bridge callbacks of the CF engine, forwarded to CfCfdpManager
//
// The engine runs only inside an EngineScope of one component instance,
// so the attached instance is always present when these are called.
// ======================================================================
#include <Fw/Types/Assert.hpp>
#include <Svc/Ccsds/CfCfdpManager/CfCfdpManager.hpp>

extern "C" {
#include "CfBridge.h"
#include "cfe.h"
}

namespace {

Svc::Ccsds::Cfdp::CfCfdpManager& instance() {
    Svc::Ccsds::Cfdp::CfCfdpManager* const manager = Svc::Ccsds::Cfdp::CfCfdpManager::shimInstance();
    FW_ASSERT(manager != nullptr);
    return *manager;
}

}  // namespace

extern "C" {

// ----------------------------------------------------------------------
// Bridge callbacks
// ----------------------------------------------------------------------

uint8* CfShim_TxBufferGet(uint8 channel, size_t size) {
    return instance().shimTxBufferGet(channel, static_cast<FwSizeType>(size));
}

void CfShim_TxBufferSend(uint8 channel, size_t size) {
    instance().shimTxBufferSend(channel, static_cast<FwSizeType>(size));
}

void CfShim_TxBufferRelease(void) {
    instance().shimTxBufferRelease();
}

void CfShim_Eot(const CfBridge_Eot* eot) {
    FW_ASSERT(eot != nullptr);
    instance().shimEot(*eot);
}

void CfShim_SetupFailed(const CfBridge_TxnInfo* info, bool canceled) {
    FW_ASSERT(info != nullptr);
    instance().shimSetupFailed(*info, canceled);
}

void CfShim_Event(uint16 eventId, uint16 eventType, const char* spec, va_list args) {
    FW_ASSERT(spec != nullptr);
    instance().shimEvent(eventId, eventType, spec, args);
}

void* CfShim_Storage(void) {
    return instance().shimStorage();
}

// ----------------------------------------------------------------------
// OSAL files
// ----------------------------------------------------------------------

// The wrapper is written with the values of CfBridge.h, the engine with those of cfe.h
static_assert(static_cast<I32>(CFSHIM_CFE_SUCCESS) == static_cast<I32>(CFE_SUCCESS), "CFE_SUCCESS");
static_assert(static_cast<I32>(CFSHIM_OS_SUCCESS) == static_cast<I32>(OS_SUCCESS), "OS_SUCCESS");
static_assert(static_cast<I32>(CFSHIM_OS_ERROR) == static_cast<I32>(OS_ERROR), "OS_ERROR");
static_assert(static_cast<I32>(CFSHIM_OS_SEEK_SET) == static_cast<I32>(OS_SEEK_SET), "OS_SEEK_SET");
static_assert(static_cast<I32>(CFSHIM_OS_SEEK_END) == static_cast<I32>(OS_SEEK_END), "OS_SEEK_END");
static_assert(static_cast<I32>(CFSHIM_EVS_DEBUG) == static_cast<I32>(CFE_EVS_EventType_DEBUG),
              "CFE_EVS_EventType_DEBUG");
static_assert(static_cast<I32>(CFSHIM_EVS_INFORMATION) == static_cast<I32>(CFE_EVS_EventType_INFORMATION),
              "CFE_EVS_EventType_INFORMATION");

int32 OS_OpenCreate(osal_id_t* filedes, const char* path, int32 flags, int32 access_mode) {
    FW_ASSERT(filedes != nullptr);
    FW_ASSERT(path != nullptr);
    U32 id = 0;
    const bool create = (flags & OS_FILE_FLAG_CREATE) != 0;
    const I32 status = instance().shimFileOpen(id, path, create, access_mode == OS_READ_ONLY);
    *filedes = (status == OS_SUCCESS) ? id : OS_OBJECT_ID_UNDEFINED;
    return status;
}

int32 OS_close(osal_id_t filedes) {
    return instance().shimFileClose(filedes);
}

int32 OS_read(osal_id_t filedes, void* buffer, size_t nbytes) {
    FW_ASSERT(buffer != nullptr);
    const int32 result = instance().shimFileRead(filedes, static_cast<U8*>(buffer), static_cast<FwSizeType>(nbytes));
    if ((result < 0) || (static_cast<size_t>(result) != nbytes)) {
        CfBridge_SourceFileFault(filedes);
    }
    return result;
}

int32 OS_write(osal_id_t filedes, const void* buffer, size_t nbytes) {
    FW_ASSERT(buffer != nullptr);
    return instance().shimFileWrite(filedes, static_cast<const U8*>(buffer), static_cast<FwSizeType>(nbytes));
}

int32 OS_lseek(osal_id_t filedes, int32 offset, uint32 whence) {
    const int32 result = instance().shimFileSeek(filedes, offset, whence);
    if ((whence == OS_SEEK_SET) && (result != offset)) {
        CfBridge_SourceFileFault(filedes);
    }
    // The engine takes a result equal to the offset it asked for as success, and it asks with a
    // 32-bit unsigned File Data offset: 0xFFFFFFFF arrives here as -1, the usual error value
    if ((result == OS_ERROR) && (offset == OS_ERROR)) {
        return OS_ERROR - 1;
    }
    return result;
}

int32 OS_remove(const char* path) {
    FW_ASSERT(path != nullptr);
    return instance().shimFileRemove(path);
}

int32 OS_mv(const char* src, const char* dest) {
    FW_ASSERT(src != nullptr);
    FW_ASSERT(dest != nullptr);
    return instance().shimFileMove(src, dest);
}

int32 OS_mkdir(const char* path, uint32 access) {
    FW_ASSERT(path != nullptr);
    static_cast<void>(access);
    return instance().shimDirectoryCreate(path);
}

int32 OS_FileOpenCheck(const char* Filename) {
    FW_ASSERT(Filename != nullptr);
    return instance().shimFileIsOpen(Filename);
}

// ----------------------------------------------------------------------
// OSAL directories
// ----------------------------------------------------------------------

int32 OS_DirectoryOpen(osal_id_t* dir_id, const char* path) {
    FW_ASSERT(dir_id != nullptr);
    FW_ASSERT(path != nullptr);
    U32 id = 0;
    const I32 status = instance().shimDirectoryOpen(id, path);
    *dir_id = (status == OS_SUCCESS) ? id : OS_OBJECT_ID_UNDEFINED;
    return status;
}

int32 OS_DirectoryClose(osal_id_t dir_id) {
    return instance().shimDirectoryClose(dir_id);
}

int32 OS_DirectoryRead(osal_id_t dir_id, os_dirent_t* dirent) {
    FW_ASSERT(dirent != nullptr);
    return instance().shimDirectoryRead(dir_id, dirent->FileName, sizeof(dirent->FileName));
}

}  // extern "C"

// ======================================================================
// \title  FileComponentStore.cpp
// \brief  cpp file for FileComponentStore component implementation class
// ======================================================================

#include "Svc/FileComponentStore/FileComponentStore.hpp"

#include <cstring>

#include "Fw/Types/Assert.hpp"
#include "Fw/Types/Serializable.hpp"
#include "Svc/FileComponentStore/FppConstantsAc.hpp"
#include "Utils/Hash/Crc32/Crc32.hpp"

namespace Svc {

constexpr FwIndexType FileComponentStore::NUM_CLIENTS;
constexpr U16 FileComponentStore::RECORDS_PER_CLIENT;
constexpr FwSizeType FileComponentStore::MAX_RECORD_SIZE;
constexpr U32 FileComponentStore::RECORD_MAGIC;
constexpr U8 FileComponentStore::RECORD_VERSION;
constexpr U32 FileComponentStore::FIRST_GENERATION;
constexpr U32 FileComponentStore::CRC_INITIAL;
constexpr FwSizeType FileComponentStore::HEADER_SIZE;
constexpr FwSizeType FileComponentStore::CRC_SIZE;
constexpr FwSizeType FileComponentStore::CHUNK_SIZE;
constexpr FwSizeType FileComponentStore::MAX_FILE_NAME_LENGTH;
constexpr FwIndexType FileComponentStore::NUM_COPIES;
constexpr FwIndexType FileComponentStore::NUM_RECORD_FILES;

// ----------------------------------------------------------------------
// Construction, initialization, and destruction
// ----------------------------------------------------------------------

FileComponentStore ::FileComponentStore(const char* const compName) : FileComponentStoreComponentBase(compName) {}

FileComponentStore ::~FileComponentStore() {}

void FileComponentStore ::configure(const Fw::ConstStringBase& directory,
                                    const FileComponentStore_WriteMode writeMode) {
    FW_ASSERT(writeMode.isValid(), static_cast<FwAssertArgType>(writeMode.e));
    const FwSizeType length = directory.length();
    FW_ASSERT(length > 0);
    // Every record file path must fit the path string
    FW_ASSERT(length + MAX_FILE_NAME_LENGTH <= this->m_directory.maxLength(), static_cast<FwAssertArgType>(length));
    this->m_writeMode = writeMode;
    const Os::FileSystem::Status status = Os::FileSystem::createDirectory(directory.toChar(), false);
    if (status == Os::FileSystem::OP_OK) {
        this->m_directory = directory;
        this->m_directoryFailed = false;
    } else {
        // Without a directory every store fails and every load finds nothing. Events cannot be emitted before
        // the topology is connected, so the failure is kept for the first dispatched message
        this->m_directory = "";
        this->m_directoryFailed = true;
        this->m_directoryStatus = status;
    }
}

// ----------------------------------------------------------------------
// Handler implementations for typed input ports
// ----------------------------------------------------------------------

void FileComponentStore ::storeIn_handler(FwIndexType portNum, U16 recordNumber, U32 typeTag, Fw::Buffer& data) {
    FW_ASSERT((portNum >= 0) && (portNum < NUM_CLIENTS), static_cast<FwAssertArgType>(portNum));
    this->startMessage();
    ComponentStoreStatus status = checkRequest(recordNumber, data);
    if ((status == ComponentStoreStatus::OK) && (data.getSize() > MAX_RECORD_SIZE)) {
        status = ComponentStoreStatus::TOO_LARGE;
    }
    if (status != ComponentStoreStatus::OK) {
        this->rejectStore(portNum, recordNumber, status, data);
    } else if (this->m_writeMode == FileComponentStore_WriteMode::ON_REQUEST) {
        status = this->writeRecord(portNum, recordNumber, typeTag, data);
        this->completeStore(portNum, recordNumber, status, data);
    } else {
        this->supersede(portNum, recordNumber);
        PendingStore& entry = this->pending(portNum, recordNumber);
        entry.held = true;
        entry.typeTag = typeTag;
        entry.buffer = data;
        this->m_storesPending++;
    }
    this->endMessage();
}

void FileComponentStore ::loadIn_handler(FwIndexType portNum, U16 recordNumber, U32 typeTag, Fw::Buffer& data) {
    FW_ASSERT((portNum >= 0) && (portNum < NUM_CLIENTS), static_cast<FwAssertArgType>(portNum));
    this->startMessage();
    const ComponentStoreStatus status = checkRequest(recordNumber, data);
    if (status != ComponentStoreStatus::OK) {
        this->rejectLoad(portNum, recordNumber, status, data);
    } else {
        const PendingStore& entry = this->pending(portNum, recordNumber);
        if (entry.held) {
            this->loadHeld(portNum, recordNumber, typeTag, entry, data);
        } else {
            this->loadStored(portNum, recordNumber, typeTag, data);
        }
    }
    this->endMessage();
}

void FileComponentStore ::schedIn_handler(FwIndexType portNum, U32 context) {
    static_cast<void>(portNum);
    static_cast<void>(context);
    this->startMessage();
    if (this->m_writeMode == FileComponentStore_WriteMode::ON_SCHEDULE) {
        for (FwIndexType client = 0; client < NUM_CLIENTS; client++) {
            for (U16 record = 0; record < RECORDS_PER_CLIENT; record++) {
                PendingStore& entry = this->pending(client, record);
                if (entry.held) {
                    Fw::Buffer buffer = entry.buffer;
                    const ComponentStoreStatus status = this->writeRecord(client, record, entry.typeTag, buffer);
                    entry.held = false;
                    entry.buffer = Fw::Buffer();
                    FW_ASSERT(this->m_storesPending > 0);
                    this->m_storesPending--;
                    this->completeStore(client, record, status, buffer);
                }
            }
        }
    }
    this->endMessage();
}

void FileComponentStore ::pingIn_handler(FwIndexType portNum, U32 key) {
    static_cast<void>(portNum);
    this->startMessage();
    this->pingOut_out(0, key);
    this->endMessage();
}

// ----------------------------------------------------------------------
// Overflow hooks
// ----------------------------------------------------------------------

void FileComponentStore ::storeIn_overflowHook(FwIndexType portNum, U16 recordNumber, U32 typeTag, Fw::Buffer& data) {
    static_cast<void>(typeTag);
    // Caller's thread: only the atomic count, the throttled event and the completion port are used
    this->m_requestsFailed++;
    this->log_WARNING_LO_StoreRejected(static_cast<U16>(portNum), recordNumber, ComponentStoreStatus::BUSY);
    this->storeDoneOut_out(portNum, recordNumber, ComponentStoreStatus::BUSY, data);
}

void FileComponentStore ::loadIn_overflowHook(FwIndexType portNum, U16 recordNumber, U32 typeTag, Fw::Buffer& data) {
    static_cast<void>(typeTag);
    // Caller's thread: only the atomic count, the throttled event and the completion port are used
    this->m_requestsFailed++;
    this->log_WARNING_LO_LoadRejected(static_cast<U16>(portNum), recordNumber, ComponentStoreStatus::BUSY);
    data.setSize(0);
    this->loadDoneOut_out(portNum, recordNumber, ComponentStoreStatus::BUSY, data);
}

void FileComponentStore ::ERASE_RECORD_cmdOverflowHook(FwOpcodeType opCode, U32 cmdSeq) {
    this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::BUSY);
}

void FileComponentStore ::ERASE_ALL_cmdOverflowHook(FwOpcodeType opCode, U32 cmdSeq) {
    this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::BUSY);
}

// ----------------------------------------------------------------------
// Handler implementations for commands
// ----------------------------------------------------------------------

void FileComponentStore ::ERASE_RECORD_cmdHandler(FwOpcodeType opCode, U32 cmdSeq, U16 client, U16 recordNumber) {
    this->startMessage();
    Fw::CmdResponse response = Fw::CmdResponse::OK;
    // client and recordNumber are ground input
    if ((client >= static_cast<U16>(NUM_CLIENTS)) || (recordNumber >= RECORDS_PER_CLIENT)) {
        this->log_WARNING_LO_EraseInvalid(client, recordNumber);
        response = Fw::CmdResponse::VALIDATION_ERROR;
    } else if (this->eraseRecord(static_cast<FwIndexType>(client), recordNumber) != ComponentStoreStatus::OK) {
        response = Fw::CmdResponse::EXECUTION_ERROR;
    } else {
        this->log_ACTIVITY_HI_RecordErased(client, recordNumber);
    }
    this->cmdResponse_out(opCode, cmdSeq, response);
    this->endMessage();
}

void FileComponentStore ::ERASE_ALL_cmdHandler(FwOpcodeType opCode, U32 cmdSeq, U32 key) {
    this->startMessage();
    Fw::CmdResponse response = Fw::CmdResponse::OK;
    // key is ground input
    if (key != static_cast<U32>(FileComponentStore_ERASE_ALL_KEY)) {
        this->log_WARNING_LO_EraseAllKeyInvalid(key);
        response = Fw::CmdResponse::VALIDATION_ERROR;
    } else {
        U32 failures = 0;
        for (FwIndexType client = 0; client < NUM_CLIENTS; client++) {
            for (U16 record = 0; record < RECORDS_PER_CLIENT; record++) {
                if (this->eraseRecord(client, record) != ComponentStoreStatus::OK) {
                    failures++;
                }
            }
        }
        this->log_ACTIVITY_HI_AllErased(failures);
        if (failures > 0) {
            response = Fw::CmdResponse::EXECUTION_ERROR;
        }
    }
    this->cmdResponse_out(opCode, cmdSeq, response);
    this->endMessage();
}

// ----------------------------------------------------------------------
// Helpers: message framing, completions and events
// ----------------------------------------------------------------------

void FileComponentStore ::startMessage() {
    if (this->m_directoryFailed) {
        this->m_directoryFailed = false;
        this->reportStorageError(0, 0, FileComponentStore_StorageOp::MKDIR, static_cast<I32>(this->m_directoryStatus));
    }
}

void FileComponentStore ::endMessage() {
    this->tlmWrite_StoresCompleted(this->m_storesCompleted);
    this->tlmWrite_LoadsCompleted(this->m_loadsCompleted);
    this->tlmWrite_RequestsFailed(this->m_requestsFailed.load());
    this->tlmWrite_StoresPending(this->m_storesPending);
}

void FileComponentStore ::reportStorageError(U16 client,
                                             U16 recordNumber,
                                             FileComponentStore_StorageOp op,
                                             I32 status) {
    this->log_WARNING_HI_StorageError(client, recordNumber, op, status);
}

void FileComponentStore ::completeStore(FwIndexType client,
                                        U16 recordNumber,
                                        ComponentStoreStatus status,
                                        Fw::Buffer& data) {
    FW_ASSERT((client >= 0) && (client < NUM_CLIENTS), static_cast<FwAssertArgType>(client));
    if (status == ComponentStoreStatus::OK) {
        this->m_storesCompleted++;
    } else if (status != ComponentStoreStatus::SUPERSEDED) {
        this->m_requestsFailed++;
    } else {
        // SUPERSEDED is counted neither as completed nor as failed
    }
    this->storeDoneOut_out(client, recordNumber, status, data);
}

void FileComponentStore ::completeLoad(FwIndexType client,
                                       U16 recordNumber,
                                       ComponentStoreStatus status,
                                       Fw::Buffer& data) {
    FW_ASSERT((client >= 0) && (client < NUM_CLIENTS), static_cast<FwAssertArgType>(client));
    if (status == ComponentStoreStatus::OK) {
        this->m_loadsCompleted++;
    } else {
        this->m_requestsFailed++;
        data.setSize(0);
    }
    this->loadDoneOut_out(client, recordNumber, status, data);
}

void FileComponentStore ::rejectStore(FwIndexType client,
                                      U16 recordNumber,
                                      ComponentStoreStatus status,
                                      Fw::Buffer& data) {
    this->log_WARNING_LO_StoreRejected(static_cast<U16>(client), recordNumber, status);
    this->completeStore(client, recordNumber, status, data);
}

void FileComponentStore ::rejectLoad(FwIndexType client,
                                     U16 recordNumber,
                                     ComponentStoreStatus status,
                                     Fw::Buffer& data) {
    this->log_WARNING_LO_LoadRejected(static_cast<U16>(client), recordNumber, status);
    this->completeLoad(client, recordNumber, status, data);
}

ComponentStoreStatus FileComponentStore ::checkRequest(U16 recordNumber, const Fw::Buffer& data) {
    // recordNumber and data come from another component and are not trusted
    ComponentStoreStatus status = ComponentStoreStatus::OK;
    if (recordNumber >= RECORDS_PER_CLIENT) {
        status = ComponentStoreStatus::INVALID_RECORD;
    } else if ((data.getData() == nullptr) || (data.getSize() == 0)) {
        status = ComponentStoreStatus::INVALID_BUFFER;
    } else {
        // The request is admitted
    }
    return status;
}

FileComponentStore::PendingStore& FileComponentStore ::pending(FwIndexType client, U16 recordNumber) {
    FW_ASSERT((client >= 0) && (client < NUM_CLIENTS), static_cast<FwAssertArgType>(client));
    FW_ASSERT(recordNumber < RECORDS_PER_CLIENT, static_cast<FwAssertArgType>(recordNumber));
    return this->m_pending[client][recordNumber];
}

void FileComponentStore ::supersede(FwIndexType client, U16 recordNumber) {
    PendingStore& entry = this->pending(client, recordNumber);
    if (entry.held) {
        Fw::Buffer buffer = entry.buffer;
        entry.held = false;
        entry.buffer = Fw::Buffer();
        FW_ASSERT(this->m_storesPending > 0);
        this->m_storesPending--;
        this->completeStore(client, recordNumber, ComponentStoreStatus::SUPERSEDED, buffer);
    }
}

// ----------------------------------------------------------------------
// Helpers: record files
// ----------------------------------------------------------------------

bool FileComponentStore ::isNewer(U32 generationX, U32 generationY) {
    // Serial-number order: the unsigned difference wraps modulo 2^32
    const U32 difference = generationX - generationY;
    return (difference >= 1U) && (difference <= 0x7FFFFFFFU);
}

bool FileComponentStore ::isUnreadable(const CopyInfo& info) {
    return (not info.valid) && ((info.defect == FileComponentStore_CopyDefect::OPEN) ||
                                (info.defect == FileComponentStore_CopyDefect::READ));
}

void FileComponentStore ::filePath(FwIndexType client,
                                   U16 recordNumber,
                                   RecordFile which,
                                   Fw::FileNameString& path) const {
    FW_ASSERT(this->m_directory.length() > 0);
    const char* extension = "tmp";
    switch (which) {
        case RecordFile::COPY_A:
            extension = "a";
            break;
        case RecordFile::COPY_B:
            extension = "b";
            break;
        case RecordFile::TEMPORARY:
            break;
        default:
            FW_ASSERT(0, static_cast<FwAssertArgType>(which));
            break;
    }
    const Fw::FormatStatus status =
        path.format("%s/c%u_r%u.%s", this->m_directory.toChar(), static_cast<unsigned int>(client),
                    static_cast<unsigned int>(recordNumber), extension);
    // configure checked that the longest file name fits
    FW_ASSERT(status == Fw::FormatStatus::SUCCESS, static_cast<FwAssertArgType>(status));
}

FileComponentStore::CopyInfo FileComponentStore ::openCopy(FwIndexType client,
                                                           U16 recordNumber,
                                                           RecordFile which,
                                                           Os::File& file,
                                                           U32& crc) {
    CopyInfo info;
    if (this->m_directory.length() == 0) {
        // No directory: no copy exists
        return info;
    }
    Fw::FileNameString path;
    this->filePath(client, recordNumber, which, path);
    const Os::File::Status openStatus = file.open(path.toChar(), Os::File::OPEN_READ);
    if (openStatus != Os::File::OP_OK) {
        info.defect = (openStatus == Os::File::DOESNT_EXIST) ? FileComponentStore_CopyDefect::ABSENT
                                                             : FileComponentStore_CopyDefect::OPEN;
        info.osStatus = static_cast<I32>(openStatus);
        return info;
    }
    FwSizeType fileSize = 0;
    FwSizeType readSize = HEADER_SIZE;
    Os::File::Status status = file.size(fileSize);
    if (status == Os::File::OP_OK) {
        status = file.read(this->m_chunk, readSize, Os::File::WAIT);
    }
    if (status != Os::File::OP_OK) {
        info.defect = FileComponentStore_CopyDefect::READ;
        info.osStatus = static_cast<I32>(status);
    } else if ((fileSize < (HEADER_SIZE + CRC_SIZE)) || (readSize != HEADER_SIZE)) {
        info.defect = FileComponentStore_CopyDefect::HEADER;
    } else {
        // The file content is not trusted: every field is checked before use
        Fw::ExternalSerializeBuffer serialBuffer(this->m_chunk, HEADER_SIZE);
        const Fw::SerializeStatus lengthStatus = serialBuffer.setBuffLen(HEADER_SIZE);
        FW_ASSERT(lengthStatus == Fw::FW_SERIALIZE_OK, static_cast<FwAssertArgType>(lengthStatus));
        const Fw::SerializeStatus headerStatus = info.header.deserializeFrom(serialBuffer);
        if ((headerStatus != Fw::FW_SERIALIZE_OK) || (info.header.get_magic() != RECORD_MAGIC) ||
            (info.header.get_version() != RECORD_VERSION) || (info.header.get_client() != static_cast<U16>(client)) ||
            (info.header.get_recordNumber() != recordNumber)) {
            info.defect = FileComponentStore_CopyDefect::HEADER;
        } else if ((info.header.get_dataSize() == 0) || (info.header.get_dataSize() > MAX_RECORD_SIZE) ||
                   (fileSize != (HEADER_SIZE + info.header.get_dataSize() + CRC_SIZE))) {
            info.defect = FileComponentStore_CopyDefect::SIZE;
        } else {
            info.valid = true;
            crc = Utils::crc32_ieee802_3_update(this->m_chunk, HEADER_SIZE, CRC_INITIAL);
        }
    }
    if (not info.valid) {
        file.close();
    }
    return info;
}

Os::File::Status FileComponentStore ::readDataChunked(Os::File& file, FwSizeType dataSize, U32& crc) {
    FW_ASSERT(dataSize <= MAX_RECORD_SIZE, static_cast<FwAssertArgType>(dataSize));
    Os::File::Status status = Os::File::OP_OK;
    FwSizeType remaining = dataSize;
    // Each pass reads at least one byte or stops, so the passes are bounded by the data size
    const FwSizeType maxPasses = (MAX_RECORD_SIZE / CHUNK_SIZE) + 1;
    for (FwSizeType pass = 0; (pass < maxPasses) && (remaining > 0) && (status == Os::File::OP_OK); pass++) {
        const FwSizeType wanted = FW_MIN(remaining, CHUNK_SIZE);
        FwSizeType readSize = wanted;
        status = file.read(this->m_chunk, readSize, Os::File::WAIT);
        if ((status == Os::File::OP_OK) && (readSize != wanted)) {
            // The file ended before the size it had when opened
            status = Os::File::OTHER_ERROR;
        }
        if (status == Os::File::OP_OK) {
            crc = Utils::crc32_ieee802_3_update(this->m_chunk, readSize, crc);
            remaining -= readSize;
        }
    }
    FW_ASSERT((status != Os::File::OP_OK) || (remaining == 0), static_cast<FwAssertArgType>(remaining));
    return status;
}

void FileComponentStore ::checkCrc(Os::File& file, U32 crc, CopyInfo& info) {
    FwSizeType readSize = CRC_SIZE;
    Os::File::Status status = file.read(this->m_chunk, readSize, Os::File::WAIT);
    if ((status == Os::File::OP_OK) && (readSize != CRC_SIZE)) {
        // The file ended before the size it had when opened
        status = Os::File::OTHER_ERROR;
    }
    if (status != Os::File::OP_OK) {
        info.valid = false;
        info.defect = FileComponentStore_CopyDefect::READ;
        info.osStatus = static_cast<I32>(status);
    } else {
        U32 stored = 0;
        Fw::ExternalSerializeBuffer serialBuffer(this->m_chunk, CRC_SIZE);
        const Fw::SerializeStatus lengthStatus = serialBuffer.setBuffLen(CRC_SIZE);
        FW_ASSERT(lengthStatus == Fw::FW_SERIALIZE_OK, static_cast<FwAssertArgType>(lengthStatus));
        const Fw::SerializeStatus crcStatus = serialBuffer.deserializeTo(stored);
        FW_ASSERT(crcStatus == Fw::FW_SERIALIZE_OK, static_cast<FwAssertArgType>(crcStatus));
        info.valid = (stored == static_cast<U32>(~crc));
        info.defect = FileComponentStore_CopyDefect::CRC;
    }
}

void FileComponentStore ::verifyCopy(Os::File& file, U32 crc, U8* destination, FwSizeType capacity, CopyInfo& info) {
    FW_ASSERT(info.valid);
    const FwSizeType dataSize = info.header.get_dataSize();
    Os::File::Status status = Os::File::OP_OK;
    if ((destination != nullptr) && (dataSize <= capacity)) {
        // The CRC is computed over the bytes placed in the destination: the bytes delivered are the bytes checked
        FwSizeType readSize = dataSize;
        status = file.read(destination, readSize, Os::File::WAIT);
        if ((status == Os::File::OP_OK) && (readSize != dataSize)) {
            status = Os::File::OTHER_ERROR;
        }
        if (status == Os::File::OP_OK) {
            crc = Utils::crc32_ieee802_3_update(destination, dataSize, crc);
        }
    } else {
        status = this->readDataChunked(file, dataSize, crc);
    }
    if (status != Os::File::OP_OK) {
        info.valid = false;
        info.defect = FileComponentStore_CopyDefect::READ;
        info.osStatus = static_cast<I32>(status);
    } else {
        this->checkCrc(file, crc, info);
    }
    file.close();
}

FileComponentStore::CopyInfo FileComponentStore ::inspectCopy(FwIndexType client, U16 recordNumber, RecordFile which) {
    Os::File file;
    U32 crc = CRC_INITIAL;
    CopyInfo info = this->openCopy(client, recordNumber, which, file, crc);
    if (info.valid) {
        this->verifyCopy(file, crc, nullptr, 0, info);
    }
    return info;
}

ComponentStoreStatus FileComponentStore ::writeCopy(FwIndexType client,
                                                    U16 recordNumber,
                                                    RecordFile which,
                                                    const FileComponentStore_RecordHeader& header,
                                                    const Fw::Buffer& data) {
    const U16 clientNumber = static_cast<U16>(client);
    if (this->m_directory.length() == 0) {
        // Not configured, or the directory could not be created: there is no file to open
        this->reportStorageError(clientNumber, recordNumber, FileComponentStore_StorageOp::OPEN,
                                 static_cast<I32>(Os::File::NOT_OPENED));
        return ComponentStoreStatus::STORAGE_ERROR;
    }
    Fw::FileNameString temporaryPath;
    Fw::FileNameString copyPath;
    this->filePath(client, recordNumber, RecordFile::TEMPORARY, temporaryPath);
    this->filePath(client, recordNumber, which, copyPath);

    // Header and checksum are serialized into the chunk buffer, one after the other
    Fw::ExternalSerializeBuffer serialBuffer(this->m_chunk, CHUNK_SIZE);
    Fw::SerializeStatus serialStatus = header.serializeTo(serialBuffer);
    FW_ASSERT(serialStatus == Fw::FW_SERIALIZE_OK, static_cast<FwAssertArgType>(serialStatus));
    FW_ASSERT(serialBuffer.getSize() == HEADER_SIZE, static_cast<FwAssertArgType>(serialBuffer.getSize()));
    U32 crc = Utils::crc32_ieee802_3_update(this->m_chunk, HEADER_SIZE, CRC_INITIAL);
    crc = Utils::crc32_ieee802_3_update(data.getData(), data.getSize(), crc);

    Os::File file;
    FileComponentStore_StorageOp op = FileComponentStore_StorageOp::OPEN;
    Os::File::Status status = file.open(temporaryPath.toChar(), Os::File::OPEN_CREATE, Os::File::OVERWRITE);
    if (status != Os::File::OP_OK) {
        this->reportStorageError(clientNumber, recordNumber, op, static_cast<I32>(status));
        return ComponentStoreStatus::STORAGE_ERROR;
    }
    op = FileComponentStore_StorageOp::WRITE;
    status = writeAll(file, this->m_chunk, HEADER_SIZE);
    if (status == Os::File::OP_OK) {
        status = writeAll(file, data.getData(), data.getSize());
    }
    if (status == Os::File::OP_OK) {
        serialBuffer.resetSer();
        serialStatus = serialBuffer.serializeFrom(static_cast<U32>(~crc));
        FW_ASSERT(serialStatus == Fw::FW_SERIALIZE_OK, static_cast<FwAssertArgType>(serialStatus));
        status = writeAll(file, this->m_chunk, CRC_SIZE);
    }
    if (status == Os::File::OP_OK) {
        op = FileComponentStore_StorageOp::FLUSH;
        status = file.flush();
    }
    file.close();
    if (status != Os::File::OP_OK) {
        this->reportStorageError(clientNumber, recordNumber, op, static_cast<I32>(status));
        // Best effort: the write failure is the reported result, the removal status adds nothing
        static_cast<void>(Os::FileSystem::removeFile(temporaryPath.toChar()));
        return ComponentStoreStatus::STORAGE_ERROR;
    }
    const Os::FileSystem::Status renameStatus = Os::FileSystem::rename(temporaryPath.toChar(), copyPath.toChar());
    if (renameStatus != Os::FileSystem::OP_OK) {
        this->reportStorageError(clientNumber, recordNumber, FileComponentStore_StorageOp::RENAME,
                                 static_cast<I32>(renameStatus));
        // Best effort: the rename failure is the reported result, the removal status adds nothing
        static_cast<void>(Os::FileSystem::removeFile(temporaryPath.toChar()));
        return ComponentStoreStatus::STORAGE_ERROR;
    }
    return ComponentStoreStatus::OK;
}

Os::File::Status FileComponentStore ::writeAll(Os::File& file, const U8* data, FwSizeType size) {
    FwSizeType written = size;
    Os::File::Status status = file.write(data, written, Os::File::WAIT);
    if ((status == Os::File::OP_OK) && (written != size)) {
        status = Os::File::OTHER_ERROR;
    }
    return status;
}

ComponentStoreStatus FileComponentStore ::writeRecord(FwIndexType client,
                                                      U16 recordNumber,
                                                      U32 typeTag,
                                                      const Fw::Buffer& data) {
    FW_ASSERT(data.getData() != nullptr);
    FW_ASSERT((data.getSize() > 0) && (data.getSize() <= MAX_RECORD_SIZE),
              static_cast<FwAssertArgType>(data.getSize()));
    const CopyInfo infoA = this->inspectCopy(client, recordNumber, RecordFile::COPY_A);
    const CopyInfo infoB = this->inspectCopy(client, recordNumber, RecordFile::COPY_B);

    FileComponentStore_RecordHeader header(RECORD_MAGIC, RECORD_VERSION, static_cast<U16>(client), recordNumber,
                                           typeTag, FIRST_GENERATION, static_cast<U32>(data.getSize()));
    ComponentStoreStatus status = ComponentStoreStatus::OK;
    if (isUnreadable(infoA) && isUnreadable(infoB)) {
        // Either copy may hold the current value: writing could leave an older value as the only valid copy
        this->reportStorageError(static_cast<U16>(client), recordNumber, FileComponentStore_StorageOp::READ,
                                 infoA.osStatus);
        status = ComponentStoreStatus::STORAGE_ERROR;
    } else if ((not infoA.valid) && (not infoB.valid)) {
        // First store: both copies
        status = this->writeCopy(client, recordNumber, RecordFile::COPY_A, header, data);
        if (status == ComponentStoreStatus::OK) {
            status = this->writeCopy(client, recordNumber, RecordFile::COPY_B, header, data);
        }
    } else {
        // Later store: the invalid copy, else the older copy. Copies of equal generation: A is current, B is replaced
        const bool currentIsB =
            infoB.valid && ((not infoA.valid) || isNewer(infoB.header.get_generation(), infoA.header.get_generation()));
        const CopyInfo& current = currentIsB ? infoB : infoA;
        // Unsigned addition wraps modulo 2^32
        header.set_generation(current.header.get_generation() + 1U);
        status =
            this->writeCopy(client, recordNumber, currentIsB ? RecordFile::COPY_A : RecordFile::COPY_B, header, data);
    }
    return status;
}

void FileComponentStore ::loadHeld(FwIndexType client,
                                   U16 recordNumber,
                                   U32 typeTag,
                                   const PendingStore& held,
                                   Fw::Buffer& data) {
    FW_ASSERT(held.held);
    FW_ASSERT(held.buffer.getData() != nullptr);
    const FwSizeType heldSize = held.buffer.getSize();
    if (typeTag != held.typeTag) {
        this->rejectLoad(client, recordNumber, ComponentStoreStatus::TAG_MISMATCH, data);
    } else if (heldSize > data.getSize()) {
        this->rejectLoad(client, recordNumber, ComponentStoreStatus::BUFFER_TOO_SMALL, data);
    } else {
        // memmove: the client may have passed overlapping memory
        static_cast<void>(::memmove(data.getData(), held.buffer.getData(), static_cast<size_t>(heldSize)));
        data.setSize(heldSize);
        this->completeLoad(client, recordNumber, ComponentStoreStatus::OK, data);
    }
}

void FileComponentStore ::loadStored(FwIndexType client, U16 recordNumber, U32 typeTag, Fw::Buffer& data) {
    const U16 clientNumber = static_cast<U16>(client);
    Os::File files[NUM_COPIES];
    U32 crcs[NUM_COPIES] = {CRC_INITIAL, CRC_INITIAL};
    CopyInfo infos[NUM_COPIES];
    infos[0] = this->openCopy(client, recordNumber, RecordFile::COPY_A, files[0], crcs[0]);
    infos[1] = this->openCopy(client, recordNumber, RecordFile::COPY_B, files[1], crcs[1]);

    // The copy whose header is newer is read first; copy A when the generations are equal
    const bool firstIsB = infos[1].valid && ((not infos[0].valid) || isNewer(infos[1].header.get_generation(),
                                                                             infos[0].header.get_generation()));
    const FwIndexType first = firstIsB ? 1 : 0;
    const FwIndexType order[NUM_COPIES] = {first, static_cast<FwIndexType>(1 - first)};
    FwIndexType chosen = -1;
    for (FwIndexType i = 0; i < NUM_COPIES; i++) {
        const FwIndexType copy = order[i];
        if (infos[copy].valid) {
            if (chosen < 0) {
                this->verifyCopy(files[copy], crcs[copy], data.getData(), data.getSize(), infos[copy]);
                if (infos[copy].valid) {
                    chosen = copy;
                }
            } else {
                // A copy is already chosen: this one is only verified, and the client's buffer is left alone
                this->verifyCopy(files[copy], crcs[copy], nullptr, 0, infos[copy]);
            }
        }
    }

    if (chosen < 0) {
        if ((infos[0].defect == FileComponentStore_CopyDefect::ABSENT) &&
            (infos[1].defect == FileComponentStore_CopyDefect::ABSENT)) {
            this->log_WARNING_LO_RecordNotFound(clientNumber, recordNumber);
            this->completeLoad(client, recordNumber, ComponentStoreStatus::NOT_FOUND, data);
        } else {
            this->log_WARNING_HI_RecordCorrupt(clientNumber, recordNumber, infos[0].defect, infos[1].defect);
            this->completeLoad(client, recordNumber, ComponentStoreStatus::CORRUPT, data);
        }
    } else {
        const FwIndexType other = (chosen == 0) ? 1 : 0;
        if (not infos[other].valid) {
            this->log_WARNING_LO_RecordCopyInvalid(
                clientNumber, recordNumber, (other == 0) ? FileComponentStore_Copy::A : FileComponentStore_Copy::B,
                infos[other].defect);
        }
        const FileComponentStore_RecordHeader& header = infos[chosen].header;
        if (header.get_typeTag() != typeTag) {
            this->rejectLoad(client, recordNumber, ComponentStoreStatus::TAG_MISMATCH, data);
        } else if (header.get_dataSize() > data.getSize()) {
            this->rejectLoad(client, recordNumber, ComponentStoreStatus::BUFFER_TOO_SMALL, data);
        } else {
            data.setSize(header.get_dataSize());
            this->completeLoad(client, recordNumber, ComponentStoreStatus::OK, data);
        }
    }
}

ComponentStoreStatus FileComponentStore ::eraseRecord(FwIndexType client, U16 recordNumber) {
    this->supersede(client, recordNumber);
    ComponentStoreStatus status = ComponentStoreStatus::OK;
    if (this->m_directory.length() > 0) {
        const RecordFile recordFiles[NUM_RECORD_FILES] = {RecordFile::COPY_A, RecordFile::COPY_B,
                                                          RecordFile::TEMPORARY};
        for (FwIndexType i = 0; i < NUM_RECORD_FILES; i++) {
            Fw::FileNameString path;
            this->filePath(client, recordNumber, recordFiles[i], path);
            const Os::FileSystem::Status removeStatus = Os::FileSystem::removeFile(path.toChar());
            if ((removeStatus != Os::FileSystem::OP_OK) && (removeStatus != Os::FileSystem::DOESNT_EXIST)) {
                this->reportStorageError(static_cast<U16>(client), recordNumber, FileComponentStore_StorageOp::REMOVE,
                                         static_cast<I32>(removeStatus));
                status = ComponentStoreStatus::STORAGE_ERROR;
            }
        }
    }
    return status;
}

}  // namespace Svc

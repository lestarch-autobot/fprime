// ======================================================================
// \title  FileComponentStore.hpp
// \brief  hpp file for FileComponentStore component implementation class
// ======================================================================

#ifndef Svc_FileComponentStore_HPP
#define Svc_FileComponentStore_HPP

#include <atomic>
#include <limits>

#include "Fw/Types/FileNameString.hpp"
#include "Os/File.hpp"
#include "Os/FileSystem.hpp"
#include "Svc/FileComponentStore/FileComponentStoreComponentAc.hpp"
#include "Svc/FileComponentStore/FileComponentStore_RecordHeaderSerializableAc.hpp"
#include "Svc/FileComponentStore/FileComponentStore_WriteModeEnumAc.hpp"
#include "config/FppConstantsAc.hpp"

namespace Svc {

class FileComponentStore final : public FileComponentStoreComponentBase {
    friend class FileComponentStoreTester;

  public:
    // ----------------------------------------------------------------------
    // Constants
    // ----------------------------------------------------------------------

    //! Number of clients
    static constexpr FwIndexType NUM_CLIENTS = static_cast<FwIndexType>(ComponentStoreClientPorts);

    //! Number of records of each client
    static constexpr U16 RECORDS_PER_CLIENT = static_cast<U16>(FileComponentStoreRecordsPerClient);

    //! Largest data size of one record, in bytes
    static constexpr FwSizeType MAX_RECORD_SIZE = static_cast<FwSizeType>(FileComponentStoreMaxRecordSize);

    //! File format identifier of a record file ("FCS1")
    static constexpr U32 RECORD_MAGIC = 0x46435331;

    //! File format version of a record file
    static constexpr U8 RECORD_VERSION = 1;

    //! Generation of the first store of a record
    static constexpr U32 FIRST_GENERATION = 1;

    //! Initial value of the CRC-32 computation; the stored checksum is the complement of the result
    static constexpr U32 CRC_INITIAL = 0xFFFFFFFF;

    //! Size of the serialized record header, in bytes
    static constexpr FwSizeType HEADER_SIZE = FileComponentStore_RecordHeader::SERIALIZED_SIZE;

    //! Size of the serialized checksum, in bytes
    static constexpr FwSizeType CRC_SIZE = sizeof(U32);

    //! Size of the buffer for header, checksum and CRC computation, in bytes
    static constexpr FwSizeType CHUNK_SIZE = static_cast<FwSizeType>(FW_FILE_CHUNK_SIZE);

    //! Longest text added to the directory to name a record file: "/c65535_r65535.tmp"
    static constexpr FwSizeType MAX_FILE_NAME_LENGTH = 18;

  private:
    static_assert(NUM_STOREIN_INPUT_PORTS == NUM_CLIENTS, "storeIn must have one port per client");
    static_assert(NUM_LOADIN_INPUT_PORTS == NUM_CLIENTS, "loadIn must have one port per client");
    static_assert(NUM_STOREDONEOUT_OUTPUT_PORTS == NUM_CLIENTS, "storeDoneOut must have one port per client");
    static_assert(NUM_LOADDONEOUT_OUTPUT_PORTS == NUM_CLIENTS, "loadDoneOut must have one port per client");
    static_assert(ComponentStoreClientPorts <= std::numeric_limits<U16>::max(), "Client numbers are reported as U16");
    static_assert(FileComponentStoreRecordsPerClient <= std::numeric_limits<U16>::max(),
                  "Record numbers are carried as U16");
    static_assert(FileComponentStoreMaxRecordSize <= std::numeric_limits<U32>::max(),
                  "The record header carries the data size as U32");
    static_assert(CHUNK_SIZE >= HEADER_SIZE, "The chunk buffer must hold a record header");
    static_assert(CHUNK_SIZE >= CRC_SIZE, "The chunk buffer must hold a checksum");

  public:
    // ----------------------------------------------------------------------
    // Construction, initialization, and destruction
    // ----------------------------------------------------------------------

    //! Construct object FileComponentStore
    explicit FileComponentStore(const char* const compName  //!< The component name
    );

    //! Destroy object FileComponentStore
    ~FileComponentStore();

    //! Set the record directory and the write mode. Call once, before the component task starts
    void configure(const Fw::ConstStringBase& directory,         //!< Directory holding the record files
                   const FileComponentStore_WriteMode writeMode  //!< When accepted stores are written
    );

  private:
    // ----------------------------------------------------------------------
    // Types
    // ----------------------------------------------------------------------

    //! A store received and not yet written
    struct PendingStore {
        bool held = false;  //!< Whether the entry holds a store
        U32 typeTag = 0;    //!< Type tag of the held store
        Fw::Buffer buffer;  //!< Client buffer of the held store
    };

    //! What is known of one record copy
    struct CopyInfo {
        bool valid = false;                                                            //!< Whether no defect was found
        FileComponentStore_CopyDefect defect = FileComponentStore_CopyDefect::ABSENT;  //!< The defect when not valid
        FileComponentStore_RecordHeader header;                                        //!< The header when valid
        I32 osStatus = 0;  //!< The Os::File::Status of the failed call when the defect is OPEN or READ
    };

    //! The files of one record
    enum class RecordFile : U8 { COPY_A, COPY_B, TEMPORARY };

    //! Number of copies of one record
    static constexpr FwIndexType NUM_COPIES = 2;

    //! Number of files of one record: the copies and the temporary file
    static constexpr FwIndexType NUM_RECORD_FILES = 3;

  private:
    // ----------------------------------------------------------------------
    // Handler implementations for typed input ports
    // ----------------------------------------------------------------------

    //! Handler implementation for loadIn
    void loadIn_handler(FwIndexType portNum,  //!< The port number
                        U16 recordNumber,     //!< Record number
                        U32 typeTag,          //!< Type tag expected by the client
                        Fw::Buffer& data      //!< The destination buffer
                        ) override;

    //! Handler implementation for pingIn
    void pingIn_handler(FwIndexType portNum,  //!< The port number
                        U32 key               //!< Value to return to pinger
                        ) override;

    //! Handler implementation for schedIn
    void schedIn_handler(FwIndexType portNum,  //!< The port number
                         U32 context           //!< The call order
                         ) override;

    //! Handler implementation for storeIn
    void storeIn_handler(FwIndexType portNum,  //!< The port number
                         U16 recordNumber,     //!< Record number
                         U32 typeTag,          //!< Type tag of the data
                         Fw::Buffer& data      //!< The bytes to keep
                         ) override;

  private:
    // ----------------------------------------------------------------------
    // Overflow hooks: called on the thread of the caller when the queue is full
    // ----------------------------------------------------------------------

    //! Overflow hook implementation for loadIn
    void loadIn_overflowHook(FwIndexType portNum, U16 recordNumber, U32 typeTag, Fw::Buffer& data) override;

    //! Overflow hook implementation for storeIn
    void storeIn_overflowHook(FwIndexType portNum, U16 recordNumber, U32 typeTag, Fw::Buffer& data) override;

    //! Overflow hook implementation for ERASE_RECORD
    void ERASE_RECORD_cmdOverflowHook(FwOpcodeType opCode, U32 cmdSeq) override;

    //! Overflow hook implementation for ERASE_ALL
    void ERASE_ALL_cmdOverflowHook(FwOpcodeType opCode, U32 cmdSeq) override;

  private:
    // ----------------------------------------------------------------------
    // Handler implementations for commands
    // ----------------------------------------------------------------------

    //! Handler implementation for command ERASE_RECORD
    void ERASE_RECORD_cmdHandler(FwOpcodeType opCode,  //!< The opcode
                                 U32 cmdSeq,           //!< The command sequence number
                                 U16 client,           //!< Client port number
                                 U16 recordNumber      //!< Record number
                                 ) override;

    //! Handler implementation for command ERASE_ALL
    void ERASE_ALL_cmdHandler(FwOpcodeType opCode,  //!< The opcode
                              U32 cmdSeq,           //!< The command sequence number
                              U32 key               //!< Must equal ERASE_ALL_KEY
                              ) override;

  private:
    // ----------------------------------------------------------------------
    // Helpers: message framing, completions and events
    // ----------------------------------------------------------------------

    //! Start of each dispatched message: reports a kept directory creation failure, once
    void startMessage();

    //! End of each dispatched message: writes the telemetry channels
    void endMessage();

    //! Emit StorageError
    void reportStorageError(U16 client, U16 recordNumber, FileComponentStore_StorageOp op, I32 status);

    //! Complete a store request and count it
    void completeStore(FwIndexType client, U16 recordNumber, ComponentStoreStatus status, Fw::Buffer& data);

    //! Complete a load request and count it. The buffer size is set to zero unless the status is OK
    void completeLoad(FwIndexType client, U16 recordNumber, ComponentStoreStatus status, Fw::Buffer& data);

    //! Complete a store request with a rejection status and emit StoreRejected
    void rejectStore(FwIndexType client, U16 recordNumber, ComponentStoreStatus status, Fw::Buffer& data);

    //! Complete a load request with a rejection status and emit LoadRejected
    void rejectLoad(FwIndexType client, U16 recordNumber, ComponentStoreStatus status, Fw::Buffer& data);

    //! Check the record number and buffer of a request
    //! \return OK, INVALID_RECORD or INVALID_BUFFER
    static ComponentStoreStatus checkRequest(U16 recordNumber, const Fw::Buffer& data);

    //! The held store of a record
    PendingStore& pending(FwIndexType client, U16 recordNumber);

    //! Complete the held store of a record, if any, with SUPERSEDED
    void supersede(FwIndexType client, U16 recordNumber);

  private:
    // ----------------------------------------------------------------------
    // Helpers: record files
    // ----------------------------------------------------------------------

    //! Whether copy x is newer than copy y in serial-number order
    static bool isNewer(U32 generationX, U32 generationY);

    //! Whether a copy was rejected because its file could not be opened or read, so its content is unknown
    static bool isUnreadable(const CopyInfo& info);

    //! Build the path of a record file. Requires a configured directory
    void filePath(FwIndexType client, U16 recordNumber, RecordFile which, Fw::FileNameString& path) const;

    //! Open a copy and check its header and file size; on success the file is left open after the header
    //! \param crc CRC-32 state after the header
    CopyInfo openCopy(FwIndexType client, U16 recordNumber, RecordFile which, Os::File& file, U32& crc);

    //! Read the data of an open copy in pieces through m_chunk, updating the CRC-32 state
    Os::File::Status readDataChunked(Os::File& file, FwSizeType dataSize, U32& crc);

    //! Read the checksum of an open copy and compare it with the CRC-32 state; updates info with the result
    void checkCrc(Os::File& file, U32 crc, CopyInfo& info);

    //! Read the data and checksum of an open copy and close it; updates info with the result
    //! \param destination memory for data that fits, or nullptr to verify through m_chunk only
    void verifyCopy(Os::File& file, U32 crc, U8* destination, FwSizeType capacity, CopyInfo& info);

    //! Open and verify one copy without keeping its data
    CopyInfo inspectCopy(FwIndexType client, U16 recordNumber, RecordFile which);

    //! Write size bytes to an open file
    static Os::File::Status writeAll(Os::File& file, const U8* data, FwSizeType size);

    //! Write one copy: temporary file, flush, rename. Emits StorageError on failure
    //! \return OK or STORAGE_ERROR
    ComponentStoreStatus writeCopy(FwIndexType client,
                                   U16 recordNumber,
                                   RecordFile which,
                                   const FileComponentStore_RecordHeader& header,
                                   const Fw::Buffer& data);

    //! Write a record to storage: both copies for a first store, else the invalid or older copy
    //! \return OK or STORAGE_ERROR
    ComponentStoreStatus writeRecord(FwIndexType client, U16 recordNumber, U32 typeTag, const Fw::Buffer& data);

    //! Load a record from its held store
    void loadHeld(FwIndexType client, U16 recordNumber, U32 typeTag, const PendingStore& held, Fw::Buffer& data);

    //! Load a record from storage
    void loadStored(FwIndexType client, U16 recordNumber, U32 typeTag, Fw::Buffer& data);

    //! Supersede the held store of a record and remove its files. Emits StorageError on failure
    //! \return OK or STORAGE_ERROR
    ComponentStoreStatus eraseRecord(FwIndexType client, U16 recordNumber);

  private:
    // ----------------------------------------------------------------------
    // Member variables
    // ----------------------------------------------------------------------

    //! When accepted stores are written
    FileComponentStore_WriteMode m_writeMode = FileComponentStore_WriteMode::ON_REQUEST;

    //! Directory holding the record files; empty before configure or when it could not be created
    Fw::FileNameString m_directory;

    //! Whether a directory creation failure awaits its event
    bool m_directoryFailed = false;

    //! Status of the failed directory creation
    Os::FileSystem::Status m_directoryStatus = Os::FileSystem::OP_OK;

    //! Stores received and not yet written (ON_SCHEDULE only)
    PendingStore m_pending[ComponentStoreClientPorts][FileComponentStoreRecordsPerClient];

    //! Number of store requests completed with OK
    U32 m_storesCompleted = 0;

    //! Number of load requests completed with OK
    U32 m_loadsCompleted = 0;

    //! Number of stores received and not yet written
    U32 m_storesPending = 0;

    //! Number of requests completed with a status other than OK or SUPERSEDED; also counted by the overflow hooks
    std::atomic<U32> m_requestsFailed{0};

    //! Buffer for header, checksum and CRC computation
    U8 m_chunk[FW_FILE_CHUNK_SIZE] = {};
};

}  // namespace Svc

#endif

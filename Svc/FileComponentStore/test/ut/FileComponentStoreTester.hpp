// ======================================================================
// \title  FileComponentStoreTester.hpp
// \brief  hpp file for FileComponentStore component test harness implementation class
// ======================================================================

#ifndef Svc_FileComponentStoreTester_HPP
#define Svc_FileComponentStoreTester_HPP

#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "Svc/FileComponentStore/FileComponentStore.hpp"
#include "Svc/FileComponentStore/FileComponentStoreGTestBase.hpp"
#include "Svc/FileComponentStore/test/ut/StorageFaults.hpp"

namespace Svc {

//! What a test keeps across component instances: a fresh record directory and the Os interceptors
class TestEnvironment {
  public:
    TestEnvironment();
    ~TestEnvironment();

    //! Path of a file in the record directory
    std::string path(const std::string& fileName) const;

    //! Names of the files in the record directory
    std::vector<std::string> listFiles() const;

    StorageFaults storage;  //!< Os call log and fault injection
    std::string directory;  //!< The record directory
};

class FileComponentStoreTester final : public FileComponentStoreGTestBase {
  public:
    // ----------------------------------------------------------------------
    // Types and constants
    // ----------------------------------------------------------------------

    using Bytes = std::vector<U8>;
    using Mode = FileComponentStore_WriteMode;
    using Status = ComponentStoreStatus;
    using Defect = FileComponentStore_CopyDefect;
    using Op = StorageFaults::Op;

    //! One completion call received from the component
    struct Done {
        FwIndexType port;  //!< Port index it arrived on
        U16 recordNumber;  //!< Record number
        Status status;     //!< Completion status
        Fw::Buffer data;   //!< The buffer returned
    };

    //! Content of a record file, for building and parsing files independently of the component
    struct Record {
        U32 magic = 0x46435331;
        U8 version = 1;
        U16 client = 0;
        U16 recordNumber = 0;
        U32 typeTag = 0;
        U32 generation = 1;
        Bytes data;
    };

    //! Ways a test damages one record copy
    enum class Damage {
        ABSENT,        //!< Remove the file
        OPEN,          //!< Os::File::open fails
        SIZE_CALL,     //!< Os::File::size fails
        READ_HEADER,   //!< Os::File::read of the header fails
        READ_DATA,     //!< Os::File::read of the data fails
        READ_CRC,      //!< Os::File::read of the checksum fails
        SHORT_DATA,    //!< Os::File::read of the data returns fewer bytes
        SHORT_CRC,     //!< Os::File::read of the checksum returns fewer bytes
        SHORT_FILE,    //!< File shorter than header and checksum
        SHORT_HEADER,  //!< Os::File::read of the header returns fewer bytes
        MAGIC,         //!< Wrong magic
        VERSION,       //!< Wrong version
        CLIENT,        //!< Header of another client
        RECORD,        //!< Header of another record
        EXTRA_BYTE,    //!< File one byte longer than the header declares
        HUGE_SIZE,     //!< Header declares more data than the largest record
        ZERO_SIZE,     //!< Well-formed file, valid checksum, whose header declares no data
        DATA_BIT,      //!< One data bit flipped
        CRC_BIT,       //!< One checksum bit flipped
        NUM_DAMAGES
    };

    //! Maximum size of histories storing events, telemetry, and port outputs
    static constexpr FwSizeType MAX_HISTORY_SIZE = 1000;

    //! Instance ID supplied to the component instance under test
    static constexpr FwEnumStoreType TEST_INSTANCE_ID = 0;

    //! Queue depth supplied to the component instance under test
    static constexpr FwSizeType TEST_INSTANCE_QUEUE_DEPTH = 10;

    static constexpr U16 NUM_CLIENTS = static_cast<U16>(ComponentStoreClientPorts);
    static constexpr U16 NUM_RECORDS = static_cast<U16>(FileComponentStoreRecordsPerClient);
    static constexpr FwSizeType MAX_SIZE = static_cast<FwSizeType>(FileComponentStoreMaxRecordSize);
    static constexpr FwSizeType HEADER_SIZE = 21;
    static constexpr FwSizeType CRC_SIZE = 4;

  public:
    // ----------------------------------------------------------------------
    // Construction and destruction
    // ----------------------------------------------------------------------

    //! Construct a tester and a component instance on the environment's directory
    //! \param configure whether to call configure on the component
    //! \param connectSched whether to connect the schedIn port
    FileComponentStoreTester(TestEnvironment& environment, Mode mode, bool configure = true, bool connectSched = true);

    ~FileComponentStoreTester();

  public:
    // ----------------------------------------------------------------------
    // Tests: one for each row of the unit-test list of the SDD
    // ----------------------------------------------------------------------

    void StoreLoad();
    void AsyncReturn();
    void LoadReadsStorage();
    static void Restart(Mode mode);
    void ClientIsolation();
    void TwoCopies();
    void ReplaceOrder();
    void GenerationWrap();
    void AtomicReplace();
    static void InterruptedStore(Mode mode, bool kill);
    void NewestValidCopy();
    void OneCopyBad();
    void BothCopiesBad();
    void NotFound();
    void TagMismatch();
    void BufferTooSmall();
    void FailurePrecedence();
    void StorageError();
    void WriteOnRequest();
    void WriteOnSchedule();
    void Superseded();
    static void ModeIgnoresConnection(bool connectSched);
    void LoadHeldStore();
    void LoadHeldStoreChecks();
    void InvalidRecord();
    void InvalidBuffer();
    void TooLarge();
    void QueueFull();
    void EraseRecord();
    void EraseAll();
    void EraseValidation();
    void EraseStorageError();
    void EraseHeldStore();
    void EraseQueueFull();
    void Telemetry();
    void RequestRejected();
    void EventLimit();
    static void Unconfigured(Mode mode);
    static void DirectoryFailure();
    void Ping();

  public:
    // ----------------------------------------------------------------------
    // Helpers: requests and completions (also used by the rules of RandomRules)
    // ----------------------------------------------------------------------

    //! Make a client buffer holding the given bytes; its context is a unique request identifier
    Fw::Buffer newBuffer(const Bytes& content);

    //! Make a client buffer of the given size, filled with 0xEE
    Fw::Buffer newBuffer(FwSizeType size);

    //! Deterministic test data
    static Bytes pattern(FwSizeType size, U32 seed);

    //! The bytes a buffer holds
    static Bytes bytesOf(const Fw::Buffer& buffer);

    //! Invoke storeIn without dispatching
    void sendStore(FwIndexType client, U16 record, U32 tag, Fw::Buffer buffer);

    //! Invoke loadIn without dispatching
    void sendLoad(FwIndexType client, U16 record, U32 tag, Fw::Buffer buffer);

    //! Dispatch every queued message
    void dispatchAll();

    //! Invoke schedIn and dispatch
    void sched();

    //! Store and bring the store to completion (with a schedIn call in ON_SCHEDULE mode)
    //! \return the completion of this store
    Done store(FwIndexType client, U16 record, U32 tag, const Bytes& content);

    //! Load with a buffer of the given capacity and dispatch
    //! \return the completion of this load
    Done load(FwIndexType client, U16 record, U32 tag, FwSizeType capacity);

    //! Load and check that the load completes OK with the expected bytes
    void expectLoad(FwIndexType client, U16 record, U32 tag, const Bytes& expected);

    //! Load and check that the load completes with a failure status and size zero
    void expectLoadFails(FwIndexType client, U16 record, U32 tag, FwSizeType capacity, Status status);

    //! Send ERASE_RECORD, dispatch, and check the response
    void eraseRecord(U16 client, U16 record, Fw::CmdResponse expected);

    //! Send ERASE_ALL, dispatch, and check the response
    void eraseAll(U32 key, Fw::CmdResponse expected);

    //! Clear the histories, the completion lists and the Os call log
    void clearAll();

    //! Last StoresPending value written since the histories were cleared
    //! \return whether one was written
    bool lastStoresPending(U32& value) const;

    //! Number of RecordCopyInvalid events since the histories were cleared
    U32 numCopyInvalidEvents() const;

    //! Move the test time forward, past the interval of the event limits
    void passEventInterval();

    //! Fill the request queue with stores of client 0, record 0, without dispatching
    void fillQueue();

  public:
    // ----------------------------------------------------------------------
    // Helpers: record files
    // ----------------------------------------------------------------------

    //! Path of a record file: copy is 'a', 'b' or 't' for the temporary file
    std::string recordPath(U16 client, U16 record, char copy) const;

    //! CRC-32 (IEEE 802.3), computed bit by bit, independent of the component's table-driven function
    static U32 crc32(const Bytes& bytes);

    //! File content of a record
    static Bytes fileBytes(const Record& record);

    //! Write a record file
    void writeRecordFile(char copy, const Record& record);

    //! Parse and check a record file
    //! \return whether the file exists and is a valid copy
    static bool parseFile(const std::string& path, Record& record);

    static bool fileExists(const std::string& path);
    static Bytes readFile(const std::string& path);
    static void writeFile(const std::string& path, const Bytes& bytes);

    //! Damage one copy of a record of the given data size, on disk or by arming a fault
    //! \return the defect the component must report for it
    Defect damage(U16 client, U16 record, char copy, FwSizeType dataSize, Damage kind);

    //! Check that exactly one StorageError event with these values was emitted
    void expectStorageError(U16 client, U16 record, FileComponentStore_StorageOp op, I32 status);

    //! Check that exactly one StoreRejected event with these values was emitted, and no LoadRejected
    void expectStoreRejected(U16 client, U16 record, Status status);

    //! Check that exactly one LoadRejected event with these values was emitted, and no StoreRejected
    void expectLoadRejected(U16 client, U16 record, Status status);

  private:
    // ----------------------------------------------------------------------
    // Handlers for typed from ports
    // ----------------------------------------------------------------------

    void from_loadDoneOut_handler(FwIndexType portNum,
                                  U16 recordNumber,
                                  const Svc::ComponentStoreStatus& status,
                                  Fw::Buffer& data) override;

    void from_storeDoneOut_handler(FwIndexType portNum,
                                   U16 recordNumber,
                                   const Svc::ComponentStoreStatus& status,
                                   Fw::Buffer& data) override;

    // ----------------------------------------------------------------------
    // Event handlers guarded for the callers on other threads (QueueFull)
    // ----------------------------------------------------------------------

#if FW_ENABLE_TEXT_LOGGING
    void textLogIn(FwEventIdType id,
                   const Fw::Time& timeTag,
                   const Fw::LogSeverity severity,
                   const Fw::TextLogString& text) override;
#endif

    void logIn_WARNING_LO_StoreRejected(U16 client,
                                        U16 recordNumber,
                                        const Svc::ComponentStoreStatus& status) override;

    void logIn_WARNING_LO_LoadRejected(U16 client,
                                       U16 recordNumber,
                                       const Svc::ComponentStoreStatus& status) override;

    //! Connect ports
    void connectPorts(bool connectSched);

    //! Initialize components
    void initComponents();

  public:
    // ----------------------------------------------------------------------
    // Member variables
    // ----------------------------------------------------------------------

    TestEnvironment& env;                          //!< Directory and Os interceptors
    const Mode mode;                               //!< Write mode of the component
    std::vector<Done> storeDone;                   //!< Store completions received
    std::vector<Done> loadDone;                    //!< Load completions received
    std::function<void(const Done&)> onStoreDone;  //!< Called at each store completion, if set
    std::vector<std::unique_ptr<Bytes>> buffers;   //!< Memory of the client buffers
    U32 cmdSeq = 0;                                //!< Sequence number of the last command
    U32 seconds = 1000;                            //!< Test time, in seconds
    std::mutex historyMutex;                       //!< Guards the histories written from the callers' threads

    //! The component under test
    FileComponentStore component;
};

}  // namespace Svc

#endif

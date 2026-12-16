// ======================================================================
// \title  CfCfdpManager.hpp
// \brief  hpp file for CfCfdpManager component implementation class
//
// CFDP file transfer built on the unmodified NASA cFS CF engine vendored
// in cf/. Drop-in replacement for Svc::Ccsds::Cfdp::CfdpManager.
// ======================================================================

#ifndef Svc_Ccsds_Cfdp_CfCfdpManager_HPP
#define Svc_Ccsds_Cfdp_CfCfdpManager_HPP

#include <Svc/Ccsds/CfCfdpManager/Shim/CfBridge.h>
#include <Fw/Types/MemAllocator.hpp>
#include <Os/Directory.hpp>
#include <Os/File.hpp>
#include <Os/Mutex.hpp>
#include <Os/Queue.hpp>
#include <Svc/Ccsds/CfCfdpManager/CfCfdpManagerComponentAc.hpp>
#include <atomic>
#include <type_traits>

namespace Svc {
namespace Ccsds {
namespace Cfdp {

class EngineEventArgs;

class CfCfdpManager final : public CfCfdpManagerComponentBase {
    friend class CfCfdpManagerTester;

  public:
    // ----------------------------------------------------------------------
    // Component construction, configuration and destruction
    // ----------------------------------------------------------------------

    //! Construct CfCfdpManager object
    explicit CfCfdpManager(const char* const compName  //!< The component name
    );

    //! Destroy CfCfdpManager object
    ~CfCfdpManager();

    //! Allocate the engine storage and the fileIn request queue, and initialize the engine.
    //! Call after init(), before or after the parameters are loaded: before, the engine takes the
    //! loaded values when loadParameters() returns. Asserts on a second call, on a component queue
    //! no deeper than the 4 messages kept for the ports other than dataIn, and on a rate of zero.
    void configure(Fw::MemAllocator& allocator,  //!< Allocator of the engine storage
                   FwSizeType fileQueueDepth,    //!< Depth of the fileIn request queue
                   FwEnumStoreType memId = 0,    //!< Memory ID passed to the allocator
                   U32 ticksPerSecond = 1        //!< Rate at which the run port is invoked, in cycles per second
    );

    //! End every transfer, report open fileIn requests on fileDoneOut, return held buffers and release
    //! the engine storage. Call after the component task has stopped and while the connected components
    //! exist. The instance cannot be configured again.
    void cleanup();

    //! Release the queues
    void deinit() override;

  public:
    // ----------------------------------------------------------------------
    // Calls made by the shim on behalf of the CF engine, on the component thread
    // ----------------------------------------------------------------------

    //! The instance attached to the engine by the current EngineScope, or nullptr
    static CfCfdpManager* shimInstance();

    U8* shimTxBufferGet(U8 channel, FwSizeType size);
    void shimTxBufferSend(U8 channel, FwSizeType size);
    void shimTxBufferRelease();
    void shimEot(const CfBridge_Eot& eot);
    void shimSetupFailed(const CfBridge_TxnInfo& info, bool canceled);
    void shimEvent(U16 eventId, U16 eventType, const char* spec, va_list args);

    //! The text the engine raises event `eventId` with, or nullptr for an identifier that is not one of
    //! the engine sources (generated: EngineEventDispatch.cpp)
    static const char* engineEventSpec(U16 eventId);

    //! Raise the typed event of engine event `eventId` with the arguments read from its text
    //! (generated: EngineEventDispatch.cpp)
    void logEngineEvent(U16 eventId, const EngineEventArgs& args);
    void* shimStorage();

    I32 shimFileOpen(U32& id, const char* path, bool create, bool readOnly);
    I32 shimFileClose(U32 id);
    I32 shimFileRead(U32 id, U8* buffer, FwSizeType size);
    I32 shimFileWrite(U32 id, const U8* buffer, FwSizeType size);
    I32 shimFileSeek(U32 id, I32 offset, U32 whence);
    I32 shimFileIsOpen(const char* path);
    I32 shimFileRemove(const char* path);
    I32 shimFileMove(const char* source, const char* destination);
    I32 shimDirectoryCreate(const char* path);
    I32 shimDirectoryOpen(U32& id, const char* path);
    I32 shimDirectoryClose(U32 id);
    I32 shimDirectoryRead(U32 id, char* name, FwSizeType nameSize);

  private:
    // ----------------------------------------------------------------------
    // Types
    // ----------------------------------------------------------------------

    //! A fileIn request waiting for the component thread
    struct FileInRequest {
        char sourceFileName[CFCFDP_MAX_FILE_PATH_SIZE];
        char destFileName[CFCFDP_MAX_FILE_PATH_SIZE];
    };

    // Copied through m_fileInQueue as octets
    static_assert(std::is_trivially_copyable<FileInRequest>::value, "FileInRequest is queued as octets");

    //! A transaction started from fileIn
    struct FileInTransaction {
        bool active;
        U8 channel;
        U32 seqNum;
    };

    //! A file the engine has open
    struct FileSlot {
        Os::File file;
        bool used;
        bool readOnly;  //!< Opened by the engine for reading only
        bool writing;   //!< The Os::File is open for writing
        bool limited;   //!< Subject to the receive size limit
        U32 position;   //!< Position of the next read or write
        char path[CFCFDP_MAX_FILE_PATH_SIZE];
    };

    //! A directory the engine has open
    struct DirectorySlot {
        Os::Directory directory;
        U32 entriesThisCycle;  //!< Entries read in the current cycle
        bool used;
    };

    //! A dataIn buffer that was not queued and awaits its return by the component thread
    struct RefusedPdu {
        U8 channel;
        Fw::Buffer buffer;
    };

    //! Largest number of dataIn buffers awaiting their return
    static constexpr FwSizeType REFUSED_PDU_DEPTH = 32;

    //! Polls, playbacks and sends a channel can hold: what stopSendsToOtherEntities can stop
    static constexpr U32 MAX_SENDS_TO_STOP =
        CFCFDP_MAX_POLLING_DIR_PER_CHAN + CFCFDP_MAX_COMMANDED_PLAYBACK_DIRECTORIES_PER_CHAN +
        CFCFDP_MAX_COMMANDED_PLAYBACK_FILES_PER_CHAN +
        ((CFCFDP_MAX_POLLING_DIR_PER_CHAN + CFCFDP_MAX_COMMANDED_PLAYBACK_DIRECTORIES_PER_CHAN) *
         CFCFDP_NUM_TRANSACTIONS_PER_PLAYBACK);

    static constexpr FwSizeType NUM_FILE_IN_TRANSACTIONS =
        static_cast<FwSizeType>(CFCFDP_NUM_CHANNELS) * CFCFDP_MAX_COMMANDED_PLAYBACK_FILES_PER_CHAN;

    // ----------------------------------------------------------------------
    // Handler implementations for typed input ports
    // ----------------------------------------------------------------------

    void run_handler(FwIndexType portNum, U32 context) override;
    void pingIn_handler(FwIndexType portNum, U32 key) override;
    void dataReturnIn_handler(FwIndexType portNum, Fw::Buffer& fwBuffer) override;
    void dataIn_handler(FwIndexType portNum, Fw::Buffer& fwBuffer) override;
    //! A received PDU buffer on the component thread
    void pduIn_internalInterfaceHandler(U8 channel, const Fw::Buffer& buffer) override;
    //! The component queue and the list of buffers held for return are both full: asserts
    void pduIn_overflowHook(U8 channel, const Fw::Buffer& buffer) override;
    //! Return the dataIn buffers that were not queued, in the context of the component thread
    void returnRefusedPdus();
    Svc::SendFileResponse fileIn_handler(FwIndexType portNum,
                                         const Fw::StringBase& sourceFileName,
                                         const Fw::StringBase& destFileName,
                                         U32 offset,
                                         U32 length) override;

    // ----------------------------------------------------------------------
    // Handler implementations for commands
    // ----------------------------------------------------------------------

    void SendFile_cmdHandler(FwOpcodeType opCode,
                             U32 cmdSeq,
                             U8 channelId,
                             EntityId destId,
                             const Class& cfdpClass,
                             const Keep& keep,
                             U8 priority,
                             const Fw::CmdStringArg& sourceFileName,
                             const Fw::CmdStringArg& destFileName) override;
    void PlaybackDirectory_cmdHandler(FwOpcodeType opCode,
                                      U32 cmdSeq,
                                      U8 channelId,
                                      EntityId destId,
                                      const Class& cfdpClass,
                                      const Keep& keep,
                                      U8 priority,
                                      const Fw::CmdStringArg& sourceDirectory,
                                      const Fw::CmdStringArg& destDirectory) override;
    void PollDirectory_cmdHandler(FwOpcodeType opCode,
                                  U32 cmdSeq,
                                  U8 channelId,
                                  U8 pollId,
                                  EntityId destId,
                                  const Class& cfdpClass,
                                  U8 priority,
                                  U32 interval,
                                  const Fw::CmdStringArg& sourceDirectory,
                                  const Fw::CmdStringArg& destDirectory) override;
    void StopPollDirectory_cmdHandler(FwOpcodeType opCode, U32 cmdSeq, U8 channelId, U8 pollId) override;
    void SetChannelFlow_cmdHandler(FwOpcodeType opCode, U32 cmdSeq, U8 channelId, const Flow& freeze) override;
    void SuspendResumeTransaction_cmdHandler(FwOpcodeType opCode,
                                             U32 cmdSeq,
                                             U8 channelId,
                                             TransactionSeq transactionSeq,
                                             EntityId entityId,
                                             const SuspendResume& action) override;
    void CancelTransaction_cmdHandler(FwOpcodeType opCode,
                                      U32 cmdSeq,
                                      U8 channelId,
                                      TransactionSeq transactionSeq,
                                      EntityId entityId) override;
    void AbandonTransaction_cmdHandler(FwOpcodeType opCode,
                                       U32 cmdSeq,
                                       U8 channelId,
                                       TransactionSeq transactionSeq,
                                       EntityId entityId) override;
    void ResetCounters_cmdHandler(FwOpcodeType opCode, U32 cmdSeq, U8 channelId) override;

    void parameterUpdated(FwPrmIdType id) override;

    //! A topology loads the parameters after configure(): the engine takes them at once
    void parametersLoaded() override;

    // ----------------------------------------------------------------------
    // Helpers
    // ----------------------------------------------------------------------

    //! Read the parameters into the engine configuration, raising ConfigUnsupported for new offences
    void writeEngineConfig(bool initialize);

    //! Start the queued fileIn requests
    void drainFileInQueue();
    //! Report STATUS_ERROR on fileDoneOut for every fileIn request and transfer that cleanup() ends
    void failFileInRequests();
    //! Take the next request of the fileIn queue; false when there is none
    bool takeFileInRequest(FileInRequest& request);
    //! Report the end of a fileIn request on fileDoneOut, when it is connected
    void reportFileDone(Svc::SendFileStatus::T status);

    //! Write ChannelTelemetry
    void writeTelemetry();

    //! Check a command may run; responds and returns false otherwise
    bool admitCommand(FwOpcodeType opCode, U32 cmdSeq, U8 channelId);

    //! Common part of the transaction commands
    void transactionCommand(FwOpcodeType opCode,
                            U32 cmdSeq,
                            U8 channelId,
                            TransactionSeq transactionSeq,
                            EntityId entityId,
                            CfBridge_Action action);

    //! Report the end of a transaction: transfer event and, for a fileIn transaction, fileDoneOut
    void reportTransferEnd(const CfBridge_TxnInfo& info, bool success, U8 conditionCode, U32 fileSize);

    //! Apply the receive policy to a reception whose Metadata PDU was just processed
    void applyMetadataPolicy(const CfBridge_RxResult& result);

    //! Resolve a received destination against rx_dir of the channel; true when it is accepted
    bool resolveRxDestination(U8 channel, Fw::StringBase& path, RxDestPathRejectReason& reason);

    //! The remote entity of a received PDU: of the transaction it belongs to, or by its direction
    EntityId remoteEntity(U8 channel, EntityId srcEid, TransactionSeq seqNum, EntityId destEid, bool towardReceiver);

    //! True when the channel is bound to an entity (ChannelPeers)
    bool isBound(U8 channel);

    //! True when the channel is bound to an entity other than `entity` (ChannelPeers)
    bool boundElsewhere(U8 channel, EntityId entity);

    //! True when the channel may send to the entity; raises ChannelEntityMismatch otherwise
    bool admitSend(U8 channel, EntityId destEid);

    //! On each bound channel, stop the polls, playbacks and sends without a PDU sent to another entity, each with
    //! ChannelEntityMismatch: those accepted before the channel was bound
    void stopSendsToOtherEntities();

    //! Longest time in seconds that the engine counts in cycles at the configured rate
    U32 longestTime() const;

    //! Raise ConfigUnsupported once per change of an offending value
    void reportUnsupported(U8 channel, CfUnsupportedConfig::T field, bool offending);

    //! Slot of a file or directory ID, or nullptr
    FileSlot* fileSlot(U32 id);
    DirectorySlot* directorySlot(U32 id);

    //! True if the temporary file of a reception is larger than the size its Metadata PDU declares
    bool rxReceivedPast(const CfBridge_TxnInfo& info, U32 declaredSize);

    //! Largest position of the temporary file of a reception
    U32 rxPositionLimit(const FileSlot& slot) const;

    //! Reopen a file slot for reading or writing at its position
    bool reopen(FileSlot& slot, bool writing);

  private:
    // ----------------------------------------------------------------------
    // Member variables
    // ----------------------------------------------------------------------

    //! Attaches an instance to the engine and the shim for the life of the object
    class EngineScope {
      public:
        explicit EngineScope(CfCfdpManager& manager);
        ~EngineScope();
        EngineScope(const EngineScope&) = delete;
        EngineScope& operator=(const EngineScope&) = delete;
    };

    //! Lock that EngineScope holds
    static Os::Mutex& engineLock();

    //! Disable the engine and close what it left open; called inside an EngineScope
    void closeEngine();

    static CfCfdpManager* s_instance;  //!< The instance attached to the engine, if any

    //! Storage of the lock, which is constructed in it and never destroyed (see engineLock)
    using LockStorage = std::aligned_storage<sizeof(Os::Mutex), alignof(Os::Mutex)>::type;
    static LockStorage s_lockStorage;

    void* m_storage;                  //!< Engine and bridge storage from the allocator
    Fw::MemAllocator* m_allocator;    //!< Allocator of m_storage
    FwEnumStoreType m_allocatorId;    //!< Memory ID of m_storage
    bool m_paramsLoaded;              //!< loadParameters() has run: the parameter values are those of the deployment
    bool m_engineReady;               //!< CF_CFDP_InitEngine succeeded
    std::atomic<bool> m_paramsDirty;  //!< A parameter changed since the engine configuration was written
    bool m_configured;                //!< configure() was called
    U32 m_ticksPerSecond;             //!< Rate of the run port given to configure(), in cycles per second

    RefusedPdu m_refused[REFUSED_PDU_DEPTH];  //!< dataIn buffers awaiting their return; under the guard
    FwSizeType m_refusedCount;                //!< Number of entries of m_refused; under the guard

    Os::Queue m_fileInQueue;        //!< fileIn requests awaiting the component thread
    FwSizeType m_fileInQueueDepth;  //!< Depth of m_fileInQueue
    FileInTransaction m_fileInTransactions[NUM_FILE_IN_TRANSACTIONS];  //!< Transactions started from fileIn

    Fw::Buffer m_txBuffer;  //!< Buffer of the PDU the engine is encoding
    bool m_txBufferHeld;    //!< m_txBuffer holds an allocated buffer
    U8 m_txChannel;         //!< Channel of m_txBuffer

    U32 m_engineEventCount;                  //!< Engine events raised this cycle, forwarded or not
    U32 m_unsupported[CFCFDP_NUM_CHANNELS];  //!< Bit per CfUnsupportedConfig value already reported

    FileSlot m_files[CFCFDP_NUM_TRANSACTIONS];            //!< Files the engine has open
    DirectorySlot m_directories[CFCFDP_NUM_DIRECTORIES];  //!< Directories the engine has open
};

}  // namespace Cfdp
}  // namespace Ccsds
}  // namespace Svc

#endif

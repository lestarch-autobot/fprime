// ======================================================================
// \title  CfCfdpManager.cpp
// \brief  cpp file for CfCfdpManager component implementation class
// ======================================================================

#include <Fw/Com/ComPacket.hpp>
#include <Fw/Prm/ParamValid.hpp>
#include <Fw/Types/Assert.hpp>
#include <Fw/Types/StringUtils.hpp>
#include <Os/FilePathUtils.hpp>
#include <Os/FileSystem.hpp>
#include <Os/QueueString.hpp>
#include <Svc/Ccsds/CfCfdpManager/CfCfdpManager.hpp>
#include <Svc/Ccsds/CfCfdpManager/EngineEventArgs.hpp>
#include <Svc/Ccsds/CfCfdpManager/FppConstantsAc.hpp>
#include <cstring>
#include <limits>
#include <new>
#include <type_traits>

namespace Svc {
namespace Ccsds {
namespace Cfdp {

// The engine sizes of config/CfCfdpEngineCfg.h must equal the CfdpCfg.fpp constants of the same meaning
static_assert(CFCFDP_NUM_CHANNELS == NumChannels, "CFCFDP_NUM_CHANNELS must equal NumChannels");
static_assert(CFCFDP_MAX_FILE_PATH_SIZE == MaxFilePathSize, "CFCFDP_MAX_FILE_PATH_SIZE must equal MaxFilePathSize");
static_assert(CFCFDP_MAX_PDU_SIZE == MaxPduSize, "CFCFDP_MAX_PDU_SIZE must equal MaxPduSize");
static_assert(CFCFDP_NAK_MAX_SEGMENTS == NakMaxSegments, "CFCFDP_NAK_MAX_SEGMENTS must equal NakMaxSegments");
static_assert(CFCFDP_R2_CRC_CHUNK_SIZE == R2CrcChunkSize, "CFCFDP_R2_CRC_CHUNK_SIZE must equal R2CrcChunkSize");
static_assert(CFCFDP_MAX_SIMULTANEOUS_RX == MaxSimultaneousRx,
              "CFCFDP_MAX_SIMULTANEOUS_RX must equal MaxSimultaneousRx");
static_assert(CFCFDP_MAX_COMMANDED_PLAYBACK_FILES_PER_CHAN == MaxCommandedPlaybackFilesPerChan,
              "CFCFDP_MAX_COMMANDED_PLAYBACK_FILES_PER_CHAN must equal MaxCommandedPlaybackFilesPerChan");
static_assert(CFCFDP_MAX_COMMANDED_PLAYBACK_DIRECTORIES_PER_CHAN == MaxCommandedPlaybackDirectoriesPerChan,
              "CFCFDP_MAX_COMMANDED_PLAYBACK_DIRECTORIES_PER_CHAN must equal MaxCommandedPlaybackDirectoriesPerChan");
static_assert(CFCFDP_MAX_POLLING_DIR_PER_CHAN == MaxPollingDirPerChan,
              "CFCFDP_MAX_POLLING_DIR_PER_CHAN must equal MaxPollingDirPerChan");
static_assert(CFCFDP_NUM_TRANSACTIONS_PER_PLAYBACK == NumTransactionsPerPlayback,
              "CFCFDP_NUM_TRANSACTIONS_PER_PLAYBACK must equal NumTransactionsPerPlayback");
static_assert(CFCFDP_NUM_HISTORIES_PER_CHANNEL == NumHistoriesPerChannel,
              "CFCFDP_NUM_HISTORIES_PER_CHANNEL must equal NumHistoriesPerChannel");
// cf_logical_pdu.h of the vendored tag fixes the number of TLVs of a PDU
static_assert(MaxTlv == 4, "the CF engine holds 4 TLVs per PDU");
static_assert(sizeof(EntityId) == sizeof(U32), "the CF engine is configured for 32-bit entity IDs");
static_assert(sizeof(TransactionSeq) == sizeof(U32), "the CF engine is configured for 32-bit sequence numbers");
static_assert(CFCFDP_EVENT_TEXT_SIZE <= FW_FIXED_LENGTH_STRING_SIZE, "engine event text must fit Fw::String");
static_assert(static_cast<FwSizeType>(MaxFilePathSize) <= static_cast<FwSizeType>(FW_FIXED_LENGTH_STRING_SIZE),
              "an engine path must fit Fw::String");

namespace {

//! Octets of printable ASCII
constexpr U8 FIRST_PRINTABLE = 0x20;
constexpr U8 LAST_PRINTABLE = 0x7E;

//! A file name for an event: names of received transactions come from the remote entity, and their
//! octets outside 0x20 to 0x7E are replaced, as in engine event text
Fw::String printable(const char* name) {
    // holds the MaxFilePathSize characters an event argument holds: a refused name can be that long
    char text[MaxFilePathSize + 1];
    FwSizeType i = 0;
    for (; (i < sizeof(text) - 1) && (name[i] != 0); i++) {
        const U8 octet = static_cast<U8>(name[i]);
        text[i] = ((octet < FIRST_PRINTABLE) || (octet > LAST_PRINTABLE)) ? '?' : name[i];
    }
    text[i] = 0;
    return Fw::String(text);
}

// Status values the engine's OSAL calls return (Shim/cfe.h, checked in Shim/CfShim.cpp)
constexpr I32 SHIM_SUCCESS = CFSHIM_OS_SUCCESS;
constexpr I32 SHIM_ERROR = CFSHIM_OS_ERROR;

// Status of the engine functions the bridge returns the result of (CFE_SUCCESS of Shim/cfe.h, checked in
// Shim/CfShim.cpp)
constexpr I32 ENGINE_SUCCESS = CFSHIM_CFE_SUCCESS;

// OS_lseek whence values (Shim/cfe.h, checked in Shim/CfShim.cpp)
constexpr U32 SHIM_SEEK_SET = CFSHIM_OS_SEEK_SET;
constexpr U32 SHIM_SEEK_END = CFSHIM_OS_SEEK_END;

// File directive codes of the PDUs a reception can start with
constexpr U8 DIRECTIVE_EOF = 0x04;
constexpr U8 DIRECTIVE_METADATA = 0x07;

// CFE_EVS event types (Shim/cfe.h, checked in Shim/CfShim.cpp)
constexpr U16 SHIM_EVENT_DEBUG = CFSHIM_EVS_DEBUG;
constexpr U16 SHIM_EVENT_INFORMATION = CFSHIM_EVS_INFORMATION;

// Largest file offset the engine handles: its offsets and OS_lseek results are signed 32-bit
constexpr U32 MAX_ENGINE_FILE_SIZE = 0x7FFFFFFF;

// CCSDS 727.0-B-5 condition codes used by the wrapper
constexpr U8 CONDITION_FILESTORE_REJECTION = 4;
constexpr U8 CONDITION_CANCEL_REQUEST_RECEIVED = 15;

//! The engine copies paths into MaxFilePathSize buffers and would cut a longer one short
bool pathsFit(const Fw::StringBase& source, const Fw::StringBase& destination) {
    return (source.length() < Svc::Ccsds::Cfdp::MaxFilePathSize) &&
           (destination.length() < Svc::Ccsds::Cfdp::MaxFilePathSize);
}

// Octets of the fixed part of a PDU header
constexpr FwSizeType FIXED_HEADER_SIZE = 4;

// Default of PostInactivitySendRetries (Parameters.fppi): another value is reported as unsupported
constexpr U8 DEFAULT_POST_INACTIVITY_SEND_RETRIES = 3;
//! Largest number of octets of a received file checksummed in one cycle
constexpr U32 MAX_RX_CRC_BYTES_PER_CYCLE = 1024U * 1024U;
//! Share of the component queue that received PDUs leave to the other ports: one in this many slots,
//! and no fewer than the minimum
constexpr FwSizeType PDU_QUEUE_RESERVE_DIVISOR = 4;
constexpr FwSizeType PDU_QUEUE_RESERVE_MIN = 4;
//! Used when tmp_dir is empty or does not fit the engine
const char* const DEFAULT_TMP_DIR = "/tmp";
//! Last character of a path the engine cut short (CF_FILENAME_TRUNCATED)
constexpr U8 TRUNCATED_PATH_MARK = '$';

// Octets CF_CFDP_GetTempName appends to tmp_dir: '/', two 32-bit decimals, '_', ".tmp" and the terminator
constexpr FwSizeType TEMP_NAME_SUFFIX_SIZE = 32;
//! Characters of the longest path that both the engine and the Os layer take
constexpr FwSizeType LONGEST_PATH_LENGTH =
    (static_cast<FwSizeType>(MaxFilePathSize) - 1 < static_cast<FwSizeType>(FileNameStringSize))
        ? static_cast<FwSizeType>(MaxFilePathSize) - 1
        : static_cast<FwSizeType>(FileNameStringSize);
static_assert(LONGEST_PATH_LENGTH + 1 > TEMP_NAME_SUFFIX_SIZE, "a temporary file name must fit a path");

constexpr U8 ALL_CHANNELS = 0xFF;

//! Largest received file accepted
constexpr U32 rxFileSizeLimit(U64 configured) {
    return (configured < MAX_ENGINE_FILE_SIZE) ? static_cast<U32>(configured) : MAX_ENGINE_FILE_SIZE;
}

//! Whether the Os layer takes a path of the engine. Os::File::open asserts on a path longer than
//! FileNameStringSize, and Os::FileSystem::moveFile opens both of its paths when it has to copy. This is
//! false only on a platform that sets FileNameStringSize below MaxFilePathSize - 1, so no unit test of the
//! default configuration reaches a refusal
bool fitsOsPath(const char* path) {
    return Fw::StringUtils::string_length(path, MaxFilePathSize) <= static_cast<FwSizeType>(FileNameStringSize);
}

//! Copy a string into a fixed array, always terminated
void copyString(char* destination, const char* source, FwSizeType size) {
    (void)Fw::StringUtils::string_copy(destination, source, size);
}

}  // namespace

CfCfdpManager* CfCfdpManager::s_instance = nullptr;
CfCfdpManager::LockStorage CfCfdpManager::s_lockStorage;

// ----------------------------------------------------------------------
// Component construction, configuration and destruction
// ----------------------------------------------------------------------

CfCfdpManager ::CfCfdpManager(const char* const compName)
    : CfCfdpManagerComponentBase(compName),
      m_storage(nullptr),
      m_allocator(nullptr),
      m_allocatorId(0),
      m_paramsLoaded(false),
      m_engineReady(false),
      m_paramsDirty(false),
      m_configured(false),
      m_ticksPerSecond(1),
      m_refusedCount(0),
      m_fileInQueueDepth(0),
      m_txBufferHeld(false),
      m_txChannel(0),
      m_engineEventCount(0) {
    for (FwSizeType i = 0; i < NUM_FILE_IN_TRANSACTIONS; i++) {
        this->m_fileInTransactions[i].active = false;
        this->m_fileInTransactions[i].channel = 0;
        this->m_fileInTransactions[i].seqNum = 0;
    }
    for (FwSizeType i = 0; i < FW_NUM_ARRAY_ELEMENTS(this->m_unsupported); i++) {
        this->m_unsupported[i] = 0;
    }
    for (FwSizeType i = 0; i < FW_NUM_ARRAY_ELEMENTS(this->m_files); i++) {
        this->m_files[i].used = false;
        this->m_files[i].readOnly = false;
        this->m_files[i].writing = false;
        this->m_files[i].limited = false;
        this->m_files[i].position = 0;
        this->m_files[i].path[0] = 0;
    }
    for (FwSizeType i = 0; i < FW_NUM_ARRAY_ELEMENTS(this->m_directories); i++) {
        this->m_directories[i].used = false;
        this->m_directories[i].entriesThisCycle = 0;
    }
}

CfCfdpManager ::~CfCfdpManager() {
    // cleanup() reads the fileIn queue, which deinit() tears down
    this->cleanup();
    this->deinit();
}

void CfCfdpManager ::configure(Fw::MemAllocator& allocator,
                               FwSizeType fileQueueDepth,
                               FwEnumStoreType memId,
                               U32 ticksPerSecond) {
    // An instance is configured once: cleanup() does not return it to the state before configure()
    FW_ASSERT(!this->m_configured);
    this->m_configured = true;
    // The engine counts its timers in cycles: seconds times this rate
    FW_ASSERT(ticksPerSecond > 0);
    this->m_ticksPerSecond = ticksPerSecond;
    // dataIn keeps PDU_QUEUE_RESERVE_MIN messages of the queue for the other ports: a queue no deeper
    // than that would take no PDU
    FW_ASSERT(this->m_queue.getDepth() > PDU_QUEUE_RESERVE_MIN, static_cast<FwAssertArgType>(this->m_queue.getDepth()));

    const FwSizeType required = static_cast<FwSizeType>(CfBridge_StorageSize());
    FwSizeType actual = required;
    bool recoverable = false;
    void* const storage = allocator.allocate(memId, actual, recoverable);
    FW_ASSERT(storage != nullptr);
    FW_ASSERT(actual >= required, static_cast<FwAssertArgType>(actual), static_cast<FwAssertArgType>(required));
    (void)::memset(storage, 0, static_cast<size_t>(required));

    this->m_storage = storage;
    this->m_allocator = &allocator;
    this->m_allocatorId = memId;

    this->m_fileInQueueDepth = fileQueueDepth;
    const Os::Queue::Status queueStatus =
        this->m_fileInQueue.create(this->getInstance(), Os::QueueString("cfCfdpFileInQueue"), fileQueueDepth,
                                   static_cast<FwSizeType>(sizeof(FileInRequest)));
    FW_ASSERT(queueStatus == Os::Queue::OP_OK, static_cast<FwAssertArgType>(queueStatus));

    const EngineScope scope(*this);
    this->writeEngineConfig(true);
}

void CfCfdpManager ::deinit() {
    this->m_fileInQueue.teardown();
    CfCfdpManagerComponentBase::deinit();
}

void CfCfdpManager ::cleanup() {
    if (this->m_storage == nullptr) {
        return;
    }
    FW_ASSERT(this->m_allocator != nullptr);
    {
        const EngineScope scope(*this);
        this->closeEngine();
    }
    this->failFileInRequests();
    this->returnRefusedPdus();
    this->m_allocator->deallocate(this->m_allocatorId, this->m_storage);
    this->m_storage = nullptr;
    this->m_allocator = nullptr;
}

void CfCfdpManager ::closeEngine() {
    FW_ASSERT(s_instance == this);
    if (this->m_engineReady) {
        CfBridge_DisableEngine();
        this->m_engineReady = false;
    }
    // Close whatever the engine left open
    for (FwSizeType i = 0; i < FW_NUM_ARRAY_ELEMENTS(this->m_files); i++) {
        // Defensive, as the directories below: the engine closes its files when it is disabled
        if (this->m_files[i].used) {
            this->m_files[i].file.close();
            this->m_files[i].used = false;
        }
    }
    for (FwSizeType i = 0; i < FW_NUM_ARRAY_ELEMENTS(this->m_directories); i++) {
        if (this->m_directories[i].used) {
            this->m_directories[i].directory.close();
            this->m_directories[i].used = false;
        }
    }
    this->shimTxBufferRelease();
}

// The engine reads its state through CF_AppData and calls the shim without naming an instance, so
// one instance at a time is attached to them. The lock is held for one handler; instances on
// different threads take turns.
CfCfdpManager::EngineScope ::EngineScope(CfCfdpManager& manager) {
    // m_storage is null until configure(); handlers then find the engine not ready
    engineLock().lock();
    FW_ASSERT(s_instance == nullptr);
    s_instance = &manager;
}

CfCfdpManager::EngineScope ::~EngineScope() {
    s_instance = nullptr;
    engineLock().unLock();
}

Os::Mutex& CfCfdpManager ::engineLock() {
    // Never destroyed: an instance with static storage may run cleanup() from its destructor after
    // any object with a destructor created here would be gone
    static Os::Mutex* const lock = new (&s_lockStorage) Os::Mutex();
    return *lock;
}

CfCfdpManager* CfCfdpManager ::shimInstance() {
    return s_instance;
}

// ----------------------------------------------------------------------
// Handler implementations for typed input ports
// ----------------------------------------------------------------------

void CfCfdpManager ::run_handler(FwIndexType portNum, U32 context) {
    this->returnRefusedPdus();
    const EngineScope scope(*this);
    if (!this->m_engineReady) {
        return;
    }
    // The budget of engine events covers one period: this cycle and the buffers and commands
    // handled until the next. What the last period dropped is reported before the count restarts.
    if (this->m_engineEventCount > EngineEventsPerCycle) {
        this->log_WARNING_LO_EngineEventsSuppressed(this->m_engineEventCount - EngineEventsPerCycle);
    }
    this->m_engineEventCount = 0;
    for (FwSizeType i = 0; i < FW_NUM_ARRAY_ELEMENTS(this->m_directories); i++) {
        this->m_directories[i].entriesThisCycle = 0;
    }

    // Cleared before the parameters are read: a parameter set during the read leaves it set
    if (this->m_paramsDirty.exchange(false)) {
        this->writeEngineConfig(false);
    }
    this->stopSendsToOtherEntities();
    this->drainFileInQueue();
    CfBridge_Cycle();
    this->writeTelemetry();
}

void CfCfdpManager ::pingIn_handler(FwIndexType portNum, U32 key) {
    this->pingOut_out(0, key);
}

void CfCfdpManager ::dataReturnIn_handler(FwIndexType portNum, Fw::Buffer& fwBuffer) {
    // Port mapping is the same from bufferAllocate -> dataOut -> dataReturnIn -> bufferDeallocate
    FW_ASSERT((portNum >= 0) && (portNum < NumChannels), static_cast<FwAssertArgType>(portNum));
    this->bufferDeallocate_out(portNum, fwBuffer);
}

void CfCfdpManager ::dataIn_handler(FwIndexType portNum, Fw::Buffer& fwBuffer) {
    // Runs in the context of the sender, under the guard: no engine state is used. The buffer is not
    // returned from here: a sender such as Svc.FprimeRouter holds its own guard during this call and
    // takes it again in its return port.
    FW_ASSERT((portNum >= 0) && (portNum < NumChannels), static_cast<FwAssertArgType>(portNum));
    // Received PDUs leave part of the queue to run, dataReturnIn and commands, so that PDUs alone
    // cannot fill it and make the next message of another port assert
    const FwSizeType depth = this->m_queue.getDepth();
    // FW_MIN is defensive: configure() asserts a queue deeper than the least reserve
    const FwSizeType reserve = FW_MIN(depth, FW_MAX(depth / PDU_QUEUE_RESERVE_DIVISOR, PDU_QUEUE_RESERVE_MIN));
    // The count is read while the component thread may take a message off the queue: it is then at most
    // one too high, and one PDU that would have fit is held for return
    if ((this->m_queue.getMessagesAvailable() >= (depth - reserve)) && (this->m_refusedCount < REFUSED_PDU_DEPTH)) {
        this->m_refused[this->m_refusedCount].channel = static_cast<U8>(portNum);
        this->m_refused[this->m_refusedCount].buffer = fwBuffer;
        this->m_refusedCount++;
    } else {
        // Also when m_refused is full: the buffer then takes a slot of the reserve
        this->pduIn_internalInterfaceInvoke(static_cast<U8>(portNum), fwBuffer);
    }
}

void CfCfdpManager ::pduIn_overflowHook(U8 channel, const Fw::Buffer& buffer) {
    // In the context of the sender. The queue and m_refused are both full, or the other ports took the
    // reserve between the check and the send: as for a full queue on the async dataIn of CfdpManager
    FW_ASSERT(0, static_cast<FwAssertArgType>(channel), static_cast<FwAssertArgType>(buffer.getSize()));
}

void CfCfdpManager ::returnRefusedPdus() {
    RefusedPdu refused[REFUSED_PDU_DEPTH];
    this->lock();
    const FwSizeType count = this->m_refusedCount;
    FW_ASSERT(count <= REFUSED_PDU_DEPTH, static_cast<FwAssertArgType>(count));
    for (FwSizeType i = 0; i < count; i++) {
        refused[i] = this->m_refused[i];
    }
    this->m_refusedCount = 0;
    this->unLock();
    // Outside the guard: the receiver of dataInReturn may call dataIn
    for (FwSizeType i = 0; i < count; i++) {
        this->log_WARNING_LO_RxBufferDropped(refused[i].channel, CfRxDropReason::QUEUE_FULL,
                                             refused[i].buffer.getSize());
        this->dataInReturn_out(refused[i].channel, refused[i].buffer);
    }
}

void CfCfdpManager ::pduIn_internalInterfaceHandler(U8 channel, const Fw::Buffer& buffer) {
    this->returnRefusedPdus();
    const EngineScope scope(*this);
    FW_ASSERT(channel < NumChannels, static_cast<FwAssertArgType>(channel));
    Fw::Buffer fwBuffer = buffer;
    const FwIndexType portNum = static_cast<FwIndexType>(channel);
    const FwSizeType bufferSize = fwBuffer.getSize();
    const U8* const data = fwBuffer.getData();
    constexpr FwSizeType descriptorSize = sizeof(FwPacketDescriptorType);

    bool admitted = false;
    CfRxDropReason::T reason = CfRxDropReason::TOO_SHORT;
    const U8* pdu = nullptr;
    FwSizeType pduSize = 0;
    U32 srcEid = 0;
    U32 seqNum = 0;
    U32 destEid = 0;

    if (!this->m_engineReady) {
        this->log_WARNING_LO_RxBufferDropped(static_cast<U8>(portNum), CfRxDropReason::ENGINE_NOT_READY,
                                             fwBuffer.getSize());
        this->dataInReturn_out(portNum, fwBuffer);
        return;
    }

    if ((data == nullptr) || (bufferSize < (descriptorSize + FIXED_HEADER_SIZE))) {
        reason = CfRxDropReason::TOO_SHORT;
    } else {
        FwPacketDescriptorType packetType = 0;
        const Fw::SerializeStatus status = fwBuffer.getDeserializer().deserializeTo(packetType);
        pdu = &data[descriptorSize];
        const FwSizeType available = bufferSize - descriptorSize;
        // CCSDS 727.0-B-5 5.1: version in bits 7-5 and CRC flag in bit 1 of octet 0, large-file flag in bit 0,
        // data field length in octets 1-2, entity ID and sequence number lengths minus one in octet 3
        const U8 version = static_cast<U8>((pdu[0] >> 5) & 0x7);
        const bool crcFlag = (pdu[0] & 0x02) != 0;
        const bool largeFile = (pdu[0] & 0x01) != 0;
        // direction in bit 3: 0 is toward the file receiver, so the PDU is of the file sender
        const bool towardReceiver = (pdu[0] & 0x08) == 0;
        const bool fileData = (pdu[0] & 0x10) != 0;
        // the entity ID the engine holds: a LocalEid set by command reaches it at the next cycle
        const U32 localEid = CfBridge_LocalEid();
        const FwSizeType dataLength = (static_cast<FwSizeType>(pdu[1]) << 8) | pdu[2];
        const FwSizeType headerSize = FIXED_HEADER_SIZE + (2 * (static_cast<FwSizeType>((pdu[3] >> 4) & 0x7) + 1)) +
                                      (static_cast<FwSizeType>(pdu[3] & 0x7) + 1);
        pduSize = headerSize + dataLength;
        // Read only from a PDU that lies within the buffer; used below once the checks before it have passed
        bool peeked = false;
        if ((pduSize <= available) && (pduSize <= MaxPduSize)) {
            peeked = CfBridge_PeekTransaction(pdu, static_cast<size_t>(pduSize), &srcEid, &seqNum, &destEid);
        }
        if ((status != Fw::FW_SERIALIZE_OK) || (packetType != Fw::ComPacketType::FW_PACKET_FILE)) {
            reason = CfRxDropReason::NOT_FILE_PACKET;
        } else if (version != 1) {
            reason = CfRxDropReason::BAD_VERSION;
        } else if (crcFlag) {
            reason = CfRxDropReason::CRC_FLAG;
        } else if (largeFile) {
            reason = CfRxDropReason::LARGE_FILE_FLAG;
        } else if (pduSize > available) {
            reason = CfRxDropReason::LENGTH_MISMATCH;
        } else if (pduSize > MaxPduSize) {
            reason = CfRxDropReason::TOO_LONG;
        } else if (!peeked) {
            // the engine drops it: an entity ID or sequence number longer than it holds
            admitted = true;
        } else if ((srcEid == localEid) && (towardReceiver || (destEid == localEid))) {
            // The engine opens a reception for an unknown transaction whose destination is the local
            // entity, whatever the direction bit says. With the local entity as source it would have the
            // source entity and sequence number of a send of this component, and the PDUs and commands
            // of that send would then find the reception. A PDU of a sender is not for a send either.
            reason = CfRxDropReason::SOURCE_IS_LOCAL;
        } else if (CfBridge_TxNotStarted(channel, srcEid, seqNum)) {
            // Whatever LocalEid is now: a send queued before a change of it carries the entity ID of then.
            // The peer cannot know a send that has sent nothing. The engine would dispatch the PDU to it,
            // and a Finished PDU would end it without an end-of-transaction packet.
            reason = CfRxDropReason::SEND_NOT_STARTED;
        } else if (this->isBound(channel) &&
                   this->boundElsewhere(channel,
                                        this->remoteEntity(channel, srcEid, seqNum, destEid, towardReceiver))) {
            reason = CfRxDropReason::OTHER_ENTITY;
        } else if (CfBridge_RxActiveOnOtherChannel(channel, srcEid, seqNum)) {
            reason = CfRxDropReason::DUPLICATE_TRANSACTION;
        } else if (!CfBridge_TransactionKnown(channel, srcEid, seqNum) &&
                   !(towardReceiver && (fileData || ((dataLength > 0) && ((pdu[headerSize] == DIRECTIVE_EOF) ||
                                                                          (pdu[headerSize] == DIRECTIVE_METADATA)))))) {
            // The engine opens a reception for any PDU of an unknown transaction that names the local entity
            // as destination. A reception starts with Metadata, File Data or EOF from the sender; an ACK of
            // the FIN of a reception that has ended would open a second one, which truncates the temporary
            // file of the first and sends a FIN of its own.
            reason = CfRxDropReason::NO_TRANSACTION;
        } else {
            admitted = true;
        }
    }

    if (admitted) {
        CfBridge_RxResult result{};
        result.metadataNew = false;
        // Octets after the declared PDU length are fill and are not given to the engine
        CfBridge_ReceivePdu(channel, pdu, static_cast<size_t>(pduSize), &result);
        if (result.metadataNew) {
            this->applyMetadataPolicy(result);
        }
    } else {
        this->log_WARNING_LO_RxBufferDropped(channel, reason, bufferSize);
    }

    this->dataInReturn_out(portNum, fwBuffer);
}

Svc::SendFileResponse CfCfdpManager ::fileIn_handler(FwIndexType portNum,
                                                     const Fw::StringBase& sourceFileName,
                                                     const Fw::StringBase& destFileName,
                                                     U32 offset,
                                                     U32 length) {
    // This handler runs on the caller's thread: it only queues. The engine is entered on the
    // component thread, when run drains the queue; the result arrives on fileDoneOut.
    Svc::SendFileResponse response;
    response.set_context(static_cast<U32>(portNum));

    if (!this->m_engineReady) {
        // Set by configure() and cleanup() only, which do not run beside port calls
        response.set_status(Svc::SendFileStatus::STATUS_INVALID);
        this->log_WARNING_LO_EngineNotReady(CfNotReadyRequest::FILE_IN);
        return response;
    }
    if ((offset > 0) || (length > 0)) {
        // The engine sends whole files
        response.set_status(Svc::SendFileStatus::STATUS_INVALID);
        this->log_WARNING_LO_UnsupportedSendFileArguments(offset, length);
        return response;
    }

    FileInRequest request;
    if ((sourceFileName.length() >= sizeof(request.sourceFileName)) ||
        (destFileName.length() >= sizeof(request.destFileName))) {
        response.set_status(Svc::SendFileStatus::STATUS_INVALID);
        this->log_WARNING_LO_SendFileInitiateFail(printable(sourceFileName.toChar()));
        return response;
    }
    (void)::memset(&request, 0, sizeof(request));
    copyString(request.sourceFileName, sourceFileName.toChar(), sizeof(request.sourceFileName));
    copyString(request.destFileName, destFileName.toChar(), sizeof(request.destFileName));

    // The queue carries octets; FileInRequest is trivially copyable (CfCfdpManager.hpp)
    const Os::Queue::Status status =
        this->m_fileInQueue.send(reinterpret_cast<const U8*>(&request), static_cast<FwSizeType>(sizeof(request)), 0,
                                 Os::Queue::BlockingType::NONBLOCKING);
    if (status != Os::Queue::Status::OP_OK) {
        // Full: the caller may retry
        response.set_status(Svc::SendFileStatus::STATUS_BUSY);
        this->log_WARNING_LO_SendFileInitiateFail(printable(sourceFileName.toChar()));
    } else {
        response.set_status(Svc::SendFileStatus::STATUS_OK);
    }
    return response;
}

// ----------------------------------------------------------------------
// Handler implementations for commands
// ----------------------------------------------------------------------

EntityId CfCfdpManager ::remoteEntity(U8 channel,
                                      EntityId srcEid,
                                      TransactionSeq seqNum,
                                      EntityId destEid,
                                      bool towardReceiver) {
    // The engine gives a PDU to the transaction it holds with that source entity and sequence number
    // without reading the direction or the destination of the PDU: the remote entity is then the one
    // of that transaction. Else it is the source of a PDU of a file sender and the destination of one
    // of a file receiver.
    U32 peer = 0;
    const bool held = CfBridge_TransactionPeer(channel, srcEid, seqNum, &peer);
    const EntityId byDirection = towardReceiver ? srcEid : destEid;
    return held ? peer : byDirection;
}

bool CfCfdpManager ::boundElsewhere(U8 channel, EntityId entity) {
    FW_ASSERT(channel < NumChannels, static_cast<FwAssertArgType>(channel));
    Fw::ParamValid valid;
    const CfChannelPeer peer = this->paramGet_ChannelPeers(valid)[channel];
    return (peer.get_bound() == Fw::Enabled::ENABLED) && (peer.get_entity() != entity);
}

bool CfCfdpManager ::isBound(U8 channel) {
    FW_ASSERT(channel < NumChannels, static_cast<FwAssertArgType>(channel));
    Fw::ParamValid valid;
    return this->paramGet_ChannelPeers(valid)[channel].get_bound() == Fw::Enabled::ENABLED;
}

bool CfCfdpManager ::admitSend(U8 channel, EntityId destEid) {
    const bool refused = this->boundElsewhere(channel, destEid);
    if (refused) {
        Fw::ParamValid valid;
        this->log_WARNING_LO_ChannelEntityMismatch(channel, this->paramGet_ChannelPeers(valid)[channel].get_entity(),
                                                   destEid);
    }
    return !refused;
}

bool CfCfdpManager ::admitCommand(FwOpcodeType opCode, U32 cmdSeq, U8 channelId) {
    if (!this->m_engineReady) {
        this->log_WARNING_LO_EngineNotReady(CfNotReadyRequest::COMMAND);
        this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::EXECUTION_ERROR);
        return false;
    }
    if (channelId >= NumChannels) {
        this->log_WARNING_LO_InvalidChannel(channelId, NumChannels);
        this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::VALIDATION_ERROR);
        return false;
    }
    return true;
}

void CfCfdpManager ::SendFile_cmdHandler(FwOpcodeType opCode,
                                         U32 cmdSeq,
                                         U8 channelId,
                                         EntityId destId,
                                         const Class& cfdpClass,
                                         const Keep& keep,
                                         U8 priority,
                                         const Fw::CmdStringArg& sourceFileName,
                                         const Fw::CmdStringArg& destFileName) {
    const EngineScope scope(*this);
    if (!this->admitCommand(opCode, cmdSeq, channelId)) {
        return;
    }
    Fw::CmdResponse::T response = Fw::CmdResponse::OK;
    U32 seqNum = 0;
    if (!this->admitSend(channelId, destId)) {
        this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::VALIDATION_ERROR);
        return;
    }
    if (!pathsFit(sourceFileName, destFileName)) {
        this->log_WARNING_LO_SendFileInitiateFail(sourceFileName);
        this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::VALIDATION_ERROR);
        return;
    }
    const I32 status = CfBridge_TxFile(channelId, sourceFileName.toChar(), destFileName.toChar(),
                                       cfdpClass == Class::CLASS_2, keep == Keep::KEEP, priority, destId, &seqNum);
    if (status == ENGINE_SUCCESS) {
        this->log_ACTIVITY_LO_TxFileQueued(sourceFileName, seqNum);
    } else {
        this->log_WARNING_LO_SendFileInitiateFail(sourceFileName);
        response = Fw::CmdResponse::EXECUTION_ERROR;
    }
    this->cmdResponse_out(opCode, cmdSeq, response);
}

void CfCfdpManager ::PlaybackDirectory_cmdHandler(FwOpcodeType opCode,
                                                  U32 cmdSeq,
                                                  U8 channelId,
                                                  EntityId destId,
                                                  const Class& cfdpClass,
                                                  const Keep& keep,
                                                  U8 priority,
                                                  const Fw::CmdStringArg& sourceDirectory,
                                                  const Fw::CmdStringArg& destDirectory) {
    const EngineScope scope(*this);
    if (!this->admitCommand(opCode, cmdSeq, channelId)) {
        return;
    }
    Fw::CmdResponse::T response = Fw::CmdResponse::OK;
    if (!this->admitSend(channelId, destId)) {
        this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::VALIDATION_ERROR);
        return;
    }
    if (!pathsFit(sourceDirectory, destDirectory)) {
        this->log_WARNING_LO_SendFileInitiateFail(sourceDirectory);
        this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::VALIDATION_ERROR);
        return;
    }
    const I32 status = CfBridge_PlaybackDir(channelId, sourceDirectory.toChar(), destDirectory.toChar(),
                                            cfdpClass == Class::CLASS_2, keep == Keep::KEEP, priority, destId);
    if (status == ENGINE_SUCCESS) {
        this->log_ACTIVITY_LO_PlaybackInitiated(sourceDirectory);
    } else {
        this->log_WARNING_LO_SendFileInitiateFail(sourceDirectory);
        response = Fw::CmdResponse::EXECUTION_ERROR;
    }
    this->cmdResponse_out(opCode, cmdSeq, response);
}

void CfCfdpManager ::PollDirectory_cmdHandler(FwOpcodeType opCode,
                                              U32 cmdSeq,
                                              U8 channelId,
                                              U8 pollId,
                                              EntityId destId,
                                              const Class& cfdpClass,
                                              U8 priority,
                                              U32 interval,
                                              const Fw::CmdStringArg& sourceDirectory,
                                              const Fw::CmdStringArg& destDirectory) {
    const EngineScope scope(*this);
    if (!this->admitCommand(opCode, cmdSeq, channelId)) {
        return;
    }
    Fw::CmdResponse::T response = Fw::CmdResponse::OK;
    if (pollId >= MaxPollingDirPerChan) {
        this->log_WARNING_LO_InvalidChannelPoll(pollId, MaxPollingDirPerChan);
        response = Fw::CmdResponse::VALIDATION_ERROR;
    } else if (interval == 0) {
        this->log_WARNING_LO_InvalidPollInterval(interval);
        response = Fw::CmdResponse::VALIDATION_ERROR;
    } else if (!this->admitSend(channelId, destId)) {
        response = Fw::CmdResponse::VALIDATION_ERROR;
    } else if (!pathsFit(sourceDirectory, destDirectory)) {
        this->log_WARNING_LO_SendFileInitiateFail(sourceDirectory);
        response = Fw::CmdResponse::VALIDATION_ERROR;
    } else {
        const bool started =
            CfBridge_PollStart(channelId, pollId, sourceDirectory.toChar(), destDirectory.toChar(),
                               cfdpClass == Class::CLASS_2, priority, destId, FW_MIN(interval, this->longestTime()));
        if (started) {
            this->log_ACTIVITY_LO_PollDirInitiated(sourceDirectory, pollId);
        } else {
            this->log_WARNING_LO_PollDirBusy(channelId, pollId);
            response = Fw::CmdResponse::EXECUTION_ERROR;
        }
    }
    this->cmdResponse_out(opCode, cmdSeq, response);
}

void CfCfdpManager ::StopPollDirectory_cmdHandler(FwOpcodeType opCode, U32 cmdSeq, U8 channelId, U8 pollId) {
    const EngineScope scope(*this);
    if (!this->admitCommand(opCode, cmdSeq, channelId)) {
        return;
    }
    Fw::CmdResponse::T response = Fw::CmdResponse::OK;
    if (pollId >= MaxPollingDirPerChan) {
        this->log_WARNING_LO_InvalidChannelPoll(pollId, MaxPollingDirPerChan);
        response = Fw::CmdResponse::VALIDATION_ERROR;
    } else {
        const bool stopped = CfBridge_PollStop(channelId, pollId);
        if (stopped) {
            this->log_ACTIVITY_LO_PollDirStopped(channelId, pollId);
        } else {
            // As CfdpManager: a sequence may stop a poll before it starts it
            this->log_WARNING_LO_PollDirNotActive(channelId, pollId);
        }
    }
    this->cmdResponse_out(opCode, cmdSeq, response);
}

void CfCfdpManager ::SetChannelFlow_cmdHandler(FwOpcodeType opCode, U32 cmdSeq, U8 channelId, const Flow& freeze) {
    const EngineScope scope(*this);
    if (!this->admitCommand(opCode, cmdSeq, channelId)) {
        return;
    }
    CfBridge_SetFrozen(channelId, freeze == Flow::FROZEN);
    this->log_ACTIVITY_LO_SetFlowState(channelId, freeze);
    this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
}

void CfCfdpManager ::transactionCommand(FwOpcodeType opCode,
                                        U32 cmdSeq,
                                        U8 channelId,
                                        TransactionSeq transactionSeq,
                                        EntityId entityId,
                                        CfBridge_Action action) {
    const EngineScope scope(*this);
    if (!this->admitCommand(opCode, cmdSeq, channelId)) {
        return;
    }
    Fw::CmdResponse::T response = Fw::CmdResponse::OK;
    if (CfBridge_TxnAction(channelId, transactionSeq, entityId, action)) {
        switch (action) {
            case CFBRIDGE_ACTION_SUSPEND:
                this->log_ACTIVITY_LO_TransactionSuspended(transactionSeq, entityId);
                break;
            case CFBRIDGE_ACTION_RESUME:
                this->log_ACTIVITY_LO_TransactionResumed(transactionSeq, entityId);
                break;
            case CFBRIDGE_ACTION_CANCEL:
                this->log_ACTIVITY_HI_TransactionCanceled(transactionSeq, entityId);
                break;
            case CFBRIDGE_ACTION_ABANDON:
                this->log_ACTIVITY_HI_TransactionAbandoned(transactionSeq, entityId);
                break;
            default:
                FW_ASSERT(0, static_cast<FwAssertArgType>(action));
                break;
        }
    } else {
        this->log_WARNING_LO_TransactionNotFound(transactionSeq, entityId);
        response = Fw::CmdResponse::EXECUTION_ERROR;
    }
    this->cmdResponse_out(opCode, cmdSeq, response);
}

void CfCfdpManager ::SuspendResumeTransaction_cmdHandler(FwOpcodeType opCode,
                                                         U32 cmdSeq,
                                                         U8 channelId,
                                                         TransactionSeq transactionSeq,
                                                         EntityId entityId,
                                                         const SuspendResume& action) {
    this->transactionCommand(opCode, cmdSeq, channelId, transactionSeq, entityId,
                             (action == SuspendResume::SUSPEND) ? CFBRIDGE_ACTION_SUSPEND : CFBRIDGE_ACTION_RESUME);
}

void CfCfdpManager ::CancelTransaction_cmdHandler(FwOpcodeType opCode,
                                                  U32 cmdSeq,
                                                  U8 channelId,
                                                  TransactionSeq transactionSeq,
                                                  EntityId entityId) {
    this->transactionCommand(opCode, cmdSeq, channelId, transactionSeq, entityId, CFBRIDGE_ACTION_CANCEL);
}

void CfCfdpManager ::AbandonTransaction_cmdHandler(FwOpcodeType opCode,
                                                   U32 cmdSeq,
                                                   U8 channelId,
                                                   TransactionSeq transactionSeq,
                                                   EntityId entityId) {
    this->transactionCommand(opCode, cmdSeq, channelId, transactionSeq, entityId, CFBRIDGE_ACTION_ABANDON);
}

void CfCfdpManager ::ResetCounters_cmdHandler(FwOpcodeType opCode, U32 cmdSeq, U8 channelId) {
    const EngineScope scope(*this);
    if (!this->m_engineReady) {
        this->log_WARNING_LO_EngineNotReady(CfNotReadyRequest::RESET_COUNTERS);
        this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::EXECUTION_ERROR);
        return;
    }
    if (channelId == ALL_CHANNELS) {
        for (U8 i = 0; i < NumChannels; i++) {
            CfBridge_ResetCounters(i);
        }
    } else if (channelId < NumChannels) {
        CfBridge_ResetCounters(channelId);
    } else {
        // CfdpManager reports NumChannels - 1 from this command and NumChannels from the others
        this->log_WARNING_LO_InvalidChannel(channelId, NumChannels - 1);
        this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::VALIDATION_ERROR);
        return;
    }
    this->log_ACTIVITY_HI_ResetCounters(channelId);
    this->writeTelemetry();
    this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
}

// ----------------------------------------------------------------------
// Parameters and telemetry
// ----------------------------------------------------------------------

void CfCfdpManager ::parametersLoaded() {
    // At once, not at the next cycle: a send commanded before the first cycle carries the local entity ID
    const EngineScope scope(*this);
    this->m_paramsLoaded = true;
    if (this->m_engineReady) {
        this->writeEngineConfig(false);
    } else {
        this->m_paramsDirty = true;
    }
}

void CfCfdpManager ::parameterUpdated(FwPrmIdType id) {
    Fw::ParamValid valid;
    switch (id) {
        case PARAMID_LOCALEID:
            this->tlmWrite_PRM_LOCAL_EID(this->paramGet_LocalEid(valid));
            break;
        case PARAMID_OUTGOINGFILECHUNKSIZE:
            this->tlmWrite_PRM_OUTGOING_FILE_CHUNK_SIZE(this->paramGet_OutgoingFileChunkSize(valid));
            break;
        case PARAMID_RXCRCCALCBYTESPERCYCLE:
            this->tlmWrite_PRM_RX_CRC_CALC_BYTES_PER_CYCLE(this->paramGet_RxCrcCalcBytesPerCycle(valid));
            break;
        case PARAMID_POSTINACTIVITYSENDRETRIES:
            this->tlmWrite_PRM_POST_INACTIVITY_SEND_RETRIES(this->paramGet_PostInactivitySendRetries(valid));
            break;
        case PARAMID_FILEINDEFAULTCHANNEL:
            this->tlmWrite_PRM_FILE_IN_DEFAULT_CHANNEL(this->paramGet_FileInDefaultChannel(valid));
            break;
        case PARAMID_FILEINDEFAULTDESTENTITYID:
            this->tlmWrite_PRM_FILE_IN_DEFAULT_DEST_ENTITY_ID(this->paramGet_FileInDefaultDestEntityId(valid));
            break;
        case PARAMID_FILEINDEFAULTCLASS:
            this->tlmWrite_PRM_FILE_IN_DEFAULT_CLASS(this->paramGet_FileInDefaultClass(valid));
            break;
        case PARAMID_FILEINDEFAULTKEEP:
            this->tlmWrite_PRM_FILE_IN_DEFAULT_KEEP(this->paramGet_FileInDefaultKeep(valid));
            break;
        case PARAMID_FILEINDEFAULTPRIORITY:
            this->tlmWrite_PRM_FILE_IN_DEFAULT_PRIORITY(this->paramGet_FileInDefaultPriority(valid));
            break;
        case PARAMID_CHANNELCONFIG:
            this->tlmWrite_PRM_CHANNEL_CONFIG(this->paramGet_ChannelConfig(valid));
            break;
        case PARAMID_CHANNELPEERS:
            // The telemetry dictionary is CfdpManager's, which has no channel for it; the wrapper reads the
            // parameter at each send and each received PDU
            break;
        default:
            FW_ASSERT(0, static_cast<FwAssertArgType>(id));
            break;
    }
    // Runs on the thread that sets the parameter; the engine is written on the component
    // thread at the start of the next cycle
    this->m_paramsDirty = true;
}

U32 CfCfdpManager ::longestTime() const {
    FW_ASSERT(this->m_ticksPerSecond > 0);
    return std::numeric_limits<U32>::max() / this->m_ticksPerSecond;
}

void CfCfdpManager ::reportUnsupported(U8 channel, CfUnsupportedConfig::T field, bool offending) {
    if (!this->m_paramsLoaded) {
        // configure() before loadParameters(): nothing to report on values that are not the deployment's
        return;
    }
    FW_ASSERT(channel < NumChannels, static_cast<FwAssertArgType>(channel));
    const U32 bit = static_cast<U32>(1) << static_cast<U32>(field);
    if (!offending) {
        this->m_unsupported[channel] &= ~bit;
    } else if ((this->m_unsupported[channel] & bit) == 0) {
        this->m_unsupported[channel] |= bit;
        this->log_WARNING_HI_ConfigUnsupported(channel, field);
    } else {
        // already reported
    }
}

void CfCfdpManager ::writeEngineConfig(bool initialize) {
    Fw::ParamValid valid;
    CfBridge_EngineConfig engineConfig;
    CfBridge_ChannelConfig channelConfigs[NumChannels];
    const ChannelArrayParams channels = this->paramGet_ChannelConfig(valid);

    // The engine has one temporary and one failed-poll directory: those of channel 0
    Fw::String tmpDir = channels[0].get_tmp_dir();
    const Fw::String failDir = channels[0].get_fail_dir();
    const bool tmpDirTooLong = tmpDir.length() > (LONGEST_PATH_LENGTH + 1 - TEMP_NAME_SUFFIX_SIZE);
    // An empty one would put the temporary files in the root directory
    const bool tmpDirUnusable = tmpDirTooLong || (tmpDir.length() == 0);
    if (tmpDirUnusable) {
        tmpDir = DEFAULT_TMP_DIR;
    }

    engineConfig.ticksPerSecond = this->m_ticksPerSecond;
    engineConfig.localEid = this->paramGet_LocalEid(valid);
    // Zero would send File Data PDUs without data, or never finish a checksum
    const U32 chunkSize = this->paramGet_OutgoingFileChunkSize(valid);
    const U32 maxChunkSize = MaxPduSize;
    engineConfig.outgoingFileChunkSize =
        static_cast<U16>((chunkSize == 0) ? 1 : ((chunkSize > maxChunkSize) ? maxChunkSize : chunkSize));
    const U32 crcBytes = this->paramGet_RxCrcCalcBytesPerCycle(valid);
    const U32 defaultCrcBytes = R2CrcChunkSize;
    // One cycle checksums at most MAX_RX_CRC_BYTES_PER_CYCLE octets while it holds the engine
    engineConfig.rxCrcCalcBytesPerCycle =
        (crcBytes == 0) ? defaultCrcBytes
                        : ((crcBytes > MAX_RX_CRC_BYTES_PER_CYCLE) ? MAX_RX_CRC_BYTES_PER_CYCLE : crcBytes);
    engineConfig.tmpDir = tmpDir.toChar();
    engineConfig.failDir = failDir.toChar();

    this->reportUnsupported(0, CfUnsupportedConfig::POST_INACTIVITY_SEND_RETRIES,
                            this->paramGet_PostInactivitySendRetries(valid) != DEFAULT_POST_INACTIVITY_SEND_RETRIES);

    Fw::String moveDirs[NumChannels];
    for (U8 i = 0; i < NumChannels; i++) {
        const ChannelParams& channel = channels[i];
        moveDirs[i] = channel.get_move_dir();
        // The engine holds a timer as a 32-bit count of cycles: a longer time is limited to what that
        // count holds. It holds a finished transaction for twice the ACK timer, so that timer has half.
        channelConfigs[i].ackTimerSec = FW_MIN(channel.get_ack_timer(), this->longestTime() / 2);
        channelConfigs[i].inactivityTimerSec = FW_MIN(channel.get_inactivity_timer(), this->longestTime());
        channelConfigs[i].ackLimit = channel.get_ack_limit();
        channelConfigs[i].maxOutgoingPdusPerCycle = channel.get_max_outgoing_pdus_per_cycle();
        channelConfigs[i].moveDir = moveDirs[i].toChar();

        this->reportUnsupported(i, CfUnsupportedConfig::TMP_DIR,
                                (channel.get_tmp_dir() != channels[0].get_tmp_dir()) || ((i == 0) && tmpDirUnusable));
        this->reportUnsupported(i, CfUnsupportedConfig::FAIL_DIR, channel.get_fail_dir() != failDir);
        this->reportUnsupported(i, CfUnsupportedConfig::NACK_LIMIT,
                                channel.get_nack_limit() != channel.get_ack_limit());
        this->reportUnsupported(i, CfUnsupportedConfig::DEQUEUE_ENABLED,
                                channel.get_dequeue_enabled() != Fw::Enabled::ENABLED);
    }

    if (initialize) {
        const I32 status = CfBridge_InitEngine(&engineConfig, channelConfigs);
        this->m_engineReady = (status == ENGINE_SUCCESS);
        if (!this->m_engineReady) {
            this->log_WARNING_HI_EngineInitFailed(status);
        }
        this->m_paramsDirty = false;
    } else {
        // tmp_dir waits until no reception is active; try again next cycle
        if (!CfBridge_SetConfig(&engineConfig, channelConfigs)) {
            this->m_paramsDirty = true;
        }
    }
}

void CfCfdpManager ::writeTelemetry() {
    // Reads the engine: called inside an EngineScope
    FW_ASSERT(s_instance == this);
    ChannelTelemetryArray telemetry;
    for (U8 i = 0; i < NumChannels; i++) {
        CfBridge_ChannelStats stats;
        CfBridge_GetChannelStats(i, &stats);
        ChannelTelemetry& channel = telemetry[i];
        channel.set_recvErrors(stats.recvErrors);
        channel.set_recvDropped(stats.recvDropped);
        channel.set_recvSpurious(stats.recvSpurious);
        channel.set_recvFileDataBytes(stats.recvFileDataBytes);
        channel.set_recvNakSegmentRequests(stats.recvNakSegmentRequests);
        channel.set_recvPdu(stats.recvPdu);
        channel.set_recvEofCanceled(stats.recvEofCanceled);
        channel.set_sentNakSegmentRequests(stats.sentNakSegmentRequests);
        channel.set_sentFileDataBytes(stats.sentFileDataBytes);
        channel.set_sentPdu(stats.sentPdu);
        channel.set_sentEofCanceled(stats.sentEofCanceled);
        channel.set_faultAckLimit(stats.faultAckLimit);
        // The engine bounds NAK rounds with ack_limit and counts their exhaustion there
        channel.set_faultNakLimit(0);
        channel.set_faultInactivityTimer(stats.faultInactivityTimer);
        channel.set_faultCrcMismatch(stats.faultCrcMismatch);
        channel.set_faultFileSizeMismatch(stats.faultFileSizeMismatch);
        channel.set_faultFileOpen(stats.faultFileOpen);
        channel.set_faultFileRead(stats.faultFileRead);
        channel.set_faultFileWrite(stats.faultFileWrite);
        channel.set_faultFileSeek(stats.faultFileSeek);
        channel.set_faultFileRename(stats.faultFileRename);
        channel.set_faultDirectoryRead(stats.faultDirectoryRead);
        channel.set_faultRxEofError(stats.faultRxEofError);
        channel.set_faultTxEofError(stats.faultTxEofError);
        channel.set_queueFree(stats.queueFree);
        channel.set_queueTxActive(stats.queueTxActive);
        channel.set_queueTxWaiting(stats.queueTxWaiting);
        channel.set_queueRx(stats.queueRx);
        channel.set_queueHistory(stats.queueHistory);
        channel.set_playbackCounter(stats.playbackCounter);
        channel.set_pollCounter(stats.pollCounter);
    }
    this->tlmWrite_ChannelTelemetry(telemetry);
}

// ----------------------------------------------------------------------
// fileIn
// ----------------------------------------------------------------------

bool CfCfdpManager ::takeFileInRequest(FileInRequest& request) {
    FwSizeType actualSize = 0;
    FwQueuePriorityType queuePriority = 0;
    // The queue carries octets; FileInRequest is trivially copyable (CfCfdpManager.hpp)
    const Os::Queue::Status status =
        this->m_fileInQueue.receive(reinterpret_cast<U8*>(&request), static_cast<FwSizeType>(sizeof(request)),
                                    Os::Queue::BlockingType::NONBLOCKING, actualSize, queuePriority);
    // The size term is defensive: fileIn_handler queues whole requests
    return (status == Os::Queue::Status::OP_OK) && (actualSize == sizeof(request));
}

void CfCfdpManager ::drainFileInQueue() {
    // The depth bounds the loop
    for (FwSizeType drained = 0; drained < this->m_fileInQueueDepth; drained++) {
        FileInRequest request;
        if (!this->takeFileInRequest(request)) {
            break;
        }
        request.sourceFileName[sizeof(request.sourceFileName) - 1] = 0;
        request.destFileName[sizeof(request.destFileName) - 1] = 0;

        Fw::ParamValid valid;
        const U8 channel = this->paramGet_FileInDefaultChannel(valid);
        const EntityId destEid = this->paramGet_FileInDefaultDestEntityId(valid);
        const Class cfdpClass = this->paramGet_FileInDefaultClass(valid);
        const Keep keep = this->paramGet_FileInDefaultKeep(valid);
        const U8 priority = this->paramGet_FileInDefaultPriority(valid);

        // A free record always exists when the engine accepts: it accepts at most
        // MaxCommandedPlaybackFilesPerChan commanded sends per channel
        FileInTransaction* record = nullptr;
        for (FwSizeType i = 0; (i < NUM_FILE_IN_TRANSACTIONS) && (record == nullptr); i++) {
            if (!this->m_fileInTransactions[i].active) {
                record = &this->m_fileInTransactions[i];
            }
        }

        bool started = false;
        bool invalid = false;
        if (channel >= NumChannels) {
            this->log_WARNING_LO_InvalidChannel(channel, NumChannels);
            invalid = true;
        } else if (!this->admitSend(channel, destEid)) {
            invalid = true;
        } else if (record != nullptr) {
            U32 seqNum = 0;
            const I32 txStatus =
                CfBridge_TxFile(channel, request.sourceFileName, request.destFileName, cfdpClass == Class::CLASS_2,
                                keep == Keep::KEEP, priority, destEid, &seqNum);
            if (txStatus == ENGINE_SUCCESS) {
                record->active = true;
                record->channel = channel;
                record->seqNum = seqNum;
                // As for a command: the ground needs the sequence number to control the transfer
                this->log_ACTIVITY_LO_TxFileQueued(printable(request.sourceFileName), seqNum);
                started = true;
            }
        } else {
            // no record: refuse
        }

        if (!started) {
            // The caller was told the request was accepted; report that it did not start
            this->log_WARNING_LO_SendFileInitiateFail(printable(request.sourceFileName));
            this->reportFileDone(invalid ? Svc::SendFileStatus::STATUS_INVALID : Svc::SendFileStatus::STATUS_ERROR);
        }
    }
}

void CfCfdpManager ::reportFileDone(Svc::SendFileStatus::T status) {
    Svc::SendFileResponse response;
    response.set_status(status);
    response.set_context(0);
    if (this->isConnected_fileDoneOut_OutputPort(0)) {
        this->fileDoneOut_out(0, response);
    }
}

void CfCfdpManager ::failFileInRequests() {
    FW_ASSERT(!this->m_engineReady);
    // The engine is closed: no accepted request can still be served, and its caller is told so
    for (FwSizeType drained = 0; drained < this->m_fileInQueueDepth; drained++) {
        FileInRequest request;
        if (!this->takeFileInRequest(request)) {
            break;
        }
        this->reportFileDone(Svc::SendFileStatus::STATUS_ERROR);
    }
    for (FwSizeType i = 0; i < NUM_FILE_IN_TRANSACTIONS; i++) {
        if (this->m_fileInTransactions[i].active) {
            this->m_fileInTransactions[i].active = false;
            this->reportFileDone(Svc::SendFileStatus::STATUS_ERROR);
        }
    }
}

// ----------------------------------------------------------------------
// Transfer results
// ----------------------------------------------------------------------

void CfCfdpManager ::reportTransferEnd(const CfBridge_TxnInfo& info, bool success, U8 conditionCode, U32 fileSize) {
    // the entity ID the engine holds, which received the PDUs of a reception
    const EntityId localEid = CfBridge_LocalEid();
    const Class cfdpClass = info.isClass2 ? Class::CLASS_2 : Class::CLASS_1;
    const Fw::String srcFile = printable(info.srcFile);
    const Fw::String dstFile = printable(info.dstFile);

    if (info.isTx) {
        if (success) {
            this->log_ACTIVITY_HI_TxFileTransferCompleted(cfdpClass, info.seqNum, info.srcEid, srcFile, info.peerEid,
                                                          dstFile, fileSize);
        } else {
            this->log_WARNING_LO_TxFileTransferFailed(cfdpClass, info.seqNum, info.srcEid, srcFile, info.peerEid,
                                                      dstFile, conditionCode);
        }
        for (FwSizeType i = 0; i < NUM_FILE_IN_TRANSACTIONS; i++) {
            FileInTransaction& record = this->m_fileInTransactions[i];
            // the sequence numbers of an instance are not per channel: the channel is compared defensively
            if (record.active && (record.channel == info.channel) && (record.seqNum == info.seqNum)) {
                record.active = false;
                this->reportFileDone(success ? Svc::SendFileStatus::STATUS_OK : Svc::SendFileStatus::STATUS_ERROR);
            }
        }
    } else if (success) {
        this->log_ACTIVITY_HI_RxFileTransferCompleted(cfdpClass, info.seqNum, info.srcEid, srcFile, localEid, dstFile,
                                                      fileSize);
    } else {
        this->log_WARNING_LO_RxFileTransferFailed(cfdpClass, info.seqNum, info.srcEid, srcFile, localEid, dstFile,
                                                  conditionCode);
    }
}

void CfCfdpManager ::stopSendsToOtherEntities() {
    Fw::ParamValid valid;
    const CfChannelPeers peers = this->paramGet_ChannelPeers(valid);
    for (U8 channel = 0; channel < NumChannels; channel++) {
        if (peers[channel].get_bound() != Fw::Enabled::ENABLED) {
            continue;
        }
        const EntityId entity = peers[channel].get_entity();
        U32 destEid = 0;
        // Each pass stops one poll, playback or waiting send for good, so the passes end; the bound is
        // every one a channel can hold
        bool stopped = true;
        for (U32 i = 0; (i < MAX_SENDS_TO_STOP) && stopped; i++) {
            stopped = CfBridge_StopSendToOther(channel, entity, &destEid);
            if (stopped) {
                this->log_WARNING_LO_ChannelEntityMismatch(channel, entity, destEid);
            }
        }
    }
}

void CfCfdpManager ::shimEot(const CfBridge_Eot& eot) {
    bool success = (eot.status == 0);
    // As CfdpManager: the status of the engine, which is a CFDP condition code up to 15 and a status of
    // the engine's own from 16
    U8 conditionCode = static_cast<U8>(eot.status);
    if (eot.abandoned && success) {
        // An abandoned transaction did not complete, whatever its status was
        success = false;
        conditionCode = CONDITION_CANCEL_REQUEST_RECEIVED;
    }
    this->reportTransferEnd(eot.txn, success, conditionCode, eot.fileSize);
}

void CfCfdpManager ::shimSetupFailed(const CfBridge_TxnInfo& info, bool canceled) {
    this->reportTransferEnd(info, false, canceled ? CONDITION_CANCEL_REQUEST_RECEIVED : CONDITION_FILESTORE_REJECTION,
                            0);
}

void* CfCfdpManager ::shimStorage() {
    return this->m_storage;
}

void CfCfdpManager ::shimEvent(U16 eventId, U16 eventType, const char* spec, va_list args) {
    FW_ASSERT(spec != nullptr);
    this->m_engineEventCount++;
    if (this->m_engineEventCount > EngineEventsPerCycle) {
        return;
    }
    // An event of the engine sources EngineEventDispatch.cpp was generated from, raised with the text
    // read there, is raised as its typed event. The text tells the types of the arguments, so one that
    // differs is not read that way.
    const char* const known = engineEventSpec(eventId);
    if ((known != nullptr) && (::strncmp(known, spec, EngineEventArgs::MAX_SPEC_SIZE) == 0)) {
        EngineEventArgs typed;
        va_list copy;
        va_copy(copy, args);
        const bool parsed = typed.parse(spec, copy);
        va_end(copy);
        // Defensive: tools/gen_engine_events.py accepts only texts that parse() reads
        if (parsed) {
            this->logEngineEvent(eventId, typed);
            return;
        }
    }
    // Any other event is forwarded as text. A text longer than CFCFDP_EVENT_TEXT_SIZE is cut. File names
    // in it come from the remote entity.
    char buffer[CFCFDP_EVENT_TEXT_SIZE];
    Fw::ExternalString text(buffer, sizeof(buffer));
    (void)text.vformat(spec, args);
    const Fw::String message = printable(text.toChar());
    if (eventType == SHIM_EVENT_DEBUG) {
        this->log_DIAGNOSTIC_EngineDebug(eventId, message);
    } else if (eventType == SHIM_EVENT_INFORMATION) {
        this->log_ACTIVITY_LO_EngineInfo(eventId, message);
    } else {
        this->log_WARNING_LO_EngineError(eventId, message);
    }
}

// ----------------------------------------------------------------------
// Outgoing PDU buffers
// ----------------------------------------------------------------------

U8* CfCfdpManager ::shimTxBufferGet(U8 channel, FwSizeType size) {
    FW_ASSERT(channel < NumChannels, static_cast<FwAssertArgType>(channel));
    FW_ASSERT(!this->m_txBufferHeld);
    const FwSizeType total = size + sizeof(FwPacketDescriptorType);
    Fw::Buffer buffer = this->bufferAllocate_out(channel, total);
    if ((buffer.getData() == nullptr) || (buffer.getSize() < total)) {
        if (buffer.getData() != nullptr) {
            this->bufferDeallocate_out(channel, buffer);
        }
        this->log_WARNING_LO_BuffersExhausted();
        return nullptr;
    }
    this->log_WARNING_LO_BuffersExhausted_ThrottleClear();
    this->m_txBuffer = buffer;
    this->m_txBufferHeld = true;
    this->m_txChannel = channel;
    return &buffer.getData()[sizeof(FwPacketDescriptorType)];
}

void CfCfdpManager ::shimTxBufferSend(U8 channel, FwSizeType size) {
    FW_ASSERT(this->m_txBufferHeld);
    FW_ASSERT(channel == this->m_txChannel, static_cast<FwAssertArgType>(channel));
    const FwSizeType total = size + sizeof(FwPacketDescriptorType);
    FW_ASSERT(total <= this->m_txBuffer.getSize(), static_cast<FwAssertArgType>(total));

    // The framer expects the FW_PACKET_FILE descriptor before the PDU, serialized in the width of its type:
    // shimTxBufferGet placed the PDU after that many octets
    const FwPacketDescriptorType descriptor = static_cast<FwPacketDescriptorType>(Fw::ComPacketType::FW_PACKET_FILE);
    const Fw::SerializeStatus status = this->m_txBuffer.getSerializer().serializeFrom(descriptor);
    FW_ASSERT(status == Fw::FW_SERIALIZE_OK, static_cast<FwAssertArgType>(status));
    this->m_txBuffer.setSize(total);
    this->m_txBufferHeld = false;
    this->dataOut_out(channel, this->m_txBuffer);
}

void CfCfdpManager ::shimTxBufferRelease() {
    if (this->m_txBufferHeld) {
        this->m_txBufferHeld = false;
        this->bufferDeallocate_out(this->m_txChannel, this->m_txBuffer);
    }
}

// ----------------------------------------------------------------------
// Receive policy
// ----------------------------------------------------------------------

bool CfCfdpManager ::resolveRxDestination(U8 channel, Fw::StringBase& path, RxDestPathRejectReason& reason) {
    FW_ASSERT(channel < NumChannels, static_cast<FwAssertArgType>(channel));
    Fw::ParamValid valid;
    const ChannelArrayParams channels = this->paramGet_ChannelConfig(valid);
    const Fw::String rxDir = channels[channel].get_rx_dir();
    if (rxDir.length() == 0) {
        // No receive directory configured: the path is accepted as received
        return true;
    }
    char root[Os::FilePathUtils::MAX_PATH_LENGTH];
    const Os::FilePathUtils::Status rootStatus =
        Os::FilePathUtils::resolveDirectoryFromCwd(rxDir.toChar(), root, sizeof(root));
    if (rootStatus != Os::FilePathUtils::VALID) {
        reason = RxDestPathRejectReason::RX_DIR_UNRESOLVABLE;
        return false;
    }
    // Relative paths land inside the receive directory; ".." is collapsed textually
    char resolved[Os::FilePathUtils::MAX_PATH_LENGTH];
    const Os::FilePathUtils::Status pathStatus =
        Os::FilePathUtils::resolvePath(path.toChar(), root, resolved, sizeof(resolved));
    if (pathStatus != Os::FilePathUtils::VALID) {
        reason = RxDestPathRejectReason::PATH_UNRESOLVABLE;
        return false;
    }
    if (Os::FilePathUtils::checkContainment(resolved, root) != Os::FilePathUtils::VALID) {
        reason = RxDestPathRejectReason::OUTSIDE_RX_DIR;
        return false;
    }
    if (Fw::StringUtils::string_length(resolved, sizeof(resolved)) >= MaxFilePathSize) {
        reason = RxDestPathRejectReason::TOO_LONG;
        return false;
    }
    path = resolved;
    return true;
}

void CfCfdpManager ::applyMetadataPolicy(const CfBridge_RxResult& result) {
    const CfBridge_TxnInfo& info = result.txn;
    Fw::String destination(info.dstFile);
    RxDestPathRejectReason reason = RxDestPathRejectReason::OUTSIDE_RX_DIR;
    const U32 limit = rxFileSizeLimit(MaxRxFileSize);

    if (!this->resolveRxDestination(info.channel, destination, reason)) {
        Fw::ParamValid valid;
        const ChannelArrayParams channels = this->paramGet_ChannelConfig(valid);
        this->log_WARNING_HI_RxDestPathRejected(info.channel, info.srcEid, info.seqNum, printable(info.dstFile),
                                                channels[info.channel].get_rx_dir(), reason);
        CfBridge_RejectRx(info.channel, info.srcEid, info.seqNum, false);
    } else if (result.fileSize > limit) {
        this->log_WARNING_LO_RxFileTooLarge(info.channel, info.srcEid, info.seqNum, result.fileSize, limit);
        CfBridge_RejectRx(info.channel, info.srcEid, info.seqNum, true);
    } else if (this->rxReceivedPast(info, result.fileSize)) {
        // As CfdpManager: File Data that arrived before the Metadata PDU ended past the size it declares.
        // The engine would checksum the declared size only and store the whole temporary file.
        CfBridge_RejectRx(info.channel, info.srcEid, info.seqNum, true);
    } else {
        // The engine moves the file to the resolved path
        CfBridge_SetRxDestination(info.channel, info.srcEid, info.seqNum, destination.toChar());
    }
}

// ----------------------------------------------------------------------
// Files of the engine
// ----------------------------------------------------------------------

CfCfdpManager::FileSlot* CfCfdpManager ::fileSlot(U32 id) {
    // An ID is the slot index plus one
    if ((id == 0) || (id > FW_NUM_ARRAY_ELEMENTS(this->m_files)) || !this->m_files[id - 1].used) {
        return nullptr;
    }
    return &this->m_files[id - 1];
}

CfCfdpManager::DirectorySlot* CfCfdpManager ::directorySlot(U32 id) {
    if ((id == 0) || (id > FW_NUM_ARRAY_ELEMENTS(this->m_directories)) || !this->m_directories[id - 1].used) {
        return nullptr;
    }
    return &this->m_directories[id - 1];
}

bool CfCfdpManager ::reopen(FileSlot& slot, bool writing) {
    // Os::File opens for reading or for writing, and the engine reads back what it received
    slot.file.close();
    Os::File::Status status = slot.file.open(slot.path, writing ? Os::File::OPEN_WRITE : Os::File::OPEN_READ);
    if (status == Os::File::OP_OK) {
        status = slot.file.seek(static_cast<FwSignedSizeType>(slot.position), Os::File::SeekType::ABSOLUTE);
    }
    if (status == Os::File::OP_OK) {
        slot.writing = writing;
    } else {
        // Not left open at another offset than the one recorded: the next use fails. Defensive: the
        // engine ends a transfer at the first file call that fails, so no unit test decides the two
        // branches apart from the status returned.
        slot.file.close();
    }
    return status == Os::File::OP_OK;
}

bool CfCfdpManager ::rxReceivedPast(const CfBridge_TxnInfo& info, U32 declaredSize) {
    char name[MaxFilePathSize];
    CfBridge_RxTempName(info.channel, info.srcEid, info.seqNum, name);
    bool past = false;
    for (U32 i = 0; i < FW_NUM_ARRAY_ELEMENTS(this->m_files); i++) {
        FileSlot& slot = this->m_files[i];
        if (slot.used && slot.limited && (::strncmp(slot.path, name, sizeof(name)) == 0)) {
            FwSizeType size = 0;
            // a file whose size cannot be read is taken as past the declared size; defensive, the file
            // is open and no unit test makes its size unreadable
            past = (slot.file.size(size) != Os::File::OP_OK) || (size > declaredSize);
        }
    }
    return past;
}

U32 CfCfdpManager ::rxPositionLimit(const FileSlot& slot) const {
    // As CfdpManager: File Data ends within the size the Metadata PDU declared once it has arrived, and
    // within the receive limit before. Without this one File Data PDU of a few octets at a large offset
    // would grow the temporary file to the receive limit.
    U32 limit = rxFileSizeLimit(MaxRxFileSize);
    U32 declared = 0;
    const bool isDeclared = CfBridge_RxDeclaredSize(slot.path, &declared);
    if (isDeclared && (declared < limit)) {
        limit = declared;
    }
    return limit;
}

I32 CfCfdpManager ::shimFileOpen(U32& id, const char* path, bool create, bool readOnly) {
    FW_ASSERT(path != nullptr);
    FileSlot* slot = nullptr;
    U32 index = 0;
    for (U32 i = 0; (i < FW_NUM_ARRAY_ELEMENTS(this->m_files)) && (slot == nullptr); i++) {
        if (!this->m_files[i].used) {
            slot = &this->m_files[i];
            index = i;
        }
    }
    // The length term is defensive: the engine holds no path longer than a slot does
    if ((slot == nullptr) || (Fw::StringUtils::string_length(path, sizeof(slot->path)) >= sizeof(slot->path))) {
        return SHIM_ERROR;
    }
    if (!fitsOsPath(path)) {
        return SHIM_ERROR;
    }
    if (readOnly && (Os::FileSystem::getPathType(path) != Os::FileSystem::PathType::FILE)) {
        // A directory can be opened for reading and has no usable size
        return SHIM_ERROR;
    }
    const Os::File::Status status =
        readOnly ? slot->file.open(path, Os::File::OPEN_READ)
                 : slot->file.open(path, create ? Os::File::OPEN_CREATE : Os::File::OPEN_WRITE, Os::File::OVERWRITE);
    if (status != Os::File::OP_OK) {
        return SHIM_ERROR;
    }
    slot->used = true;
    slot->readOnly = readOnly;
    slot->writing = !readOnly;
    // The engine creates only the temporary file of a reception
    slot->limited = create;
    slot->position = 0;
    copyString(slot->path, path, sizeof(slot->path));
    id = index + 1;
    return SHIM_SUCCESS;
}

I32 CfCfdpManager ::shimFileClose(U32 id) {
    FileSlot* const slot = this->fileSlot(id);
    if (slot == nullptr) {
        return SHIM_ERROR;
    }
    slot->file.close();
    slot->used = false;
    slot->path[0] = 0;
    return SHIM_SUCCESS;
}

I32 CfCfdpManager ::shimFileRead(U32 id, U8* buffer, FwSizeType size) {
    FW_ASSERT(buffer != nullptr);
    FileSlot* const slot = this->fileSlot(id);
    // The size term is defensive: the engine reads no more than a PDU or a checksum chunk
    if ((slot == nullptr) || (size > MAX_ENGINE_FILE_SIZE)) {
        return SHIM_ERROR;
    }
    if (slot->writing && !this->reopen(*slot, false)) {
        return SHIM_ERROR;
    }
    FwSizeType actual = size;
    const Os::File::Status status = slot->file.read(buffer, actual, Os::File::WaitType::WAIT);
    if (status != Os::File::OP_OK) {
        return SHIM_ERROR;
    }
    slot->position += static_cast<U32>(actual);
    return static_cast<I32>(actual);
}

I32 CfCfdpManager ::shimFileWrite(U32 id, const U8* buffer, FwSizeType size) {
    FW_ASSERT(buffer != nullptr);
    FileSlot* const slot = this->fileSlot(id);
    // The readOnly and size terms are defensive: the engine writes to the files it opened for writing,
    // and no more than a PDU
    if ((slot == nullptr) || slot->readOnly || (size > MAX_ENGINE_FILE_SIZE)) {
        return SHIM_ERROR;
    }
    if (slot->limited && ((static_cast<U64>(slot->position) + size) > this->rxPositionLimit(*slot))) {
        // A reception may not grow its temporary file past the receive limit, nor past its declared size
        // As CfdpManager for either bound: file size error
        CfBridge_RxPastSizeBound(slot->path);
        return SHIM_ERROR;
    }
    if (!slot->writing && !this->reopen(*slot, true)) {
        return SHIM_ERROR;
    }
    FwSizeType actual = size;
    const Os::File::Status status = slot->file.write(buffer, actual, Os::File::WaitType::WAIT);
    if (status != Os::File::OP_OK) {
        return SHIM_ERROR;
    }
    slot->position += static_cast<U32>(actual);
    return static_cast<I32>(actual);
}

I32 CfCfdpManager ::shimFileSeek(U32 id, I32 offset, U32 whence) {
    FileSlot* const slot = this->fileSlot(id);
    if (slot == nullptr) {
        return SHIM_ERROR;
    }
    U64 target = 0;
    if (whence == SHIM_SEEK_SET) {
        if (offset < 0) {
            // an offset of 2^31 or more of a File Data PDU: past the receive limit
            if (slot->limited) {
                CfBridge_RxPastSizeBound(slot->path);
            }
            return SHIM_ERROR;
        }
        target = static_cast<U64>(offset);
    } else if ((whence == SHIM_SEEK_END) && (offset == 0)) {
        FwSizeType fileSize = 0;
        if (slot->file.size(fileSize) != Os::File::OP_OK) {
            return SHIM_ERROR;
        }
        if (fileSize > MAX_ENGINE_FILE_SIZE) {
            // The engine measures a source file this way before sending it
            CfBridge_TxnInfo info{};
            const bool pending = CfBridge_CurrentPendingSend(&info);
            // readOnly is defensive: the engine measures no file it writes while a send is being set up
            if (slot->readOnly && pending) {
                this->log_WARNING_HI_TxFileTooLarge(info.isClass2 ? Class::CLASS_2 : Class::CLASS_1, info.srcEid,
                                                    info.seqNum, printable(slot->path), fileSize, MAX_ENGINE_FILE_SIZE);
            }
            return SHIM_ERROR;
        }
        target = fileSize;
    } else {
        // the engine seeks to an offset from the start and to the end, and no other way
        return SHIM_ERROR;
    }
    const U64 limit = slot->limited ? this->rxPositionLimit(*slot) : MAX_ENGINE_FILE_SIZE;
    if (target > limit) {
        if (slot->limited) {
            CfBridge_RxPastSizeBound(slot->path);
        }
        return SHIM_ERROR;
    }
    if (slot->file.seek(static_cast<FwSignedSizeType>(target), Os::File::SeekType::ABSOLUTE) != Os::File::OP_OK) {
        return SHIM_ERROR;
    }
    slot->position = static_cast<U32>(target);
    return static_cast<I32>(target);
}

I32 CfCfdpManager ::shimFileIsOpen(const char* path) {
    FW_ASSERT(path != nullptr);
    // OS_FileOpenCheck: success means the file is open
    for (FwSizeType i = 0; i < FW_NUM_ARRAY_ELEMENTS(this->m_files); i++) {
        const FileSlot& slot = this->m_files[i];
        if (slot.used && (::strncmp(slot.path, path, sizeof(slot.path)) == 0)) {
            return SHIM_SUCCESS;
        }
    }
    return SHIM_ERROR;
}

I32 CfCfdpManager ::shimFileRemove(const char* path) {
    FW_ASSERT(path != nullptr);
    if (!fitsOsPath(path)) {
        return SHIM_ERROR;
    }
    CfBridge_TxnInfo info{};
    const bool isReception = CfBridge_FindRxByTempName(path, &info);
    if (isReception) {
        Fw::ParamValid valid;
        const ChannelArrayParams channels = this->paramGet_ChannelConfig(valid);
        if (channels[info.channel].get_rx_keep_incomplete() == Keep::KEEP) {
            // A reception abandoned after its file was stored has no temporary file left to keep
            if (Os::FileSystem::exists(path)) {
                this->log_ACTIVITY_LO_RxIncompleteFileKept(info.channel, Fw::String(path));
            }
            return SHIM_SUCCESS;
        }
    }
    return (Os::FileSystem::removeFile(path) == Os::FileSystem::OP_OK) ? SHIM_SUCCESS : SHIM_ERROR;
}

I32 CfCfdpManager ::shimFileMove(const char* source, const char* destination) {
    FW_ASSERT(source != nullptr);
    FW_ASSERT(destination != nullptr);
    if (!fitsOsPath(source) || !fitsOsPath(destination)) {
        return SHIM_ERROR;
    }
    CfBridge_TxnInfo info{};
    // The engine cuts a move_dir or fail_dir target that does not fit to the longest path it holds and
    // marks its last character; files would then be renamed and overwrite one another
    // (no unit test decides the term of the mark: none moves to a target of that length without it)
    const FwSizeType length = Fw::StringUtils::string_length(destination, MaxFilePathSize);
    const bool cut = (length == (static_cast<FwSizeType>(MaxFilePathSize) - 1)) &&
                     (static_cast<U8>(destination[length - 1]) == TRUNCATED_PATH_MARK);
    const bool isReception = CfBridge_FindRxByTempName(source, &info);
    if (isReception) {
        // Repeats the check made when the Metadata PDU arrived: rx_dir may have changed since
        Fw::String resolved(destination);
        RxDestPathRejectReason reason = RxDestPathRejectReason::OUTSIDE_RX_DIR;
        // The comparison is defensive: a path that resolved at Metadata time resolves to itself
        if (!this->resolveRxDestination(info.channel, resolved, reason) || (resolved != destination)) {
            Fw::ParamValid valid;
            const ChannelArrayParams channels = this->paramGet_ChannelConfig(valid);
            this->log_WARNING_HI_RxDestPathRejected(info.channel, info.srcEid, info.seqNum, printable(destination),
                                                    channels[info.channel].get_rx_dir(), reason);
            return SHIM_ERROR;
        }
    } else if (cut) {
        // the destination of a reception is not a target the engine built, and may end in the mark
        return SHIM_ERROR;
    } else {
        // a move of a sent or failed file to a target that fits
    }
    const bool moved = (Os::FileSystem::moveFile(source, destination) == Os::FileSystem::OP_OK);
    // The received file is now stored under its destination name. It is announced here and not with
    // RxFileTransferCompleted: a Class 2 reception can still end as failed while it waits for the ACK of
    // its FIN, and its file stays stored.
    if (moved && isReception && this->isConnected_fileAnnounce_OutputPort(0)) {
        Fw::String fileName(destination);
        this->fileAnnounce_out(0, fileName);
    }
    return moved ? SHIM_SUCCESS : SHIM_ERROR;
}

// ----------------------------------------------------------------------
// Directories of the engine
// ----------------------------------------------------------------------

I32 CfCfdpManager ::shimDirectoryCreate(const char* path) {
    FW_ASSERT(path != nullptr);
    if (!fitsOsPath(path)) {
        return SHIM_ERROR;
    }
    return (Os::FileSystem::createDirectory(path, false) == Os::FileSystem::OP_OK) ? SHIM_SUCCESS : SHIM_ERROR;
}

I32 CfCfdpManager ::shimDirectoryOpen(U32& id, const char* path) {
    FW_ASSERT(path != nullptr);
    if (!fitsOsPath(path)) {
        return SHIM_ERROR;
    }
    for (U32 i = 0; i < FW_NUM_ARRAY_ELEMENTS(this->m_directories); i++) {
        DirectorySlot& slot = this->m_directories[i];
        if (!slot.used) {
            if (slot.directory.open(path, Os::Directory::OpenMode::READ) != Os::Directory::OP_OK) {
                return SHIM_ERROR;
            }
            slot.used = true;
            slot.entriesThisCycle = 0;
            id = i + 1;
            return SHIM_SUCCESS;
        }
    }
    return SHIM_ERROR;
}

I32 CfCfdpManager ::shimDirectoryClose(U32 id) {
    DirectorySlot* const slot = this->directorySlot(id);
    if (slot == nullptr) {
        return SHIM_ERROR;
    }
    slot->directory.close();
    slot->used = false;
    return SHIM_SUCCESS;
}

I32 CfCfdpManager ::shimDirectoryRead(U32 id, char* name, FwSizeType nameSize) {
    FW_ASSERT(name != nullptr);
    DirectorySlot* const slot = this->directorySlot(id);
    const char* srcDir = nullptr;
    const char* dstDir = nullptr;
    if (slot == nullptr) {
        return SHIM_ERROR;
    }
    const bool isPlayback = CfBridge_FindPlaybackByDir(id, &srcDir, &dstDir);
    if (!isPlayback) {
        return SHIM_ERROR;
    }
    const FwSizeType srcDirLength = Fw::StringUtils::string_length(srcDir, MaxFilePathSize);
    const FwSizeType dstDirLength = Fw::StringUtils::string_length(dstDir, MaxFilePathSize);

    // Return the next entry the engine can send: a regular file whose source and destination
    // paths fit. At most DirectoryEntriesPerRead entries of one directory are read in a cycle,
    // so a directory of any size or content cannot extend the cycle.
    // A while loop: the count advances first, so that it also counts the entry the function returns
    while (slot->entriesThisCycle < DirectoryEntriesPerRead) {
        slot->entriesThisCycle++;
        char entry[MaxFilePathSize];
        const Os::Directory::Status status = slot->directory.read(entry, sizeof(entry));
        if (status != Os::Directory::OP_OK) {
            return SHIM_ERROR;
        }
        entry[sizeof(entry) - 1] = 0;
        const FwSizeType entryLength = Fw::StringUtils::string_length(entry, sizeof(entry));
        // '/' between directory and entry
        const FwSizeType srcLength = srcDirLength + 1 + entryLength;
        const FwSizeType dstLength = dstDirLength + 1 + entryLength;
        // The engine holds a path in MaxFilePathSize octets, its terminator included.
        // The second term is defensive: the engine's name buffer is as long as the entry read here
        if ((srcLength >= MaxFilePathSize) || (entryLength >= nameSize)) {
            this->log_WARNING_LO_PlaybackSourcePathTooLong(srcLength, MaxFilePathSize - 1, printable(srcDir),
                                                           printable(entry));
        } else if (dstLength >= MaxFilePathSize) {
            this->log_WARNING_LO_PlaybackDestinationPathTooLong(dstLength, MaxFilePathSize - 1, printable(dstDir),
                                                                printable(entry));
        } else {
            Fw::String path;
            // fits: the lengths were checked above
            const Fw::FormatStatus formatStatus = path.format("%s/%s", srcDir, entry);
            FW_ASSERT(formatStatus == Fw::FormatStatus::SUCCESS, static_cast<FwAssertArgType>(formatStatus));
            if (Os::FileSystem::getPathType(path.toChar()) == Os::FileSystem::PathType::FILE) {
                copyString(name, entry, nameSize);
                return SHIM_SUCCESS;
            }
        }
    }
    // Not the end of the directory. The engine skips "." and would read again at once, so the
    // bridge makes it leave this directory until the next cycle.
    CfBridge_PausePlaybackByDir(id);
    copyString(name, ".", nameSize);
    return SHIM_SUCCESS;
}

}  // namespace Cfdp
}  // namespace Ccsds
}  // namespace Svc

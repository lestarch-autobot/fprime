// ======================================================================
// \title  FileComponentStoreTester.cpp
// \brief  cpp file for FileComponentStore component test harness implementation class
// ======================================================================

#include "Svc/FileComponentStore/test/ut/FileComponentStoreTester.hpp"

#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#include <atomic>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <set>
#include <thread>

#include "Os/Directory.hpp"
#include "Os/File.hpp"
#include "Os/FileSystem.hpp"
#include "Svc/FileComponentStore/FppConstantsAc.hpp"

namespace Svc {

using StorageOp = FileComponentStore_StorageOp;

constexpr U16 FileComponentStoreTester::NUM_CLIENTS;
constexpr U16 FileComponentStoreTester::NUM_RECORDS;
constexpr FwSizeType FileComponentStoreTester::MAX_SIZE;
constexpr FwSizeType FileComponentStoreTester::HEADER_SIZE;
constexpr FwSizeType FileComponentStoreTester::CRC_SIZE;
constexpr FwSizeType FileComponentStoreTester::MAX_HISTORY_SIZE;
constexpr FwEnumStoreType FileComponentStoreTester::TEST_INSTANCE_ID;
constexpr FwSizeType FileComponentStoreTester::TEST_INSTANCE_QUEUE_DEPTH;

using Copy = FileComponentStore_Copy;

// ----------------------------------------------------------------------
// TestEnvironment
// ----------------------------------------------------------------------

TestEnvironment::TestEnvironment() {
    char pattern[] = "/tmp/FileComponentStoreUt_XXXXXX";
    const char* const created = ::mkdtemp(pattern);
    EXPECT_NE(created, nullptr);
    // The record directory itself does not exist yet: configure creates it
    this->directory = std::string(pattern) + "/records";
}

TestEnvironment::~TestEnvironment() {
    for (const std::string& name : this->listFiles()) {
        static_cast<void>(::unlink(this->path(name).c_str()));
    }
    static_cast<void>(::rmdir(this->directory.c_str()));
    static_cast<void>(::rmdir(this->directory.substr(0, this->directory.rfind('/')).c_str()));
}

std::string TestEnvironment::path(const std::string& fileName) const {
    return this->directory + "/" + fileName;
}

std::vector<std::string> TestEnvironment::listFiles() const {
    std::vector<std::string> names;
    DIR* const dir = ::opendir(this->directory.c_str());
    if (dir != nullptr) {
        for (const struct dirent* entry = ::readdir(dir); entry != nullptr; entry = ::readdir(dir)) {
            const std::string name(entry->d_name);
            if ((name != ".") && (name != "..")) {
                names.push_back(name);
            }
        }
        static_cast<void>(::closedir(dir));
    }
    return names;
}

// ----------------------------------------------------------------------
// Construction and destruction
// ----------------------------------------------------------------------

FileComponentStoreTester::FileComponentStoreTester(TestEnvironment& environment,
                                                   Mode writeMode,
                                                   bool configure,
                                                   bool connectSched)
    : FileComponentStoreGTestBase("FileComponentStoreTester", FileComponentStoreTester::MAX_HISTORY_SIZE),
      env(environment),
      mode(writeMode),
      component("FileComponentStore") {
    this->initComponents();
    this->connectPorts(connectSched);
    this->setTestTime(Fw::Time(TimeBase::TB_WORKSTATION_TIME, this->seconds, 0));
    if (configure) {
        this->component.configure(Fw::String(this->env.directory.c_str()), writeMode);
    }
}

FileComponentStoreTester::~FileComponentStoreTester() {
    this->component.deinit();
}

void FileComponentStoreTester::initComponents() {
    this->init();
    this->component.init(TEST_INSTANCE_QUEUE_DEPTH, TEST_INSTANCE_ID);
}

void FileComponentStoreTester::connectPorts(bool connectSched) {
    this->connect_to_cmdIn(0, this->component.get_cmdIn_InputPort(0));
    this->component.set_cmdRegOut_OutputPort(0, this->get_from_cmdRegOut(0));
    this->component.set_cmdResponseOut_OutputPort(0, this->get_from_cmdResponseOut(0));
    this->component.set_eventOut_OutputPort(0, this->get_from_eventOut(0));
#if FW_ENABLE_TEXT_LOGGING == 1
    this->component.set_textEventOut_OutputPort(0, this->get_from_textEventOut(0));
#endif
    this->component.set_timeGetOut_OutputPort(0, this->get_from_timeGetOut(0));
    this->component.set_tlmOut_OutputPort(0, this->get_from_tlmOut(0));
    for (FwIndexType i = 0; i < static_cast<FwIndexType>(NUM_CLIENTS); i++) {
        this->connect_to_loadIn(i, this->component.get_loadIn_InputPort(i));
        this->connect_to_storeIn(i, this->component.get_storeIn_InputPort(i));
        this->component.set_loadDoneOut_OutputPort(i, this->get_from_loadDoneOut(i));
        this->component.set_storeDoneOut_OutputPort(i, this->get_from_storeDoneOut(i));
    }
    this->connect_to_pingIn(0, this->component.get_pingIn_InputPort(0));
    this->component.set_pingOut_OutputPort(0, this->get_from_pingOut(0));
    if (connectSched) {
        this->connect_to_schedIn(0, this->component.get_schedIn_InputPort(0));
    }
}

// ----------------------------------------------------------------------
// Handlers for typed from ports
// ----------------------------------------------------------------------

void FileComponentStoreTester::from_loadDoneOut_handler(FwIndexType portNum,
                                                        U16 recordNumber,
                                                        const Svc::ComponentStoreStatus& status,
                                                        Fw::Buffer& data) {
    std::lock_guard<std::mutex> lock(this->historyMutex);
    this->loadDone.push_back({portNum, recordNumber, status, data});
}

void FileComponentStoreTester::from_storeDoneOut_handler(FwIndexType portNum,
                                                         U16 recordNumber,
                                                         const Svc::ComponentStoreStatus& status,
                                                         Fw::Buffer& data) {
    const Done done = {portNum, recordNumber, status, data};
    {
        std::lock_guard<std::mutex> lock(this->historyMutex);
        this->storeDone.push_back(done);
    }
    if (this->onStoreDone) {
        this->onStoreDone(done);
    }
}

#if FW_ENABLE_TEXT_LOGGING
void FileComponentStoreTester::textLogIn(FwEventIdType id,
                                         const Fw::Time& timeTag,
                                         const Fw::LogSeverity severity,
                                         const Fw::TextLogString& text) {
    std::lock_guard<std::mutex> lock(this->historyMutex);
    FileComponentStoreGTestBase::textLogIn(id, timeTag, severity, text);
}
#endif

void FileComponentStoreTester::logIn_WARNING_LO_StoreRejected(U16 client,
                                                              U16 recordNumber,
                                                              const Svc::ComponentStoreStatus& status) {
    std::lock_guard<std::mutex> lock(this->historyMutex);
    FileComponentStoreGTestBase::logIn_WARNING_LO_StoreRejected(client, recordNumber, status);
}

void FileComponentStoreTester::logIn_WARNING_LO_LoadRejected(U16 client,
                                                             U16 recordNumber,
                                                             const Svc::ComponentStoreStatus& status) {
    std::lock_guard<std::mutex> lock(this->historyMutex);
    FileComponentStoreGTestBase::logIn_WARNING_LO_LoadRejected(client, recordNumber, status);
}

// ----------------------------------------------------------------------
// Helpers: requests and completions
// ----------------------------------------------------------------------

Fw::Buffer FileComponentStoreTester::newBuffer(const Bytes& content) {
    this->buffers.push_back(std::unique_ptr<Bytes>(new Bytes(content)));
    Bytes& memory = *this->buffers.back();
    return Fw::Buffer(memory.data(), static_cast<FwSizeType>(memory.size()), static_cast<U32>(this->buffers.size()));
}

Fw::Buffer FileComponentStoreTester::newBuffer(FwSizeType size) {
    return this->newBuffer(Bytes(size, 0xEE));
}

FileComponentStoreTester::Bytes FileComponentStoreTester::pattern(FwSizeType size, U32 seed) {
    Bytes bytes(size);
    U32 value = seed * 2654435761U + 12345U;
    for (U8& byte : bytes) {
        value = value * 1664525U + 1013904223U;
        byte = static_cast<U8>(value >> 24);
    }
    return bytes;
}

FileComponentStoreTester::Bytes FileComponentStoreTester::bytesOf(const Fw::Buffer& buffer) {
    return Bytes(buffer.getData(), buffer.getData() + buffer.getSize());
}

void FileComponentStoreTester::sendStore(FwIndexType client, U16 record, U32 tag, Fw::Buffer buffer) {
    this->invoke_to_storeIn(client, record, tag, buffer);
}

void FileComponentStoreTester::sendLoad(FwIndexType client, U16 record, U32 tag, Fw::Buffer buffer) {
    this->invoke_to_loadIn(client, record, tag, buffer);
}

void FileComponentStoreTester::dispatchAll() {
    U32 dispatched = 0;
    // doDispatch of an active component blocks on an empty queue
    while (this->component.m_queue.getMessagesAvailable() > 0) {
        ASSERT_EQ(this->component.doDispatch(), Fw::QueuedComponentBase::MSG_DISPATCH_OK);
        dispatched++;
        ASSERT_LE(dispatched, TEST_INSTANCE_QUEUE_DEPTH);
    }
}

void FileComponentStoreTester::sched() {
    this->invoke_to_schedIn(0, 0);
    this->dispatchAll();
}

FileComponentStoreTester::Done FileComponentStoreTester::store(FwIndexType client,
                                                               U16 record,
                                                               U32 tag,
                                                               const Bytes& content) {
    const size_t before = this->storeDone.size();
    Fw::Buffer buffer = this->newBuffer(content);
    this->sendStore(client, record, tag, buffer);
    this->dispatchAll();
    if (this->mode == Mode::ON_SCHEDULE) {
        this->sched();
    }
    Done result = {-1, 0, Status::BUSY, Fw::Buffer()};
    U32 found = 0;
    for (size_t i = before; i < this->storeDone.size(); i++) {
        if (this->storeDone[i].data.getContext() == buffer.getContext()) {
            found++;
            result = this->storeDone[i];
        }
    }
    // SVC-FCS-003: one completion, on the client's port, with the request's buffer unchanged
    EXPECT_EQ(found, 1U);
    EXPECT_EQ(result.port, client);
    EXPECT_EQ(result.recordNumber, record);
    EXPECT_EQ(result.data.getData(), buffer.getData());
    EXPECT_EQ(result.data.getSize(), buffer.getSize());
    EXPECT_EQ(bytesOf(buffer), content);
    return result;
}

FileComponentStoreTester::Done FileComponentStoreTester::load(FwIndexType client,
                                                              U16 record,
                                                              U32 tag,
                                                              FwSizeType capacity) {
    const size_t before = this->loadDone.size();
    Fw::Buffer buffer = this->newBuffer(capacity);
    this->sendLoad(client, record, tag, buffer);
    this->dispatchAll();
    Done result = {-1, 0, Status::BUSY, Fw::Buffer()};
    // SVC-FCS-003: one completion, on the client's port, with the request's buffer
    EXPECT_EQ(this->loadDone.size(), before + 1);
    if (this->loadDone.size() == before + 1) {
        result = this->loadDone.back();
    }
    EXPECT_EQ(result.port, client);
    EXPECT_EQ(result.recordNumber, record);
    EXPECT_EQ(result.data.getData(), buffer.getData());
    EXPECT_EQ(result.data.getContext(), buffer.getContext());
    EXPECT_LE(result.data.getSize(), capacity);
    return result;
}

void FileComponentStoreTester::expectLoad(FwIndexType client, U16 record, U32 tag, const Bytes& expected) {
    const Done done = this->load(client, record, tag, MAX_SIZE);
    ASSERT_EQ(done.status, Status::OK);
    ASSERT_EQ(done.data.getSize(), expected.size());
    ASSERT_EQ(bytesOf(done.data), expected);
}

void FileComponentStoreTester::expectLoadFails(FwIndexType client,
                                               U16 record,
                                               U32 tag,
                                               FwSizeType capacity,
                                               Status status) {
    const Done done = this->load(client, record, tag, capacity);
    ASSERT_EQ(done.status, status);
    // SVC-FCS-022
    ASSERT_EQ(done.data.getSize(), 0U);
}

void FileComponentStoreTester::eraseRecord(U16 client, U16 record, Fw::CmdResponse expected) {
    this->cmdResponseHistory->clear();
    this->cmdSeq++;
    this->sendCmd_ERASE_RECORD(TEST_INSTANCE_ID, this->cmdSeq, client, record);
    this->dispatchAll();
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, FileComponentStore::OPCODE_ERASE_RECORD, this->cmdSeq, expected);
}

void FileComponentStoreTester::eraseAll(U32 key, Fw::CmdResponse expected) {
    this->cmdResponseHistory->clear();
    this->cmdSeq++;
    this->sendCmd_ERASE_ALL(TEST_INSTANCE_ID, this->cmdSeq, key);
    this->dispatchAll();
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, FileComponentStore::OPCODE_ERASE_ALL, this->cmdSeq, expected);
}

void FileComponentStoreTester::clearAll() {
    this->clearHistory();
    this->storeDone.clear();
    this->loadDone.clear();
    this->env.storage.clearLog();
}

bool FileComponentStoreTester::lastStoresPending(U32& value) const {
    const U32 size = static_cast<U32>(this->tlmHistory_StoresPending->size());
    if (size > 0) {
        value = this->tlmHistory_StoresPending->at(size - 1).arg;
    }
    return size > 0;
}

U32 FileComponentStoreTester::numCopyInvalidEvents() const {
    return static_cast<U32>(this->eventHistory_RecordCopyInvalid->size());
}

void FileComponentStoreTester::passEventInterval() {
    this->seconds += 61;
    this->setTestTime(Fw::Time(TimeBase::TB_WORKSTATION_TIME, this->seconds, 0));
}

void FileComponentStoreTester::fillQueue() {
    for (FwSizeType i = 0; i < TEST_INSTANCE_QUEUE_DEPTH; i++) {
        this->sendStore(0, 0, 1, this->newBuffer(pattern(16, static_cast<U32>(i))));
    }
}

// ----------------------------------------------------------------------
// Helpers: record files
// ----------------------------------------------------------------------

std::string FileComponentStoreTester::recordPath(U16 client, U16 record, char copy) const {
    const std::string extension = (copy == 't') ? "tmp" : std::string(1, copy);
    return this->env.path("c" + std::to_string(client) + "_r" + std::to_string(record) + "." + extension);
}

U32 FileComponentStoreTester::crc32(const Bytes& bytes) {
    U32 crc = 0xFFFFFFFFU;
    for (const U8 byte : bytes) {
        crc ^= byte;
        for (U32 bit = 0; bit < 8; bit++) {
            crc = ((crc & 1U) != 0U) ? ((crc >> 1) ^ 0xEDB88320U) : (crc >> 1);
        }
    }
    return ~crc;
}

namespace {
void pushBigEndian(std::vector<U8>& bytes, U32 value, U32 size) {
    for (U32 i = 0; i < size; i++) {
        bytes.push_back(static_cast<U8>(value >> (8U * (size - 1U - i))));
    }
}
U32 readBigEndian(const std::vector<U8>& bytes, size_t offset, U32 size) {
    U32 value = 0;
    for (U32 i = 0; i < size; i++) {
        value = (value << 8) | bytes[offset + i];
    }
    return value;
}
}  // namespace

FileComponentStoreTester::Bytes FileComponentStoreTester::fileBytes(const Record& record) {
    Bytes bytes;
    pushBigEndian(bytes, record.magic, 4);
    pushBigEndian(bytes, record.version, 1);
    pushBigEndian(bytes, record.client, 2);
    pushBigEndian(bytes, record.recordNumber, 2);
    pushBigEndian(bytes, record.typeTag, 4);
    pushBigEndian(bytes, record.generation, 4);
    pushBigEndian(bytes, static_cast<U32>(record.data.size()), 4);
    bytes.insert(bytes.end(), record.data.begin(), record.data.end());
    pushBigEndian(bytes, crc32(bytes), 4);
    return bytes;
}

void FileComponentStoreTester::writeRecordFile(char copy, const Record& record) {
    writeFile(this->recordPath(record.client, record.recordNumber, copy), fileBytes(record));
}

bool FileComponentStoreTester::parseFile(const std::string& path, Record& record) {
    if (not fileExists(path)) {
        return false;
    }
    const Bytes bytes = readFile(path);
    if (bytes.size() < HEADER_SIZE + CRC_SIZE) {
        return false;
    }
    record.magic = readBigEndian(bytes, 0, 4);
    record.version = static_cast<U8>(readBigEndian(bytes, 4, 1));
    record.client = static_cast<U16>(readBigEndian(bytes, 5, 2));
    record.recordNumber = static_cast<U16>(readBigEndian(bytes, 7, 2));
    record.typeTag = readBigEndian(bytes, 9, 4);
    record.generation = readBigEndian(bytes, 13, 4);
    const U32 dataSize = readBigEndian(bytes, 17, 4);
    if (bytes.size() != HEADER_SIZE + dataSize + CRC_SIZE) {
        return false;
    }
    record.data.assign(bytes.begin() + HEADER_SIZE, bytes.end() - CRC_SIZE);
    const Bytes checked(bytes.begin(), bytes.end() - CRC_SIZE);
    return (record.magic == 0x46435331U) && (record.version == 1) &&
           (readBigEndian(bytes, bytes.size() - CRC_SIZE, 4) == crc32(checked));
}

bool FileComponentStoreTester::fileExists(const std::string& path) {
    struct stat info;
    return ::stat(path.c_str(), &info) == 0;
}

FileComponentStoreTester::Bytes FileComponentStoreTester::readFile(const std::string& path) {
    std::ifstream stream(path, std::ios::binary);
    return Bytes((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
}

void FileComponentStoreTester::writeFile(const std::string& path, const Bytes& bytes) {
    std::ofstream stream(path, std::ios::binary | std::ios::trunc);
    stream.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    ASSERT_TRUE(stream.good()) << path;
}

FileComponentStoreTester::Defect FileComponentStoreTester::damage(U16 client,
                                                                  U16 record,
                                                                  char copy,
                                                                  FwSizeType dataSize,
                                                                  Damage kind) {
    const std::string path = this->recordPath(client, record, copy);
    const std::string suffix = std::string(".") + copy;
    StorageFaults& storage = this->env.storage;
    Record content;
    Bytes bytes;
    if (kind != Damage::ABSENT) {
        EXPECT_TRUE(parseFile(path, content)) << path;
        bytes = readFile(path);
    }
    // The reads of one copy are: header, data (one read when the data is within one chunk), checksum
    EXPECT_LE(dataSize, static_cast<FwSizeType>(FW_FILE_CHUNK_SIZE));
    Defect defect = Defect::ABSENT;
    switch (kind) {
        case Damage::ABSENT:
            static_cast<void>(::unlink(path.c_str()));
            defect = Defect::ABSENT;
            break;
        case Damage::OPEN:
            storage.failOp(Op::OPEN, suffix, Os::File::NO_PERMISSION);
            defect = Defect::OPEN;
            break;
        case Damage::SIZE_CALL:
            storage.failOp(Op::SIZE, suffix, Os::File::OTHER_ERROR);
            defect = Defect::READ;
            break;
        case Damage::READ_HEADER:
            storage.failOp(Op::READ, suffix, Os::File::OTHER_ERROR, 0);
            defect = Defect::READ;
            break;
        case Damage::READ_DATA:
            storage.failOp(Op::READ, suffix, Os::File::OTHER_ERROR, 1);
            defect = Defect::READ;
            break;
        case Damage::READ_CRC:
            storage.failOp(Op::READ, suffix, Os::File::OTHER_ERROR, 2);
            defect = Defect::READ;
            break;
        case Damage::SHORT_DATA:
            storage.failOp(Op::READ, suffix, Os::File::OP_OK, 1, 1, StorageFaults::Effect::SHORT);
            defect = Defect::READ;
            break;
        case Damage::SHORT_CRC:
            storage.failOp(Op::READ, suffix, Os::File::OP_OK, 2, 1, StorageFaults::Effect::SHORT);
            defect = Defect::READ;
            break;
        case Damage::SHORT_HEADER:
            storage.failOp(Op::READ, suffix, Os::File::OP_OK, 0, 1, StorageFaults::Effect::SHORT);
            defect = Defect::HEADER;
            break;
        case Damage::SHORT_FILE:
            bytes.resize(HEADER_SIZE + CRC_SIZE - 1);
            writeFile(path, bytes);
            defect = Defect::HEADER;
            break;
        case Damage::MAGIC:
            content.magic ^= 0x100U;
            writeFile(path, fileBytes(content));
            defect = Defect::HEADER;
            break;
        case Damage::VERSION:
            content.version = 2;
            writeFile(path, fileBytes(content));
            defect = Defect::HEADER;
            break;
        case Damage::CLIENT:
            content.client = static_cast<U16>(content.client + 1);
            writeFile(path, fileBytes(content));
            defect = Defect::HEADER;
            break;
        case Damage::RECORD:
            content.recordNumber = static_cast<U16>(content.recordNumber + 1);
            writeFile(path, fileBytes(content));
            defect = Defect::HEADER;
            break;
        case Damage::EXTRA_BYTE:
            bytes.push_back(0);
            writeFile(path, bytes);
            defect = Defect::SIZE;
            break;
        case Damage::HUGE_SIZE:
            // A well-formed file whose data is one byte above the largest record
            content.data = pattern(MAX_SIZE + 1, 99);
            writeFile(path, fileBytes(content));
            defect = Defect::SIZE;
            break;
        case Damage::ZERO_SIZE:
            // A store never writes such a file: size zero is the failure marker of a load (SVC-FCS-022)
            content.data.clear();
            writeFile(path, fileBytes(content));
            defect = Defect::SIZE;
            break;
        case Damage::DATA_BIT:
            bytes[HEADER_SIZE] ^= 0x01;
            writeFile(path, bytes);
            defect = Defect::CRC;
            break;
        case Damage::CRC_BIT:
            bytes[bytes.size() - 1] ^= 0x80;
            writeFile(path, bytes);
            defect = Defect::CRC;
            break;
        default:
            ADD_FAILURE() << "unknown damage";
            break;
    }
    return defect;
}

void FileComponentStoreTester::expectStorageError(U16 client, U16 record, StorageOp op, I32 status) {
    ASSERT_EVENTS_StorageError_SIZE(1);
    ASSERT_EVENTS_StorageError(0, client, record, op, status);
}

void FileComponentStoreTester::expectStoreRejected(U16 client, U16 record, Status status) {
    ASSERT_EVENTS_StoreRejected_SIZE(1);
    ASSERT_EVENTS_StoreRejected(0, client, record, status);
    ASSERT_EVENTS_LoadRejected_SIZE(0);
}

void FileComponentStoreTester::expectLoadRejected(U16 client, U16 record, Status status) {
    ASSERT_EVENTS_LoadRejected_SIZE(1);
    ASSERT_EVENTS_LoadRejected(0, client, record, status);
    ASSERT_EVENTS_StoreRejected_SIZE(0);
}

namespace {
//! A record of client 1, record 2, as the tests place it on disk
FileComponentStoreTester::Record recordOf(U32 generation, const FileComponentStoreTester::Bytes& data, U32 tag = 7) {
    FileComponentStoreTester::Record record;
    record.client = 1;
    record.recordNumber = 2;
    record.typeTag = tag;
    record.generation = generation;
    record.data = data;
    return record;
}
}  // namespace

// ----------------------------------------------------------------------
// Tests
// ----------------------------------------------------------------------

// SVC-FCS-001, SVC-FCS-002, SVC-FCS-003, SVC-FCS-005, SVC-FCS-037
void FileComponentStoreTester::StoreLoad() {
    const Bytes first = pattern(100, 1);
    const Bytes second = pattern(37, 2);
    // A store completes once, OK, with its buffer (checked by store)
    this->clearAll();
    const Done stored = this->store(2, 3, 0xA5A5, first);
    ASSERT_EQ(stored.status, Status::OK);
    ASSERT_EQ(this->storeDone.size(), 1U);
    ASSERT_EVENTS_SIZE(0);
    // A load completes once, OK, with the same bytes
    this->expectLoad(2, 3, 0xA5A5, first);
    ASSERT_EQ(this->loadDone.size(), 1U);
    ASSERT_EVENTS_SIZE(0);
    // The telemetry counts one OK store and one OK load
    ASSERT_TLM_StoresCompleted(this->tlmHistory_StoresCompleted->size() - 1, 1);
    ASSERT_TLM_LoadsCompleted(this->tlmHistory_LoadsCompleted->size() - 1, 1);
    // A load returns the latest store: three more stores, each loaded back
    ASSERT_EQ(this->store(2, 3, 0xA5A5, second).status, Status::OK);
    this->expectLoad(2, 3, 0xA5A5, second);
    ASSERT_EQ(this->store(2, 3, 0x11, first).status, Status::OK);
    this->expectLoad(2, 3, 0x11, first);
    ASSERT_EQ(this->store(2, 3, 0x11, Bytes(1, 0x42)).status, Status::OK);
    this->expectLoad(2, 3, 0x11, Bytes(1, 0x42));
    // Repeating the load gives the same answer
    this->expectLoad(2, 3, 0x11, Bytes(1, 0x42));
    ASSERT_EVENTS_SIZE(0);
}

// SVC-FCS-004
void FileComponentStoreTester::AsyncReturn() {
    // A record to load and erase
    ASSERT_EQ(this->store(0, 0, 1, pattern(10, 1)).status, Status::OK);
    this->clearAll();
    // Store: the call returns with no Os call made and no completion
    this->sendStore(0, 1, 1, this->newBuffer(pattern(10, 2)));
    ASSERT_EQ(this->env.storage.calls.size(), 0U);
    ASSERT_EQ(this->storeDone.size(), 0U);
    this->dispatchAll();
    if (this->mode == Mode::ON_SCHEDULE) {
        ASSERT_EQ(this->env.storage.calls.size(), 0U);
        this->invoke_to_schedIn(0, 0);
        ASSERT_EQ(this->env.storage.calls.size(), 0U);
        this->dispatchAll();
    }
    ASSERT_GT(this->env.storage.calls.size(), 0U);
    ASSERT_EQ(this->storeDone.size(), 1U);
    // Load: the same
    this->env.storage.clearLog();
    this->sendLoad(0, 0, 1, this->newBuffer(10));
    ASSERT_EQ(this->env.storage.calls.size(), 0U);
    ASSERT_EQ(this->loadDone.size(), 0U);
    this->dispatchAll();
    ASSERT_GT(this->env.storage.calls.size(), 0U);
    ASSERT_EQ(this->loadDone.size(), 1U);
    // Erase commands: the same
    this->env.storage.clearLog();
    this->sendCmd_ERASE_RECORD(TEST_INSTANCE_ID, 1, 0, 0);
    this->sendCmd_ERASE_ALL(TEST_INSTANCE_ID, 2, FileComponentStore_ERASE_ALL_KEY);
    ASSERT_EQ(this->env.storage.calls.size(), 0U);
    ASSERT_CMD_RESPONSE_SIZE(0);
    this->dispatchAll();
    ASSERT_GT(this->env.storage.calls.size(), 0U);
    ASSERT_CMD_RESPONSE_SIZE(2);
}

// SVC-FCS-006
void FileComponentStoreTester::LoadReadsStorage() {
    const Bytes stored = pattern(64, 1);
    ASSERT_EQ(this->store(1, 2, 7, stored).status, Status::OK);
    // Each load opens both copies for reading and reads them; nothing is cached between loads
    for (U32 i = 0; i < 3; i++) {
        this->clearAll();
        this->expectLoad(1, 2, 7, stored);
        ASSERT_EQ(this->env.storage.count(Op::OPEN, "c1_r2.a"), 1U);
        ASSERT_EQ(this->env.storage.count(Op::OPEN, "c1_r2.b"), 1U);
        ASSERT_GE(this->env.storage.count(Op::READ, "c1_r2.a"), 3U);
        ASSERT_GE(this->env.storage.count(Op::READ, "c1_r2.b"), 3U);
        // A load changes nothing on storage and never touches the temporary file
        ASSERT_EQ(this->env.storage.count(Op::WRITE), 0U);
        ASSERT_EQ(this->env.storage.count(Op::RENAME), 0U);
        ASSERT_EQ(this->env.storage.count(Op::REMOVE), 0U);
        ASSERT_EQ(this->env.storage.count(Op::OPEN, ".tmp"), 0U);
        for (const StorageFaults::Call& call : this->env.storage.calls) {
            ASSERT_FALSE(call.forWriting);
        }
    }
    // Files changed behind the component are what the next load returns
    const Bytes other = pattern(80, 2);
    this->writeRecordFile('a', recordOf(9, other));
    this->writeRecordFile('b', recordOf(9, other));
    this->expectLoad(1, 2, 7, other);
}

// SVC-FCS-008
void FileComponentStoreTester::Restart(Mode mode) {
    TestEnvironment env;
    const Bytes small = pattern(1, 1);
    const Bytes large = pattern(MAX_SIZE, 2);
    const Bytes replaced = pattern(300, 3);
    {
        FileComponentStoreTester first(env, mode);
        ASSERT_EQ(first.store(0, 0, 1, small).status, Status::OK);
        ASSERT_EQ(first.store(7, 7, 2, large).status, Status::OK);
        ASSERT_EQ(first.store(3, 4, 3, small).status, Status::OK);
        ASSERT_EQ(first.store(3, 4, 4, replaced).status, Status::OK);
    }
    // A second instance on the same directory (which now exists) loads identical bytes
    for (U32 restart = 0; restart < 2; restart++) {
        FileComponentStoreTester second(env, mode);
        second.expectLoad(0, 0, 1, small);
        second.expectLoad(7, 7, 2, large);
        second.expectLoad(3, 4, 4, replaced);
        ASSERT_EQ(second.eventsSize, 0U);
    }
}

// SVC-FCS-007
void FileComponentStoreTester::ClientIsolation() {
    // Every client stores its own data under record number 5
    for (U16 client = 0; client < NUM_CLIENTS; client++) {
        ASSERT_EQ(this->store(client, 5, 100U + client, pattern(40U + client, client)).status, Status::OK);
    }
    for (U16 client = 0; client < NUM_CLIENTS; client++) {
        this->expectLoad(client, 5, 100U + client, pattern(40U + client, client));
    }
    // A store of one client changes no other client's record
    ASSERT_EQ(this->store(3, 5, 103, pattern(9, 77)).status, Status::OK);
    for (U16 client = 0; client < NUM_CLIENTS; client++) {
        this->expectLoad(client, 5, 100U + client, (client == 3) ? pattern(9, 77) : pattern(40U + client, client));
    }
    // A record stored by client 2 only is not found by client 1
    ASSERT_EQ(this->store(2, 6, 1, pattern(8, 1)).status, Status::OK);
    this->expectLoadFails(1, 6, 1, 100, Status::NOT_FOUND);
    // Files of client 2 placed under the names of client 1 are rejected: the header names the client
    writeFile(this->recordPath(1, 6, 'a'), readFile(this->recordPath(2, 6, 'a')));
    writeFile(this->recordPath(1, 6, 'b'), readFile(this->recordPath(2, 6, 'b')));
    this->clearAll();
    this->expectLoadFails(1, 6, 1, 100, Status::CORRUPT);
    ASSERT_EVENTS_RecordCorrupt(0, 1, 6, Defect::HEADER, Defect::HEADER);
    // An erase of one client's record leaves the others
    this->eraseRecord(4, 5, Fw::CmdResponse::OK);
    for (U16 client = 0; client < NUM_CLIENTS; client++) {
        if (client == 4) {
            this->expectLoadFails(client, 5, 100U + client, 100, Status::NOT_FOUND);
        } else {
            this->expectLoad(client, 5, 100U + client, (client == 3) ? pattern(9, 77) : pattern(40U + client, client));
        }
    }
}

// SVC-FCS-009, SVC-FCS-010
void FileComponentStoreTester::TwoCopies() {
    const Bytes data = pattern(600, 5);
    ASSERT_EQ(this->store(1, 2, 0x01020304, data).status, Status::OK);
    // Exactly the two copies exist; the temporary file is gone
    std::vector<std::string> names = this->env.listFiles();
    ASSERT_EQ(names.size(), 2U);
    for (const char copy : {'a', 'b'}) {
        const std::string path = this->recordPath(1, 2, copy);
        // Each copy verifies against an independent CRC-32 and holds the stored values
        Record record;
        ASSERT_TRUE(parseFile(path, record)) << path;
        ASSERT_EQ(record.client, 1);
        ASSERT_EQ(record.recordNumber, 2);
        ASSERT_EQ(record.typeTag, 0x01020304U);
        ASSERT_EQ(record.generation, 1U);
        ASSERT_EQ(record.data, data);
        // The file is exactly the format of SDD section 4
        ASSERT_EQ(readFile(path), fileBytes(recordOf(1, data, 0x01020304)));
        ASSERT_EQ(readFile(path).size(), HEADER_SIZE + data.size() + CRC_SIZE);
    }
    // The header is big-endian: magic "FCS1", version 1, client 1, record 2
    const Bytes bytes = readFile(this->recordPath(1, 2, 'a'));
    const Bytes expectedStart = {0x46, 0x43, 0x53, 0x31, 0x01, 0x00, 0x01, 0x00, 0x02, 0x01, 0x02, 0x03, 0x04};
    ASSERT_EQ(Bytes(bytes.begin(), bytes.begin() + 13), expectedStart);
    // The independent CRC-32 is the standard one
    ASSERT_EQ(crc32({'1', '2', '3', '4', '5', '6', '7', '8', '9'}), 0xCBF43926U);
}

// SVC-FCS-011
void FileComponentStoreTester::ReplaceOrder() {
    Record a;
    Record b;
    const std::string pathA = this->recordPath(1, 2, 'a');
    const std::string pathB = this->recordPath(1, 2, 'b');
    // First store: both copies, generation 1
    ASSERT_EQ(this->store(1, 2, 7, pattern(50, 1)).status, Status::OK);
    ASSERT_TRUE(parseFile(pathA, a));
    ASSERT_TRUE(parseFile(pathB, b));
    ASSERT_EQ(a.generation, 1U);
    ASSERT_EQ(b.generation, 1U);
    // Later stores replace the older copy: B (equal generations: A is current), then A, then B
    const char expectedCopy[] = {'b', 'a', 'b', 'a'};
    for (U32 i = 0; i < 4; i++) {
        const Bytes data = pattern(50, 2 + i);
        const Bytes untouched = readFile((expectedCopy[i] == 'a') ? pathB : pathA);
        ASSERT_EQ(this->store(1, 2, 7, data).status, Status::OK);
        ASSERT_TRUE(parseFile(this->recordPath(1, 2, expectedCopy[i]), a));
        ASSERT_EQ(a.generation, 2 + i);
        ASSERT_EQ(a.data, data);
        ASSERT_EQ(readFile((expectedCopy[i] == 'a') ? pathB : pathA), untouched);
        this->expectLoad(1, 2, 7, data);
    }
    // Now A has generation 5 (current) and B generation 4. A copy that is absent, unreadable or failing its
    // CRC-32 is replaced first, even when it is the current one; the valid copy is left alone
    for (U32 kind = 0; kind < static_cast<U32>(Damage::NUM_DAMAGES); kind++) {
        for (const char copy : {'a', 'b'}) {
            const Bytes previous = pattern(50, 100);
            const Bytes data = pattern(50, 200 + kind);
            this->writeRecordFile('a', recordOf(5, previous));
            this->writeRecordFile('b', recordOf(4, previous));
            this->env.storage.revive();
            static_cast<void>(this->damage(1, 2, copy, 50, static_cast<Damage>(kind)));
            const Bytes untouched = readFile((copy == 'a') ? pathB : pathA);
            ASSERT_EQ(this->store(1, 2, 7, data).status, Status::OK) << kind;
            this->env.storage.revive();
            ASSERT_TRUE(parseFile(this->recordPath(1, 2, copy), a)) << kind;
            // One more than the valid copy's generation
            ASSERT_EQ(a.generation, (copy == 'a') ? 5U : 6U) << kind;
            ASSERT_EQ(a.data, data);
            ASSERT_EQ(readFile((copy == 'a') ? pathB : pathA), untouched) << kind;
            this->clearAll();
            this->expectLoad(1, 2, 7, data);
            ASSERT_EVENTS_SIZE(0);
        }
    }
    // Both copies invalid: a first store again, both copies with generation 1
    this->writeRecordFile('a', recordOf(5, pattern(50, 1)));
    this->writeRecordFile('b', recordOf(4, pattern(50, 1)));
    static_cast<void>(this->damage(1, 2, 'a', 50, Damage::DATA_BIT));
    static_cast<void>(this->damage(1, 2, 'b', 50, Damage::CRC_BIT));
    ASSERT_EQ(this->store(1, 2, 7, pattern(50, 9)).status, Status::OK);
    ASSERT_TRUE(parseFile(pathA, a));
    ASSERT_TRUE(parseFile(pathB, b));
    ASSERT_EQ(a.generation, 1U);
    ASSERT_EQ(b.generation, 1U);
    ASSERT_EQ(a.data, pattern(50, 9));
    ASSERT_EQ(b.data, pattern(50, 9));
}

// SVC-FCS-011, SVC-FCS-014
void FileComponentStoreTester::GenerationWrap() {
    const Bytes dataA = pattern(20, 1);
    const Bytes dataB = pattern(20, 2);
    struct Case {
        U32 generationA;
        U32 generationB;
        bool newerIsB;
    };
    const Case cases[] = {
        {0xFFFFFFFFU, 0x00000000U, true},   // B is one ahead across the wrap
        {0x00000000U, 0xFFFFFFFFU, false},  // A is one ahead across the wrap
        {0xFFFFFFFEU, 0x00000001U, true},   // B is three ahead across the wrap
        {0x00000000U, 0x7FFFFFFFU, true},   // B is 2^31 - 1 ahead: the largest "newer" distance
        {0x7FFFFFFFU, 0x00000000U, false},  // A is 2^31 - 1 ahead
        {0x00000000U, 0x80000000U, false},  // 2^31 apart: neither is newer, copy A is used
        {0x80000000U, 0x00000000U, false},  // 2^31 apart the other way: copy A is used
        {0x00000005U, 0x00000005U, false},  // equal: copy A is used
        {0x00000001U, 0x80000002U, false},  // B is 2^31 + 1 ahead, so A is newer
    };
    for (const Case& testCase : cases) {
        this->writeRecordFile('a', recordOf(testCase.generationA, dataA));
        this->writeRecordFile('b', recordOf(testCase.generationB, dataB));
        // SVC-FCS-014: the load returns the newer copy
        this->clearAll();
        this->expectLoad(1, 2, 7, testCase.newerIsB ? dataB : dataA);
        ASSERT_EVENTS_SIZE(0);
        // SVC-FCS-011: the store replaces the older copy with the generation after the newer one, modulo 2^32
        const Bytes data = pattern(20, 3);
        ASSERT_EQ(this->store(1, 2, 7, data).status, Status::OK);
        Record written;
        ASSERT_TRUE(parseFile(this->recordPath(1, 2, testCase.newerIsB ? 'a' : 'b'), written));
        ASSERT_EQ(written.generation, (testCase.newerIsB ? testCase.generationB : testCase.generationA) + 1U);
        ASSERT_EQ(written.data, data);
        Record kept;
        ASSERT_TRUE(parseFile(this->recordPath(1, 2, testCase.newerIsB ? 'b' : 'a'), kept));
        ASSERT_EQ(kept.data, testCase.newerIsB ? dataB : dataA);
        this->expectLoad(1, 2, 7, data);
    }
}

// SVC-FCS-012
void FileComponentStoreTester::AtomicReplace() {
    const std::string temporary = this->recordPath(1, 2, 't');
    // A stale temporary file is overwritten
    writeFile(temporary, pattern(5000, 1));
    for (U32 storeNumber = 0; storeNumber < 3; storeNumber++) {
        this->clearAll();
        const Bytes data = pattern(700, storeNumber);
        ASSERT_EQ(this->store(1, 2, 7, data).status, Status::OK);
        // The calls that change storage, in order
        std::vector<StorageFaults::Call> changes;
        for (const StorageFaults::Call& call : this->env.storage.calls) {
            const bool closesTemporary = (call.op == Op::CLOSE) && (call.path == temporary);
            if (call.forWriting || closesTemporary || (call.op == Op::WRITE) || (call.op == Op::FLUSH) ||
                (call.op == Op::RENAME) || (call.op == Op::REMOVE)) {
                changes.push_back(call);
            }
        }
        // The first store writes A then B; the later ones write one copy: B, then A
        const std::vector<char> copies =
            (storeNumber == 0) ? std::vector<char>{'a', 'b'} : std::vector<char>{(storeNumber == 1) ? 'b' : 'a'};
        ASSERT_EQ(changes.size(), 7U * copies.size());
        for (size_t i = 0; i < copies.size(); i++) {
            const size_t base = 7U * i;
            // Open the temporary file, write header, data and checksum, flush, close, rename over the copy
            const Op expectedOps[] = {Op::OPEN, Op::WRITE, Op::WRITE, Op::WRITE, Op::FLUSH, Op::CLOSE, Op::RENAME};
            for (size_t step = 0; step < 7; step++) {
                ASSERT_EQ(changes[base + step].op, expectedOps[step]) << step;
                // Only the temporary file is ever written
                ASSERT_EQ(changes[base + step].path, temporary) << step;
            }
            ASSERT_EQ(changes[base + 6].dest, this->recordPath(1, 2, copies[i]));
        }
        // The temporary file is gone and the copy is complete
        ASSERT_FALSE(fileExists(temporary));
        Record written;
        ASSERT_TRUE(parseFile(this->recordPath(1, 2, copies.back()), written));
        ASSERT_EQ(written.data, data);
    }
}

// SVC-FCS-013 (kill), SVC-FCS-040 (failure)
void FileComponentStoreTester::InterruptedStore(Mode mode, bool kill) {
    const Bytes newData = pattern(700, 50);
    const Bytes valueA = pattern(300, 70);
    const Bytes valueB = pattern(310, 71);
    //! What storage holds before the interrupted store
    struct Start {
        const char* name;
        std::function<void(FileComponentStoreTester&)> setup;  //!< Puts the record files in place
        bool hasPrevious;                                      //!< Whether a value loads before the store
        Bytes previous;                                        //!< That value
        Status emptyStatus;                                    //!< Status of a load before the store otherwise
    };
    std::vector<Start> starts;
    // 0 to 3 stores completed OK
    for (U32 previousStores = 0; previousStores < 4; previousStores++) {
        starts.push_back({"stores",
                          [previousStores](FileComponentStoreTester& tester) {
                              for (U32 i = 0; i < previousStores; i++) {
                                  ASSERT_EQ(tester.store(1, 2, 7, pattern(600, i + 1)).status, Status::OK);
                              }
                          },
                          previousStores > 0, pattern(600, previousStores), Status::NOT_FOUND});
    }
    // Crafted copies: generations of A and B, and the damage done to each
    struct Crafted {
        const char* name;
        U32 generationA;
        U32 generationB;
        Damage damageA;  //!< NUM_DAMAGES for none
        Damage damageB;  //!< NUM_DAMAGES for none
        char current;    //!< Copy a load returns: 'a', 'b', or 'n' for none
    };
    const Damage none = Damage::NUM_DAMAGES;
    const Crafted crafted[] = {
        {"wrap, A newer", 0xFFFFFFFFU, 0xFFFFFFFEU, none, none, 'a'},
        {"wrap, B newer", 0xFFFFFFFFU, 0, none, none, 'b'},
        {"equal generations, different data", 5, 5, none, none, 'a'},
        {"generations 2^31 apart", 0, 0x80000000U, none, none, 'a'},
        {"A corrupt", 5, 4, Damage::DATA_BIT, none, 'b'},
        {"B corrupt", 4, 5, none, Damage::CRC_BIT, 'a'},
        {"A absent", 5, 4, Damage::ABSENT, none, 'b'},
        {"B absent", 4, 5, none, Damage::ABSENT, 'a'},
        {"both corrupt", 5, 4, Damage::DATA_BIT, Damage::ZERO_SIZE, 'n'},
    };
    for (const Crafted& state : crafted) {
        starts.push_back({state.name,
                          [state, valueA, valueB, none](FileComponentStoreTester& tester) {
                              tester.writeRecordFile('a', recordOf(state.generationA, valueA));
                              tester.writeRecordFile('b', recordOf(state.generationB, valueB));
                              if (state.damageA != none) {
                                  static_cast<void>(tester.damage(1, 2, 'a', valueA.size(), state.damageA));
                              }
                              if (state.damageB != none) {
                                  static_cast<void>(tester.damage(1, 2, 'b', valueB.size(), state.damageB));
                              }
                          },
                          state.current != 'n', (state.current == 'a') ? valueA : valueB, Status::CORRUPT});
    }
    for (const Start& start : starts) {
        U32 numCalls = 0;
        // The first pass interrupts nothing and counts the Os calls of the store; the others interrupt one call each
        for (U32 pass = 0; pass <= numCalls; pass++) {
            const U32 index = (pass == 0) ? 0xFFFFFFFFU : (pass - 1);
            SCOPED_TRACE(std::string(start.name) + ", call " + std::to_string(index));
            TestEnvironment env;
            std::unique_ptr<FileComponentStoreTester> tester(new FileComponentStoreTester(env, mode));
            start.setup(*tester);
            if (pass == 0) {
                // The start state is what it claims to be
                const Done before = tester->load(1, 2, 7, MAX_SIZE);
                ASSERT_EQ(before.status, start.hasPrevious ? Status(Status::OK) : start.emptyStatus);
                if (start.hasPrevious) {
                    ASSERT_EQ(bytesOf(before.data), start.previous);
                }
            }
            tester->clearAll();
            // The store, with the Os call at this index failing, or the process dying there
            env.storage.failCall(index, kill);
            const Done done = tester->store(1, 2, 7, newData);
            const bool interrupted = pass > 0;
            if (pass == 0) {
                numCalls = env.storage.fallibleCalls();
                ASSERT_GT(numCalls, 5U);
            }
            if (done.status != Status::OK) {
                ASSERT_EQ(done.status, Status::STORAGE_ERROR);
                ASSERT_TRUE(interrupted);
                ASSERT_GE(tester->eventHistory_StorageError->size(), 1U);
            }
            env.storage.revive();
            if (kill) {
                // The process restarts
                tester.reset(new FileComponentStoreTester(env, mode));
            }
            // The load returns the previous or the new value, never anything else
            const Done loaded = tester->load(1, 2, 7, MAX_SIZE);
            if ((done.status == Status::OK) && (not kill)) {
                // SVC-FCS-005: a store completed OK is what loads
                ASSERT_EQ(loaded.status, Status::OK);
                ASSERT_EQ(bytesOf(loaded.data), newData);
            } else if (not start.hasPrevious) {
                // No previous value: as before the store, or the new value
                if (loaded.status == Status::OK) {
                    ASSERT_EQ(bytesOf(loaded.data), newData);
                } else {
                    ASSERT_EQ(loaded.status, start.emptyStatus);
                }
            } else {
                ASSERT_EQ(loaded.status, Status::OK);
                const Bytes value = bytesOf(loaded.data);
                ASSERT_TRUE((value == start.previous) || (value == newData));
            }
            if (not interrupted) {
                ASSERT_EQ(done.status, Status::OK);
                ASSERT_EQ(bytesOf(loaded.data), newData);
            }
            // The record stays usable: the next store completes OK and loads
            const Bytes next = pattern(10, 60);
            ASSERT_EQ(tester->store(1, 2, 7, next).status, Status::OK);
            tester->expectLoad(1, 2, 7, next);
        }
    }

    // Both copies unreadable (SDD section 4): the store must not take them for absent and write a first store.
    // A holds the current value and B an older one; were A replaced with generation 1 and the store then stopped
    // before B, the older value would load
    const Damage unreadable[] = {Damage::OPEN,     Damage::SIZE_CALL,  Damage::READ_HEADER, Damage::READ_DATA,
                                 Damage::READ_CRC, Damage::SHORT_DATA, Damage::SHORT_CRC};
    for (const Damage damageA : unreadable) {
        for (const Damage damageB : unreadable) {
            SCOPED_TRACE("unreadable A " + std::to_string(static_cast<U32>(damageA)) + ", B " +
                         std::to_string(static_cast<U32>(damageB)));
            TestEnvironment env;
            std::unique_ptr<FileComponentStoreTester> tester(new FileComponentStoreTester(env, mode));
            tester->writeRecordFile('a', recordOf(9, valueA));
            tester->writeRecordFile('b', recordOf(8, valueB));
            const Bytes fileA = readFile(tester->recordPath(1, 2, 'a'));
            const Bytes fileB = readFile(tester->recordPath(1, 2, 'b'));
            static_cast<void>(tester->damage(1, 2, 'a', valueA.size(), damageA));
            static_cast<void>(tester->damage(1, 2, 'b', valueB.size(), damageB));
            // The third failure of the reviewed scenario: it is never reached
            env.storage.failOp(Op::RENAME, ".b", Os::FileSystem::NO_PERMISSION);
            tester->clearAll();
            ASSERT_EQ(tester->store(1, 2, 7, newData).status, Status::STORAGE_ERROR);
            ASSERT_EQ(tester->eventsSize, 1U);
            tester->expectStorageError(1, 2, StorageOp::READ,
                                       (damageA == Damage::OPEN) ? static_cast<I32>(Os::File::NO_PERMISSION)
                                                                 : static_cast<I32>(Os::File::OTHER_ERROR));
            // Nothing on storage changed: no file was opened for writing, renamed or removed
            ASSERT_EQ(env.storage.count(Op::OPEN, ".tmp"), 0U);
            ASSERT_EQ(env.storage.count(Op::WRITE), 0U);
            ASSERT_EQ(env.storage.count(Op::RENAME), 0U);
            ASSERT_EQ(env.storage.count(Op::REMOVE), 0U);
            ASSERT_EQ(readFile(tester->recordPath(1, 2, 'a')), fileA);
            ASSERT_EQ(readFile(tester->recordPath(1, 2, 'b')), fileB);
            env.storage.revive();
            if (kill) {
                tester.reset(new FileComponentStoreTester(env, mode));
            }
            // The previous value loads, and the record stays usable
            tester->expectLoad(1, 2, 7, valueA);
            ASSERT_EQ(tester->store(1, 2, 7, newData).status, Status::OK);
            tester->expectLoad(1, 2, 7, newData);
        }
    }
    // Both copies stay unreadable: stores keep failing and loads complete CORRUPT until an erase removes the files
    {
        TestEnvironment env;
        std::unique_ptr<FileComponentStoreTester> tester(new FileComponentStoreTester(env, mode));
        tester->writeRecordFile('a', recordOf(9, valueA));
        tester->writeRecordFile('b', recordOf(8, valueB));
        const U32 always = 1000;
        env.storage.failOp(Op::READ, ".a", Os::File::OTHER_ERROR, 0, always);
        env.storage.failOp(Op::SIZE, ".b", Os::File::OTHER_ERROR, 0, always);
        for (U32 i = 0; i < 3; i++) {
            tester->clearAll();
            ASSERT_EQ(tester->store(1, 2, 7, newData).status, Status::STORAGE_ERROR);
            tester->expectStorageError(1, 2, StorageOp::READ, static_cast<I32>(Os::File::OTHER_ERROR));
            tester->expectLoadFails(1, 2, 7, valueA.size(), Status::CORRUPT);
        }
        // The erase works with the faults still armed, and the next store is a first store
        tester->clearAll();
        tester->eraseRecord(1, 2, Fw::CmdResponse::OK);
        ASSERT_EQ(tester->store(1, 2, 7, newData).status, Status::OK);
        ASSERT_EQ(tester->eventHistory_StorageError->size(), 0U);
        env.storage.revive();
        tester->expectLoad(1, 2, 7, newData);
    }
    // One copy unreadable and the other absent or with bad content: not that case, the store writes
    for (const Damage other : {Damage::ABSENT, Damage::DATA_BIT, Damage::MAGIC, Damage::ZERO_SIZE}) {
        for (const char unreadableCopy : {'a', 'b'}) {
            SCOPED_TRACE("unreadable " + std::string(1, unreadableCopy) + ", other " +
                         std::to_string(static_cast<U32>(other)));
            TestEnvironment env;
            std::unique_ptr<FileComponentStoreTester> tester(new FileComponentStoreTester(env, mode));
            tester->writeRecordFile('a', recordOf(9, valueA));
            tester->writeRecordFile('b', recordOf(8, valueB));
            static_cast<void>(tester->damage(1, 2, (unreadableCopy == 'a') ? 'b' : 'a', valueA.size(), other));
            static_cast<void>(tester->damage(1, 2, unreadableCopy, valueA.size(), Damage::READ_HEADER));
            tester->clearAll();
            ASSERT_EQ(tester->store(1, 2, 7, newData).status, Status::OK);
            ASSERT_EQ(tester->eventsSize, 0U);
            tester->expectLoad(1, 2, 7, newData);
        }
    }
}

// SVC-FCS-014
void FileComponentStoreTester::NewestValidCopy() {
    const Bytes dataA = pattern(30, 1);
    const Bytes dataB = pattern(40, 2);
    // B newer
    this->writeRecordFile('a', recordOf(7, dataA));
    this->writeRecordFile('b', recordOf(9, dataB));
    this->clearAll();
    this->expectLoad(1, 2, 7, dataB);
    ASSERT_EVENTS_SIZE(0);
    // The newer header is read first: B before A
    size_t firstDataReadA = 0;
    size_t firstDataReadB = 0;
    U32 readsA = 0;
    U32 readsB = 0;
    for (size_t i = 0; i < this->env.storage.calls.size(); i++) {
        const StorageFaults::Call& call = this->env.storage.calls[i];
        if (call.op == Op::READ) {
            const bool isA = call.path == this->recordPath(1, 2, 'a');
            U32& reads = isA ? readsA : readsB;
            reads++;
            if (reads == 2) {
                (isA ? firstDataReadA : firstDataReadB) = i;
            }
        }
    }
    ASSERT_LT(firstDataReadB, firstDataReadA);
    // A newer
    this->writeRecordFile('a', recordOf(10, dataA));
    this->expectLoad(1, 2, 7, dataA);
    // Equal generations: copy A
    this->writeRecordFile('b', recordOf(10, dataB));
    this->expectLoad(1, 2, 7, dataA);
    // The newest copy does not verify: the older valid copy is returned
    static_cast<void>(this->damage(1, 2, 'a', 30, Damage::DATA_BIT));
    this->clearAll();
    this->expectLoad(1, 2, 7, dataB);
    ASSERT_EVENTS_RecordCopyInvalid_SIZE(1);
    // After stores, the load follows the most recent store
    for (U32 i = 0; i < 5; i++) {
        ASSERT_EQ(this->store(1, 2, 7, pattern(25, 10 + i)).status, Status::OK);
        this->expectLoad(1, 2, 7, pattern(25, 10 + i));
    }
}

// SVC-FCS-015, SVC-FCS-016
void FileComponentStoreTester::OneCopyBad() {
    const Bytes dataA = pattern(30, 1);
    const Bytes dataB = pattern(40, 2);
    struct Setup {
        U32 generationA;
        U32 generationB;
    };
    // Copy B newer, copy A newer, equal
    const Setup setups[] = {{5, 6}, {6, 5}, {1, 1}};
    for (const Setup& setup : setups) {
        for (U32 kind = 0; kind < static_cast<U32>(Damage::NUM_DAMAGES); kind++) {
            for (const char copy : {'a', 'b'}) {
                this->env.storage.revive();
                this->writeRecordFile('a', recordOf(setup.generationA, dataA));
                this->writeRecordFile('b', recordOf(setup.generationB, dataB));
                const Defect defect = this->damage(1, 2, copy, (copy == 'a') ? 30 : 40, static_cast<Damage>(kind));
                this->clearAll();
                // The load completes OK from the other copy
                this->expectLoad(1, 2, 7, (copy == 'a') ? dataB : dataA);
                // One low warning names the rejected copy and its defect
                ASSERT_EVENTS_SIZE(1);
                ASSERT_EVENTS_RecordCopyInvalid_SIZE(1);
                ASSERT_EVENTS_RecordCopyInvalid(0, 1, 2, (copy == 'a') ? Copy::A : Copy::B, defect);
                // A load repairs nothing: the next one reports the same (faults on Os calls are spent)
                ASSERT_EQ(this->env.storage.count(Op::WRITE), 0U);
            }
        }
    }
    // A record larger than a chunk: the older copy is verified in pieces, and its defect is still found
    this->env.storage.revive();
    const Bytes large = pattern(1300, 3);
    this->writeRecordFile('a', recordOf(2, large));
    this->writeRecordFile('b', recordOf(1, large));
    Bytes bytes = readFile(this->recordPath(1, 2, 'b'));
    bytes[HEADER_SIZE + 1299] ^= 0x10;
    writeFile(this->recordPath(1, 2, 'b'), bytes);
    this->clearAll();
    this->expectLoad(1, 2, 7, large);
    ASSERT_EVENTS_RecordCopyInvalid(0, 1, 2, Copy::B, Defect::CRC);
    // A read failure in the middle of the pieces
    this->writeRecordFile('b', recordOf(1, large));
    this->env.storage.failOp(Op::READ, ".b", Os::File::OTHER_ERROR, 2);
    this->clearAll();
    this->expectLoad(1, 2, 7, large);
    ASSERT_EVENTS_RecordCopyInvalid(0, 1, 2, Copy::B, Defect::READ);
    // A short read in the middle of the pieces
    this->env.storage.revive();
    this->env.storage.failOp(Op::READ, ".b", Os::File::OP_OK, 2, 1, StorageFaults::Effect::SHORT);
    this->clearAll();
    this->expectLoad(1, 2, 7, large);
    ASSERT_EVENTS_RecordCopyInvalid(0, 1, 2, Copy::B, Defect::READ);
}

// SVC-FCS-017, SVC-FCS-022
void FileComponentStoreTester::BothCopiesBad() {
    const Bytes data = pattern(30, 1);
    for (U32 kindA = 0; kindA < static_cast<U32>(Damage::NUM_DAMAGES); kindA++) {
        for (U32 kindB = 0; kindB < static_cast<U32>(Damage::NUM_DAMAGES); kindB++) {
            if ((static_cast<Damage>(kindA) == Damage::ABSENT) && (static_cast<Damage>(kindB) == Damage::ABSENT)) {
                // No copy at all is NOT_FOUND: see NotFound
                continue;
            }
            this->env.storage.revive();
            this->writeRecordFile('a', recordOf(3, data));
            this->writeRecordFile('b', recordOf(2, data));
            const Defect defectA = this->damage(1, 2, 'a', 30, static_cast<Damage>(kindA));
            const Defect defectB = this->damage(1, 2, 'b', 30, static_cast<Damage>(kindB));
            this->clearAll();
            // CORRUPT with size zero
            this->expectLoadFails(1, 2, 7, MAX_SIZE, Status::CORRUPT);
            // One high warning with both defects
            ASSERT_EVENTS_SIZE(1);
            ASSERT_EVENTS_RecordCorrupt_SIZE(1);
            ASSERT_EVENTS_RecordCorrupt(0, 1, 2, defectA, defectB);
        }
    }
    // The next store repairs the record
    this->env.storage.revive();
    ASSERT_EQ(this->store(1, 2, 7, data).status, Status::OK);
    this->clearAll();
    this->expectLoad(1, 2, 7, data);
    ASSERT_EVENTS_SIZE(0);
}

// SVC-FCS-018, SVC-FCS-022
void FileComponentStoreTester::NotFound() {
    // Another record exists
    ASSERT_EQ(this->store(1, 3, 7, pattern(10, 1)).status, Status::OK);
    this->clearAll();
    this->expectLoadFails(1, 2, 7, 100, Status::NOT_FOUND);
    // One low warning, and no other event
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_RecordNotFound_SIZE(1);
    ASSERT_EVENTS_RecordNotFound(0, 1, 2);
    // A temporary file alone is not a record: a load never reads it
    this->writeRecordFile('t', recordOf(1, pattern(10, 2)));
    this->clearAll();
    this->expectLoadFails(1, 2, 7, 100, Status::NOT_FOUND);
    ASSERT_EVENTS_RecordNotFound(0, 1, 2);
    ASSERT_EQ(this->env.storage.count(Op::OPEN, ".tmp"), 0U);
    // Every load of the missing record reports it
    this->expectLoadFails(1, 2, 7, 100, Status::NOT_FOUND);
    ASSERT_EVENTS_RecordNotFound_SIZE(2);
}

// SVC-FCS-019, SVC-FCS-022
void FileComponentStoreTester::TagMismatch() {
    const Bytes data = pattern(30, 1);
    ASSERT_EQ(this->store(1, 2, 0x80000001U, data).status, Status::OK);
    for (const U32 tag : {0x80000000U, 0x80000002U, 0x00000001U, 0U, 0xFFFFFFFFU}) {
        this->clearAll();
        this->expectLoadFails(1, 2, tag, 100, Status::TAG_MISMATCH);
        ASSERT_EVENTS_SIZE(1);
        this->expectLoadRejected(1, 2, Status::TAG_MISMATCH);
    }
    this->expectLoad(1, 2, 0x80000001U, data);
}

// SVC-FCS-020, SVC-FCS-022
void FileComponentStoreTester::BufferTooSmall() {
    for (const FwSizeType size : {static_cast<FwSizeType>(2), static_cast<FwSizeType>(600), MAX_SIZE}) {
        const Bytes data = pattern(size, 1);
        ASSERT_EQ(this->store(1, 2, 7, data).status, Status::OK);
        // One byte short
        this->clearAll();
        this->expectLoadFails(1, 2, 7, size - 1, Status::BUFFER_TOO_SMALL);
        ASSERT_EVENTS_SIZE(1);
        this->expectLoadRejected(1, 2, Status::BUFFER_TOO_SMALL);
        // Exactly the record size
        const Done exact = this->load(1, 2, 7, size);
        ASSERT_EQ(exact.status, Status::OK);
        ASSERT_EQ(bytesOf(exact.data), data);
        // One byte more: the size returned is the record size
        const Done larger = this->load(1, 2, 7, size + 1);
        ASSERT_EQ(larger.status, Status::OK);
        ASSERT_EQ(bytesOf(larger.data), data);
    }
}

// SVC-FCS-021
void FileComponentStoreTester::FailurePrecedence() {
    const Bytes data = pattern(1300, 1);
    ASSERT_EQ(this->store(1, 2, 7, data).status, Status::OK);
    // Wrong tag and short buffer: TAG_MISMATCH
    this->clearAll();
    this->expectLoadFails(1, 2, 8, 1299, Status::TAG_MISMATCH);
    this->expectLoadRejected(1, 2, Status::TAG_MISMATCH);
    // Short buffer only: BUFFER_TOO_SMALL
    this->clearAll();
    this->expectLoadFails(1, 2, 7, 1299, Status::BUFFER_TOO_SMALL);
    this->expectLoadRejected(1, 2, Status::BUFFER_TOO_SMALL);
    // One copy corrupt, wrong tag and short buffer: the valid copy decides, TAG_MISMATCH
    static_cast<void>(this->damage(1, 2, 'a', 1, Damage::CRC_BIT));
    this->clearAll();
    this->expectLoadFails(1, 2, 8, 1299, Status::TAG_MISMATCH);
    ASSERT_EVENTS_RecordCopyInvalid(0, 1, 2, Copy::A, Defect::CRC);
    this->clearAll();
    this->expectLoadFails(1, 2, 7, 1299, Status::BUFFER_TOO_SMALL);
    ASSERT_EVENTS_RecordCopyInvalid(0, 1, 2, Copy::A, Defect::CRC);
    // Both copies corrupt, wrong tag and short buffer: CORRUPT, decided though the data does not fit the buffer
    static_cast<void>(this->damage(1, 2, 'b', 1, Damage::DATA_BIT));
    this->clearAll();
    this->expectLoadFails(1, 2, 8, 1299, Status::CORRUPT);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_RecordCorrupt(0, 1, 2, Defect::CRC, Defect::CRC);
    // Both copies corrupt and wrong tag, buffer large enough: CORRUPT
    this->clearAll();
    this->expectLoadFails(1, 2, 8, MAX_SIZE, Status::CORRUPT);
    // Both copies corrupt and short buffer, right tag: CORRUPT
    this->clearAll();
    this->expectLoadFails(1, 2, 7, 1, Status::CORRUPT);
    ASSERT_EVENTS_StoreRejected_SIZE(0);
    ASSERT_EVENTS_LoadRejected_SIZE(0);
}

// SVC-FCS-023
void FileComponentStoreTester::StorageError() {
    struct Case {
        Op op;
        const char* suffix;
        I32 status;
        U32 skip;
        StorageFaults::Effect effect;
        StorageOp reportedOp;
        I32 reportedStatus;
    };
    const StorageFaults::Effect fail = StorageFaults::Effect::FAIL;
    const StorageFaults::Effect shortWrite = StorageFaults::Effect::SHORT;
    const Case cases[] = {
        {Op::OPEN, ".tmp", Os::File::NO_PERMISSION, 0, fail, StorageOp::OPEN, Os::File::NO_PERMISSION},
        {Op::OPEN, ".tmp", Os::File::NO_SPACE, 0, fail, StorageOp::OPEN, Os::File::NO_SPACE},
        // The three writes: header, data, checksum
        {Op::WRITE, ".tmp", Os::File::NO_SPACE, 0, fail, StorageOp::WRITE, Os::File::NO_SPACE},
        {Op::WRITE, ".tmp", Os::File::NOT_OPENED, 1, fail, StorageOp::WRITE, Os::File::NOT_OPENED},
        {Op::WRITE, ".tmp", Os::File::OTHER_ERROR, 2, fail, StorageOp::WRITE, Os::File::OTHER_ERROR},
        // A write that reports success but transfers fewer bytes
        {Op::WRITE, ".tmp", Os::File::OP_OK, 0, shortWrite, StorageOp::WRITE, Os::File::OTHER_ERROR},
        {Op::WRITE, ".tmp", Os::File::OP_OK, 1, shortWrite, StorageOp::WRITE, Os::File::OTHER_ERROR},
        {Op::WRITE, ".tmp", Os::File::OP_OK, 2, shortWrite, StorageOp::WRITE, Os::File::OTHER_ERROR},
        {Op::FLUSH, ".tmp", Os::File::OTHER_ERROR, 0, fail, StorageOp::FLUSH, Os::File::OTHER_ERROR},
        {Op::RENAME, ".tmp", Os::FileSystem::NO_PERMISSION, 0, fail, StorageOp::RENAME, Os::FileSystem::NO_PERMISSION},
        {Op::RENAME, ".tmp", Os::FileSystem::BUSY, 0, fail, StorageOp::RENAME, Os::FileSystem::BUSY},
    };
    U32 caseNumber = 0;
    U32 failures = 0;
    for (const Case& testCase : cases) {
        caseNumber++;
        // On a first store (copy A, then copy B with the fault one copy later) and on a later store
        for (U32 variant = 0; variant < 3; variant++) {
            const U16 record = static_cast<U16>(variant);
            const Bytes previous = pattern(20, 1);
            if (variant == 2) {
                ASSERT_EQ(this->store(1, record, 7, previous).status, Status::OK);
            }
            const U32 callsPerCopy = (testCase.op == Op::WRITE) ? 3 : 1;
            this->env.storage.failOp(testCase.op, testCase.suffix, testCase.status,
                                     testCase.skip + ((variant == 1) ? callsPerCopy : 0), 1, testCase.effect);
            this->clearAll();
            // Keep the event limit (SVC-FCS-045) out of this test
            this->passEventInterval();
            const Done done = this->store(1, record, 7, pattern(30, 2));
            this->env.storage.revive();
            // STORAGE_ERROR with one high warning naming the operation and its status
            ASSERT_EQ(done.status, Status::STORAGE_ERROR) << caseNumber << " " << variant;
            ASSERT_EVENTS_SIZE(1);
            this->expectStorageError(1, record, testCase.reportedOp, testCase.reportedStatus);
            // The temporary file of a failed write, flush or rename is removed
            ASSERT_EQ(this->env.storage.count(Op::REMOVE, ".tmp"), (testCase.op == Op::OPEN) ? 0U : 1U);
            ASSERT_FALSE(fileExists(this->recordPath(1, record, 't'))) << caseNumber << " " << variant;
            // The failure is counted
            failures++;
            ASSERT_TLM_RequestsFailed(this->tlmHistory_RequestsFailed->size() - 1, failures);
            // SVC-FCS-040: the previous or the new value loads
            if (variant == 0) {
                this->expectLoadFails(1, record, 7, 100, Status::NOT_FOUND);
                failures++;
            } else if (variant == 1) {
                this->expectLoad(1, record, 7, pattern(30, 2));
            } else {
                this->expectLoad(1, record, 7, previous);
            }
            // Clean up for the next case
            this->eraseRecord(1, record, Fw::CmdResponse::OK);
        }
    }
    // The removal of the temporary file is best effort: its failure changes neither the status nor the events
    for (const Op op : {Op::WRITE, Op::FLUSH, Op::RENAME}) {
        const Bytes previous = pattern(20, 3);
        ASSERT_EQ(this->store(1, 3, 7, previous).status, Status::OK);
        const I32 status =
            (op == Op::RENAME) ? static_cast<I32>(Os::FileSystem::NO_SPACE) : static_cast<I32>(Os::File::NO_SPACE);
        this->env.storage.failOp(op, ".tmp", status);
        this->env.storage.failOp(Op::REMOVE, ".tmp", Os::FileSystem::NO_PERMISSION);
        this->clearAll();
        this->passEventInterval();
        ASSERT_EQ(this->store(1, 3, 7, pattern(30, 4)).status, Status::STORAGE_ERROR);
        this->env.storage.revive();
        ASSERT_EVENTS_SIZE(1);
        const StorageOp reported =
            (op == Op::WRITE) ? StorageOp::WRITE : ((op == Op::FLUSH) ? StorageOp::FLUSH : StorageOp::RENAME);
        this->expectStorageError(1, 3, reported, status);
        ASSERT_EQ(this->env.storage.count(Op::REMOVE, ".tmp"), 1U);
        ASSERT_TRUE(fileExists(this->recordPath(1, 3, 't')));
        // The previous value loads, and the next store overwrites the leftover temporary file
        this->expectLoad(1, 3, 7, previous);
        ASSERT_EQ(this->store(1, 3, 7, pattern(30, 5)).status, Status::OK);
        ASSERT_FALSE(fileExists(this->recordPath(1, 3, 't')));
        this->expectLoad(1, 3, 7, pattern(30, 5));
    }
}

// SVC-FCS-024
void FileComponentStoreTester::WriteOnRequest() {
    const Bytes data = pattern(100, 1);
    U32 completions = 0;
    // At the completion call the record is on storage, complete, in both copies
    this->onStoreDone = [&](const Done& done) {
        completions++;
        ASSERT_EQ(done.status, Status::OK);
        for (const char copy : {'a', 'b'}) {
            Record record;
            ASSERT_TRUE(parseFile(this->recordPath(1, done.recordNumber, copy), record));
            ASSERT_EQ(record.data, data);
        }
        ASSERT_FALSE(fileExists(this->recordPath(1, done.recordNumber, 't')));
        ASSERT_EQ(this->env.storage.count(Op::FLUSH), 2U);
        ASSERT_EQ(this->env.storage.count(Op::RENAME), 2U);
    };
    for (U16 record = 0; record < 3; record++) {
        this->clearAll();
        this->sendStore(1, record, 7, this->newBuffer(data));
        // Dispatching the request alone writes and completes it: no schedule call is needed
        this->dispatchAll();
        ASSERT_EQ(completions, record + 1U);
        ASSERT_EQ(this->storeDone.size(), 1U);
    }
    // A schedule call in ON_REQUEST mode is ignored
    this->clearAll();
    this->sched();
    ASSERT_EQ(this->env.storage.calls.size(), 0U);
    ASSERT_EQ(this->storeDone.size(), 0U);
}

// SVC-FCS-025
void FileComponentStoreTester::WriteOnSchedule() {
    U32 completions = 0;
    this->onStoreDone = [&](const Done& done) {
        completions++;
        ASSERT_EQ(done.status, Status::OK);
        // Written, then completed
        Record record;
        ASSERT_TRUE(parseFile(this->recordPath(static_cast<U16>(done.port), done.recordNumber, 'a'), record));
        ASSERT_EQ(record.data, bytesOf(done.data));
    };
    this->clearAll();
    // Stores of three records of two clients
    this->sendStore(1, 0, 7, this->newBuffer(pattern(10, 1)));
    this->sendStore(1, 7, 7, this->newBuffer(pattern(20, 2)));
    this->sendStore(7, 0, 7, this->newBuffer(pattern(30, 3)));
    this->dispatchAll();
    // Nothing is written or completed before the schedule call
    ASSERT_EQ(this->env.storage.calls.size(), 0U);
    ASSERT_EQ(this->storeDone.size(), 0U);
    ASSERT_EQ(this->env.listFiles().size(), 0U);
    ASSERT_TLM_StoresPending(this->tlmHistory_StoresPending->size() - 1, 3);
    // The schedule call writes and completes each of them
    this->sched();
    ASSERT_EQ(completions, 3U);
    ASSERT_EQ(this->storeDone.size(), 3U);
    ASSERT_EQ(this->env.listFiles().size(), 6U);
    ASSERT_TLM_StoresPending(this->tlmHistory_StoresPending->size() - 1, 0);
    ASSERT_TLM_StoresCompleted(this->tlmHistory_StoresCompleted->size() - 1, 3);
    // A schedule call with nothing held does nothing
    this->clearAll();
    this->sched();
    ASSERT_EQ(this->env.storage.calls.size(), 0U);
    ASSERT_EQ(this->storeDone.size(), 0U);
    this->onStoreDone = nullptr;
    this->expectLoad(1, 0, 7, pattern(10, 1));
    this->expectLoad(1, 7, 7, pattern(20, 2));
    this->expectLoad(7, 0, 7, pattern(30, 3));
    // A held store whose write fails completes STORAGE_ERROR at the schedule call, the others OK
    this->clearAll();
    Fw::Buffer failing = this->newBuffer(pattern(10, 4));
    this->sendStore(1, 1, 7, failing);
    this->sendStore(1, 2, 7, this->newBuffer(pattern(10, 5)));
    this->dispatchAll();
    this->env.storage.failOp(Op::FLUSH, "c1_r1.tmp", Os::File::OTHER_ERROR);
    this->sched();
    ASSERT_EQ(this->storeDone.size(), 2U);
    ASSERT_EQ(this->storeDone[0].status, Status::STORAGE_ERROR);
    ASSERT_EQ(this->storeDone[0].data.getContext(), failing.getContext());
    ASSERT_EQ(this->storeDone[1].status, Status::OK);
    ASSERT_TLM_StoresPending(this->tlmHistory_StoresPending->size() - 1, 0);
}

// SVC-FCS-026
void FileComponentStoreTester::Superseded() {
    this->clearAll();
    Fw::Buffer first = this->newBuffer(pattern(10, 1));
    Fw::Buffer second = this->newBuffer(pattern(20, 2));
    Fw::Buffer third = this->newBuffer(pattern(30, 3));
    Fw::Buffer other = this->newBuffer(pattern(40, 4));
    this->sendStore(1, 2, 7, first);
    this->sendStore(1, 3, 7, other);
    this->dispatchAll();
    ASSERT_EQ(this->storeDone.size(), 0U);
    // The second store of the record completes the first one SUPERSEDED, with the first one's buffer
    this->sendStore(1, 2, 8, second);
    this->dispatchAll();
    ASSERT_EQ(this->storeDone.size(), 1U);
    ASSERT_EQ(this->storeDone[0].status, Status::SUPERSEDED);
    ASSERT_EQ(this->storeDone[0].port, 1);
    ASSERT_EQ(this->storeDone[0].recordNumber, 2);
    ASSERT_EQ(this->storeDone[0].data.getContext(), first.getContext());
    ASSERT_EQ(this->storeDone[0].data.getData(), first.getData());
    ASSERT_EQ(this->storeDone[0].data.getSize(), first.getSize());
    // And the third the second
    this->sendStore(1, 2, 9, third);
    this->dispatchAll();
    ASSERT_EQ(this->storeDone.size(), 2U);
    ASSERT_EQ(this->storeDone[1].status, Status::SUPERSEDED);
    ASSERT_EQ(this->storeDone[1].data.getContext(), second.getContext());
    // SUPERSEDED is neither a failure nor a completed store, it has no event, and two stores stay held
    ASSERT_EVENTS_SIZE(0);
    ASSERT_TLM_RequestsFailed(this->tlmHistory_RequestsFailed->size() - 1, 0);
    ASSERT_TLM_StoresCompleted(this->tlmHistory_StoresCompleted->size() - 1, 0);
    ASSERT_TLM_StoresPending(this->tlmHistory_StoresPending->size() - 1, 2);
    ASSERT_EQ(this->env.storage.calls.size(), 0U);
    // The schedule call writes only the last store of the record, and the other record
    this->sched();
    ASSERT_EQ(this->storeDone.size(), 4U);
    ASSERT_EQ(this->storeDone[2].status, Status::OK);
    ASSERT_EQ(this->storeDone[2].data.getContext(), third.getContext());
    ASSERT_EQ(this->storeDone[3].status, Status::OK);
    ASSERT_EQ(this->storeDone[3].data.getContext(), other.getContext());
    ASSERT_EQ(this->env.storage.count(Op::RENAME), 4U);
    this->expectLoad(1, 2, 9, pattern(30, 3));
    this->expectLoad(1, 3, 7, pattern(40, 4));
}

// SVC-FCS-027
void FileComponentStoreTester::ModeIgnoresConnection(bool connectSched) {
    const Bytes data = pattern(10, 1);
    {
        // ON_REQUEST: written and completed at dispatch, with or without the connection
        TestEnvironment env;
        FileComponentStoreTester tester(env, Mode::ON_REQUEST, true, connectSched);
        tester.sendStore(1, 2, 7, tester.newBuffer(data));
        tester.dispatchAll();
        ASSERT_EQ(tester.storeDone.size(), 1U);
        ASSERT_EQ(tester.storeDone[0].status, Status::OK);
        ASSERT_EQ(env.listFiles().size(), 2U);
        ASSERT_EQ(tester.tlmHistory_StoresPending->size(), 1U);
        ASSERT_EQ(tester.tlmHistory_StoresPending->at(0).arg, 0U);
        tester.expectLoad(1, 2, 7, data);
        ASSERT_GT(env.storage.count(Op::READ), 0U);
    }
    {
        // ON_SCHEDULE: held at dispatch, with or without the connection
        TestEnvironment env;
        FileComponentStoreTester tester(env, Mode::ON_SCHEDULE, true, connectSched);
        env.storage.clearLog();
        tester.sendStore(1, 2, 7, tester.newBuffer(data));
        tester.dispatchAll();
        ASSERT_EQ(tester.storeDone.size(), 0U);
        ASSERT_EQ(env.listFiles().size(), 0U);
        ASSERT_EQ(tester.tlmHistory_StoresPending->at(0).arg, 1U);
        // The load is answered from the held store
        tester.expectLoad(1, 2, 7, data);
        ASSERT_EQ(env.storage.calls.size(), 0U);
        if (connectSched) {
            tester.sched();
            ASSERT_EQ(tester.storeDone.size(), 1U);
            ASSERT_EQ(tester.storeDone[0].status, Status::OK);
            ASSERT_EQ(env.listFiles().size(), 2U);
        }
    }
}

// SVC-FCS-044, SVC-FCS-005
void FileComponentStoreTester::LoadHeldStore() {
    // A value on storage, then a held store of another value
    ASSERT_EQ(this->store(1, 2, 7, pattern(10, 1)).status, Status::OK);
    this->clearAll();
    Fw::Buffer held = this->newBuffer(pattern(MAX_SIZE, 2));
    this->sendStore(1, 2, 8, held);
    this->dispatchAll();
    // The load returns the held bytes, in the load's own buffer, without any Os call
    const Done loaded = this->load(1, 2, 8, MAX_SIZE);
    ASSERT_EQ(loaded.status, Status::OK);
    ASSERT_EQ(bytesOf(loaded.data), pattern(MAX_SIZE, 2));
    ASSERT_NE(loaded.data.getData(), held.getData());
    ASSERT_EQ(this->env.storage.calls.size(), 0U);
    ASSERT_EVENTS_SIZE(0);
    ASSERT_TLM_LoadsCompleted(this->tlmHistory_LoadsCompleted->size() - 1, 1);
    // The store stays held and its buffer is untouched
    ASSERT_EQ(this->storeDone.size(), 0U);
    ASSERT_EQ(bytesOf(held), pattern(MAX_SIZE, 2));
    // Another record of the client, and the same record of another client, are not answered from it
    this->expectLoadFails(1, 3, 8, 100, Status::NOT_FOUND);
    this->expectLoadFails(2, 2, 8, 100, Status::NOT_FOUND);
    // A superseding store changes what loads
    this->sendStore(1, 2, 9, this->newBuffer(pattern(5, 3)));
    this->dispatchAll();
    this->expectLoad(1, 2, 9, pattern(5, 3));
    // After the schedule call the same value loads from storage
    this->sched();
    this->env.storage.clearLog();
    this->expectLoad(1, 2, 9, pattern(5, 3));
    ASSERT_GT(this->env.storage.calls.size(), 0U);
}

// SVC-FCS-044, SVC-FCS-019, SVC-FCS-020
void FileComponentStoreTester::LoadHeldStoreChecks() {
    this->sendStore(1, 2, 7, this->newBuffer(pattern(100, 1)));
    this->dispatchAll();
    // Another tag
    this->clearAll();
    this->expectLoadFails(1, 2, 8, 100, Status::TAG_MISMATCH);
    ASSERT_EVENTS_SIZE(1);
    this->expectLoadRejected(1, 2, Status::TAG_MISMATCH);
    // One byte short
    this->clearAll();
    this->expectLoadFails(1, 2, 7, 99, Status::BUFFER_TOO_SMALL);
    ASSERT_EVENTS_SIZE(1);
    this->expectLoadRejected(1, 2, Status::BUFFER_TOO_SMALL);
    // Both: TAG_MISMATCH first
    this->clearAll();
    this->expectLoadFails(1, 2, 8, 99, Status::TAG_MISMATCH);
    // Exact size and one more
    this->clearAll();
    const Done exact = this->load(1, 2, 7, 100);
    ASSERT_EQ(exact.status, Status::OK);
    ASSERT_EQ(bytesOf(exact.data), pattern(100, 1));
    const Done larger = this->load(1, 2, 7, 101);
    ASSERT_EQ(larger.status, Status::OK);
    ASSERT_EQ(bytesOf(larger.data), pattern(100, 1));
    ASSERT_EVENTS_SIZE(0);
    // Storage was never read
    ASSERT_EQ(this->env.storage.calls.size(), 0U);
}

// SVC-FCS-028, SVC-FCS-022
void FileComponentStoreTester::InvalidRecord() {
    // The last valid record number is accepted
    ASSERT_EQ(this->store(1, NUM_RECORDS - 1, 7, pattern(10, 1)).status, Status::OK);
    this->expectLoad(1, NUM_RECORDS - 1, 7, pattern(10, 1));
    for (const U16 record : {NUM_RECORDS, static_cast<U16>(NUM_RECORDS + 1), static_cast<U16>(0xFFFF)}) {
        // Store: completed at dispatch in both modes, with the buffer unchanged
        this->clearAll();
        Fw::Buffer buffer = this->newBuffer(pattern(10, 2));
        this->sendStore(1, record, 7, buffer);
        this->dispatchAll();
        ASSERT_EQ(this->storeDone.size(), 1U);
        ASSERT_EQ(this->storeDone[0].status, Status::INVALID_RECORD);
        ASSERT_EQ(this->storeDone[0].recordNumber, record);
        ASSERT_EQ(this->storeDone[0].data.getContext(), buffer.getContext());
        ASSERT_EQ(this->storeDone[0].data.getSize(), 10U);
        ASSERT_EVENTS_SIZE(1);
        this->expectStoreRejected(1, record, Status::INVALID_RECORD);
        // Load: size zero
        this->clearAll();
        this->expectLoadFails(1, record, 7, 100, Status::INVALID_RECORD);
        ASSERT_EVENTS_SIZE(1);
        this->expectLoadRejected(1, record, Status::INVALID_RECORD);
        // No storage access
        ASSERT_EQ(this->env.storage.calls.size(), 0U);
    }
    // An invalid record number is reported before an invalid buffer
    this->clearAll();
    this->sendStore(1, NUM_RECORDS, 7, Fw::Buffer(nullptr, 0, 5));
    this->dispatchAll();
    ASSERT_EQ(this->storeDone[0].status, Status::INVALID_RECORD);
    ASSERT_EQ(this->env.listFiles().size(), 2U);
}

// SVC-FCS-029
void FileComponentStoreTester::InvalidBuffer() {
    U8 memory[4] = {1, 2, 3, 4};
    const Fw::Buffer invalid[] = {
        Fw::Buffer(nullptr, 4, 11),    // null address
        Fw::Buffer(memory, 0, 12),     // zero size
        Fw::Buffer(nullptr, 0, 13),    // both
        Fw::Buffer(nullptr, 5000, 14)  // null address, and a size above the limit: INVALID_BUFFER comes first
    };
    for (const Fw::Buffer& buffer : invalid) {
        this->clearAll();
        this->sendStore(1, 2, 7, buffer);
        this->dispatchAll();
        ASSERT_EQ(this->storeDone.size(), 1U);
        ASSERT_EQ(this->storeDone[0].status, Status::INVALID_BUFFER);
        ASSERT_EQ(this->storeDone[0].data.getContext(), buffer.getContext());
        ASSERT_EQ(this->storeDone[0].data.getData(), buffer.getData());
        ASSERT_EVENTS_SIZE(1);
        this->expectStoreRejected(1, 2, Status::INVALID_BUFFER);

        this->clearAll();
        this->sendLoad(1, 2, 7, buffer);
        this->dispatchAll();
        ASSERT_EQ(this->loadDone.size(), 1U);
        ASSERT_EQ(this->loadDone[0].status, Status::INVALID_BUFFER);
        ASSERT_EQ(this->loadDone[0].data.getContext(), buffer.getContext());
        ASSERT_EQ(this->loadDone[0].data.getData(), buffer.getData());
        ASSERT_EQ(this->loadDone[0].data.getSize(), 0U);
        ASSERT_EVENTS_SIZE(1);
        this->expectLoadRejected(1, 2, Status::INVALID_BUFFER);
        ASSERT_EQ(this->env.storage.calls.size(), 0U);
    }
    // The smallest valid buffer is accepted
    ASSERT_EQ(this->store(1, 2, 7, Bytes(1, 9)).status, Status::OK);
    const Done loaded = this->load(1, 2, 7, 1);
    ASSERT_EQ(loaded.status, Status::OK);
    ASSERT_EQ(bytesOf(loaded.data), Bytes(1, 9));
}

// SVC-FCS-030
void FileComponentStoreTester::TooLarge() {
    // At the limit
    const Bytes largest = pattern(MAX_SIZE, 1);
    ASSERT_EQ(this->store(1, 2, 7, largest).status, Status::OK);
    this->expectLoad(1, 2, 7, largest);
    // One byte more: completed at dispatch in both modes, nothing written, the stored record unchanged
    for (const FwSizeType size : {MAX_SIZE + 1, MAX_SIZE * 2}) {
        this->clearAll();
        Fw::Buffer buffer = this->newBuffer(pattern(size, 2));
        this->sendStore(1, 2, 7, buffer);
        this->dispatchAll();
        ASSERT_EQ(this->storeDone.size(), 1U);
        ASSERT_EQ(this->storeDone[0].status, Status::TOO_LARGE);
        ASSERT_EQ(this->storeDone[0].data.getContext(), buffer.getContext());
        ASSERT_EQ(this->storeDone[0].data.getSize(), size);
        ASSERT_EVENTS_SIZE(1);
        this->expectStoreRejected(1, 2, Status::TOO_LARGE);
        ASSERT_EQ(this->env.storage.calls.size(), 0U);
    }
    this->expectLoad(1, 2, 7, largest);
    // A load buffer above the limit is accepted
    const Done loaded = this->load(1, 2, 7, MAX_SIZE + 1);
    ASSERT_EQ(loaded.status, Status::OK);
    ASSERT_EQ(bytesOf(loaded.data), largest);
}

// SVC-FCS-031, SVC-FCS-022
void FileComponentStoreTester::QueueFull() {
    this->clearAll();
    this->fillQueue();
    ASSERT_EQ(this->storeDone.size(), 0U);
    // A store arriving now completes BUSY before the call returns, with its buffer
    Fw::Buffer storeBuffer = this->newBuffer(pattern(10, 1));
    this->sendStore(3, 4, 7, storeBuffer);
    ASSERT_EQ(this->storeDone.size(), 1U);
    ASSERT_EQ(this->storeDone[0].status, Status::BUSY);
    ASSERT_EQ(this->storeDone[0].port, 3);
    ASSERT_EQ(this->storeDone[0].recordNumber, 4);
    ASSERT_EQ(this->storeDone[0].data.getContext(), storeBuffer.getContext());
    ASSERT_EQ(this->storeDone[0].data.getSize(), 10U);
    ASSERT_EVENTS_SIZE(1);
    this->expectStoreRejected(3, 4, Status::BUSY);
    // A load arriving now completes BUSY with size zero
    Fw::Buffer loadBuffer = this->newBuffer(100);
    this->sendLoad(5, 6, 7, loadBuffer);
    ASSERT_EQ(this->loadDone.size(), 1U);
    ASSERT_EQ(this->loadDone[0].status, Status::BUSY);
    ASSERT_EQ(this->loadDone[0].port, 5);
    ASSERT_EQ(this->loadDone[0].recordNumber, 6);
    ASSERT_EQ(this->loadDone[0].data.getContext(), loadBuffer.getContext());
    ASSERT_EQ(this->loadDone[0].data.getSize(), 0U);
    // The store hook emitted StoreRejected and the load hook LoadRejected
    ASSERT_EVENTS_SIZE(2);
    ASSERT_EVENTS_StoreRejected_SIZE(1);
    ASSERT_EVENTS_LoadRejected_SIZE(1);
    ASSERT_EVENTS_LoadRejected(0, 5, 6, Status::BUSY);
    // Nothing was dispatched and storage was not touched
    ASSERT_EQ(this->env.storage.calls.size(), 0U);
    // The queued requests are unaffected; the two BUSY completions are counted as failures
    this->dispatchAll();
    if (this->mode == Mode::ON_SCHEDULE) {
        this->sched();
    }
    ASSERT_EQ(this->storeDone.size(), 1U + TEST_INSTANCE_QUEUE_DEPTH);
    ASSERT_EQ(this->storeDone.back().status, Status::OK);
    ASSERT_TLM_RequestsFailed(this->tlmHistory_RequestsFailed->size() - 1, 2);
    this->expectLoad(0, 0, 1, pattern(16, static_cast<U32>(TEST_INSTANCE_QUEUE_DEPTH - 1)));
    // The BUSY store changed nothing
    this->expectLoadFails(3, 4, 7, 100, Status::NOT_FOUND);
    // With room in the queue again, requests are accepted
    ASSERT_EQ(this->store(3, 4, 7, pattern(10, 1)).status, Status::OK);

    // SVC-FCS-031, SVC-FCS-038: two threads get BUSY at the same time, while the component thread is inside a
    // dispatch. The component thread is held in its first storage write, with the queue full, so that every
    // request of the callers is BUSY whatever the interleaving of the two callers
    static constexpr U32 CALLS = 200;
    static constexpr U32 NUM_CALLERS = 2;
    this->clearAll();
    const U32 failedBefore = this->component.m_requestsFailed.load();
    std::mutex gateMutex;
    std::condition_variable gate;
    bool entered = false;
    bool released = false;
    this->env.storage.onCall = [&](Op op) {
        std::unique_lock<std::mutex> lock(gateMutex);
        if ((op == Op::WRITE) && (not entered)) {
            entered = true;
            gate.notify_all();
            gate.wait(lock, [&]() { return released; });
        }
    };
    // Requests that lead to one storage write: in the write-on-schedule mode the stores are held until the cycle
    U32 numStores = static_cast<U32>(TEST_INSTANCE_QUEUE_DEPTH) - 1;
    for (U32 i = 0; i < numStores; i++) {
        this->sendStore(0, 0, 1, this->newBuffer(pattern(16, i)));
    }
    if (this->mode == Mode::ON_SCHEDULE) {
        this->invoke_to_schedIn(0, 0);
    } else {
        this->sendStore(0, 0, 1, this->newBuffer(pattern(16, numStores)));
        numStores++;
    }
    std::atomic<U32> toDispatch(static_cast<U32>(TEST_INSTANCE_QUEUE_DEPTH));
    std::atomic<U32> dispatchFailures(0);
    std::thread componentThread([&]() {
        for (U32 i = 0; i < toDispatch.load(); i++) {
            if (this->component.doDispatch() != Fw::QueuedComponentBase::MSG_DISPATCH_OK) {
                dispatchFailures++;
            }
        }
    });
    // A failed assertion returns from here: release and join the component thread first, whatever the path
    struct Releaser {
        std::function<void()> release;
        ~Releaser() { release(); }
    } releaser{[&]() {
        {
            std::lock_guard<std::mutex> lock(gateMutex);
            released = true;
        }
        gate.notify_all();
        if (componentThread.joinable()) {
            componentThread.join();
        }
        this->env.storage.onCall = nullptr;
    }};
    {
        std::unique_lock<std::mutex> lock(gateMutex);
        gate.wait(lock, [&]() { return entered; });
    }
    // The component thread is inside a dispatch and stays there: fill the queue again
    const U32 room =
        static_cast<U32>(TEST_INSTANCE_QUEUE_DEPTH) - static_cast<U32>(this->component.m_queue.getMessagesAvailable());
    ASSERT_GE(room, 1U);
    const Bytes last = pattern(16, 500);
    for (U32 i = 0; i < room; i++) {
        this->sendStore(0, 1, 1, this->newBuffer(last));
    }
    numStores += room;
    toDispatch += room;
    size_t storesBefore = 0;
    {
        std::lock_guard<std::mutex> lock(this->historyMutex);
        storesBefore = this->storeDone.size();
        ASSERT_EQ(this->loadDone.size(), 0U);
    }
    // The buffers of the callers, made here: the buffer list is not shared with the callers
    std::vector<Fw::Buffer> storeBuffers[NUM_CALLERS];
    std::vector<Fw::Buffer> loadBuffers[NUM_CALLERS];
    std::set<U32> storeContexts;
    std::set<U32> loadContexts;
    for (U32 caller = 0; caller < NUM_CALLERS; caller++) {
        for (U32 i = 0; i < CALLS; i++) {
            storeBuffers[caller].push_back(this->newBuffer(pattern(10, i)));
            loadBuffers[caller].push_back(this->newBuffer(100));
            storeContexts.insert(storeBuffers[caller].back().getContext());
            loadContexts.insert(loadBuffers[caller].back().getContext());
        }
    }
    std::vector<std::thread> callers;
    for (U32 caller = 0; caller < NUM_CALLERS; caller++) {
        callers.emplace_back([&, caller]() {
            for (U32 i = 0; i < CALLS; i++) {
                this->sendStore(static_cast<FwIndexType>(2 + caller), static_cast<U16>(i % NUM_RECORDS), 7,
                                storeBuffers[caller][i]);
                this->sendLoad(static_cast<FwIndexType>(2 + caller), static_cast<U16>(i % NUM_RECORDS), 7,
                               loadBuffers[caller][i]);
            }
        });
    }
    for (std::thread& caller : callers) {
        caller.join();
    }
    // Every request completed BUSY once, on its port, with its buffer, before its call returned
    U32 badCompletions = 0;
    {
        std::lock_guard<std::mutex> lock(this->historyMutex);
        ASSERT_EQ(this->storeDone.size(), storesBefore + NUM_CALLERS * CALLS);
        ASSERT_EQ(this->loadDone.size(), NUM_CALLERS * CALLS);
        for (size_t i = storesBefore; i < this->storeDone.size(); i++) {
            const Done& done = this->storeDone[i];
            const bool good = (done.status == Status::BUSY) && ((done.port == 2) || (done.port == 3)) &&
                              (done.data.getSize() == 10) && (storeContexts.erase(done.data.getContext()) == 1);
            badCompletions += good ? 0 : 1;
        }
        for (const Done& done : this->loadDone) {
            const bool good = (done.status == Status::BUSY) && ((done.port == 2) || (done.port == 3)) &&
                              (done.data.getSize() == 0) && (loadContexts.erase(done.data.getContext()) == 1);
            badCompletions += good ? 0 : 1;
        }
    }
    ASSERT_EQ(badCompletions, 0U);
    ASSERT_TRUE(storeContexts.empty());
    ASSERT_TRUE(loadContexts.empty());
    // No BUSY completion was lost from the count, and the event limit held across the two threads (SVC-FCS-045)
    ASSERT_EQ(this->component.m_requestsFailed.load(), failedBefore + 2 * NUM_CALLERS * CALLS);
    // (one of the ten events of this interval was emitted above, for each of the two events)
    ASSERT_EVENTS_StoreRejected_SIZE(9);
    ASSERT_EVENTS_LoadRejected_SIZE(9);
    // The component thread goes on and dispatches everything that was queued
    {
        std::lock_guard<std::mutex> lock(gateMutex);
        released = true;
    }
    gate.notify_all();
    componentThread.join();
    this->env.storage.onCall = nullptr;
    ASSERT_EQ(dispatchFailures.load(), 0U);
    ASSERT_EQ(this->component.m_queue.getMessagesAvailable(), 0U);
    if (this->mode == Mode::ON_SCHEDULE) {
        this->sched();
    }
    // Each queued store completed once more, and the telemetry carries the BUSY completions
    ASSERT_EQ(this->storeDone.size(), NUM_CALLERS * CALLS + numStores);
    ASSERT_TLM_RequestsFailed(this->tlmHistory_RequestsFailed->size() - 1, failedBefore + 2 * NUM_CALLERS * CALLS);
    this->expectLoad(0, 1, 1, last);
}

// SVC-FCS-032
void FileComponentStoreTester::EraseRecord() {
    ASSERT_EQ(this->store(1, 1, 7, pattern(10, 1)).status, Status::OK);
    ASSERT_EQ(this->store(1, 2, 7, pattern(10, 2)).status, Status::OK);
    ASSERT_EQ(this->store(2, 1, 7, pattern(10, 3)).status, Status::OK);
    // A leftover temporary file of the record
    this->writeRecordFile('t', recordOf(1, pattern(10, 4)));
    ASSERT_EQ(this->env.listFiles().size(), 7U);
    this->clearAll();
    this->eraseRecord(1, 2, Fw::CmdResponse::OK);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_RecordErased_SIZE(1);
    ASSERT_EVENTS_RecordErased(0, 1, 2);
    // Both copies and the temporary file are gone; the other records' files remain
    ASSERT_FALSE(fileExists(this->recordPath(1, 2, 'a')));
    ASSERT_FALSE(fileExists(this->recordPath(1, 2, 'b')));
    ASSERT_FALSE(fileExists(this->recordPath(1, 2, 't')));
    ASSERT_EQ(this->env.listFiles().size(), 4U);
    this->expectLoadFails(1, 2, 7, 100, Status::NOT_FOUND);
    this->expectLoad(1, 1, 7, pattern(10, 1));
    this->expectLoad(2, 1, 7, pattern(10, 3));
    // Erasing a record that does not exist succeeds
    this->clearAll();
    this->eraseRecord(1, 2, Fw::CmdResponse::OK);
    ASSERT_EVENTS_RecordErased(0, 1, 2);
    // The last client and record number are accepted
    this->eraseRecord(NUM_CLIENTS - 1, NUM_RECORDS - 1, Fw::CmdResponse::OK);
    // The erased record can be stored again, as a first store
    ASSERT_EQ(this->store(1, 2, 7, pattern(10, 5)).status, Status::OK);
    Record record;
    ASSERT_TRUE(parseFile(this->recordPath(1, 2, 'b'), record));
    ASSERT_EQ(record.generation, 1U);
    this->expectLoad(1, 2, 7, pattern(10, 5));
}

// SVC-FCS-033
void FileComponentStoreTester::EraseAll() {
    // Every record of every client
    for (U16 client = 0; client < NUM_CLIENTS; client++) {
        for (U16 record = 0; record < NUM_RECORDS; record++) {
            ASSERT_EQ(this->store(client, record, 7, pattern(4, client * 100U + record)).status, Status::OK);
        }
    }
    ASSERT_EQ(this->env.listFiles().size(), 2U * NUM_CLIENTS * NUM_RECORDS);
    this->clearAll();
    this->eraseAll(FileComponentStore_ERASE_ALL_KEY, Fw::CmdResponse::OK);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_AllErased_SIZE(1);
    ASSERT_EVENTS_AllErased(0, 0);
    ASSERT_EQ(this->env.listFiles().size(), 0U);
    // Two copies and the temporary file of each record
    ASSERT_EQ(this->env.storage.count(Op::REMOVE), 3U * NUM_CLIENTS * NUM_RECORDS);
    for (U16 client = 0; client < NUM_CLIENTS; client++) {
        for (U16 record = 0; record < NUM_RECORDS; record++) {
            this->expectLoadFails(client, record, 7, 100, Status::NOT_FOUND);
        }
    }
    // Erasing an empty store succeeds
    this->clearAll();
    this->eraseAll(FileComponentStore_ERASE_ALL_KEY, Fw::CmdResponse::OK);
    ASSERT_EVENTS_AllErased(0, 0);
}

// SVC-FCS-034, SVC-FCS-042
void FileComponentStoreTester::EraseValidation() {
    ASSERT_EQ(this->store(1, 2, 7, pattern(10, 1)).status, Status::OK);
    ASSERT_EQ(this->store(NUM_CLIENTS - 1, NUM_RECORDS - 1, 7, pattern(10, 2)).status, Status::OK);
    struct Case {
        U16 client;
        U16 record;
    };
    const Case cases[] = {{NUM_CLIENTS, 0},
                          {0, NUM_RECORDS},
                          {NUM_CLIENTS, NUM_RECORDS},
                          {0xFFFF, 2},
                          {1, 0xFFFF},
                          {0xFFFF, 0xFFFF},
                          {static_cast<U16>(NUM_CLIENTS + 1), 2},
                          {1, static_cast<U16>(NUM_RECORDS + 1)}};
    for (const Case& testCase : cases) {
        this->clearAll();
        this->eraseRecord(testCase.client, testCase.record, Fw::CmdResponse::VALIDATION_ERROR);
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_EraseInvalid_SIZE(1);
        ASSERT_EVENTS_EraseInvalid(0, testCase.client, testCase.record);
        ASSERT_EQ(this->env.storage.calls.size(), 0U);
    }
    for (const U32 key : {0U, static_cast<U32>(FileComponentStore_ERASE_ALL_KEY) + 1U,
                          static_cast<U32>(FileComponentStore_ERASE_ALL_KEY) - 1U, 0xFFFFFFFFU, 0x53415245U}) {
        this->clearAll();
        this->eraseAll(key, Fw::CmdResponse::VALIDATION_ERROR);
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_EraseAllKeyInvalid_SIZE(1);
        ASSERT_EVENTS_EraseAllKeyInvalid(0, key);
        ASSERT_EQ(this->env.storage.calls.size(), 0U);
    }
    // No record changed
    ASSERT_EQ(this->env.listFiles().size(), 4U);
    this->expectLoad(1, 2, 7, pattern(10, 1));
    this->expectLoad(NUM_CLIENTS - 1, NUM_RECORDS - 1, 7, pattern(10, 2));
    // The key is 0x45524153
    ASSERT_EQ(static_cast<U32>(FileComponentStore_ERASE_ALL_KEY), 0x45524153U);
}

// SVC-FCS-035
void FileComponentStoreTester::EraseStorageError() {
    const Bytes data = pattern(10, 1);
    for (const char* const suffix : {"c1_r2.a", "c1_r2.b", "c1_r2.tmp"}) {
        ASSERT_EQ(this->store(1, 2, 7, data).status, Status::OK);
        this->env.storage.failOp(Op::REMOVE, suffix, Os::FileSystem::NO_PERMISSION);
        this->clearAll();
        this->eraseRecord(1, 2, Fw::CmdResponse::EXECUTION_ERROR);
        // One high warning; the record is not reported erased
        ASSERT_EVENTS_SIZE(1);
        this->expectStorageError(1, 2, StorageOp::REMOVE, Os::FileSystem::NO_PERMISSION);
        // The other files were still removed
        ASSERT_EQ(this->env.storage.count(Op::REMOVE), 3U);
        // Repeating the command finishes the erase
        this->clearAll();
        this->eraseRecord(1, 2, Fw::CmdResponse::OK);
        ASSERT_EVENTS_RecordErased(0, 1, 2);
        this->expectLoadFails(1, 2, 7, 100, Status::NOT_FOUND);
    }
    // ERASE_ALL: two records fail, the rest are erased, and the count is reported
    ASSERT_EQ(this->store(1, 2, 7, data).status, Status::OK);
    ASSERT_EQ(this->store(3, 4, 7, data).status, Status::OK);
    ASSERT_EQ(this->store(5, 6, 7, data).status, Status::OK);
    this->env.storage.failOp(Op::REMOVE, "c1_r2.a", Os::FileSystem::BUSY);
    this->env.storage.failOp(Op::REMOVE, "c1_r2.b", Os::FileSystem::BUSY);
    this->env.storage.failOp(Op::REMOVE, "c3_r4.b", Os::FileSystem::OTHER_ERROR);
    this->clearAll();
    this->eraseAll(FileComponentStore_ERASE_ALL_KEY, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EVENTS_SIZE(4);
    ASSERT_EVENTS_StorageError_SIZE(3);
    ASSERT_EVENTS_StorageError(0, 1, 2, StorageOp::REMOVE, Os::FileSystem::BUSY);
    ASSERT_EVENTS_StorageError(1, 1, 2, StorageOp::REMOVE, Os::FileSystem::BUSY);
    ASSERT_EVENTS_StorageError(2, 3, 4, StorageOp::REMOVE, Os::FileSystem::OTHER_ERROR);
    ASSERT_EVENTS_AllErased(0, 2);
    ASSERT_EQ(this->env.listFiles().size(), 3U);
    this->expectLoadFails(5, 6, 7, 100, Status::NOT_FOUND);
    // The copy that was left loads OK
    this->expectLoad(3, 4, 7, data);
    this->clearAll();
    this->eraseAll(FileComponentStore_ERASE_ALL_KEY, Fw::CmdResponse::OK);
    ASSERT_EVENTS_AllErased(0, 0);
    ASSERT_EQ(this->env.listFiles().size(), 0U);
}

// SVC-FCS-036
void FileComponentStoreTester::EraseHeldStore() {
    // Records on storage, then held stores of three records
    ASSERT_EQ(this->store(1, 2, 7, pattern(10, 1)).status, Status::OK);
    this->clearAll();
    Fw::Buffer first = this->newBuffer(pattern(10, 2));
    Fw::Buffer second = this->newBuffer(pattern(10, 3));
    Fw::Buffer third = this->newBuffer(pattern(10, 4));
    this->sendStore(1, 2, 7, first);
    this->sendStore(3, 4, 7, second);
    this->sendStore(7, 7, 7, third);
    this->dispatchAll();
    ASSERT_EQ(this->storeDone.size(), 0U);
    // ERASE_RECORD completes the held store of that record SUPERSEDED, and no other
    this->eraseRecord(1, 2, Fw::CmdResponse::OK);
    ASSERT_EQ(this->storeDone.size(), 1U);
    ASSERT_EQ(this->storeDone[0].status, Status::SUPERSEDED);
    ASSERT_EQ(this->storeDone[0].port, 1);
    ASSERT_EQ(this->storeDone[0].recordNumber, 2);
    ASSERT_EQ(this->storeDone[0].data.getContext(), first.getContext());
    ASSERT_EQ(this->storeDone[0].data.getSize(), 10U);
    ASSERT_TLM_StoresPending(this->tlmHistory_StoresPending->size() - 1, 2);
    // Neither the held nor the stored value loads
    this->expectLoadFails(1, 2, 7, 100, Status::NOT_FOUND);
    // ERASE_ALL completes every remaining held store SUPERSEDED
    this->eraseAll(FileComponentStore_ERASE_ALL_KEY, Fw::CmdResponse::OK);
    ASSERT_EQ(this->storeDone.size(), 3U);
    ASSERT_EQ(this->storeDone[1].status, Status::SUPERSEDED);
    ASSERT_EQ(this->storeDone[1].port, 3);
    ASSERT_EQ(this->storeDone[1].data.getContext(), second.getContext());
    ASSERT_EQ(this->storeDone[2].status, Status::SUPERSEDED);
    ASSERT_EQ(this->storeDone[2].port, 7);
    ASSERT_EQ(this->storeDone[2].data.getContext(), third.getContext());
    ASSERT_TLM_StoresPending(this->tlmHistory_StoresPending->size() - 1, 0);
    ASSERT_TLM_RequestsFailed(this->tlmHistory_RequestsFailed->size() - 1, 1);
    // The schedule call has nothing left to write
    this->env.storage.clearLog();
    this->sched();
    ASSERT_EQ(this->storeDone.size(), 3U);
    ASSERT_EQ(this->env.storage.calls.size(), 0U);
    ASSERT_EQ(this->env.listFiles().size(), 0U);
    this->expectLoadFails(3, 4, 7, 100, Status::NOT_FOUND);
    // An erase whose removal fails still completes the held store SUPERSEDED
    ASSERT_EQ(this->store(1, 2, 7, pattern(10, 1)).status, Status::OK);
    this->clearAll();
    this->sendStore(1, 2, 7, first);
    this->dispatchAll();
    this->env.storage.failOp(Op::REMOVE, ".a", Os::FileSystem::NO_PERMISSION);
    this->eraseRecord(1, 2, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EQ(this->storeDone.size(), 1U);
    ASSERT_EQ(this->storeDone[0].status, Status::SUPERSEDED);
}

// SVC-FCS-043
void FileComponentStoreTester::EraseQueueFull() {
    ASSERT_EQ(this->store(1, 2, 7, pattern(10, 1)).status, Status::OK);
    this->clearAll();
    this->fillQueue();
    // Both commands respond BUSY before the send returns
    this->sendCmd_ERASE_RECORD(TEST_INSTANCE_ID, 21, 1, 2);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, FileComponentStore::OPCODE_ERASE_RECORD, 21, Fw::CmdResponse::BUSY);
    this->sendCmd_ERASE_ALL(TEST_INSTANCE_ID, 22, FileComponentStore_ERASE_ALL_KEY);
    ASSERT_CMD_RESPONSE_SIZE(2);
    ASSERT_CMD_RESPONSE(1, FileComponentStore::OPCODE_ERASE_ALL, 22, Fw::CmdResponse::BUSY);
    ASSERT_EQ(this->env.storage.calls.size(), 0U);
    ASSERT_EVENTS_SIZE(0);
    // Nothing was erased, then or later
    this->dispatchAll();
    if (this->mode == Mode::ON_SCHEDULE) {
        this->sched();
    }
    ASSERT_CMD_RESPONSE_SIZE(2);
    ASSERT_EQ(this->env.storage.count(Op::REMOVE), 0U);
    this->expectLoad(1, 2, 7, pattern(10, 1));
    // With room in the queue the command is accepted
    this->eraseRecord(1, 2, Fw::CmdResponse::OK);
}

// SVC-FCS-037, SVC-FCS-038
void FileComponentStoreTester::Telemetry() {
    U32 stores = 0;
    U32 loads = 0;
    U32 failed = 0;
    U32 pending = 0;
    // Every dispatched message writes the four channels, and the last values are the expected counts
    const auto check = [&](U32 messages) {
        ASSERT_TLM_SIZE(4 * messages);
        ASSERT_TLM_StoresCompleted_SIZE(messages);
        ASSERT_TLM_LoadsCompleted_SIZE(messages);
        ASSERT_TLM_RequestsFailed_SIZE(messages);
        ASSERT_TLM_StoresPending_SIZE(messages);
        ASSERT_TLM_StoresCompleted(messages - 1, stores);
        ASSERT_TLM_LoadsCompleted(messages - 1, loads);
        ASSERT_TLM_RequestsFailed(messages - 1, failed);
        ASSERT_TLM_StoresPending(messages - 1, pending);
        this->clearAll();
    };
    this->clearAll();
    // A ping: all counts zero
    this->invoke_to_pingIn(0, 1);
    this->dispatchAll();
    check(1);
    // Two held stores
    this->sendStore(1, 2, 7, this->newBuffer(pattern(10, 1)));
    this->dispatchAll();
    pending = 1;
    check(1);
    this->sendStore(1, 3, 7, this->newBuffer(pattern(10, 2)));
    this->dispatchAll();
    pending = 2;
    check(1);
    // A superseding store: still two held, nothing failed
    this->sendStore(1, 3, 7, this->newBuffer(pattern(10, 3)));
    this->dispatchAll();
    check(1);
    // A load from a held store
    this->expectLoad(1, 2, 7, pattern(10, 1));
    loads = 1;
    check(1);
    // The schedule call: two stores OK, none held
    this->sched();
    stores = 2;
    pending = 0;
    check(1);
    // A load from storage
    this->expectLoad(1, 3, 7, pattern(10, 3));
    loads = 2;
    check(1);
    // Failures of loads: NOT_FOUND, TAG_MISMATCH, BUFFER_TOO_SMALL, INVALID_RECORD, INVALID_BUFFER, CORRUPT
    this->expectLoadFails(1, 4, 7, 100, Status::NOT_FOUND);
    failed++;
    check(1);
    this->expectLoadFails(1, 3, 8, 100, Status::TAG_MISMATCH);
    failed++;
    check(1);
    this->expectLoadFails(1, 3, 7, 9, Status::BUFFER_TOO_SMALL);
    failed++;
    check(1);
    this->expectLoadFails(1, NUM_RECORDS, 7, 100, Status::INVALID_RECORD);
    failed++;
    check(1);
    this->sendLoad(1, 3, 7, Fw::Buffer(nullptr, 10, 1));
    this->dispatchAll();
    failed++;
    check(1);
    static_cast<void>(this->damage(1, 2, 'a', 10, Damage::DATA_BIT));
    static_cast<void>(this->damage(1, 2, 'b', 10, Damage::DATA_BIT));
    this->expectLoadFails(1, 2, 7, 100, Status::CORRUPT);
    failed++;
    check(1);
    // Failures of stores: INVALID_RECORD, INVALID_BUFFER, TOO_LARGE, STORAGE_ERROR
    this->sendStore(1, NUM_RECORDS, 7, this->newBuffer(10));
    this->dispatchAll();
    failed++;
    check(1);
    this->sendStore(1, 3, 7, Fw::Buffer(nullptr, 10, 1));
    this->dispatchAll();
    failed++;
    check(1);
    this->sendStore(1, 3, 7, this->newBuffer(MAX_SIZE + 1));
    this->dispatchAll();
    failed++;
    check(1);
    this->sendStore(1, 3, 7, this->newBuffer(10));
    this->dispatchAll();
    pending = 1;
    check(1);
    this->env.storage.failOp(Op::OPEN, ".tmp", Os::File::NO_SPACE);
    this->sched();
    pending = 0;
    failed++;
    check(1);
    // An erase superseding a held store: not a failure
    this->sendStore(1, 3, 7, this->newBuffer(10));
    this->dispatchAll();
    pending = 1;
    check(1);
    this->eraseRecord(1, 3, Fw::CmdResponse::OK);
    pending = 0;
    check(1);
    ASSERT_EQ(failed, 10U);
}

// SVC-FCS-041
void FileComponentStoreTester::RequestRejected() {
    ASSERT_EQ(this->store(1, 2, 7, pattern(10, 1)).status, Status::OK);
    // INVALID_RECORD
    this->clearAll();
    this->sendStore(1, NUM_RECORDS, 7, this->newBuffer(10));
    this->dispatchAll();
    ASSERT_EVENTS_SIZE(1);
    this->expectStoreRejected(1, NUM_RECORDS, Status::INVALID_RECORD);
    // INVALID_BUFFER
    this->clearAll();
    this->sendLoad(2, 3, 7, Fw::Buffer(nullptr, 10, 1));
    this->dispatchAll();
    ASSERT_EVENTS_SIZE(1);
    this->expectLoadRejected(2, 3, Status::INVALID_BUFFER);
    // TOO_LARGE
    this->clearAll();
    this->sendStore(3, 4, 7, this->newBuffer(MAX_SIZE + 1));
    this->dispatchAll();
    ASSERT_EVENTS_SIZE(1);
    this->expectStoreRejected(3, 4, Status::TOO_LARGE);
    // TAG_MISMATCH
    this->clearAll();
    this->expectLoadFails(1, 2, 8, 100, Status::TAG_MISMATCH);
    ASSERT_EVENTS_SIZE(1);
    this->expectLoadRejected(1, 2, Status::TAG_MISMATCH);
    // BUFFER_TOO_SMALL
    this->clearAll();
    this->expectLoadFails(1, 2, 7, 9, Status::BUFFER_TOO_SMALL);
    ASSERT_EVENTS_SIZE(1);
    this->expectLoadRejected(1, 2, Status::BUFFER_TOO_SMALL);
    // BUSY
    this->clearAll();
    this->fillQueue();
    this->sendStore(7, 7, 7, this->newBuffer(10));
    ASSERT_EVENTS_SIZE(1);
    this->expectStoreRejected(7, 7, Status::BUSY);
    this->clearAll();
    this->sendLoad(6, 5, 7, this->newBuffer(10));
    ASSERT_EVENTS_SIZE(1);
    this->expectLoadRejected(6, 5, Status::BUSY);
    this->dispatchAll();
    // The statuses common to both requests, from the other request
    this->clearAll();
    this->expectLoadFails(1, NUM_RECORDS, 7, 10, Status::INVALID_RECORD);
    ASSERT_EVENTS_SIZE(1);
    this->expectLoadRejected(1, NUM_RECORDS, Status::INVALID_RECORD);
    this->clearAll();
    this->sendStore(2, 3, 7, Fw::Buffer(nullptr, 10, 1));
    this->dispatchAll();
    ASSERT_EVENTS_SIZE(1);
    this->expectStoreRejected(2, 3, Status::INVALID_BUFFER);
    // Other completions emit neither event: OK, SUPERSEDED, NOT_FOUND, CORRUPT, STORAGE_ERROR
    if (this->mode == Mode::ON_SCHEDULE) {
        this->sched();
    }
    this->clearAll();
    this->expectLoad(1, 2, 7, pattern(10, 1));
    this->expectLoadFails(1, 3, 7, 100, Status::NOT_FOUND);
    this->env.storage.failOp(Op::OPEN, ".tmp", Os::File::NO_SPACE);
    ASSERT_EQ(this->store(1, 2, 7, pattern(10, 2)).status, Status::STORAGE_ERROR);
    static_cast<void>(this->damage(1, 2, 'a', 10, Damage::DATA_BIT));
    static_cast<void>(this->damage(1, 2, 'b', 10, Damage::DATA_BIT));
    this->expectLoadFails(1, 2, 7, 100, Status::CORRUPT);
    ASSERT_EVENTS_StoreRejected_SIZE(0);
    ASSERT_EVENTS_LoadRejected_SIZE(0);
}

// SVC-FCS-045
void FileComponentStoreTester::EventLimit() {
    const auto setSeconds = [&](U32 offset) {
        this->setTestTime(Fw::Time(TimeBase::TB_WORKSTATION_TIME, this->seconds + offset, 0));
    };
    const auto rejectedStores = [&](U32 count) {
        for (U32 i = 0; i < count; i++) {
            ASSERT_EQ(this->store(1, NUM_RECORDS, 7, pattern(10, 1)).status, Status::INVALID_RECORD);
        }
    };
    const auto rejected = [&](U32 count) {
        for (U32 i = 0; i < count; i++) {
            this->expectLoadFails(1, NUM_RECORDS, 7, 10, Status::INVALID_RECORD);
        }
    };
    const auto failedStores = [&](U32 count) {
        for (U32 i = 0; i < count; i++) {
            ASSERT_EQ(this->store(1, 2, 7, pattern(10, 1)).status, Status::STORAGE_ERROR);
        }
    };
    this->env.storage.failOp(Op::OPEN, ".tmp", Os::File::NO_SPACE, 0, 1000);
    this->clearAll();
    // LoadRejected: the first at second 5; ten are emitted and the next two are not
    setSeconds(5);
    rejected(1);
    setSeconds(20);
    rejected(11);
    ASSERT_EVENTS_LoadRejected_SIZE(10);
    // The limit applies per event: StoreRejected, first at second 25
    setSeconds(25);
    rejectedStores(12);
    ASSERT_EVENTS_StoreRejected_SIZE(10);
    ASSERT_EVENTS_LoadRejected_SIZE(10);
    // The limit of one event does not stop the other: StorageError, first at second 30
    setSeconds(30);
    failedStores(12);
    ASSERT_EVENTS_StorageError_SIZE(10);
    ASSERT_EVENTS_LoadRejected_SIZE(10);
    // 59 seconds after the first LoadRejected: still stopped
    setSeconds(64);
    rejected(1);
    ASSERT_EVENTS_LoadRejected_SIZE(10);
    // 60 seconds after the first: emitted again, and limited again to ten
    setSeconds(65);
    rejected(12);
    ASSERT_EVENTS_LoadRejected_SIZE(20);
    // StoreRejected: 59 seconds after its first, still stopped; at 60 seconds it resumes
    setSeconds(84);
    rejectedStores(1);
    ASSERT_EVENTS_StoreRejected_SIZE(10);
    setSeconds(85);
    rejectedStores(12);
    ASSERT_EVENTS_StoreRejected_SIZE(20);
    // StorageError: 59 seconds after its first, still stopped; at 60 seconds it resumes
    setSeconds(89);
    failedStores(1);
    ASSERT_EVENTS_StorageError_SIZE(10);
    setSeconds(90);
    failedStores(12);
    ASSERT_EVENTS_StorageError_SIZE(20);
    // An erase failure is the same event, under the same limit
    this->env.storage.failOp(Op::REMOVE, ".a", Os::FileSystem::NO_PERMISSION);
    this->eraseRecord(1, 2, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EVENTS_StorageError_SIZE(20);
    // Every failure was counted, emitted or not: 25 rejected loads, 25 rejected stores and 25 failed stores
    ASSERT_TLM_RequestsFailed(this->tlmHistory_RequestsFailed->size() - 1, 75);
    // Events without a limit are not stopped
    for (U32 i = 0; i < 15; i++) {
        this->expectLoadFails(1, 5, 7, 10, Status::NOT_FOUND);
    }
    ASSERT_EVENTS_RecordNotFound_SIZE(15);
}

// SVC-FCS-023, SVC-FCS-018
void FileComponentStoreTester::Unconfigured(Mode mode) {
    TestEnvironment env;
    FileComponentStoreTester tester(env, mode, false);
    // Stores complete STORAGE_ERROR with a high warning
    tester.clearAll();
    ASSERT_EQ(tester.store(1, 2, 7, pattern(10, 1)).status, Status::STORAGE_ERROR);
    ASSERT_EQ(tester.eventsSize, 1U);
    tester.expectStorageError(1, 2, StorageOp::OPEN, Os::File::NOT_OPENED);
    // Loads complete NOT_FOUND with a low warning
    tester.clearAll();
    tester.expectLoadFails(1, 2, 7, 100, Status::NOT_FOUND);
    ASSERT_EQ(tester.eventsSize, 1U);
    ASSERT_EQ(tester.eventHistory_RecordNotFound->size(), 1U);
    // Erase commands find nothing to remove
    tester.eraseRecord(1, 2, Fw::CmdResponse::OK);
    tester.eraseAll(FileComponentStore_ERASE_ALL_KEY, Fw::CmdResponse::OK);
    // No Os call was made and no directory was created
    ASSERT_EQ(env.storage.calls.size(), 0U);
    ASSERT_FALSE(fileExists(env.directory));
    // Without configure the mode is ON_REQUEST: a schedule call is not needed for the completion
    tester.clearAll();
    tester.sendStore(1, 2, 7, tester.newBuffer(10));
    tester.dispatchAll();
    ASSERT_EQ(tester.storeDone.size(), 1U);
}

// SVC-FCS-023
void FileComponentStoreTester::DirectoryFailure() {
    {
        TestEnvironment env;
        env.storage.failOp(Op::MKDIR, "", Os::Directory::NO_PERMISSION);
        // configure runs in the constructor, before any message: nothing is emitted there
        FileComponentStoreTester tester(env, Mode::ON_REQUEST);
        ASSERT_EQ(env.storage.count(Op::MKDIR, env.directory), 1U);
        ASSERT_EQ(tester.eventsSize, 0U);
        // The first dispatched message reports it, with client 0 and record 0
        tester.invoke_to_pingIn(0, 1);
        tester.dispatchAll();
        ASSERT_EQ(tester.eventsSize, 1U);
        tester.expectStorageError(0, 0, StorageOp::MKDIR, Os::FileSystem::NO_PERMISSION);
        // Once only
        tester.clearAll();
        tester.invoke_to_pingIn(0, 2);
        tester.dispatchAll();
        ASSERT_EQ(tester.eventsSize, 0U);
        // Stores complete STORAGE_ERROR and loads NOT_FOUND, without touching storage
        ASSERT_EQ(tester.store(1, 2, 7, pattern(10, 1)).status, Status::STORAGE_ERROR);
        tester.expectStorageError(1, 2, StorageOp::OPEN, Os::File::NOT_OPENED);
        tester.expectLoadFails(1, 2, 7, 100, Status::NOT_FOUND);
        tester.eraseRecord(1, 2, Fw::CmdResponse::OK);
        ASSERT_EQ(env.storage.calls.size(), 0U);
        ASSERT_FALSE(fileExists(env.directory));
    }
    // Whatever the first message is, it carries the report: here a load
    {
        TestEnvironment second;
        second.storage.failOp(Op::MKDIR, "", Os::Directory::OTHER_ERROR);
        FileComponentStoreTester other(second, Mode::ON_SCHEDULE);
        other.expectLoadFails(1, 2, 7, 100, Status::NOT_FOUND);
        ASSERT_EQ(other.eventHistory_StorageError->size(), 1U);
        ASSERT_EQ(other.eventHistory_StorageError->at(0).op, StorageOp::MKDIR);
        ASSERT_EQ(other.eventHistory_StorageError->at(0).client, 0);
        ASSERT_EQ(other.eventHistory_StorageError->at(0).recordNumber, 0);
    }
}

// No requirement: health ping
void FileComponentStoreTester::Ping() {
    for (const U32 key : {0U, 1U, 0xDEADBEEFU, 0xFFFFFFFFU}) {
        this->clearAll();
        this->invoke_to_pingIn(0, key);
        ASSERT_from_pingOut_SIZE(0);
        this->dispatchAll();
        ASSERT_from_pingOut_SIZE(1);
        ASSERT_from_pingOut(0, key);
    }
    // A ping is answered while stores are held
    if (this->mode == Mode::ON_SCHEDULE) {
        this->sendStore(1, 2, 7, this->newBuffer(10));
        this->dispatchAll();
        this->clearAll();
        this->invoke_to_pingIn(0, 5);
        this->dispatchAll();
        ASSERT_from_pingOut(0, 5);
        ASSERT_EQ(this->storeDone.size(), 0U);
    }
}

}  // namespace Svc

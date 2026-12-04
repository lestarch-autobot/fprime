// ======================================================================
// \title  FileWorkerRulesTester.cpp
// \brief  Black-box, rules-based tests for FileWorker
//
// The component is driven only through its ports, and observed only
// through its events, its port calls and the file system. Expected
// behavior comes from a shadow model of the files: their bytes, and
// whether their checksum file matches.
//
// The time port of the component is connected to a clock of this test.
// The component reads the time between two chunks, so the clock is where
// the test lets time run out, or cancels the operation under way.
// ======================================================================

#include <gtest/gtest.h>
#include <sys/stat.h>
#include <unistd.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <string>
#include <vector>

#include "FileWorkerGTestBase.hpp"
#include "Fw/Time/Time.hpp"
#include "Fw/Types/String.hpp"
#include "STest/Pick/Pick.hpp"
#include "STest/Random/Random.hpp"
#include "STest/Scenario/BoundedScenario.hpp"
#include "STest/Scenario/RandomScenario.hpp"
#include "Svc/FileWorker/FileWorker.hpp"
#include "TestUtils/RuleBasedTesting.hpp"
#include "Utils/CRCChecker.hpp"
#include "Utils/Hash/Hash.hpp"

namespace Svc {

namespace {

constexpr FwSizeType RULES_QUEUE_DEPTH = 10;
constexpr FwEnumStoreType RULES_INSTANCE = 0;
constexpr FwSizeType RULES_MAX_HISTORY = 100;

constexpr U32 CHUNK_SIZE = 100;         //!< Bytes that the component moves at a time
constexpr U32 MAX_DATA_SIZE = 1000;     //!< Most bytes in a request
constexpr U32 NUM_FILES = 5;            //!< File names in use
constexpr U32 HASH_DIR_FILE = 4;        //!< The file whose checksum file cannot be: a directory has its name
constexpr U64 CHUNK_TIMEOUT = 1000000;  //!< Microseconds allowed for each chunk

}  // namespace

class FileWorkerRulesTester : public FileWorkerGTestBase {
  public:
    FileWorkerRulesTester() : FileWorkerGTestBase("Tester", RULES_MAX_HISTORY), component("FileWorker") {
        this->init();
        this->component.init(RULES_QUEUE_DEPTH, RULES_INSTANCE);
        this->connect_to_cancelIn(0, this->component.get_cancelIn_InputPort(0));
        this->connect_to_cmdIn(0, this->component.get_cmdIn_InputPort(0));
        this->connect_to_readIn(0, this->component.get_readIn_InputPort(0));
        this->connect_to_verifyIn(0, this->component.get_verifyIn_InputPort(0));
        this->connect_to_writeIn(0, this->component.get_writeIn_InputPort(0));
        this->component.set_cmdRegOut_OutputPort(0, this->get_from_cmdRegOut(0));
        this->component.set_cmdResponseOut_OutputPort(0, this->get_from_cmdResponseOut(0));
        this->component.set_logOut_OutputPort(0, this->get_from_logOut(0));
        this->component.set_logTextOut_OutputPort(0, this->get_from_logTextOut(0));
        this->component.set_prmGetOut_OutputPort(0, this->get_from_prmGetOut(0));
        this->component.set_prmSetOut_OutputPort(0, this->get_from_prmSetOut(0));
        this->component.set_readDoneOut_OutputPort(0, this->get_from_readDoneOut(0));
        this->component.set_tlmOut_OutputPort(0, this->get_from_tlmOut(0));
        this->component.set_verifyDoneOut_OutputPort(0, this->get_from_verifyDoneOut(0));
        this->component.set_writeDoneOut_OutputPort(0, this->get_from_writeDoneOut(0));
        // The clock of this test gives the time
        this->m_clockPort.init();
        this->m_clockPort.addCallComp(this, clockCallback);
        this->component.set_timeCaller_OutputPort(0, &this->m_clockPort);
        this->component.configure(CHUNK_SIZE);

        // The files, in a directory of this process
        char directory[] = "/tmp/fw_rules_XXXXXX";
        EXPECT_NE(nullptr, mkdtemp(directory));
        this->m_directory = directory;
        EXPECT_EQ(0, mkdir(this->hashPath(HASH_DIR_FILE).c_str(), 0777));
    }

    ~FileWorkerRulesTester() {
        for (U32 i = 0; i < NUM_FILES; i++) {
            (void)remove(this->filePath(i).c_str());
            (void)remove(this->hashPath(i).c_str());
        }
        (void)rmdir(this->m_directory.c_str());
        this->component.deinit();
    }

    // ----------------------------------------------------------------------
    // Rules (group: Worker)
    // ----------------------------------------------------------------------

    //! Write or append a buffer to a file, from an offset in the buffer
    FW_RBT_DEFINE_RULE(FileWorkerRulesTester, Worker, Write);

    //! Ask for a write that the component must refuse
    FW_RBT_DEFINE_RULE(FileWorkerRulesTester, Worker, WriteInvalid);

    //! Read the start of a file into a buffer
    FW_RBT_DEFINE_RULE(FileWorkerRulesTester, Worker, Read);

    //! Ask for a read that the component must refuse
    FW_RBT_DEFINE_RULE(FileWorkerRulesTester, Worker, ReadInvalid);

    //! Verify a file against a checksum
    FW_RBT_DEFINE_RULE(FileWorkerRulesTester, Worker, Verify);

    //! Ask for a verification that the component must refuse
    FW_RBT_DEFINE_RULE(FileWorkerRulesTester, Worker, VerifyInvalid);

    //! Change a byte of a file, without the component: its checksum file no longer matches
    FW_RBT_DEFINE_RULE(FileWorkerRulesTester, Worker, Corrupt);

    //! Cancel while nothing is under way: the next operation is not affected
    FW_RBT_DEFINE_RULE(FileWorkerRulesTester, Worker, CancelIdle);

  public:
    //! Apply the Worker rules in a random order
    void runRandomScenario(U32 steps) {
        Worker__Write write;
        Worker__WriteInvalid writeInvalid;
        Worker__Read read;
        Worker__ReadInvalid readInvalid;
        Worker__Verify verify;
        Worker__VerifyInvalid verifyInvalid;
        Worker__Corrupt corrupt;
        Worker__CancelIdle cancelIdle;
        STest::Rule<FileWorkerRulesTester>* rules[] = {
            &write, &write,       &write,  &write,  &writeInvalid, &read,          &read,    &read,
            &read,  &readInvalid, &verify, &verify, &verify,       &verifyInvalid, &corrupt, &cancelIdle};
        STest::RandomScenario<FileWorkerRulesTester> random("Random Worker rules", rules, FW_NUM_ARRAY_ELEMENTS(rules));
        STest::BoundedScenario<FileWorkerRulesTester> bounded("Bounded random Worker rules", random, steps);
        const U32 applied = bounded.run(*this);
        ASSERT_EQ(steps, applied);
    }

  private:
    //! What the clock does when the component reads the time
    enum class Clock {
        STOPPED,  //!< Time stands still
        RUN_OUT,  //!< Each reading is later than the time allowed for the whole operation
        CANCEL    //!< Each reading cancels the operation under way
    };

    //! A file, in the model
    struct File {
        std::vector<U8> data;  //!< Its bytes
        bool valid;            //!< Whether its checksum file matches
    };

    //! The clock: called when the component reads the time
    static void clockCallback(Fw::PassiveComponentBase* callComp, FwIndexType portNum, Fw::Time& time) {
        FileWorkerRulesTester* const tester = static_cast<FileWorkerRulesTester*>(callComp);
        switch (tester->m_clock) {
            case Clock::RUN_OUT:
                tester->m_seconds += 2 * (MAX_DATA_SIZE / CHUNK_SIZE);
                break;
            case Clock::CANCEL:
                tester->invoke_to_cancelIn(0);
                break;
            default:
                break;
        }
        time.set(TimeBase::TB_WORKSTATION_TIME, tester->m_seconds, 0);
    }

    //! Run the component task once
    void dispatch() { ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, dispatchOne(this->component)); }

    std::string filePath(U32 index) const { return this->m_directory + "/f" + std::to_string(index); }
    std::string hashPath(U32 index) const { return this->filePath(index) + Utils::Hash::getFileExtensionString(); }

    //! Whether a file exists, in the model
    bool hasFile(U32 index) const { return this->m_files.count(index) > 0; }

    //! Pick what the clock does: most often, time stands still
    Clock pickClock() {
        const U32 choice = STest::Pick::lowerUpper(0, 9);
        return (choice == 0) ? Clock::RUN_OUT : ((choice == 1) ? Clock::CANCEL : Clock::STOPPED);
    }

    //! Pick the name of a file that does not fit, or no name
    Fw::String pickBadPath(const char*& issue) {
        Fw::String path;
        if (STest::Pick::lowerUpper(0, 1) == 0) {
            issue = "empty path";
        } else {
            // Too long for the extension of the checksum file to be added
            const FwSizeType longest = FileNameStringSize - Utils::Hash::getFileExtensionLength();
            const FwSizeType length = STest::Pick::lowerUpper(static_cast<U32>(longest + 1), FileNameStringSize);
            path = std::string(length, 'p').c_str();
            issue = "path too long";
        }
        return path;
    }

    //! Check the bytes of a file on disk against the model
    void checkFileOnDisk(U32 index) {
        std::ifstream stream(this->filePath(index), std::ios::binary);
        if (!this->hasFile(index)) {
            ASSERT_FALSE(stream.good());
            return;
        }
        ASSERT_TRUE(stream.good());
        const std::vector<char> bytes((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
        const std::vector<U8>& expected = this->m_files[index].data;
        ASSERT_EQ(expected.size(), bytes.size());
        ASSERT_EQ(0, memcmp(expected.data(), bytes.data(), expected.size()));
    }

    //! Check that the component refused a request for its input
    void checkInvalidInput(const char* handler, const char* issue) {
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_InvalidInput_SIZE(1);
        ASSERT_EVENTS_InvalidInput(0, handler, issue);
    }

  private:
    FileWorker component;  //!< Component under test

    Fw::InputTimePort m_clockPort;    //!< The port that gives the time to the component
    Clock m_clock = Clock::STOPPED;   //!< What the clock does
    U32 m_seconds = 0;                //!< The time
    std::string m_directory;          //!< Where the files are
    U8 m_buffer[MAX_DATA_SIZE] = {};  //!< The storage of a request
    std::map<U32, File> m_files;      //!< Model: the files
};

// ----------------------------------------------------------------------
// Write
// ----------------------------------------------------------------------

bool FileWorkerRulesTester::Worker__Write__precondition() const {
    return true;
}

void FileWorkerRulesTester::Worker__Write__action() {
    this->clearHistory();
    const U32 index = STest::Pick::lowerUpper(0, NUM_FILES - 1);
    const std::string name = this->filePath(index);
    const U32 bufferSize = STest::Pick::lowerUpper(1, MAX_DATA_SIZE);
    for (U32 i = 0; i < bufferSize; i++) {
        this->m_buffer[i] = static_cast<U8>(STest::Pick::any());
    }
    // An offset at the end of the buffer leaves nothing to write
    const U32 offsetChoice = STest::Pick::lowerUpper(0, 3);
    const U32 offset =
        (offsetChoice == 0) ? 0 : ((offsetChoice == 1) ? bufferSize : STest::Pick::lowerUpper(0, bufferSize));
    const U32 size = bufferSize - offset;
    const bool append = STest::Pick::lowerUpper(0, 1) == 1;
    Fw::Buffer buffer(this->m_buffer, bufferSize);

    this->m_clock = this->pickClock();
    this->invoke_to_writeIn(0, Fw::String(name.c_str()), buffer, offset, append);
    this->dispatch();
    const Clock clock = this->m_clock;
    this->m_clock = Clock::STOPPED;

    ASSERT_from_writeDoneOut_SIZE(1);
    if (size == 0) {
        // Nothing to write: the file and its checksum file stay as they are
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_WriteCompleted_SIZE(1);
        ASSERT_EVENTS_WriteCompleted(0, 0, name.c_str());
        ASSERT_from_writeDoneOut(0, FW_STATUS_DONE_WRITE, 0);
        this->checkFileOnDisk(index);
        return;
    }
    const bool existed = this->hasFile(index);
    File& file = this->m_files[index];
    if (!append) {
        file.data.clear();
    }
    ASSERT_EVENTS_WriteBegin_SIZE(1);
    ASSERT_EVENTS_WriteBegin(0, size, name.c_str());
    if (clock == Clock::STOPPED) {
        file.data.insert(file.data.end(), &this->m_buffer[offset], &this->m_buffer[bufferSize]);
        // The checksum of a new file, or of a file written whole, matches. An append carries on
        // from the checksum file, so it stays as good or as bad as it was.
        file.valid = (index != HASH_DIR_FILE) && ((!append) || (!existed) || file.valid);
        ASSERT_EVENTS_WriteCompleted_SIZE(1);
        ASSERT_EVENTS_WriteCompleted(0, size, name.c_str());
        ASSERT_EVENTS_WriteTimeout_SIZE(0);
        ASSERT_EVENTS_WriteAborted_SIZE(0);
        ASSERT_from_writeDoneOut(0, FW_STATUS_DONE_WRITE, size);
    } else {
        // The first chunk is in the file when the component reads the time. The operation stops
        // there, the chunk is not counted, and the checksum file is not updated.
        const U32 chunk = FW_MIN(size, CHUNK_SIZE);
        file.data.insert(file.data.end(), &this->m_buffer[offset], &this->m_buffer[offset + chunk]);
        file.valid = false;
        ASSERT_EVENTS_WriteCompleted_SIZE(0);
        if (clock == Clock::RUN_OUT) {
            const U64 timeout = ((size + CHUNK_SIZE - 1) / CHUNK_SIZE) * CHUNK_TIMEOUT;
            ASSERT_EVENTS_WriteTimeout_SIZE(1);
            ASSERT_EVENTS_WriteTimeout(0, 0, size, name.c_str(), timeout);
        } else {
            ASSERT_EVENTS_WriteAborted_SIZE(1);
            ASSERT_EVENTS_WriteAborted(0, 0, size, name.c_str());
        }
        ASSERT_from_writeDoneOut(0, FW_STATUS_FAILED_TO_WRITE, 0);
    }
    this->checkFileOnDisk(index);
}

bool FileWorkerRulesTester::Worker__WriteInvalid__precondition() const {
    return true;
}

void FileWorkerRulesTester::Worker__WriteInvalid__action() {
    this->clearHistory();
    const U32 bufferSize = STest::Pick::lowerUpper(1, MAX_DATA_SIZE);
    Fw::Buffer buffer(this->m_buffer, bufferSize);
    const bool append = STest::Pick::lowerUpper(0, 1) == 1;
    const U32 index = STest::Pick::lowerUpper(0, NUM_FILES - 1);
    const char* issue = "";
    switch (STest::Pick::lowerUpper(0, 3)) {
        case 0: {
            const Fw::String path = this->pickBadPath(issue);
            this->invoke_to_writeIn(0, path, buffer, 0, append);
            break;
        }
        case 1: {
            Fw::Buffer invalid;
            issue = "invalid buffer";
            this->invoke_to_writeIn(0, Fw::String(this->filePath(index).c_str()), invalid, 0, append);
            break;
        }
        case 2:
            issue = "invalid offset";
            this->invoke_to_writeIn(0, Fw::String(this->filePath(index).c_str()), buffer,
                                    bufferSize + STest::Pick::lowerUpper(1, 10), append);
            break;
        default: {
            // A file in a directory that does not exist: the request is valid, and the write fails
            const std::string name = this->m_directory + "/none/f";
            this->invoke_to_writeIn(0, Fw::String(name.c_str()), buffer, 0, append);
            this->dispatch();
            ASSERT_EVENTS_WriteBegin_SIZE(0);
            ASSERT_EVENTS_WriteCompleted_SIZE(0);
            ASSERT_from_writeDoneOut_SIZE(1);
            ASSERT_from_writeDoneOut(0, FW_STATUS_FAILED_TO_WRITE, 0);
            return;
        }
    }
    this->dispatch();
    this->checkInvalidInput("writeIn", issue);
    ASSERT_from_writeDoneOut_SIZE(1);
    ASSERT_from_writeDoneOut(0, FW_STATUS_INVALID_INPUT, 0);
    this->checkFileOnDisk(index);
}

// ----------------------------------------------------------------------
// Read
// ----------------------------------------------------------------------

bool FileWorkerRulesTester::Worker__Read__precondition() const {
    return true;
}

void FileWorkerRulesTester::Worker__Read__action() {
    this->clearHistory();
    const U32 index = STest::Pick::lowerUpper(0, NUM_FILES - 1);
    const std::string name = this->filePath(index);
    const U32 length = this->hasFile(index) ? static_cast<U32>(this->m_files[index].data.size()) : 0;
    // As many bytes as the file has, fewer, or more
    const U32 sizeChoice = STest::Pick::lowerUpper(0, 3);
    U32 size = STest::Pick::lowerUpper(1, MAX_DATA_SIZE);
    if ((sizeChoice == 0) && (length > 0)) {
        size = FW_MIN(length, MAX_DATA_SIZE);
    } else if ((sizeChoice == 1) && (length > 0)) {
        size = STest::Pick::lowerUpper(1, FW_MIN(length, MAX_DATA_SIZE));
    }
    (void)memset(this->m_buffer, 0, sizeof(this->m_buffer));
    Fw::Buffer buffer(this->m_buffer, size);

    this->m_clock = this->pickClock();
    this->invoke_to_readIn(0, Fw::String(name.c_str()), buffer);
    this->dispatch();
    const Clock clock = this->m_clock;
    this->m_clock = Clock::STOPPED;

    ASSERT_from_readDoneOut_SIZE(1);
    if ((!this->hasFile(index)) || (!this->m_files[index].valid)) {
        // No file, or a checksum file that does not match: nothing is read
        ASSERT_EVENTS_ReadBegin_SIZE(0);
        ASSERT_from_readDoneOut(0, FW_STATUS_FAILED_CRC, 0);
        return;
    }
    ASSERT_EVENTS_ReadBegin_SIZE(1);
    ASSERT_EVENTS_ReadBegin(0, size, name.c_str());
    ASSERT_EVENTS_ReadCompleted_SIZE(1);
    const U32 chunk = FW_MIN(size, CHUNK_SIZE);
    if (((clock == Clock::STOPPED) && (size > length)) || (chunk > length)) {
        // The file is shorter than the request: all its bytes are read, and the read fails
        const U32 bytesRead = (clock == Clock::STOPPED) ? length : FW_MIN(length, chunk);
        ASSERT_EVENTS_SIZE(3);
        ASSERT_EVENTS_ReadError_SIZE(1);
        ASSERT_EVENTS_ReadError(0, bytesRead, size, name.c_str());
        ASSERT_from_readDoneOut(0, FW_STATUS_FAILED_TO_READ, 0);
    } else if (clock == Clock::RUN_OUT) {
        // The first chunk is read when the component reads the time; it is not counted
        const U64 timeout = ((size + CHUNK_SIZE - 1) / CHUNK_SIZE) * CHUNK_TIMEOUT;
        ASSERT_EVENTS_SIZE(3);
        ASSERT_EVENTS_ReadTimeout_SIZE(1);
        ASSERT_EVENTS_ReadTimeout(0, 0, size, name.c_str(), timeout);
        ASSERT_from_readDoneOut(0, FW_STATUS_FAILED_TO_READ, 0);
    } else if (clock == Clock::CANCEL) {
        ASSERT_EVENTS_SIZE(3);
        ASSERT_EVENTS_ReadAborted_SIZE(1);
        ASSERT_EVENTS_ReadAborted(0, 0, size, name.c_str());
        ASSERT_from_readDoneOut(0, FW_STATUS_FAILED_TO_READ, 0);
    } else {
        ASSERT_EVENTS_SIZE(2);
        ASSERT_EVENTS_ReadCompleted(0, size, name.c_str());
        ASSERT_from_readDoneOut(0, FW_STATUS_DONE_READ, size);
        ASSERT_EQ(0, memcmp(this->m_files[index].data.data(), this->m_buffer, size));
    }
}

bool FileWorkerRulesTester::Worker__ReadInvalid__precondition() const {
    return true;
}

void FileWorkerRulesTester::Worker__ReadInvalid__action() {
    this->clearHistory();
    const char* issue = "";
    if (STest::Pick::lowerUpper(0, 1) == 0) {
        Fw::Buffer buffer(this->m_buffer, STest::Pick::lowerUpper(1, MAX_DATA_SIZE));
        const Fw::String path = this->pickBadPath(issue);
        this->invoke_to_readIn(0, path, buffer);
    } else {
        Fw::Buffer invalid;
        issue = "invalid buffer";
        const U32 index = STest::Pick::lowerUpper(0, NUM_FILES - 1);
        this->invoke_to_readIn(0, Fw::String(this->filePath(index).c_str()), invalid);
    }
    this->dispatch();
    this->checkInvalidInput("readIn", issue);
    ASSERT_from_readDoneOut_SIZE(1);
    ASSERT_from_readDoneOut(0, FW_STATUS_INVALID_INPUT, 0);
}

// ----------------------------------------------------------------------
// Verify
// ----------------------------------------------------------------------

bool FileWorkerRulesTester::Worker__Verify__precondition() const {
    return true;
}

void FileWorkerRulesTester::Worker__Verify__action() {
    this->clearHistory();
    const U32 index = STest::Pick::lowerUpper(0, NUM_FILES - 1);
    const std::string name = this->filePath(index);
    // The checksum of the file as it is, or another one
    U32 stored = 0;
    U32 actual = 0;
    (void)Utils::verify_checksum(name.c_str(), stored, actual);
    const bool match = STest::Pick::lowerUpper(0, 1) == 0;
    const U32 crc = match ? actual : (actual + STest::Pick::lowerUpper(1, 1000));
    this->invoke_to_verifyIn(0, Fw::String(name.c_str()), crc);
    this->dispatch();

    ASSERT_from_verifyDoneOut_SIZE(1);
    ASSERT_EVENTS_CrcVerificationError_SIZE(match ? 0 : 1);
    if (!match) {
        ASSERT_EVENTS_CrcVerificationError(0, crc, actual);
    }
    if (!this->hasFile(index)) {
        ASSERT_from_verifyDoneOut(0, FW_STATUS_FAILED_FILE_SIZE, 0);
        return;
    }
    const File& file = this->m_files[index];
    const bool success = match && file.valid;
    if (success) {
        ASSERT_EVENTS_SIZE(0);
    }
    // The size of the file comes with the status, whatever the status
    const U32 status = success ? FW_STATUS_DONE : FW_STATUS_FAILED_CRC;
    ASSERT_from_verifyDoneOut(0, status, file.data.size());
}

bool FileWorkerRulesTester::Worker__VerifyInvalid__precondition() const {
    return true;
}

void FileWorkerRulesTester::Worker__VerifyInvalid__action() {
    this->clearHistory();
    const char* issue = "";
    const Fw::String path = this->pickBadPath(issue);
    this->invoke_to_verifyIn(0, path, STest::Pick::any());
    this->dispatch();
    this->checkInvalidInput("verifyIn", issue);
    ASSERT_from_verifyDoneOut_SIZE(1);
    ASSERT_from_verifyDoneOut(0, FW_STATUS_INVALID_INPUT, 0);
}

// ----------------------------------------------------------------------
// Corrupt, cancel
// ----------------------------------------------------------------------

bool FileWorkerRulesTester::Worker__Corrupt__precondition() const {
    return !this->m_files.empty();
}

void FileWorkerRulesTester::Worker__Corrupt__action() {
    // One of the files that exist
    std::map<U32, File>::iterator it = this->m_files.begin();
    std::advance(it, STest::Pick::lowerUpper(0, static_cast<U32>(this->m_files.size()) - 1));
    File& file = it->second;
    if (!file.valid) {
        // A second change could bring the checksum back
        return;
    }
    const U32 position = STest::Pick::lowerUpper(0, static_cast<U32>(file.data.size()) - 1);
    file.data[position] = static_cast<U8>(file.data[position] ^ 0xFFU);
    file.valid = false;
    std::ofstream stream(this->filePath(it->first), std::ios::binary | std::ios::trunc);
    stream.write(reinterpret_cast<const char*>(file.data.data()), static_cast<std::streamsize>(file.data.size()));
    ASSERT_TRUE(stream.good());
}

bool FileWorkerRulesTester::Worker__CancelIdle__precondition() const {
    return true;
}

void FileWorkerRulesTester::Worker__CancelIdle__action() {
    this->clearHistory();
    this->invoke_to_cancelIn(0);
    ASSERT_EVENTS_SIZE(0);
    ASSERT_from_writeDoneOut_SIZE(0);
    ASSERT_from_readDoneOut_SIZE(0);
    ASSERT_from_verifyDoneOut_SIZE(0);
}

TEST(FileWorkerRules, Random) {
    STest::Random::seed();
    FileWorkerRulesTester tester;
    tester.runRandomScenario(20000);
}

}  // namespace Svc

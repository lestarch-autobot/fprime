// ======================================================================
// \title  FileManagerRulesTester.cpp
// \brief  Black-box, rules-based tests for FileManager
//
// The component is driven only through its commands and ports, and
// observed only through its events, telemetry, command responses, data
// products and the file system. Expected behavior comes from a shadow
// model of the files and directories, of the listing under way and of
// the data product generation under way.
// ======================================================================

#include <gtest/gtest.h>
#include <sys/stat.h>
#include <unistd.h>
#include <cstdio>
#include <fstream>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "FileManagerGTestBase.hpp"
#include "STest/Pick/Pick.hpp"
#include "STest/Random/Random.hpp"
#include "STest/Scenario/BoundedScenario.hpp"
#include "STest/Scenario/RandomScenario.hpp"
#include "Svc/FileManager/FileManager.hpp"
#include "TestUtils/RuleBasedTesting.hpp"
#include "config/FileManagerConfig.hpp"

namespace Svc {

namespace {

constexpr FwSizeType RULES_QUEUE_DEPTH = 5;
constexpr FwEnumStoreType RULES_INSTANCE = 0;
constexpr FwSizeType RULES_MAX_HISTORY = 100;

constexpr U32 NUM_FILES = 6;  //!< File names in use
constexpr U32 NUM_DIRS = 3;   //!< Directory names in use
constexpr U32 MAX_FILE_SIZE = 3000;

// Opcodes of the commands, as the model of the component defines them
constexpr FwOpcodeType RULES_OPCODE_CREATE_DIRECTORY = 0x0;
constexpr FwOpcodeType RULES_OPCODE_MOVE_FILE = 0x1;
constexpr FwOpcodeType RULES_OPCODE_REMOVE_DIRECTORY = 0x2;
constexpr FwOpcodeType RULES_OPCODE_REMOVE_FILE = 0x3;
constexpr FwOpcodeType RULES_OPCODE_APPEND_FILE = 0x5;
constexpr FwOpcodeType RULES_OPCODE_FILE_SIZE = 0x6;
constexpr FwOpcodeType RULES_OPCODE_LIST_DIRECTORY = 0x7;
constexpr FwOpcodeType RULES_OPCODE_CALCULATE_CRC = 0x8;
constexpr FwOpcodeType RULES_OPCODE_GENERATE_DP = 0x9;

//! A path outside of the directory that the component may use
const char* const OUTSIDE_PATH = "/etc/hostname";

}  // namespace

class FileManagerRulesTester : public FileManagerGTestBase {
  public:
    //! \param connectProducts Whether the data product ports are connected
    explicit FileManagerRulesTester(bool connectProducts = true)
        : FileManagerGTestBase("Tester", RULES_MAX_HISTORY), component("FileManager") {
        this->init();
        this->component.init(RULES_QUEUE_DEPTH, RULES_INSTANCE);
        this->connect_to_cmdIn(0, this->component.get_cmdIn_InputPort(0));
        this->connect_to_pingIn(0, this->component.get_pingIn_InputPort(0));
        this->connect_to_schedIn(0, this->component.get_schedIn_InputPort(0));
        this->component.set_LogText_OutputPort(0, this->get_from_LogText(0));
        this->component.set_cmdRegOut_OutputPort(0, this->get_from_cmdRegOut(0));
        this->component.set_cmdResponseOut_OutputPort(0, this->get_from_cmdResponseOut(0));
        this->component.set_eventOut_OutputPort(0, this->get_from_eventOut(0));
        this->component.set_pingOut_OutputPort(0, this->get_from_pingOut(0));
        this->component.set_timeCaller_OutputPort(0, this->get_from_timeCaller(0));
        this->component.set_tlmOut_OutputPort(0, this->get_from_tlmOut(0));
        if (connectProducts) {
            this->component.set_productGetOut_OutputPort(0, this->get_from_productGetOut(0));
            this->component.set_productSendOut_OutputPort(0, this->get_from_productSendOut(0));
        }

        // The component may use one directory of this process, and what is below it.
        // The names fit in a command argument.
        this->m_root = "fm_rules_" + std::to_string(getpid());
        EXPECT_EQ(0, mkdir(this->m_root.c_str(), 0777));
        this->component.configure(this->m_root.c_str());

        // Two entries stay there for the listings: a link to nothing, which is neither a file nor a
        // directory, and a file whose name is too long to be joined to the name of the directory
        this->m_linkName = "link";
        EXPECT_EQ(0, symlink("nothing", this->path(this->m_linkName).c_str()));
        this->m_longName = std::string(250, 'n');
        std::ofstream stream(this->path(this->m_longName));
        EXPECT_TRUE(stream.good());
    }

    ~FileManagerRulesTester() {
        for (U32 i = 0; i < NUM_FILES; i++) {
            (void)remove(this->filePath(i).c_str());
        }
        for (U32 i = 0; i < NUM_DIRS; i++) {
            (void)rmdir(this->dirPath(i).c_str());
        }
        (void)remove(this->path(this->m_linkName).c_str());
        (void)remove(this->path(this->m_longName).c_str());
        (void)rmdir(this->m_root.c_str());
        this->component.deinit();
    }

    // ----------------------------------------------------------------------
    // Rules (group: Files)
    // ----------------------------------------------------------------------

    //! Write a file, without the component
    FW_RBT_DEFINE_RULE(FileManagerRulesTester, Files, WriteFile);

    //! Command the creation of a directory
    FW_RBT_DEFINE_RULE(FileManagerRulesTester, Files, CreateDirectory);

    //! Command the removal of a directory
    FW_RBT_DEFINE_RULE(FileManagerRulesTester, Files, RemoveDirectory);

    //! Command the removal of a file, with errors ignored or not
    FW_RBT_DEFINE_RULE(FileManagerRulesTester, Files, RemoveFile);

    //! Command the move of a file
    FW_RBT_DEFINE_RULE(FileManagerRulesTester, Files, MoveFile);

    //! Command the append of a file to another
    FW_RBT_DEFINE_RULE(FileManagerRulesTester, Files, AppendFile);

    //! Command the report of the size of a file
    FW_RBT_DEFINE_RULE(FileManagerRulesTester, Files, FileSize);

    //! Command the computation of the CRC of a file
    FW_RBT_DEFINE_RULE(FileManagerRulesTester, Files, CalculateCrc);

    //! Command the listing of a directory
    FW_RBT_DEFINE_RULE(FileManagerRulesTester, Files, ListDirectory);

    //! Command the generation of data products from a file
    FW_RBT_DEFINE_RULE(FileManagerRulesTester, Files, GenerateDp);

    //! Shorten the file whose data products are generated, so that it cannot be read
    FW_RBT_DEFINE_RULE(FileManagerRulesTester, Files, TruncateDpFile);

    //! Send a command with a path that the component may not use
    FW_RBT_DEFINE_RULE(FileManagerRulesTester, Files, OutsideSandbox);

    //! Run a cycle: one entry of the listing, one data product
    FW_RBT_DEFINE_RULE(FileManagerRulesTester, Files, Sched);

    //! Run a cycle while the queue is full: the cycle is lost, and the next ones are not
    FW_RBT_DEFINE_RULE(FileManagerRulesTester, Files, SchedQueueFull);

    //! Ping the component
    FW_RBT_DEFINE_RULE(FileManagerRulesTester, Files, Ping);

  public:
    //! Apply the Files rules in a random order
    void runRandomScenario(U32 steps) {
        Files__WriteFile writeFile;
        Files__CreateDirectory createDirectory;
        Files__RemoveDirectory removeDirectory;
        Files__RemoveFile removeFile;
        Files__MoveFile moveFile;
        Files__AppendFile appendFile;
        Files__FileSize fileSize;
        Files__CalculateCrc calculateCrc;
        Files__ListDirectory listDirectory;
        Files__GenerateDp generateDp;
        Files__TruncateDpFile truncateDpFile;
        Files__OutsideSandbox outsideSandbox;
        Files__Sched sched;
        Files__SchedQueueFull schedQueueFull;
        Files__Ping ping;
        // Cycles come often, so that listings and generations finish
        STest::Rule<FileManagerRulesTester>* rules[] = {
            &writeFile,  &writeFile,     &createDirectory, &removeDirectory, &removeFile,     &moveFile,
            &appendFile, &fileSize,      &calculateCrc,    &listDirectory,   &generateDp,     &generateDp,
            &sched,      &sched,         &sched,           &sched,           &sched,          &sched,
            &sched,      &sched,         &sched,           &sched,           &truncateDpFile, &outsideSandbox,
            &ping,       &schedQueueFull};
        STest::RandomScenario<FileManagerRulesTester> random("Random Files rules", rules, FW_NUM_ARRAY_ELEMENTS(rules));
        STest::BoundedScenario<FileManagerRulesTester> bounded("Bounded random Files rules", random, steps);
        const U32 applied = bounded.run(*this);
        ASSERT_EQ(steps, applied);
    }

    //! With the data product ports not connected, no generation starts
    void generateDpNotConnected() {
        this->clear();
        const U32 cmdSeq = STest::Pick::any();
        this->sendCmd_GenerateDp(0, cmdSeq, Fw::CmdStringArg(this->filePath(0).c_str()), 0, 0, 0, 0,
                                 FileManager_GenerateDpMode::IMMEDIATE);
        this->dispatch();
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_GenerateDpBufferFailed_SIZE(1);
        ASSERT_EVENTS_GenerateDpBufferFailed(0, this->filePath(0).c_str());
        ASSERT_CMD_RESPONSE_SIZE(1);
        ASSERT_CMD_RESPONSE(0, RULES_OPCODE_GENERATE_DP, cmdSeq, Fw::CmdResponse::OK);
        ASSERT_TLM_SIZE(0);
    }

  private:
    //! Hand out the buffer for a data product
    Fw::Success::T productGet_handler(FwDpIdType id, FwSizeType dataSize, Fw::Buffer& buffer) override {
        if (dataSize > sizeof(this->m_productData)) {
            return Fw::Success::FAILURE;
        }
        buffer = Fw::Buffer(this->m_productData, static_cast<Fw::Buffer::SizeType>(dataSize));
        return Fw::Success::SUCCESS;
    }

    //! Count the data products
    void productSend_handler(FwDpIdType id, const Fw::Buffer& buffer) override { this->m_productsSent++; }

  private:
    //! Run the component task once
    void dispatch() { ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, dispatchOne(this->component)); }

    //! Forget what the component sent so far
    void clear() {
        this->clearHistory();
        this->m_productsSent = 0;
    }

    std::string path(const std::string& name) const { return this->m_root + "/" + name; }
    std::string fileName(U32 index) const { return "f" + std::to_string(index); }
    std::string dirName(U32 index) const { return "d" + std::to_string(index); }
    std::string filePath(U32 index) const { return this->path(this->fileName(index)); }
    std::string dirPath(U32 index) const { return this->path(this->dirName(index)); }

    //! Whether a file exists, in the model
    bool hasFile(U32 index) const { return this->m_files.count(index) > 0; }

    //! Whether the files and directories may change: not during a listing or a generation
    bool quiet() const { return (!this->m_listing) && (!this->m_dpActive); }

    //! Write a file of a given size
    void writeFile(U32 index, U32 size) {
        std::vector<char> data(size);
        for (char& byte : data) {
            byte = static_cast<char>(STest::Pick::any());
        }
        std::ofstream stream(this->filePath(index), std::ios::binary | std::ios::trunc);
        stream.write(data.data(), static_cast<std::streamsize>(size));
        ASSERT_TRUE(stream.good());
        this->m_files[index] = size;
    }

    //! Check the size of a file on disk against the model
    void checkFileOnDisk(U32 index) {
        struct stat info;
        const int status = stat(this->filePath(index).c_str(), &info);
        if (this->hasFile(index)) {
            ASSERT_EQ(0, status);
            ASSERT_EQ(this->m_files[index], static_cast<U32>(info.st_size));
        } else {
            ASSERT_NE(0, status);
        }
    }

    //! Check the telemetry and the response that end a file system command
    void checkOutcome(FwOpcodeType opcode, U32 cmdSeq, bool success) {
        ASSERT_TLM_SIZE(1);
        if (success) {
            this->m_commandsExecuted++;
            ASSERT_TLM_CommandsExecuted_SIZE(1);
            ASSERT_TLM_CommandsExecuted(0, this->m_commandsExecuted);
        } else {
            this->m_errors++;
            ASSERT_TLM_Errors_SIZE(1);
            ASSERT_TLM_Errors(0, this->m_errors);
        }
        ASSERT_CMD_RESPONSE_SIZE(1);
        ASSERT_CMD_RESPONSE(0, opcode, cmdSeq, success ? Fw::CmdResponse::OK : Fw::CmdResponse::EXECUTION_ERROR);
    }

    //! Check the end of a data product generation
    void checkDpDone() {
        // The response comes first in a cycle that also ends a listing
        ASSERT_GE(this->cmdResponseHistory->size(), 1U);
        ASSERT_CMD_RESPONSE(0, RULES_OPCODE_GENERATE_DP, this->m_dpCmdSeq, Fw::CmdResponse::OK);
        this->m_dpActive = false;
        if (this->m_dpTruncated) {
            // Put the file back, with the size that the model knows
            this->writeFile(this->m_dpFile, this->m_files[this->m_dpFile]);
            this->m_dpTruncated = false;
        }
    }

    //! Check the cycle of a paced generation: one data product, or the failure to read
    void checkDpCycle() {
        const std::string name = this->filePath(this->m_dpFile);
        if (this->m_dpTruncated) {
            ASSERT_EVENTS_GenerateDpFailed_SIZE(1);
            ASSERT_EVENTS_GenerateDpFailed(0, name.c_str(), FileManager_GenerateDpStage::READ,
                                           static_cast<U32>(Os::File::OP_OK));
            ASSERT_EQ(0U, this->m_productsSent);
            this->checkDpDone();
            return;
        }
        ASSERT_EQ(1U, this->m_productsSent);
        this->m_dpChunks++;
        const U64 remaining = this->m_dpEnd - this->m_dpOffset;
        this->m_dpOffset += FW_MIN(remaining, static_cast<U64>(this->m_dpChunkSize));
        if (this->m_dpOffset >= this->m_dpEnd) {
            ASSERT_EVENTS_GenerateDpComplete_SIZE(1);
            ASSERT_EVENTS_GenerateDpComplete(0, name.c_str(), this->m_dpChunks);
            this->checkDpDone();
        }
    }

    //! Check the cycle of a listing: one entry, or the end.
    //! The order of the entries is up to the file system.
    void checkListCycle() {
        const char* const dir = this->m_root.c_str();
        if (this->eventHistory_ListDirectorySucceeded->size() == 1) {
            // The end, after all the entries
            ASSERT_TRUE(this->m_listRemaining.empty());
            ASSERT_EVENTS_ListDirectorySucceeded(0, dir, this->m_listTotal);
            this->m_commandsExecuted++;
            ASSERT_TLM_SIZE(1);
            ASSERT_TLM_CommandsExecuted(0, this->m_commandsExecuted);
            ASSERT_CMD_RESPONSE(this->cmdResponseHistory->size() - 1, RULES_OPCODE_LIST_DIRECTORY, this->m_listCmdSeq,
                                Fw::CmdResponse::OK);
            this->m_listing = false;
            return;
        }
        ASSERT_TLM_SIZE(0);
        std::string name;
        if (this->eventHistory_DirectoryListing->size() == 1) {
            // A file with its size, or what is neither a file nor a directory
            const EventEntry_DirectoryListing& entry = this->eventHistory_DirectoryListing->at(0);
            ASSERT_STREQ(dir, entry.dirName.toChar());
            name = entry.fileName.toChar();
            FwSizeType size = 0;
            if (name != this->m_linkName) {
                ASSERT_EQ('f', name[0]);
                const U32 index = static_cast<U32>(name[1] - '0');
                ASSERT_EQ(this->fileName(index), name);
                ASSERT_TRUE(this->hasFile(index));
                size = this->m_files[index];
            }
            ASSERT_EQ(size, entry.fileSize);
        } else if (this->eventHistory_DirectoryListingSubdir->size() == 1) {
            const EventEntry_DirectoryListingSubdir& entry = this->eventHistory_DirectoryListingSubdir->at(0);
            ASSERT_STREQ(dir, entry.dirName.toChar());
            name = entry.dirName.toChar();
            name = entry.subdirName.toChar();
        } else {
            // The name that cannot be joined to the name of the directory
            ASSERT_EVENTS_FileNameFormatError_SIZE(1);
            name = this->m_longName;
        }
        // Each entry shows once
        ASSERT_EQ(1U, this->m_listRemaining.erase(name)) << name;
        this->m_listTotal++;
    }

  private:
    FileManager component;  //!< Component under test

    std::string m_root;      //!< The directory that the component may use
    std::string m_linkName;  //!< The name of the link to nothing
    std::string m_longName;  //!< The name too long to be joined

    U8 m_productData[2048] = {};  //!< The storage of a data product
    U32 m_productsSent = 0;       //!< The data products since the last clear

    // Model
    std::map<U32, U32> m_files;             //!< The files and their sizes
    std::set<U32> m_dirs;                   //!< The directories
    U32 m_commandsExecuted = 0;             //!< Telemetry: commands executed
    U32 m_errors = 0;                       //!< Telemetry: errors
    bool m_listing = false;                 //!< Whether a listing is under way
    U32 m_listCmdSeq = 0;                   //!< The sequence number of its command
    std::set<std::string> m_listRemaining;  //!< The entries not listed yet
    U32 m_listTotal = 0;                    //!< The entries listed
    bool m_dpActive = false;                //!< Whether a paced generation is under way
    bool m_dpTruncated = false;             //!< Whether its file was shortened
    U32 m_dpCmdSeq = 0;                     //!< The sequence number of its command
    U32 m_dpFile = 0;                       //!< Its file
    U64 m_dpOffset = 0;                     //!< The next byte to package
    U64 m_dpEnd = 0;                        //!< The byte after the last one to package
    U32 m_dpChunkSize = 0;                  //!< The bytes in a data product
    U32 m_dpChunks = 0;                     //!< The data products sent
};

// ----------------------------------------------------------------------
// Files and directories
// ----------------------------------------------------------------------

bool FileManagerRulesTester::Files__WriteFile__precondition() const {
    return this->quiet();
}

void FileManagerRulesTester::Files__WriteFile__action() {
    const U32 size = (STest::Pick::lowerUpper(0, 4) == 0) ? 0 : STest::Pick::lowerUpper(1, MAX_FILE_SIZE);
    this->writeFile(STest::Pick::lowerUpper(0, NUM_FILES - 1), size);
}

bool FileManagerRulesTester::Files__CreateDirectory__precondition() const {
    return this->quiet();
}

void FileManagerRulesTester::Files__CreateDirectory__action() {
    this->clear();
    const U32 index = STest::Pick::lowerUpper(0, NUM_DIRS - 1);
    const std::string name = this->dirPath(index);
    const U32 cmdSeq = STest::Pick::any();
    this->sendCmd_CreateDirectory(0, cmdSeq, Fw::CmdStringArg(name.c_str()));
    this->dispatch();
    // A directory that exists is not created again
    const bool success = this->m_dirs.count(index) == 0;
    ASSERT_EVENTS_SIZE(2);
    ASSERT_EVENTS_CreateDirectoryStarted(0, name.c_str());
    if (success) {
        ASSERT_EVENTS_CreateDirectorySucceeded(0, name.c_str());
        this->m_dirs.insert(index);
    } else {
        ASSERT_EVENTS_DirectoryCreateError(0, name.c_str(), Os::FileSystem::ALREADY_EXISTS);
    }
    this->checkOutcome(RULES_OPCODE_CREATE_DIRECTORY, cmdSeq, success);
    struct stat info;
    ASSERT_EQ(0, stat(name.c_str(), &info));
    ASSERT_TRUE(S_ISDIR(info.st_mode));
}

bool FileManagerRulesTester::Files__RemoveDirectory__precondition() const {
    return this->quiet();
}

void FileManagerRulesTester::Files__RemoveDirectory__action() {
    this->clear();
    const U32 index = STest::Pick::lowerUpper(0, NUM_DIRS - 1);
    const std::string name = this->dirPath(index);
    const U32 cmdSeq = STest::Pick::any();
    this->sendCmd_RemoveDirectory(0, cmdSeq, Fw::CmdStringArg(name.c_str()));
    this->dispatch();
    const bool success = this->m_dirs.count(index) > 0;
    ASSERT_EVENTS_SIZE(2);
    ASSERT_EVENTS_RemoveDirectoryStarted(0, name.c_str());
    if (success) {
        ASSERT_EVENTS_RemoveDirectorySucceeded(0, name.c_str());
        this->m_dirs.erase(index);
    } else {
        ASSERT_EVENTS_DirectoryRemoveError(0, name.c_str(), Os::FileSystem::DOESNT_EXIST);
    }
    this->checkOutcome(RULES_OPCODE_REMOVE_DIRECTORY, cmdSeq, success);
    struct stat info;
    ASSERT_NE(0, stat(name.c_str(), &info));
}

bool FileManagerRulesTester::Files__RemoveFile__precondition() const {
    return this->quiet();
}

void FileManagerRulesTester::Files__RemoveFile__action() {
    this->clear();
    const U32 index = STest::Pick::lowerUpper(0, NUM_FILES - 1);
    const std::string name = this->filePath(index);
    const U32 cmdSeq = STest::Pick::any();
    const bool ignoreErrors = STest::Pick::lowerUpper(0, 1) == 1;
    this->sendCmd_RemoveFile(0, cmdSeq, Fw::CmdStringArg(name.c_str()), ignoreErrors);
    this->dispatch();
    const bool success = this->hasFile(index);
    ASSERT_EVENTS_SIZE(2);
    ASSERT_EVENTS_RemoveFileStarted(0, name.c_str());
    if (success) {
        ASSERT_EVENTS_RemoveFileSucceeded(0, name.c_str());
        this->m_files.erase(index);
        this->checkOutcome(RULES_OPCODE_REMOVE_FILE, cmdSeq, true);
    } else {
        ASSERT_EVENTS_FileRemoveError(0, name.c_str(), Os::FileSystem::DOESNT_EXIST);
        if (ignoreErrors) {
            // The error is counted, and the command succeeds
            this->m_errors++;
            ASSERT_TLM_SIZE(1);
            ASSERT_TLM_Errors(0, this->m_errors);
            ASSERT_CMD_RESPONSE_SIZE(1);
            ASSERT_CMD_RESPONSE(0, RULES_OPCODE_REMOVE_FILE, cmdSeq, Fw::CmdResponse::OK);
        } else {
            this->checkOutcome(RULES_OPCODE_REMOVE_FILE, cmdSeq, false);
        }
    }
    this->checkFileOnDisk(index);
}

bool FileManagerRulesTester::Files__MoveFile__precondition() const {
    return this->quiet();
}

void FileManagerRulesTester::Files__MoveFile__action() {
    this->clear();
    const U32 source = STest::Pick::lowerUpper(0, NUM_FILES - 1);
    const U32 dest = (source + STest::Pick::lowerUpper(1, NUM_FILES - 1)) % NUM_FILES;
    const std::string sourceName = this->filePath(source);
    const std::string destName = this->filePath(dest);
    const U32 cmdSeq = STest::Pick::any();
    this->sendCmd_MoveFile(0, cmdSeq, Fw::CmdStringArg(sourceName.c_str()), Fw::CmdStringArg(destName.c_str()));
    this->dispatch();
    const bool success = this->hasFile(source);
    ASSERT_EVENTS_SIZE(2);
    ASSERT_EVENTS_MoveFileStarted(0, sourceName.c_str(), destName.c_str());
    if (success) {
        // The move replaces the destination
        ASSERT_EVENTS_MoveFileSucceeded(0, sourceName.c_str(), destName.c_str());
        this->m_files[dest] = this->m_files[source];
        this->m_files.erase(source);
    } else {
        ASSERT_EVENTS_FileMoveError(0, sourceName.c_str(), destName.c_str(), Os::FileSystem::DOESNT_EXIST);
    }
    this->checkOutcome(RULES_OPCODE_MOVE_FILE, cmdSeq, success);
    this->checkFileOnDisk(source);
    this->checkFileOnDisk(dest);
}

bool FileManagerRulesTester::Files__AppendFile__precondition() const {
    return this->quiet();
}

void FileManagerRulesTester::Files__AppendFile__action() {
    this->clear();
    const U32 source = STest::Pick::lowerUpper(0, NUM_FILES - 1);
    const U32 target = (source + STest::Pick::lowerUpper(1, NUM_FILES - 1)) % NUM_FILES;
    const std::string sourceName = this->filePath(source);
    const std::string targetName = this->filePath(target);
    const U32 cmdSeq = STest::Pick::any();
    this->sendCmd_AppendFile(0, cmdSeq, Fw::CmdStringArg(sourceName.c_str()), Fw::CmdStringArg(targetName.c_str()));
    this->dispatch();
    const bool success = this->hasFile(source);
    ASSERT_EVENTS_SIZE(2);
    ASSERT_EVENTS_AppendFileStarted(0, sourceName.c_str(), targetName.c_str());
    if (success) {
        // A target that does not exist is created
        ASSERT_EVENTS_AppendFileSucceeded(0, sourceName.c_str(), targetName.c_str());
        this->m_files[target] = (this->hasFile(target) ? this->m_files[target] : 0) + this->m_files[source];
    } else {
        ASSERT_EVENTS_AppendFileFailed(0, sourceName.c_str(), targetName.c_str(), Os::FileSystem::DOESNT_EXIST);
    }
    this->checkOutcome(RULES_OPCODE_APPEND_FILE, cmdSeq, success);
    this->checkFileOnDisk(source);
    this->checkFileOnDisk(target);
}

bool FileManagerRulesTester::Files__FileSize__precondition() const {
    return true;
}

void FileManagerRulesTester::Files__FileSize__action() {
    this->clear();
    const U32 index = STest::Pick::lowerUpper(0, NUM_FILES - 1);
    const std::string name = this->filePath(index);
    const U32 cmdSeq = STest::Pick::any();
    this->sendCmd_FileSize(0, cmdSeq, Fw::CmdStringArg(name.c_str()));
    this->dispatch();
    const bool success = this->hasFile(index);
    ASSERT_EVENTS_SIZE(2);
    ASSERT_EVENTS_FileSizeStarted(0, name.c_str());
    if (success) {
        // During a generation the file may be shortened
        const U32 size = (this->m_dpTruncated && (index == this->m_dpFile)) ? 0 : this->m_files[index];
        ASSERT_EVENTS_FileSizeSucceeded(0, name.c_str(), size);
    } else {
        ASSERT_EVENTS_FileSizeError(0, name.c_str(), Os::FileSystem::DOESNT_EXIST);
    }
    this->checkOutcome(RULES_OPCODE_FILE_SIZE, cmdSeq, success);
}

bool FileManagerRulesTester::Files__CalculateCrc__precondition() const {
    return true;
}

void FileManagerRulesTester::Files__CalculateCrc__action() {
    this->clear();
    const U32 index = STest::Pick::lowerUpper(0, NUM_FILES - 1);
    const std::string name = this->filePath(index);
    const U32 cmdSeq = STest::Pick::any();
    this->sendCmd_CalculateCrc(0, cmdSeq, Fw::CmdStringArg(name.c_str()));
    this->dispatch();
    ASSERT_EVENTS_SIZE(2);
    ASSERT_EVENTS_CalculateCrcStarted(0, name.c_str());
    ASSERT_CMD_RESPONSE_SIZE(1);
    if (this->hasFile(index)) {
        ASSERT_EVENTS_CalculateCrcSucceeded_SIZE(1);
        ASSERT_CMD_RESPONSE(0, RULES_OPCODE_CALCULATE_CRC, cmdSeq, Fw::CmdResponse::OK);
    } else {
        ASSERT_EVENTS_CalculateCrcFailed(0, name.c_str(), Os::File::DOESNT_EXIST);
        ASSERT_CMD_RESPONSE(0, RULES_OPCODE_CALCULATE_CRC, cmdSeq, Fw::CmdResponse::EXECUTION_ERROR);
    }
    // This command does not count in the telemetry
    ASSERT_TLM_SIZE(0);
}

// ----------------------------------------------------------------------
// Listing
// ----------------------------------------------------------------------

bool FileManagerRulesTester::Files__ListDirectory__precondition() const {
    // Not while a file is shortened: a listing reports the sizes of the files
    return !this->m_dpTruncated;
}

void FileManagerRulesTester::Files__ListDirectory__action() {
    this->clear();
    const U32 cmdSeq = STest::Pick::any();
    // The directory with all the entries, or one that may not exist
    const U32 index = STest::Pick::lowerUpper(0, NUM_DIRS);
    const bool missing = (index < NUM_DIRS) && (this->m_dirs.count(index) == 0);
    const std::string name = (missing || this->m_listing) ? this->dirPath(index % NUM_DIRS) : this->m_root;
    this->sendCmd_ListDirectory(0, cmdSeq, Fw::CmdStringArg(name.c_str()));
    this->dispatch();
    if (this->m_listing) {
        // One listing at a time
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_ListDirectoryError(0, name.c_str(), static_cast<U32>(Os::Directory::OTHER_ERROR));
        this->checkOutcome(RULES_OPCODE_LIST_DIRECTORY, cmdSeq, false);
    } else if (missing) {
        ASSERT_EVENTS_SIZE(2);
        ASSERT_EVENTS_ListDirectoryStarted(0, name.c_str());
        ASSERT_EVENTS_ListDirectoryError_SIZE(1);
        this->checkOutcome(RULES_OPCODE_LIST_DIRECTORY, cmdSeq, false);
    } else {
        // The entries come with the cycles, and the response after them
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_ListDirectoryStarted(0, name.c_str());
        ASSERT_TLM_SIZE(0);
        ASSERT_CMD_RESPONSE_SIZE(0);
        this->m_listing = true;
        this->m_listCmdSeq = cmdSeq;
        this->m_listTotal = 0;
        this->m_listRemaining.clear();
        this->m_listRemaining.insert(this->m_linkName);
        this->m_listRemaining.insert(this->m_longName);
        for (const auto& file : this->m_files) {
            this->m_listRemaining.insert(this->fileName(file.first));
        }
        for (const U32 dir : this->m_dirs) {
            this->m_listRemaining.insert(this->dirName(dir));
        }
    }
}

// ----------------------------------------------------------------------
// Data products
// ----------------------------------------------------------------------

bool FileManagerRulesTester::Files__GenerateDp__precondition() const {
    return true;
}

void FileManagerRulesTester::Files__GenerateDp__action() {
    this->clear();
    const U32 index = STest::Pick::lowerUpper(0, NUM_FILES - 1);
    const std::string name = this->filePath(index);
    const U32 cmdSeq = STest::Pick::any();
    const U64 size = this->hasFile(index) ? this->m_files[index] : 0;
    // A size of 0, or one above the limit, stands for the limit
    U32 chunkSize = 0;
    switch (STest::Pick::lowerUpper(0, 3)) {
        case 0:
            break;
        case 1:
            chunkSize = STest::Pick::lowerUpper(1, FileManagerConfig::GENERATE_DP_MAX_CHUNK_SIZE);
            break;
        case 2:
            chunkSize = FileManagerConfig::GENERATE_DP_MAX_CHUNK_SIZE + STest::Pick::lowerUpper(1, 1000);
            break;
        default:
            chunkSize = STest::Pick::lowerUpper(1, 16);
            break;
    }
    // Offsets within the file, at its end, or beyond; an end of 0 stands for the end of the file
    const U64 begin = (STest::Pick::lowerUpper(0, 1) == 0) ? 0 : STest::Pick::lowerUpper(0, static_cast<U32>(size) + 2);
    const U64 end = (STest::Pick::lowerUpper(0, 1) == 0) ? 0 : STest::Pick::lowerUpper(0, static_cast<U32>(size) + 2);
    const U32 priority = STest::Pick::lowerUpper(0, 3);
    const bool paced = STest::Pick::lowerUpper(0, 1) == 0;
    this->sendCmd_GenerateDp(0, cmdSeq, Fw::CmdStringArg(name.c_str()), chunkSize, begin, end, priority,
                             paced ? FileManager_GenerateDpMode::PACED : FileManager_GenerateDpMode::IMMEDIATE);
    this->dispatch();
    // Failures show as events, and the command succeeds; nothing counts in the telemetry
    ASSERT_TLM_SIZE(0);

    if (this->m_dpActive) {
        // One generation at a time
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_GenerateDpFailed(0, name.c_str(), FileManager_GenerateDpStage::BUSY, 0);
        ASSERT_CMD_RESPONSE_SIZE(1);
        ASSERT_CMD_RESPONSE(0, RULES_OPCODE_GENERATE_DP, cmdSeq, Fw::CmdResponse::OK);
        ASSERT_EQ(0U, this->m_productsSent);
        return;
    }
    if (!this->hasFile(index)) {
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_GenerateDpFailed(0, name.c_str(), FileManager_GenerateDpStage::OPEN,
                                       static_cast<U32>(Os::File::DOESNT_EXIST));
        ASSERT_CMD_RESPONSE_SIZE(1);
        ASSERT_CMD_RESPONSE(0, RULES_OPCODE_GENERATE_DP, cmdSeq, Fw::CmdResponse::OK);
        return;
    }
    const U64 effectiveEnd = ((end == 0) || (end > size)) ? size : end;
    if ((begin > size) || ((size != 0) && (begin >= effectiveEnd))) {
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_GenerateDpInvalidRange(0, name.c_str(), begin, end, size);
        ASSERT_CMD_RESPONSE_SIZE(1);
        ASSERT_CMD_RESPONSE(0, RULES_OPCODE_GENERATE_DP, cmdSeq, Fw::CmdResponse::OK);
        return;
    }
    if ((chunkSize == 0) || (chunkSize > FileManagerConfig::GENERATE_DP_MAX_CHUNK_SIZE)) {
        chunkSize = FileManagerConfig::GENERATE_DP_MAX_CHUNK_SIZE;
    }
    const U64 length = effectiveEnd - begin;
    ASSERT_EVENTS_GenerateDpStarted_SIZE(1);
    ASSERT_EVENTS_GenerateDpStarted(0, name.c_str(), length);
    this->m_dpCmdSeq = cmdSeq;
    this->m_dpFile = index;
    if ((length == 0) || (!paced)) {
        // All the data products at once; an empty file gives none
        const U32 chunks = static_cast<U32>((length + chunkSize - 1) / chunkSize);
        ASSERT_EVENTS_SIZE(2);
        ASSERT_EVENTS_GenerateDpComplete(0, name.c_str(), chunks);
        ASSERT_EQ(chunks, this->m_productsSent);
        this->checkDpDone();
        return;
    }
    // The data products come with the cycles, and the response after them
    ASSERT_EVENTS_SIZE(1);
    ASSERT_CMD_RESPONSE_SIZE(0);
    ASSERT_EQ(0U, this->m_productsSent);
    this->m_dpActive = true;
    this->m_dpOffset = begin;
    this->m_dpEnd = effectiveEnd;
    this->m_dpChunkSize = chunkSize;
    this->m_dpChunks = 0;
}

bool FileManagerRulesTester::Files__TruncateDpFile__precondition() const {
    // Not during a listing, which reports the sizes of the files
    return this->m_dpActive && (!this->m_dpTruncated) && (!this->m_listing);
}

void FileManagerRulesTester::Files__TruncateDpFile__action() {
    ASSERT_EQ(0, truncate(this->filePath(this->m_dpFile).c_str(), 0));
    this->m_dpTruncated = true;
}

// ----------------------------------------------------------------------
// Sandbox, cycles, ping
// ----------------------------------------------------------------------

bool FileManagerRulesTester::Files__OutsideSandbox__precondition() const {
    return true;
}

void FileManagerRulesTester::Files__OutsideSandbox__action() {
    this->clear();
    const U32 cmdSeq = STest::Pick::any();
    const Fw::CmdStringArg outside(OUTSIDE_PATH);
    const Fw::CmdStringArg inside(this->filePath(0).c_str());
    FwOpcodeType opcode = 0;
    switch (STest::Pick::lowerUpper(0, 10)) {
        case 0:
            opcode = RULES_OPCODE_CREATE_DIRECTORY;
            this->sendCmd_CreateDirectory(0, cmdSeq, outside);
            break;
        case 1:
            opcode = RULES_OPCODE_MOVE_FILE;
            this->sendCmd_MoveFile(0, cmdSeq, outside, inside);
            break;
        case 2:
            opcode = RULES_OPCODE_MOVE_FILE;
            this->sendCmd_MoveFile(0, cmdSeq, inside, outside);
            break;
        case 3:
            opcode = RULES_OPCODE_REMOVE_DIRECTORY;
            this->sendCmd_RemoveDirectory(0, cmdSeq, outside);
            break;
        case 4:
            opcode = RULES_OPCODE_REMOVE_FILE;
            this->sendCmd_RemoveFile(0, cmdSeq, outside, STest::Pick::lowerUpper(0, 1) == 1);
            break;
        case 5:
            opcode = RULES_OPCODE_APPEND_FILE;
            this->sendCmd_AppendFile(0, cmdSeq, outside, inside);
            break;
        case 6:
            opcode = RULES_OPCODE_APPEND_FILE;
            this->sendCmd_AppendFile(0, cmdSeq, inside, outside);
            break;
        case 7:
            opcode = RULES_OPCODE_FILE_SIZE;
            this->sendCmd_FileSize(0, cmdSeq, outside);
            break;
        case 8:
            opcode = RULES_OPCODE_CALCULATE_CRC;
            this->sendCmd_CalculateCrc(0, cmdSeq, outside);
            break;
        case 9:
            // During a listing or a generation, those are refused for that reason first
            if (this->m_listing || this->m_dpActive) {
                opcode = RULES_OPCODE_FILE_SIZE;
                this->sendCmd_FileSize(0, cmdSeq, outside);
            } else {
                opcode = RULES_OPCODE_GENERATE_DP;
                this->sendCmd_GenerateDp(0, cmdSeq, outside, 0, 0, 0, 0, FileManager_GenerateDpMode::IMMEDIATE);
            }
            break;
        default:
            if (this->m_listing) {
                opcode = RULES_OPCODE_FILE_SIZE;
                this->sendCmd_FileSize(0, cmdSeq, outside);
            } else {
                opcode = RULES_OPCODE_LIST_DIRECTORY;
                this->sendCmd_ListDirectory(0, cmdSeq, outside);
            }
            break;
    }
    this->dispatch();
    // Refused before anything starts
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_PathOutsideSandbox_SIZE(1);
    ASSERT_STREQ(OUTSIDE_PATH, this->eventHistory_PathOutsideSandbox->at(0).path.toChar());
    this->m_errors++;
    ASSERT_TLM_SIZE(1);
    ASSERT_TLM_Errors(0, this->m_errors);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, opcode, cmdSeq, Fw::CmdResponse::VALIDATION_ERROR);
}

bool FileManagerRulesTester::Files__Sched__precondition() const {
    return true;
}

void FileManagerRulesTester::Files__Sched__action() {
    this->clear();
    this->invoke_to_schedIn(0, 0);
    this->dispatch();
    U32 events = 0;
    U32 responses = 0;
    const bool listing = this->m_listing;
    if (this->m_dpActive) {
        this->checkDpCycle();
        events += this->m_dpActive ? 0 : 1;
        responses += this->m_dpActive ? 0 : 1;
    }
    if (listing) {
        this->checkListCycle();
        events += 1;
        responses += this->m_listing ? 0 : 1;
    } else {
        ASSERT_TLM_SIZE(0);
    }
    ASSERT_EVENTS_SIZE(events);
    ASSERT_CMD_RESPONSE_SIZE(responses);
}

bool FileManagerRulesTester::Files__SchedQueueFull__precondition() const {
    return true;
}

void FileManagerRulesTester::Files__SchedQueueFull__action() {
    this->clear();
    // Fill the queue with commands
    const std::string name = this->filePath(STest::Pick::lowerUpper(0, NUM_FILES - 1));
    for (U32 i = 0; i < RULES_QUEUE_DEPTH; i++) {
        this->sendCmd_CalculateCrc(0, i, Fw::CmdStringArg(name.c_str()));
    }
    // The cycle finds no room
    this->invoke_to_schedIn(0, 0);
    ASSERT_EVENTS_SIZE(0);
    for (U32 i = 0; i < RULES_QUEUE_DEPTH; i++) {
        this->dispatch();
    }
    // Only the commands ran: no entry of a listing, no data product
    ASSERT_EVENTS_SIZE(2 * RULES_QUEUE_DEPTH);
    ASSERT_EVENTS_CalculateCrcStarted_SIZE(RULES_QUEUE_DEPTH);
    ASSERT_CMD_RESPONSE_SIZE(RULES_QUEUE_DEPTH);
    ASSERT_EQ(0U, this->m_productsSent);
    // The cycles that follow do run: the Sched rule finds out
}

bool FileManagerRulesTester::Files__Ping__precondition() const {
    return true;
}

void FileManagerRulesTester::Files__Ping__action() {
    this->clear();
    const U32 key = STest::Pick::any();
    this->invoke_to_pingIn(0, key);
    this->dispatch();
    ASSERT_from_pingOut_SIZE(1);
    ASSERT_from_pingOut(0, key);
    ASSERT_EVENTS_SIZE(0);
}

TEST(FileManagerRules, Random) {
    STest::Random::seed();
    FileManagerRulesTester tester;
    tester.runRandomScenario(20000);
}

TEST(FileManagerRules, GenerateDpNotConnected) {
    STest::Random::seed();
    FileManagerRulesTester tester(false);
    tester.generateDpNotConnected();
}

}  // namespace Svc

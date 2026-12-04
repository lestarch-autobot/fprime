// ======================================================================
// \title  PrmDbRulesTester.cpp
// \brief  Black-box, rules-based tests for PrmDb
//
// The component is driven only through its ports, commands and public
// functions, and observed only through its events, command responses and
// returned parameter values. Expected behavior comes from a shadow model
// of the active database, the staged database and the parameter file.
//
// This executable installs its own Os::File test interceptor: files are
// kept in memory, and any one file operation can be made to fail. This
// reaches the file error handling without touching the component.
// ======================================================================

#include <gtest/gtest.h>
#include <Fw/Test/UnitTest.hpp>
#include <Fw/Types/Serializable.hpp>
#include <Os/File.hpp>
#include <Os/test/ut/interceptors/FileTestInterceptor.hpp>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#include "PrmDbGTestBase.hpp"
#include "STest/Pick/Pick.hpp"
#include "STest/Random/Random.hpp"
#include "STest/Scenario/BoundedScenario.hpp"
#include "STest/Scenario/RandomScenario.hpp"
#include "Svc/PrmDb/PrmDbImpl.hpp"
#include "TestUtils/RuleBasedTesting.hpp"
#include "config/PrmDbImplCfg.hpp"

namespace Svc {

namespace {

// ----------------------------------------------------------------------
// In-memory file with fault injection
// ----------------------------------------------------------------------

//! Replaces every Os::File call; never calls the real implementation
class FaultFile : public Os::Test::FileTestInterceptor {
  public:
    //! Contents of every file, by path
    static std::map<std::string, std::vector<U8>> s_files;
    //! Number of the operation that fails, counting from 1; 0 for none
    static U32 s_failAt;
    //! Status of the operation that fails
    static Status s_failStatus;
    //! Operations since the fault was armed
    static U32 s_operations;
    //! Whether the armed fault has happened
    static bool s_failed;
    //! Whether the fault is a wrong size reported by a read or a write, with a good status
    static bool s_failSize;

    //! Make one of the next operations fail (0: none)
    static void arm(U32 failAt, Status status = Status::OTHER_ERROR, bool failSize = false) {
        s_failSize = failSize;
        s_failAt = failAt;
        s_failStatus = status;
        s_operations = 0;
        s_failed = false;
    }

    Status open(Os::FileInterface& real, const char* path, Mode mode, OverwriteType overwrite) override {
        const Status fault = this->count();
        if (fault != Status::OP_OK) {
            return fault;
        }
        if ((mode == Mode::OPEN_READ) && (s_files.count(path) == 0)) {
            return Status::DOESNT_EXIST;
        }
        s_path = path;
        s_position = 0;
        if (mode != Mode::OPEN_READ) {
            // The component rewrites its file from the start
            s_files[s_path].clear();
        }
        return Status::OP_OK;
    }

    void close(Os::FileInterface& real) override {}

    Status size(Os::FileInterface& real, FwSizeType& size_result) override {
        size_result = s_files[s_path].size();
        return this->count();
    }

    Status position(Os::FileInterface& real, FwSizeType& position_result) override {
        position_result = s_position;
        return this->count();
    }

    Status preallocate(Os::FileInterface& real, FwSizeType offset, FwSizeType length) override { return Status::OP_OK; }

    Status seek(Os::FileInterface& real, FwSignedSizeType offset, SeekType seekType) override {
        const Status fault = this->count();
        if (fault != Status::OP_OK) {
            return fault;
        }
        s_position = static_cast<U32>((seekType == SeekType::ABSOLUTE) ? offset : (s_position + offset));
        return Status::OP_OK;
    }

    Status flush(Os::FileInterface& real) override { return Status::OP_OK; }

    Status read(Os::FileInterface& real, U8* buffer, FwSizeType& size, WaitType wait) override {
        const Status fault = this->count();
        if (fault != Status::OP_OK) {
            size = 0;
            return fault;
        }
        const std::vector<U8>& contents = s_files[s_path];
        const FwSizeType left = (s_position < contents.size()) ? (contents.size() - s_position) : 0;
        const bool isChecksumRead = (size == FW_FILE_CHUNK_SIZE);
        size = FW_MIN(size, left);
        if (size > 0) {
            (void)memcpy(buffer, &contents[s_position], size);
        }
        s_position += static_cast<U32>(size);
        // A wrong size: not at the end of the file, which is a size of zero,
        // and not for the checksum, which accepts any size
        if (s_wrongSize && (size > 0) && (!isChecksumRead)) {
            s_failed = true;
            size += 1;
        }
        s_wrongSize = false;
        return Status::OP_OK;
    }

    Status write(Os::FileInterface& real, const U8* buffer, FwSizeType& size, WaitType wait) override {
        const Status fault = this->count();
        if (fault != Status::OP_OK) {
            size = 0;
            return fault;
        }
        std::vector<U8>& contents = s_files[s_path];
        if (contents.size() < s_position + size) {
            contents.resize(s_position + size);
        }
        if (size > 0) {
            (void)memcpy(&contents[s_position], buffer, size);
        }
        s_position += static_cast<U32>(size);
        if (s_wrongSize) {
            s_failed = true;
            size += 1;
        }
        s_wrongSize = false;
        return Status::OP_OK;
    }

  private:
    //! Count an operation. Return the status it must fail with, if any.
    Status count() {
        s_operations++;
        s_wrongSize = false;
        if (s_operations == s_failAt) {
            if (s_failSize) {
                // Only a read or a write acts on this
                s_wrongSize = true;
            } else {
                s_failed = true;
                return s_failStatus;
            }
        }
        return Status::OP_OK;
    }

    // The handle has no room for data. The component has one file open at a time,
    // so the open file is kept here.
    static std::string s_path;
    static U32 s_position;
    //! Whether the operation under way must report a wrong size
    static bool s_wrongSize;
};

std::map<std::string, std::vector<U8>> FaultFile::s_files;
std::string FaultFile::s_path;
U32 FaultFile::s_position = 0;
U32 FaultFile::s_failAt = 0;
Os::File::Status FaultFile::s_failStatus = Os::File::OTHER_ERROR;
U32 FaultFile::s_operations = 0;
bool FaultFile::s_failed = false;
bool FaultFile::s_failSize = false;
bool FaultFile::s_wrongSize = false;

//! Intercepts every Os::File call of this executable
FaultFile g_faultFile;

constexpr FwSizeType RULES_QUEUE_DEPTH = 10;
constexpr FwEnumStoreType RULES_INSTANCE = 0;
constexpr FwSizeType RULES_MAX_HISTORY = 100;
constexpr U32 RULES_CMD_SEQ = 17;

// Opcodes of the commands, as the model of the component defines them
constexpr FwOpcodeType RULES_OPCODE_PRM_SAVE_FILE = 0x0;
constexpr FwOpcodeType RULES_OPCODE_PRM_LOAD_FILE = 0x1;
constexpr FwOpcodeType RULES_OPCODE_PRM_COMMIT_STAGED = 0x2;

//! Limit of the throttled PrmIdNotFound event
constexpr U32 THROTTLE_NOT_FOUND = 5;

//! More IDs than the database holds, so that it fills up
constexpr U32 NUM_IDS = PRMDB_NUM_DB_ENTRIES + 6;

const char* const FILE_NAME = "/prm/rules.prm";
const char* const SANDBOX = "/prm";

using Database = std::map<FwPrmIdType, std::vector<U8>>;

}  // namespace

class PrmDbRulesTester : public PrmDbGTestBase {
  public:
    PrmDbRulesTester() : PrmDbGTestBase("Tester", RULES_MAX_HISTORY), component("PrmDb") {
        this->init();
        this->component.init(RULES_QUEUE_DEPTH, RULES_INSTANCE);
        this->connect_to_getPrm(0, this->component.get_getPrm_InputPort(0));
        this->connect_to_setPrm(0, this->component.get_setPrm_InputPort(0));
        this->connect_to_pingIn(0, this->component.get_pingIn_InputPort(0));
        this->connect_to_CmdDisp(0, this->component.get_CmdDisp_InputPort(0));
        this->component.set_pingOut_OutputPort(0, this->get_from_pingOut(0));
        this->component.set_CmdStatus_OutputPort(0, this->get_from_CmdStatus(0));
        this->component.set_CmdReg_OutputPort(0, this->get_from_CmdReg(0));
        this->component.set_Log_OutputPort(0, this->get_from_Log(0));
        this->component.set_LogText_OutputPort(0, this->get_from_LogText(0));
        this->component.set_Time_OutputPort(0, this->get_from_Time(0));
        this->component.configure(FILE_NAME);
        this->component.configureSandbox(SANDBOX);
        FaultFile::s_files.clear();
        FaultFile::arm(0);
    }

    ~PrmDbRulesTester() {
        FaultFile::s_files.clear();
        this->component.deinit();
    }

    // ----------------------------------------------------------------------
    // Rules (group: Prm)
    // ----------------------------------------------------------------------

    //! Set a parameter: added, updated, refused when full or when a file load is staged
    FW_RBT_DEFINE_RULE(PrmDbRulesTester, Prm, Set);

    //! Get a parameter that is or is not in the database
    FW_RBT_DEFINE_RULE(PrmDbRulesTester, Prm, Get);

    //! Ping the component
    FW_RBT_DEFINE_RULE(PrmDbRulesTester, Prm, Ping);

    //! Save the database to the file; one of the file operations may fail
    FW_RBT_DEFINE_RULE(PrmDbRulesTester, Prm, Save);

    //! Damage the saved file
    FW_RBT_DEFINE_RULE(PrmDbRulesTester, Prm, CorruptFile);

    //! Write a parameter file from outside the component: sound, or with a record that cannot be read
    FW_RBT_DEFINE_RULE(PrmDbRulesTester, Prm, WriteFile);

    //! Load a file into the staged database; one of the file operations may fail
    FW_RBT_DEFINE_RULE(PrmDbRulesTester, Prm, Load);

    //! Ask for a load without naming a file
    FW_RBT_DEFINE_RULE(PrmDbRulesTester, Prm, LoadNoName);

    //! Commit the staged database
    FW_RBT_DEFINE_RULE(PrmDbRulesTester, Prm, Commit);

    //! Read the parameter file as at start-up
    FW_RBT_DEFINE_RULE(PrmDbRulesTester, Prm, ReadAtStartup);

  public:
    //! Apply the Prm rules in a random order
    void runRandomScenario(U32 steps) {
        Prm__Set set;
        Prm__Get get;
        Prm__Ping ping;
        Prm__Save save;
        Prm__CorruptFile corruptFile;
        Prm__WriteFile writeFile;
        Prm__Load load;
        Prm__LoadNoName loadNoName;
        Prm__Commit commit;
        Prm__ReadAtStartup readAtStartup;
        // Set is frequent, so that the database fills up
        STest::Rule<PrmDbRulesTester>* rules[] = {
            &set,       &set,       &set,  &set,  &set,  &set,        &set,    &set,    &set,
            &set,       &set,       &set,  &get,  &get,  &ping,       &save,   &save,   &corruptFile,
            &writeFile, &writeFile, &load, &load, &load, &loadNoName, &commit, &commit, &readAtStartup};
        STest::RandomScenario<PrmDbRulesTester> random("Random Prm rules", rules, FW_NUM_ARRAY_ELEMENTS(rules));
        STest::BoundedScenario<PrmDbRulesTester> bounded("Bounded random Prm rules", random, steps);
        const U32 applied = bounded.run(*this);
        ASSERT_EQ(steps, applied);
    }

  private:
    enum class FileState { NONE, VALID, CORRUPT, NO_CHECKSUM };

    //! Run the component task once
    void dispatch() { ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, dispatchOne(this->component)); }

    //! Check the response to the command just sent
    void checkResponse(FwOpcodeType opcode, Fw::CmdResponse response) {
        ASSERT_CMD_RESPONSE_SIZE(1);
        ASSERT_CMD_RESPONSE(0, opcode, RULES_CMD_SEQ, response);
    }

    //! Check the refusal of an action while a file load is in a given state
    void checkInvalidAction(PrmDb_PrmDbFileLoadState state, PrmDb_PrmLoadAction action) {
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_PrmDbFileLoadInvalidAction_SIZE(1);
        ASSERT_EVENTS_PrmDbFileLoadInvalidAction(0, state, action);
    }

    //! Pick a file operation to fail, by its status or by its size: none half of the time
    static void armRandomFault(U32 maxOperation) {
        static const Os::File::Status statuses[] = {Os::File::DOESNT_EXIST,  Os::File::NO_SPACE,
                                                    Os::File::NO_PERMISSION, Os::File::BAD_SIZE,
                                                    Os::File::NOT_OPENED,    Os::File::OTHER_ERROR};
        const U32 failAt = (STest::Pick::lowerUpper(0, 1) == 0) ? 0 : STest::Pick::lowerUpper(1, maxOperation);
        FaultFile::arm(failAt, statuses[STest::Pick::lowerUpper(0, FW_NUM_ARRAY_ELEMENTS(statuses) - 1)],
                       STest::Pick::lowerUpper(0, 2) == 0);
    }

    //! Model the reading of the file into a database.
    //! Return whether it succeeds, how many records were new, updated and dropped,
    //! and whether a record that cannot be read was met.
    bool modelRead(Database& database, U32& added, U32& updated, U32& dropped, bool& broken) const {
        broken = false;
        added = 0;
        updated = 0;
        dropped = 0;
        if ((this->m_fileState != FileState::VALID) || FaultFile::s_failed) {
            return false;
        }
        // The records before a broken one are read
        // No more records are read than the database holds: the rest of the file is ignored
        U32 recordsRead = 0;
        for (const auto& record : this->m_file) {
            if (recordsRead == PRMDB_NUM_DB_ENTRIES) {
                return dropped == 0;
            }
            recordsRead++;
            if (database.count(record.first) != 0) {
                database[record.first] = record.second;
                updated++;
            } else if (database.size() < PRMDB_NUM_DB_ENTRIES) {
                database[record.first] = record.second;
                added++;
            } else {
                dropped++;
            }
        }
        broken = this->m_fileBroken && (recordsRead < PRMDB_NUM_DB_ENTRIES);
        return (dropped == 0) && (!broken);
    }

    //! Append a record of the parameter file
    static void appendRecord(std::vector<U8>& contents, FwPrmIdType id, const std::vector<U8>& value) {
        U8 header[sizeof(U32) + sizeof(FwPrmIdType)];
        Fw::ExternalSerializeBuffer buffer(header, sizeof(header));
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, buffer.serializeFrom(static_cast<U32>(sizeof(FwPrmIdType) + value.size())));
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, buffer.serializeFrom(id));
        contents.push_back(PRMDB_ENTRY_DELIMITER);
        contents.insert(contents.end(), header, header + sizeof(header));
        contents.insert(contents.end(), value.begin(), value.end());
    }

    //! Write the parameter file: its checksum, then the records given
    static void writeFile(const std::vector<U8>& records) {
        // Have the file interface compute the checksum of the records
        const char* const scratch = "/prm/scratch";
        FaultFile::s_files[scratch] = records;
        U32 checksum = 0;
        Os::File file;
        ASSERT_EQ(Os::File::OP_OK, file.open(scratch, Os::File::OPEN_READ));
        ASSERT_EQ(Os::File::OP_OK, file.calculateCrc(checksum));
        file.close();
        FaultFile::s_files.clear();

        U8 header[sizeof(U32)];
        Fw::ExternalSerializeBuffer buffer(header, sizeof(header));
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, buffer.serializeFrom(checksum));
        std::vector<U8>& contents = FaultFile::s_files[FILE_NAME];
        contents.assign(header, header + sizeof(header));
        contents.insert(contents.end(), records.begin(), records.end());
    }

  private:
    PrmDbImpl component;  //!< Component under test

    // Model
    Database m_active;                        //!< The parameters in use
    Database m_staged;                        //!< The parameters loaded from a file, not yet in use
    bool m_isStaged = false;                  //!< Whether a file load awaits its commit
    Database m_file;                          //!< The parameters in the saved file that can be read
    bool m_fileBroken = false;                //!< Whether the saved file has a record that cannot be read
    U32 m_notFoundCount = 0;                  //!< Throttle count of PrmIdNotFound
    FileState m_fileState = FileState::NONE;  //!< The condition of the saved file
};

// ----------------------------------------------------------------------
// Set, get, ping
// ----------------------------------------------------------------------

bool PrmDbRulesTester::Prm__Set__precondition() const {
    return true;
}

void PrmDbRulesTester::Prm__Set__action() {
    this->clearHistory();
    const FwPrmIdType id = static_cast<FwPrmIdType>(STest::Pick::lowerUpper(0, NUM_IDS - 1));
    // A value of any size the parameter buffer can hold, including none
    U8 bytes[FW_PARAM_BUFFER_MAX_SIZE];
    const U32 size = STest::Pick::lowerUpper(0, FW_PARAM_BUFFER_MAX_SIZE);
    for (U32 index = 0; index < size; index++) {
        bytes[index] = static_cast<U8>(STest::Pick::any());
    }
    Fw::ParamBuffer value;
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, value.serializeFrom(bytes, size, Fw::Serialization::OMIT_LENGTH));
    this->invoke_to_setPrm(0, id, value);
    this->dispatch();

    ASSERT_EVENTS_SIZE(1);
    if (this->m_isStaged) {
        this->checkInvalidAction(PrmDb_PrmDbFileLoadState::FILE_UPDATES_STAGED, PrmDb_PrmLoadAction::SET_PARAMETER);
    } else if (this->m_active.count(id) != 0) {
        ASSERT_EVENTS_PrmIdUpdated_SIZE(1);
        ASSERT_EVENTS_PrmIdUpdated(0, id);
        this->m_active[id].assign(bytes, bytes + size);
    } else if (this->m_active.size() < PRMDB_NUM_DB_ENTRIES) {
        ASSERT_EVENTS_PrmIdAdded_SIZE(1);
        ASSERT_EVENTS_PrmIdAdded(0, id);
        this->m_active[id].assign(bytes, bytes + size);
    } else {
        ASSERT_EVENTS_PrmDbFull_SIZE(1);
        ASSERT_EVENTS_PrmDbFull(0, id);
    }
}

bool PrmDbRulesTester::Prm__Get__precondition() const {
    return true;
}

void PrmDbRulesTester::Prm__Get__action() {
    this->clearHistory();
    const FwPrmIdType id = static_cast<FwPrmIdType>(STest::Pick::lowerUpper(0, NUM_IDS - 1));
    Fw::ParamBuffer value;
    const Fw::ParamValid valid = this->invoke_to_getPrm(0, id, value);
    // A staged file load does not change what is returned
    const auto entry = this->m_active.find(id);
    if (entry != this->m_active.end()) {
        ASSERT_EQ(Fw::ParamValid::VALID, valid.e);
        ASSERT_EQ(entry->second, std::vector<U8>(value.getBuffAddr(), value.getBuffAddr() + value.getSize()));
        ASSERT_EVENTS_SIZE(0);
    } else {
        ASSERT_EQ(Fw::ParamValid::INVALID, valid.e);
        // The event is throttled, and nothing ever clears the throttle
        if (this->m_notFoundCount < THROTTLE_NOT_FOUND) {
            this->m_notFoundCount++;
            ASSERT_EVENTS_SIZE(1);
            ASSERT_EVENTS_PrmIdNotFound_SIZE(1);
            ASSERT_EVENTS_PrmIdNotFound(0, id);
        } else {
            ASSERT_EVENTS_SIZE(0);
        }
    }
}

bool PrmDbRulesTester::Prm__Ping__precondition() const {
    return true;
}

void PrmDbRulesTester::Prm__Ping__action() {
    this->clearHistory();
    const U32 key = STest::Pick::any();
    this->invoke_to_pingIn(0, key);
    this->dispatch();
    ASSERT_from_pingOut_SIZE(1);
    ASSERT_from_pingOut(0, key);
    ASSERT_EVENTS_SIZE(0);
}

// ----------------------------------------------------------------------
// Save
// ----------------------------------------------------------------------

bool PrmDbRulesTester::Prm__Save__precondition() const {
    return true;
}

void PrmDbRulesTester::Prm__Save__action() {
    this->clearHistory();
    // Saving opens the file, writes a placeholder and four items per parameter,
    // then finds its position, seeks, writes and seeks again
    armRandomFault(static_cast<U32>(4 * this->m_active.size() + 6));
    this->sendCmd_PRM_SAVE_FILE(0, RULES_CMD_SEQ);
    this->dispatch();

    ASSERT_EVENTS_SIZE(1);
    if (this->m_isStaged) {
        this->checkInvalidAction(PrmDb_PrmDbFileLoadState::FILE_UPDATES_STAGED, PrmDb_PrmLoadAction::SAVE_FILE_COMMAND);
        this->checkResponse(RULES_OPCODE_PRM_SAVE_FILE, Fw::CmdResponse::BUSY);
        ASSERT_EQ(0U, FaultFile::s_operations);
    } else if (FaultFile::s_failed && FaultFile::s_failSize && (this->eventHistory_PrmFileSaveComplete->size() == 1)) {
        // A write that reports a wrong size with a good status: the component checks the size of
        // some of its writes only, and which ones is not specified. Here it went on, and the file is whole.
        this->checkResponse(RULES_OPCODE_PRM_SAVE_FILE, Fw::CmdResponse::OK);
        this->m_file = this->m_active;
        this->m_fileBroken = false;
        this->m_fileState = FileState::VALID;
    } else if (FaultFile::s_failed) {
        ASSERT_EVENTS_PrmFileWriteError_SIZE(1);
        this->checkResponse(RULES_OPCODE_PRM_SAVE_FILE, Fw::CmdResponse::EXECUTION_ERROR);
        // What a failed save leaves behind is not specified: remove it
        FaultFile::s_files.clear();
        this->m_fileState = FileState::NONE;
    } else {
        ASSERT_EVENTS_PrmFileSaveComplete_SIZE(1);
        ASSERT_EVENTS_PrmFileSaveComplete(0, static_cast<U32>(this->m_active.size()));
        this->checkResponse(RULES_OPCODE_PRM_SAVE_FILE, Fw::CmdResponse::OK);
        this->m_file = this->m_active;
        this->m_fileBroken = false;
        this->m_fileState = FileState::VALID;
    }
    FaultFile::arm(0);
}

bool PrmDbRulesTester::Prm__CorruptFile__precondition() const {
    return this->m_fileState == FileState::VALID;
}

void PrmDbRulesTester::Prm__CorruptFile__action() {
    // Flip one bit of the only file there is; the checksum cannot miss that
    ASSERT_EQ(1U, FaultFile::s_files.size());
    std::vector<U8>& contents = FaultFile::s_files.begin()->second;
    ASSERT_FALSE(contents.empty());
    const U32 index = STest::Pick::lowerUpper(0, static_cast<U32>(contents.size() - 1));
    contents[index] = static_cast<U8>(contents[index] ^ (1U << STest::Pick::lowerUpper(0, 7)));
    this->m_fileState = FileState::CORRUPT;
}

bool PrmDbRulesTester::Prm__WriteFile__precondition() const {
    return true;
}

void PrmDbRulesTester::Prm__WriteFile__action() {
    enum Kind { SOUND, BAD_DELIMITER, BAD_RECORD_SIZE, CUT_SHORT, NO_CHECKSUM, NUM_KINDS };
    const U32 kind = STest::Pick::lowerUpper(0, NUM_KINDS - 1);
    // Records in the order of their IDs: possibly more than the database holds
    const U32 chance = STest::Pick::lowerUpper(1, 4);
    std::vector<U8> records;
    this->m_file.clear();
    for (U32 id = 0; id < NUM_IDS; id++) {
        if (STest::Pick::lowerUpper(1, 4) > chance) {
            continue;
        }
        const U32 size = (STest::Pick::lowerUpper(0, 9) == 0) ? static_cast<U32>(FW_PARAM_BUFFER_MAX_SIZE)
                                                              : STest::Pick::lowerUpper(0, 8);
        std::vector<U8> value(size);
        for (U32 index = 0; index < size; index++) {
            value[index] = static_cast<U8>(STest::Pick::any());
        }
        appendRecord(records, static_cast<FwPrmIdType>(id), value);
        this->m_file[static_cast<FwPrmIdType>(id)] = value;
    }
    this->m_fileBroken = (kind != SOUND);
    this->m_fileState = FileState::VALID;
    // The record that cannot be read comes last
    const FwSizeType start = records.size();
    if (kind != SOUND) {
        appendRecord(records, static_cast<FwPrmIdType>(NUM_IDS), std::vector<U8>(STest::Pick::lowerUpper(0, 8)));
    }
    switch (kind) {
        case BAD_DELIMITER:
            records[start] = static_cast<U8>(records[start] ^ STest::Pick::lowerUpper(1, 0xFF));
            break;
        case BAD_RECORD_SIZE: {
            // Too small for an ID, or too large for a value
            const U32 size =
                (STest::Pick::lowerUpper(0, 1) == 0)
                    ? STest::Pick::lowerUpper(0, sizeof(FwPrmIdType) - 1)
                    : STest::Pick::lowerUpper(FW_PARAM_BUFFER_MAX_SIZE + sizeof(FwPrmIdType) + 1, 0xFFFFFFFF);
            Fw::ExternalSerializeBuffer buffer(&records[start + 1], sizeof(U32));
            ASSERT_EQ(Fw::FW_SERIALIZE_OK, buffer.serializeFrom(size));
            break;
        }
        case CUT_SHORT:
            // Keep the delimiter, and lose at least the last byte
            records.resize(start + STest::Pick::lowerUpper(1, static_cast<U32>(records.size() - start - 1)));
            break;
        default:
            break;
    }
    writeFile(records);
    if (kind == NO_CHECKSUM) {
        // Nothing but a part of the checksum
        FaultFile::s_files[FILE_NAME].resize(STest::Pick::lowerUpper(0, sizeof(U32) - 1));
        this->m_file.clear();
        this->m_fileBroken = false;
        this->m_fileState = FileState::NO_CHECKSUM;
    }
}

// ----------------------------------------------------------------------
// Load and commit
// ----------------------------------------------------------------------

bool PrmDbRulesTester::Prm__Load__precondition() const {
    return true;
}

void PrmDbRulesTester::Prm__Load__action() {
    this->clearHistory();
    const bool merge = (STest::Pick::lowerUpper(0, 1) == 0);
    // One time in five the file named does not exist
    const bool exists = (STest::Pick::lowerUpper(0, 4) != 0);
    armRandomFault(static_cast<U32>(4 * this->m_file.size() + 8));
    this->sendCmd_PRM_LOAD_FILE(0, RULES_CMD_SEQ, Fw::CmdStringArg(exists ? FILE_NAME : "/prm/missing.prm"),
                                merge ? PrmDb_Merge::MERGE : PrmDb_Merge::RESET);
    this->dispatch();

    if (this->m_isStaged) {
        this->checkInvalidAction(PrmDb_PrmDbFileLoadState::FILE_UPDATES_STAGED, PrmDb_PrmLoadAction::LOAD_FILE_COMMAND);
        this->checkResponse(RULES_OPCODE_PRM_LOAD_FILE, Fw::CmdResponse::BUSY);
        ASSERT_EQ(0U, FaultFile::s_operations);
    } else {
        // Merging starts from the parameters in use
        Database staged = merge ? this->m_active : Database();
        U32 added = 0;
        U32 updated = 0;
        U32 dropped = 0;
        bool broken = false;
        // Merging reports the copy of the parameters in use
        const U32 copies = merge ? 1 : 0;
        ASSERT_EVENTS_PrmDbCopyAllComplete_SIZE(copies);
        if (merge) {
            ASSERT_EVENTS_PrmDbCopyAllComplete(0, "ACTIVE", "STAGING");
        }
        if (exists && this->modelRead(staged, added, updated, dropped, broken)) {
            ASSERT_EVENTS_SIZE(copies + 1);
            ASSERT_EVENTS_PrmFileLoadComplete_SIZE(1);
            ASSERT_EVENTS_PrmFileLoadComplete(0, "STAGING", added + updated, added, updated);
            this->checkResponse(RULES_OPCODE_PRM_LOAD_FILE, Fw::CmdResponse::OK);
            this->m_staged = staged;
            this->m_isStaged = true;
        } else {
            // Parameters that do not fit are reported one by one
            if (!FaultFile::s_failed) {
                ASSERT_EVENTS_PrmDbFull_SIZE(dropped);
            }
            ASSERT_EVENTS_PrmFileLoadComplete_SIZE(0);
            ASSERT_EVENTS_PrmDbFileLoadFailed_SIZE(1);
            this->checkResponse(RULES_OPCODE_PRM_LOAD_FILE, Fw::CmdResponse::EXECUTION_ERROR);
        }
    }
    FaultFile::arm(0);
}

bool PrmDbRulesTester::Prm__LoadNoName__precondition() const {
    return !this->m_isStaged;
}

void PrmDbRulesTester::Prm__LoadNoName__action() {
    this->clearHistory();
    this->sendCmd_PRM_LOAD_FILE(0, RULES_CMD_SEQ, Fw::CmdStringArg(""), PrmDb_Merge::MERGE);
    this->dispatch();
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_PrmDbFileLoadFailed_SIZE(1);
    this->checkResponse(RULES_OPCODE_PRM_LOAD_FILE, Fw::CmdResponse::VALIDATION_ERROR);
}

bool PrmDbRulesTester::Prm__Commit__precondition() const {
    return true;
}

void PrmDbRulesTester::Prm__Commit__action() {
    this->clearHistory();
    this->sendCmd_PRM_COMMIT_STAGED(0, RULES_CMD_SEQ);
    this->dispatch();
    ASSERT_EVENTS_SIZE(1);
    if (this->m_isStaged) {
        ASSERT_EVENTS_PrmDbCommitComplete_SIZE(1);
        this->checkResponse(RULES_OPCODE_PRM_COMMIT_STAGED, Fw::CmdResponse::OK);
        this->m_active = this->m_staged;
        this->m_staged.clear();
        this->m_isStaged = false;
    } else {
        this->checkInvalidAction(PrmDb_PrmDbFileLoadState::IDLE, PrmDb_PrmLoadAction::COMMIT_STAGED_COMMAND);
        this->checkResponse(RULES_OPCODE_PRM_COMMIT_STAGED, Fw::CmdResponse::VALIDATION_ERROR);
    }
}

// ----------------------------------------------------------------------
// Start-up
// ----------------------------------------------------------------------

bool PrmDbRulesTester::Prm__ReadAtStartup__precondition() const {
    // Reading at start-up is only allowed when no file load is staged
    return !this->m_isStaged;
}

void PrmDbRulesTester::Prm__ReadAtStartup__action() {
    this->clearHistory();
    this->component.readParamFile();
    // The database is emptied, then filled from the file if it can be read
    this->m_active.clear();
    U32 added = 0;
    U32 updated = 0;
    U32 dropped = 0;
    bool broken = false;
    if (this->modelRead(this->m_active, added, updated, dropped, broken)) {
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_PrmFileLoadComplete_SIZE(1);
        ASSERT_EVENTS_PrmFileLoadComplete(0, "ACTIVE", added, added, 0);
    } else if ((this->m_fileState == FileState::NONE) || (this->m_fileState == FileState::NO_CHECKSUM)) {
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_PrmFileReadError_SIZE(1);
    } else if (this->m_fileState == FileState::CORRUPT) {
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_PrmFileBadCrc_SIZE(1);
    } else {
        // The parameters before a broken record stay; those that do not fit are reported one by one
        const U32 readErrors = broken ? 1 : 0;
        ASSERT_EVENTS_SIZE(dropped + readErrors);
        ASSERT_EVENTS_PrmDbFull_SIZE(dropped);
        ASSERT_EVENTS_PrmFileReadError_SIZE(readErrors);
    }
    ASSERT_CMD_RESPONSE_SIZE(0);
}

TEST(PrmDbRules, Random) {
    REQUIREMENT("PRMDB-001");
    REQUIREMENT("PRMDB-002");
    REQUIREMENT("PRMDB-003");
    REQUIREMENT("PRMDB-004");
    REQUIREMENT("PRMDB-005");
    STest::Random::seed();
    PrmDbRulesTester tester;
    tester.runRandomScenario(20000);
}

}  // namespace Svc

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}

// ======================================================================
// \title  SeqSchedulerTester.cpp
// \brief  cpp file for SeqScheduler component test harness implementation class
// ======================================================================

#include "SeqSchedulerTester.hpp"
#include <atomic>
#include <thread>

#include <sys/stat.h>
#include <unistd.h>
#include <cstdio>
#include <cstring>

#include <limits>
#include "Os/File.hpp"
#include "Os/FileSystem.hpp"

#include "STest/Pick/Pick.hpp"
#include "STest/Random/Random.hpp"
#include "Utils/Hash/Hash.hpp"

namespace Svc {

namespace {
U32 testerCount = 0;  //!< Gives each tester its own default table file
}

// ----------------------------------------------------------------------
// Construction and destruction
// ----------------------------------------------------------------------

SeqSchedulerTester::SeqSchedulerTester(FwSizeType rows)
    : SeqSchedulerGTestBase("SeqSchedulerTester", SeqSchedulerTester::MAX_HISTORY_SIZE),
      component("SeqScheduler"),
      m_rows(rows) {
    this->initComponents();
    this->connectPorts();
    this->m_defaultFile.format("seqsched_ut_%u.tbl", testerCount++);
    this->removeFile(this->m_defaultFile.toChar());
    this->component.configure(this->m_defaultFile, rows, TICK_USEC, this->m_allocator, 0);
    this->setTime(this->m_seconds, 0);
}

SeqSchedulerTester::~SeqSchedulerTester() {
    this->component.cleanup();
    this->component.deinit();
    this->removeFile(this->m_defaultFile.toChar());
}

// ----------------------------------------------------------------------
// Handlers for data products
// ----------------------------------------------------------------------

Fw::Success::T SeqSchedulerTester::productGet_handler(FwDpIdType id, FwSizeType dataSize, Fw::Buffer& buffer) {
    this->pushProductGetEntry(id, dataSize);
    if (!this->m_dpGrant) {
        return Fw::Success::FAILURE;
    }
    const FwSizeType wanted = Fw::DpContainer::getPacketSizeForDataSize(dataSize);
    this->m_dpAsked = dataSize;
    const FwSizeType size = (wanted < this->m_dpLimit) ? wanted : this->m_dpLimit;
    buffer.set(this->m_dpStorage, size);
    return Fw::Success::SUCCESS;
}

// ----------------------------------------------------------------------
// Helpers
// ----------------------------------------------------------------------

const char* SeqSchedulerTester::defaultFile() const {
    return this->m_defaultFile.toChar();
}

void SeqSchedulerTester::setTime(U32 seconds, U32 useconds, TimeBase::T base) {
    this->m_seconds = seconds;
    this->m_useconds = useconds;
    this->m_base = base;
    this->setTestTime(Fw::Time(base, seconds, useconds));
}

void SeqSchedulerTester::tick(U32 count) {
    for (U32 i = 0; i < count; i++) {
        this->setTime(this->m_seconds + 1, this->m_useconds, this->m_base);
        this->invoke_to_run(0, 0);
        this->component.doDispatch();
    }
}

void SeqSchedulerTester::tickBatch(U32 count) {
    this->setTime(this->m_seconds + count, this->m_useconds, this->m_base);
    for (U32 i = 0; i < count; i++) {
        this->invoke_to_run(0, 0);
    }
    this->component.doDispatch();
}

FwSizeType SeqSchedulerTester::readBytes(const char* name, U8* bytes, FwSizeType capacity) {
    Os::File file;
    if (file.open(name, Os::File::OPEN_READ) != Os::File::OP_OK) {
        return 0;
    }
    FwSizeType size = capacity;
    const Os::File::Status status = file.read(bytes, size);
    file.close();
    return (status == Os::File::OP_OK) ? size : 0;
}

void SeqSchedulerTester::done(Fw::CmdResponse::T response) {
    this->invoke_to_seqDoneIn(0, 0, 0, Fw::CmdResponse(response));
    this->component.doDispatch();
}

FwSizeType SeqSchedulerTester::buildFile(U8* bytes, FwSizeType capacity, const FileRow* rows, FwSizeType count) {
    // Layout of SDD section 4.2, written here independently of the component and of the generated serializers
    static_assert(sizeof(FwSizeStoreType) == 8, "buildFile writes a string length of 8 bytes");
    static_assert(sizeof(FwTimeBaseStoreType) == 2, "buildFile writes a time base of 2 bytes");
    FW_ASSERT(FILE_HEADER_SIZE + HASH_DIGEST_LENGTH <= capacity);
    bytes[0] = 2;
    bytes[1] = static_cast<U8>(count >> 8);
    bytes[2] = static_cast<U8>(count & 0xFF);
    FwSizeType at = FILE_HEADER_SIZE;
    for (FwSizeType i = 0; i < count; i++) {
        const FileRow& row = rows[i];
        const FwSizeType length = strlen(row.fileName);
        FW_ASSERT(at + FILE_ROW_FIXED_SIZE + length + HASH_DIGEST_LENGTH <= capacity);
        U8* const r = &bytes[at];
        r[0] = static_cast<U8>(static_cast<U16>(row.base) >> 8);
        r[1] = static_cast<U8>(static_cast<U16>(row.base) & 0xFF);
        r[2] = 0;
        r[3] = static_cast<U8>(row.seconds >> 24);
        r[4] = static_cast<U8>(row.seconds >> 16);
        r[5] = static_cast<U8>(row.seconds >> 8);
        r[6] = static_cast<U8>(row.seconds);
        r[7] = static_cast<U8>(row.useconds >> 24);
        r[8] = static_cast<U8>(row.useconds >> 16);
        r[9] = static_cast<U8>(row.useconds >> 8);
        r[10] = static_cast<U8>(row.useconds);
        r[11] = row.mode;
        // The length of the name in FwSizeStoreType, then its characters with no terminator
        const U64 lengthField = (row.lengthField < 0) ? length : static_cast<U64>(row.lengthField);
        for (FwSizeType b = 0; b < 8; b++) {
            r[12 + b] = static_cast<U8>(lengthField >> (8 * (7 - b)));
        }
        (void)memcpy(&r[FILE_NAME_AT], row.fileName, length);
        r[FILE_NAME_AT + length] = row.policy;
        // Fw.Enabled: DISABLED is 0, ENABLED is 1
        r[FILE_NAME_AT + length + 1] =
            (row.enabledByte >= 0) ? static_cast<U8>(row.enabledByte) : ((row.enabled != 0) ? 0x01 : 0x00);
        at += FILE_ROW_FIXED_SIZE + length;
    }
    const FwSizeType size = at + HASH_DIGEST_LENGTH;
    rehash(bytes, size);
    return size;
}

void SeqSchedulerTester::writeBytes(const char* name, const U8* bytes, FwSizeType size) {
    Os::File file;
    ASSERT_EQ(file.open(name, Os::File::OPEN_CREATE, Os::File::OVERWRITE), Os::File::OP_OK);
    FwSizeType written = size;
    ASSERT_EQ(file.write(bytes, written), Os::File::OP_OK);
    ASSERT_EQ(written, size);
    file.close();
}

void SeqSchedulerTester::writeFile(const char* name, const FileRow* rows, FwSizeType count) {
    static U8 bytes[64 * 1024];
    const FwSizeType size = this->buildFile(bytes, sizeof(bytes), rows, count);
    this->writeBytes(name, bytes, size);
}

void SeqSchedulerTester::removeFile(const char* name) {
    (void)Os::FileSystem::removeFile(name);
}

void SeqSchedulerTester::cmdLoad() {
    this->sendCmd_LOAD_TABLE(0, ++this->m_cmdSeq);
    this->component.doDispatch();
}

void SeqSchedulerTester::cmdSave() {
    this->sendCmd_SAVE_TABLE(0, ++this->m_cmdSeq);
    this->component.doDispatch();
}

void SeqSchedulerTester::cmdSetRow(FwSizeType row,
                                   Mode::T mode,
                                   U32 seconds,
                                   const char* fileName,
                                   Policy::T policy,
                                   U32 useconds,
                                   TimeBase::T base) {
    this->sendCmd_SET_ROW(0, ++this->m_cmdSeq, row, Fw::TimeValue(base, 0, seconds, useconds), Mode(mode),
                          Fw::String(fileName), Policy(policy));
    this->component.doDispatch();
}

void SeqSchedulerTester::cmdRowEnabled(FwSizeType row, bool enabled) {
    this->sendCmd_SET_ROW_ENABLED(0, ++this->m_cmdSeq, row,
                                  Fw::Enabled(enabled ? Fw::Enabled::ENABLED : Fw::Enabled::DISABLED));
    this->component.doDispatch();
}

void SeqSchedulerTester::cmdSeqEnabled(const char* fileName, bool enabled) {
    this->sendCmd_SET_SEQ_ENABLED(0, ++this->m_cmdSeq, Fw::String(fileName),
                                  Fw::Enabled(enabled ? Fw::Enabled::ENABLED : Fw::Enabled::DISABLED));
    this->component.doDispatch();
}

void SeqSchedulerTester::cmdDump() {
    this->sendCmd_DUMP_TABLE(0, ++this->m_cmdSeq);
    this->component.doDispatch();
}

void SeqSchedulerTester::cmdReport() {
    this->sendCmd_REPORT_ACTIVE_ROW(0, ++this->m_cmdSeq);
    this->component.doDispatch();
}

void SeqSchedulerTester::cmdClear() {
    this->sendCmd_CLEAR_TABLE(0, ++this->m_cmdSeq);
    this->component.doDispatch();
}

void SeqSchedulerTester::cmdValidate(const char* fileName) {
    this->sendCmd_VALIDATE_TABLE(0, ++this->m_cmdSeq, Fw::String(fileName));
    this->component.doDispatch();
}

void SeqSchedulerTester::assertFlags(const bool* flags) const {
    for (FwSizeType i = 0; i < this->m_rows; i++) {
        ASSERT_EQ(this->component.m_table[i].get_row().get_enabled() == Fw::Enabled::ENABLED, flags[i]) << "row " << i;
    }
}

void SeqSchedulerTester::cmdEnabled(bool enabled) {
    this->sendCmd_SET_ENABLED(0, ++this->m_cmdSeq, Fw::Enabled(enabled ? Fw::Enabled::ENABLED : Fw::Enabled::DISABLED));
    this->component.doDispatch();
}

void SeqSchedulerTester::absRow(FwSizeType row, U32 offset, const char* fileName, Policy::T policy) {
    this->cmdSetRow(row, Mode::ABSOLUTE, T0 + offset, fileName, policy);
    this->cmdRowEnabled(row, true);
}

void SeqSchedulerTester::setMaxWait(U32 seconds) {
    this->paramSet_MAX_WAIT_SEC(seconds, Fw::ParamValid::VALID);
    this->paramSend_MAX_WAIT_SEC(0, 0);
}

void SeqSchedulerTester::startEmpty() {
    this->tick();
    ASSERT_EVENTS_TableFileMissing_SIZE(1);
    this->clearHistory();
}

SeqSchedulerTester::State::T SeqSchedulerTester::state(FwSizeType row) const {
    return this->component.m_table[row].get_state();
}

void SeqSchedulerTester::assertLastCmd(FwOpcodeType opCode, Fw::CmdResponse::T response) {
    ASSERT_GT(this->cmdResponseHistory->size(), 0U);
    const CmdResponse& last = this->cmdResponseHistory->at(this->cmdResponseHistory->size() - 1);
    ASSERT_EQ(last.opCode, opCode);
    ASSERT_EQ(last.cmdSeq, this->m_cmdSeq);
    ASSERT_EQ(last.response, Fw::CmdResponse(response));
}

bool SeqSchedulerTester::query(FwSizeType i, Fw::Time& timeDue, Fw::String& fileName) {
    return this->invoke_to_queryIn(0, i, timeDue, fileName);
}

void SeqSchedulerTester::assertRun(U32 index, FwSizeType row, const char* fileName) {
    ASSERT_GT(this->eventHistory_SeqRun->size(), index);
    ASSERT_EQ(this->eventHistory_SeqRun->at(index).row, row);
    ASSERT_STREQ(this->eventHistory_SeqRun->at(index).fileName.toChar(), fileName);
    ASSERT_GT(this->fromPortHistory_seqRunOut->size(), index);
    ASSERT_STREQ(this->fromPortHistory_seqRunOut->at(index).filename.toChar(), fileName);
}

// TESTS-BEGIN

void SeqSchedulerTester::StartupLoad() {
    // REQ-SeqScheduler-001: loaded by the first tick, before a row is evaluated
    const FileRow rows[] = {
        {TimeBase::TB_WORKSTATION_TIME, T0, 0, Mode::ABSOLUTE, Policy::WAIT_FOR_RUNNING, 1, "a.bin"}};
    Fw::String other("seqsched_ut_param.tbl");
    this->writeFile(other.toChar(), rows, 1);
    this->paramSet_TABLE_FILE(other, Fw::ParamValid::VALID);
    this->paramSend_TABLE_FILE(0, 0);
    this->clearHistory();
    this->tick();
    ASSERT_EVENTS_TableLoaded_SIZE(1);
    ASSERT_EVENTS_TableLoaded(0, other.toChar(), 1);
    this->assertRun(0, 0, "a.bin");
    // Loaded once: a later tick does not load again
    this->tick();
    ASSERT_EVENTS_TableLoaded_SIZE(1);
    this->removeFile(other.toChar());

    // By the first command, before it is handled; a first LOAD_TABLE reads the file once
    SeqSchedulerTester second;
    second.writeFile(second.defaultFile(), rows, 1);
    second.cmdRowEnabled(0, false);
    second.assertLastCmd(SeqScheduler::OPCODE_SET_ROW_ENABLED, Fw::CmdResponse::OK);
    ASSERT_EQ(second.eventHistory_TableLoaded->size(), 1U);
    SeqSchedulerTester third;
    third.writeFile(third.defaultFile(), rows, 1);
    third.cmdLoad();
    third.assertLastCmd(SeqScheduler::OPCODE_LOAD_TABLE, Fw::CmdResponse::OK);
    ASSERT_EQ(third.eventHistory_TableLoaded->size(), 1U);
}

void SeqSchedulerTester::MissingTableFile() {
    // REQ-SeqScheduler-053: missing file at the start-up load gives an empty table
    this->tick();
    ASSERT_EVENTS_TableFileMissing_SIZE(1);
    ASSERT_EVENTS_TableFileMissing(0, this->defaultFile());
    ASSERT_EVENTS_TableLoaded_SIZE(0);
    ASSERT_EVENTS_TableLoadFailed_SIZE(0);
    ASSERT_TLM_TableLoaded(0, true);
    // It can be edited, and then saved
    this->clearHistory();
    this->absRow(0, 100, "a.bin");
    this->cmdSave();
    this->assertLastCmd(SeqScheduler::OPCODE_SAVE_TABLE, Fw::CmdResponse::OK);
    ASSERT_EVENTS_TableSaved_SIZE(1);
    // REQ-SeqScheduler-003: on a later LOAD_TABLE a missing file is a load failure, table unchanged
    this->removeFile(this->defaultFile());
    this->clearHistory();
    this->cmdLoad();
    this->assertLastCmd(SeqScheduler::OPCODE_LOAD_TABLE, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EVENTS_TableLoadFailed_SIZE(1);
    ASSERT_EVENTS_TableLoadFailed(0, this->defaultFile(), SeqScheduler_LoadFailure::OPEN);
    ASSERT_EVENTS_TableFileMissing_SIZE(0);
    ASSERT_STREQ(this->component.m_table[0].get_row().get_fileName().toChar(), "a.bin");

    // A first LOAD_TABLE is the start-up load: a missing file gives an empty table
    SeqSchedulerTester second;
    second.cmdLoad();
    second.assertLastCmd(SeqScheduler::OPCODE_LOAD_TABLE, Fw::CmdResponse::OK);
    ASSERT_EQ(second.eventHistory_TableFileMissing->size(), 1U);
    ASSERT_EQ(second.eventHistory_TableLoadFailed->size(), 0U);
}

void SeqSchedulerTester::AbsoluteDue() {
    // REQ-SeqScheduler-006, 012, 020, 040, 077, 078
    this->startEmpty();
    this->absRow(0, 3, "a.bin");
    this->clearHistory();
    this->tick(2);
    ASSERT_from_seqRunOut_SIZE(0);
    ASSERT_EQ(this->state(0), State::PENDING);
    this->tick();
    ASSERT_from_seqRunOut_SIZE(1);
    ASSERT_EVENTS_SeqRun_SIZE(1);
    this->assertRun(0, 0, "a.bin");
    ASSERT_EQ(this->eventHistory_SeqRun->at(0).lateMs, 0U);  // found at its time
    ASSERT_EQ(this->state(0), State::EXECUTING);
    this->tick();
    ASSERT_EQ(this->state(0), State::EXECUTING);
    ASSERT_TLM_RunningRow(this->tlmHistory_RunningRow->size() - 1, 0);
    this->done();
    ASSERT_EVENTS_SeqCompleted_SIZE(1);
    ASSERT_EVENTS_SeqCompleted(0, 0, Fw::CmdResponse::OK);
    ASSERT_EQ(this->state(0), State::EXECUTED);
    ASSERT_TLM_LastExecutedRow_SIZE(1);
    ASSERT_TLM_LastExecutedRow(0, 0);
    ASSERT_EVENTS_SeqFailed_SIZE(0);
    this->tick(3);
    ASSERT_from_seqRunOut_SIZE(1);
    // A row found 0.4 s past its time
    this->cmdSetRow(1, Mode::ABSOLUTE, this->m_seconds + 3, "b.bin", Policy::WAIT_FOR_RUNNING, 600000);
    this->tick(4);
    this->assertRun(1, 1, "b.bin");
    ASSERT_EQ(this->eventHistory_SeqRun->at(1).lateMs, 400U);
}

void SeqSchedulerTester::AbsoluteOtherBase() {
    // REQ-SeqScheduler-007
    this->startEmpty();
    this->cmdSetRow(0, Mode::ABSOLUTE, T0 + 2, "a.bin", Policy::WAIT_FOR_RUNNING, 0, TimeBase::TB_SC_TIME);
    this->cmdRowEnabled(0, true);
    this->tick(5);
    ASSERT_from_seqRunOut_SIZE(0);
    ASSERT_EQ(this->state(0), State::PENDING);
    ASSERT_EVENTS_RowLate_SIZE(0);
    // Judged once its base is reported: now long past, so late
    this->setTime(this->m_seconds, 0, TimeBase::TB_SC_TIME);
    this->tick();
    ASSERT_EVENTS_RowLate_SIZE(1);
    ASSERT_EQ(this->state(0), State::SKIPPED);
}

void SeqSchedulerTester::CancelBetweenDue() {
    // REQ-SeqScheduler-060, 015, 045, 017: a CANCEL_RUNNING row due between other due rows
    this->startEmpty();
    this->absRow(0, 1, "long.bin");
    this->absRow(1, 2, "w1.bin");
    this->absRow(3, 3, "w3.bin");
    this->absRow(2, 4, "c.bin", Policy::CANCEL_RUNNING);
    this->absRow(5, 5, "after5.bin");
    this->absRow(4, 6, "after4.bin");
    this->clearHistory();
    this->tick(3);  // row 0 runs, rows 1 and 3 wait
    ASSERT_from_seqRunOut_SIZE(1);
    ASSERT_TLM_RowsWaiting(this->tlmHistory_RowsWaiting->size() - 1, 2);
    this->tick();  // cancel row comes due
    ASSERT_from_seqCancelOut_SIZE(1);
    ASSERT_EVENTS_SeqCancelled_SIZE(1);
    ASSERT_EVENTS_SeqCancelled(0, 0, 2);
    ASSERT_EVENTS_RowSkippedByCancel_SIZE(2);
    ASSERT_EVENTS_RowSkippedByCancel(0, 1, 2);
    ASSERT_EVENTS_RowSkippedByCancel(1, 3, 2);
    ASSERT_EQ(this->state(1), State::SKIPPED);
    ASSERT_EQ(this->state(3), State::SKIPPED);
    this->tick(2);  // rows 5 and 4 come due after the cancel was sent: kept, no second cancel
    ASSERT_from_seqCancelOut_SIZE(1);
    ASSERT_EVENTS_RowSkippedByCancel_SIZE(2);
    ASSERT_from_seqRunOut_SIZE(1);
    this->done(Fw::CmdResponse::EXECUTION_ERROR);
    this->tick();
    this->assertRun(1, 2, "c.bin");
    this->done();
    this->tick();
    this->assertRun(2, 5, "after5.bin");
    this->done();
    this->tick();
    this->assertRun(3, 4, "after4.bin");
    ASSERT_from_seqRunOut_SIZE(4);
    ASSERT_EVENTS_RowLate_SIZE(0);
}

void SeqSchedulerTester::CancelLastOfSeveralDue() {
    // REQ-SeqScheduler-060, 015, 017: several rows wait and a CANCEL_RUNNING row comes due after all of them
    this->startEmpty();
    this->absRow(0, 1, "long.bin");
    this->absRow(3, 2, "w3.bin");
    this->absRow(1, 2, "w1.bin");
    this->absRow(2, 3, "w2.bin");
    this->absRow(4, 4, "c.bin", Policy::CANCEL_RUNNING);
    this->clearHistory();
    this->tick(4);
    ASSERT_from_seqCancelOut_SIZE(1);
    ASSERT_EVENTS_RowSkippedByCancel_SIZE(3);
    ASSERT_EVENTS_RowSkippedByCancel(0, 1, 4);
    ASSERT_EVENTS_RowSkippedByCancel(1, 3, 4);
    ASSERT_EVENTS_RowSkippedByCancel(2, 2, 4);
    ASSERT_from_seqRunOut_SIZE(1);
    this->done(Fw::CmdResponse::EXECUTION_ERROR);
    this->tick();
    this->assertRun(1, 4, "c.bin");
    ASSERT_from_seqRunOut_SIZE(2);
    ASSERT_TLM_RowsWaiting(this->tlmHistory_RowsWaiting->size() - 1, 0);
}

void SeqSchedulerTester::TwoCancelsDue() {
    // REQ-SeqScheduler-060, 015: every row ahead of the later cancel row is skipped; one cancel is sent
    this->startEmpty();
    this->absRow(0, 1, "long.bin");
    this->absRow(1, 2, "w1.bin");
    this->absRow(2, 3, "c2.bin", Policy::CANCEL_RUNNING);
    this->absRow(3, 4, "w3.bin");
    this->absRow(4, 5, "c4.bin", Policy::CANCEL_RUNNING);
    this->absRow(5, 6, "w5.bin");
    this->clearHistory();
    this->tick(6);
    ASSERT_from_seqCancelOut_SIZE(1);
    ASSERT_EVENTS_SeqCancelled_SIZE(1);
    ASSERT_EVENTS_SeqCancelled(0, 0, 2);
    ASSERT_EVENTS_RowSkippedByCancel_SIZE(3);
    ASSERT_EVENTS_RowSkippedByCancel(0, 1, 2);
    ASSERT_EVENTS_RowSkippedByCancel(1, 2, 4);
    ASSERT_EVENTS_RowSkippedByCancel(2, 3, 4);
    this->done(Fw::CmdResponse::EXECUTION_ERROR);
    this->tick();
    this->assertRun(1, 4, "c4.bin");
    this->done();
    this->tick();
    this->assertRun(2, 5, "w5.bin");
    ASSERT_from_seqRunOut_SIZE(3);
}

void SeqSchedulerTester::Ping() {
    const U32 key = STest::Pick::any();
    this->invoke_to_pingIn(0, key);
    this->component.doDispatch();
    ASSERT_from_pingOut_SIZE(1);
    ASSERT_from_pingOut(0, key);
}

void SeqSchedulerTester::StartRelativeDue() {
    // REQ-SeqScheduler-008, 010: due its delay after the first tick (tick 1)
    this->startEmpty();
    this->cmdSetRow(0, Mode::START_RELATIVE, 3, "a.bin");
    this->cmdRowEnabled(0, true);
    this->tick(2);
    ASSERT_from_seqRunOut_SIZE(0);
    this->tick();
    this->assertRun(0, 0, "a.bin");
}

void SeqSchedulerTester::TimeBaseRelativeDue() {
    // REQ-SeqScheduler-009, 010, 011
    this->startEmpty();
    this->cmdSetRow(0, Mode::TIME_BASE_RELATIVE, 3, "a.bin", Policy::WAIT_FOR_RUNNING, 0, TimeBase::TB_SC_TIME);
    this->cmdRowEnabled(0, true);
    this->tick(5);
    ASSERT_from_seqRunOut_SIZE(0);
    ASSERT_EQ(this->state(0), State::PENDING);
    // The base is first reported on this tick; it goes and returns without moving the origin
    this->setTime(this->m_seconds, 0, TimeBase::TB_SC_TIME);
    this->tick();
    this->setTime(this->m_seconds, 0, TimeBase::TB_WORKSTATION_TIME);
    this->tick();
    this->setTime(this->m_seconds, 0, TimeBase::TB_SC_TIME);
    this->tick();
    ASSERT_from_seqRunOut_SIZE(0);
    this->tick();
    this->assertRun(0, 0, "a.bin");
}

void SeqSchedulerTester::TickRounding() {
    // REQ-SeqScheduler-010: delays round up to whole ticks and ignore system-time jumps
    this->startEmpty();
    this->cmdSetRow(0, Mode::START_RELATIVE, 1, "a.bin", Policy::WAIT_FOR_RUNNING, 1);
    this->cmdRowEnabled(0, true);
    this->tick();
    ASSERT_from_seqRunOut_SIZE(0);
    this->setTime(this->m_seconds + 5000, 0);
    this->tick();
    this->assertRun(0, 0, "a.bin");
    ASSERT_EVENTS_RowLate_SIZE(0);
}

void SeqSchedulerTester::TicksWhileBusy() {
    // REQ-SeqScheduler-010: ticks arriving while one is queued queue no second message and are all counted
    this->startEmpty();
    this->cmdSetRow(0, Mode::START_RELATIVE, 4, "a.bin");
    this->cmdRowEnabled(0, true);
    this->tickBatch(3);
    ASSERT_EQ(this->component.m_tick, 4U);
    ASSERT_EQ(this->component.m_queue.getMessagesAvailable(), 0U);
    ASSERT_from_seqRunOut_SIZE(0);
    this->tick();
    this->assertRun(0, 0, "a.bin");
}

void SeqSchedulerTester::LoadBeforeFirstTick() {
    // REQ-SeqScheduler-008, 010: a load command before the first tick leaves the first tick as tick 1
    const FileRow rows[] = {{TimeBase::TB_NONE, 2, 0, Mode::START_RELATIVE, Policy::WAIT_FOR_RUNNING, 1, "a.bin"}};
    this->writeFile(this->defaultFile(), rows, 1);
    this->cmdLoad();
    ASSERT_EQ(this->component.m_tick, 0U);
    this->tick(2);
    ASSERT_from_seqRunOut_SIZE(0);
    this->tick();
    this->assertRun(0, 0, "a.bin");
}

void SeqSchedulerTester::WaitForRunning() {
    // REQ-SeqScheduler-013, 014: runs after either completion status
    this->startEmpty();
    this->absRow(0, 1, "a.bin");
    this->absRow(1, 2, "b.bin");
    this->absRow(2, 3, "c.bin");
    this->tick(4);
    ASSERT_from_seqRunOut_SIZE(1);
    ASSERT_from_seqCancelOut_SIZE(0);
    this->done(Fw::CmdResponse::EXECUTION_ERROR);
    this->tick();
    this->assertRun(1, 1, "b.bin");
    this->done(Fw::CmdResponse::OK);
    this->tick();
    this->assertRun(2, 2, "c.bin");
}

void SeqSchedulerTester::CancelRunning() {
    // REQ-SeqScheduler-013, 015: one cancel, none while one is pending, runs once reported complete
    this->startEmpty();
    this->absRow(0, 1, "a.bin");
    this->absRow(1, 2, "b.bin", Policy::CANCEL_RUNNING);
    this->tick(2);
    ASSERT_from_seqCancelOut_SIZE(1);
    ASSERT_EVENTS_SeqCancelled(0, 0, 1);
    this->tick(3);
    ASSERT_from_seqCancelOut_SIZE(1);
    ASSERT_from_seqRunOut_SIZE(1);
    this->done(Fw::CmdResponse::EXECUTION_ERROR);
    this->tick();
    this->assertRun(1, 1, "b.bin");
    ASSERT_EQ(this->state(0), State::FAILED);
}

void SeqSchedulerTester::SkipWhenRunning() {
    // REQ-SeqScheduler-013, 016, 012
    this->startEmpty();
    this->absRow(0, 1, "a.bin");
    this->absRow(1, 2, "b.bin", Policy::SKIP_WHEN_RUNNING);
    this->absRow(2, 5, "c.bin", Policy::SKIP_WHEN_RUNNING);
    this->tick(2);
    ASSERT_EVENTS_RowSkippedBusy_SIZE(1);
    ASSERT_EVENTS_RowSkippedBusy(0, 1, 0);
    ASSERT_EQ(this->state(1), State::SKIPPED);
    this->done();
    this->tick(3);
    this->assertRun(1, 2, "c.bin");
    ASSERT_from_seqRunOut_SIZE(2);
}

void SeqSchedulerTester::SameTickOrder() {
    // REQ-SeqScheduler-017: rows found due on one tick are handled in the order they came due, then index
    this->startEmpty();
    this->cmdSetRow(3, Mode::ABSOLUTE, T0 + 1, "abs_late.bin", Policy::WAIT_FOR_RUNNING, 700000);
    this->cmdSetRow(2, Mode::ABSOLUTE, T0 + 1, "abs_early.bin", Policy::WAIT_FOR_RUNNING, 200000);
    this->cmdSetRow(1, Mode::START_RELATIVE, 2, "rel.bin");
    this->cmdSetRow(0, Mode::ABSOLUTE, T0 + 1, "abs_late0.bin", Policy::WAIT_FOR_RUNNING, 700000);
    for (FwSizeType row = 0; row < 4; row++) {
        this->cmdRowEnabled(row, true);
    }
    this->tick(2);
    this->assertRun(0, 2, "abs_early.bin");
    this->done();
    this->tick();
    this->assertRun(1, 0, "abs_late0.bin");
    this->done();
    this->tick();
    this->assertRun(2, 3, "abs_late.bin");
    this->done();
    this->tick();
    this->assertRun(3, 1, "rel.bin");
}

void SeqSchedulerTester::DueOrderEarlyTicks() {
    // REQ-SeqScheduler-017: an ABSOLUTE row past its time on tick 1 has a place in the order below zero
    const FileRow rows[] = {
        {TimeBase::TB_NONE, 0, 0, Mode::START_RELATIVE, Policy::WAIT_FOR_RUNNING, 1, "rel.bin"},
        {TimeBase::TB_WORKSTATION_TIME, T0 - 3, 0, Mode::ABSOLUTE, Policy::WAIT_FOR_RUNNING, 1, "abs.bin"}};
    this->writeFile(this->defaultFile(), rows, 2);
    this->paramSet_LATE_TOLERANCE_SEC(10, Fw::ParamValid::VALID);
    this->paramSend_LATE_TOLERANCE_SEC(0, 0);
    this->tick();
    this->assertRun(0, 1, "abs.bin");
    ASSERT_LT(this->component.m_rowDue[1].dueUsec, 0);  // the ABSOLUTE row came due before the first tick
    this->done();
    this->tick();
    this->assertRun(1, 0, "rel.bin");
}

void SeqSchedulerTester::WaitingOrder() {
    // REQ-SeqScheduler-045, 017: one per completion report, in the order they came due, then index
    this->startEmpty();
    this->absRow(0, 1, "a.bin");
    this->absRow(1, 4, "late.bin");
    this->absRow(4, 2, "early4.bin");
    this->absRow(2, 2, "early2.bin");
    this->tick(4);
    ASSERT_from_seqRunOut_SIZE(1);
    this->done();
    this->tick();
    this->assertRun(1, 2, "early2.bin");
    this->tick();
    ASSERT_from_seqRunOut_SIZE(2);
    this->done();
    this->tick();
    this->assertRun(2, 4, "early4.bin");
    this->done();
    this->tick();
    this->assertRun(3, 1, "late.bin");
}

void SeqSchedulerTester::WaitingNotLate() {
    // REQ-SeqScheduler-014, 021, 076: with no maximum wait a row that waits beyond the late tolerance still runs
    this->startEmpty();
    this->setMaxWait(0);  // the default value
    this->absRow(0, 1, "a.bin");
    this->absRow(1, 2, "b.bin");
    for (U32 i = 0; i < 1000; i++) {
        this->clearHistory();  // the tester histories are bounded
        this->tick();
        ASSERT_EVENTS_RowLate_SIZE(0);
        ASSERT_EVENTS_RowWaitExceeded_SIZE(0);
    }
    ASSERT_EQ(this->state(1), State::PENDING);
    this->done();
    this->tick();
    this->assertRun(0, 1, "b.bin");
    // A parameter that is not valid is no limit either
    this->setMaxWait(5);
    this->component.m_param_MAX_WAIT_SEC_valid = Fw::ParamValid::INVALID;
    const U32 now = this->m_seconds - T0;
    this->absRow(2, now + 1, "c.bin");
    for (U32 i = 0; i < 1000; i++) {
        this->clearHistory();
        this->tick();
        ASSERT_EVENTS_RowLate_SIZE(0);
        ASSERT_EVENTS_RowWaitExceeded_SIZE(0);
    }
    ASSERT_EQ(this->state(2), State::PENDING);
    this->done();
    this->tick();
    this->assertRun(0, 2, "c.bin");
}

void SeqSchedulerTester::LateRow() {
    // REQ-SeqScheduler-021, 056
    this->startEmpty();
    this->absRow(0, 0, "abs.bin");  // 2 s past on the next tick: tolerance is 1 s
    this->setTime(this->m_seconds + 1);
    this->cmdSetRow(1, Mode::START_RELATIVE, 0, "rel.bin");
    this->cmdRowEnabled(1, true);
    this->clearHistory();
    this->tickBatch(2);  // the relative row is found two ticks past due
    ASSERT_EVENTS_RowLate_SIZE(2);
    ASSERT_EVENTS_RowLate(0, 0);
    ASSERT_EVENTS_RowLate(1, 1);
    ASSERT_EQ(this->state(0), State::SKIPPED);
    ASSERT_EQ(this->state(1), State::SKIPPED);
    ASSERT_from_seqRunOut_SIZE(0);
    // No event on the first tick handled after a load
    this->cmdSave();
    this->cmdLoad();
    this->clearHistory();
    this->tick();
    ASSERT_EVENTS_RowLate_SIZE(0);
    ASSERT_EQ(this->state(0), State::SKIPPED);
    ASSERT_EQ(this->state(1), State::SKIPPED);
}

void SeqSchedulerTester::DisableThenEnableSkipsWaiting() {
    // SDD 7: a waiting row at a component disable is SKIPPED for good, also when the enable precedes the next tick
    this->startEmpty();
    this->absRow(0, 1, "a.bin");
    this->absRow(1, 1, "b.bin");
    this->tick();
    ASSERT_EQ(this->state(0), State::EXECUTING);
    ASSERT_EQ(this->component.m_due.getSize(), 1U);  // row 1 waits
    this->clearHistory();
    this->cmdEnabled(false);
    ASSERT_EQ(this->state(1), State::SKIPPED);
    ASSERT_EQ(this->component.m_due.getSize(), 0U);
    ASSERT_EVENTS_RowSkippedDisabled_SIZE(1);
    ASSERT_EVENTS_RowSkippedDisabled(0, 1, Svc::SeqScheduler_SkipCause::WAITING_AT_DISABLE);
    this->cmdEnabled(true);
    this->done();
    this->tick(2);
    ASSERT_EQ(this->state(0), State::EXECUTED);
    ASSERT_EQ(this->state(1), State::SKIPPED);
    ASSERT_from_seqRunOut_SIZE(0);  // nothing run since the history was cleared
}

void SeqSchedulerTester::FirstTickStandsForSeveral() {
    // SDD 3.4: the first handled tick that stands for several is recorded as tick 1, with its time moved back
    this->tickBatch(3);
    ASSERT_EQ(this->component.m_tick, 3U);
    ASSERT_EQ(this->component.m_baseCount, 1U);
    ASSERT_EQ(this->component.m_bases[0].firstTick, 1U);
    ASSERT_EQ(this->component.m_bases[0].firstTime.getSeconds(), static_cast<U32>(T0));
    this->cmdSetRow(0, Mode::START_RELATIVE, 4, "a.bin");
    this->cmdRowEnabled(0, true);
    this->tick();
    ASSERT_from_seqRunOut_SIZE(0);
    this->tick();  // tick 5: four periods after tick 1
    this->assertRun(0, 0, "a.bin");
}

void SeqSchedulerTester::PingOnFullQueue() {
    // A ping arriving on a full queue is dropped, not asserted on
    const U32 depth = static_cast<U32>(this->component.m_queue.getDepth());
    for (U32 i = 0; i < depth + 2; i++) {
        this->invoke_to_pingIn(0, i);
    }
    for (U32 i = 0; i < depth; i++) {
        this->component.doDispatch();
    }
    ASSERT_EQ(this->component.m_queue.getMessagesAvailable(), 0U);
    ASSERT_from_pingOut_SIZE(depth);
    ASSERT_from_pingOut(depth - 1, depth - 1);
}

void SeqSchedulerTester::SaveWriteFailureKeepsFile() {
    // REQ-SeqScheduler-033: a save that cannot write leaves the old file as it was
    if (::access("/dev/full", W_OK) != 0) {
        GTEST_SKIP() << "/dev/full, the source of the write failure, is not available on this platform";
    }
    Fw::String tmp;
    tmp.format("%s.tmp", this->defaultFile());
    this->removeFile(tmp.toChar());  // a link left by an aborted run
    this->startEmpty();
    this->absRow(0, 50, "a.bin");
    this->cmdSave();
    ASSERT_EVENTS_TableSaved_SIZE(1);
    U8 before[512];
    U8 after[512];
    const FwSizeType sizeBefore = this->readBytes(this->defaultFile(), before, sizeof(before));
    ASSERT_GT(sizeBefore, 0U);
    ASSERT_EQ(::symlink("/dev/full", tmp.toChar()), 0);  // every write to it fails
    this->absRow(1, 60, "b.bin");
    this->clearHistory();
    this->cmdSave();
    this->assertLastCmd(SeqScheduler::OPCODE_SAVE_TABLE, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EVENTS_TableSaveFailed_SIZE(1);
    ASSERT_EVENTS_TableSaveFailed(0, this->defaultFile(), SeqScheduler_SaveFailure::WRITE);
    const FwSizeType sizeAfter = this->readBytes(this->defaultFile(), after, sizeof(after));
    ASSERT_EQ(sizeAfter, sizeBefore);
    ASSERT_EQ(::memcmp(before, after, sizeBefore), 0);
    ASSERT_NE(::access(tmp.toChar(), F_OK), 0);  // the temporary file is not left behind
}

namespace {
//! Allocator double: counts the calls and can grant fewer bytes than asked for
class CountingAllocator final : public Fw::MemAllocator {
  public:
    void* allocate(const FwEnumStoreType identifier,
                   FwSizeType& size,
                   bool& recoverable,
                   FwSizeType alignment) override {
        this->allocations++;
        if (this->grantShort) {
            size = size / 2;
        }
        return this->m_source.allocate(identifier, size, recoverable, alignment);
    }
    void deallocate(const FwEnumStoreType identifier, void* ptr) override {
        this->deallocations++;
        this->m_source.deallocate(identifier, ptr);
    }
    U32 allocations = 0;
    U32 deallocations = 0;
    bool grantShort = false;

  private:
    Fw::MallocAllocator m_source;
};
}  // namespace

void SeqSchedulerTester::ConfigureAllocation() {
    // REQ-SeqScheduler-004: one allocation, returned once by cleanup; a short allocation asserts
    this->component.cleanup();
    CountingAllocator allocator;
    this->component.configure(this->m_defaultFile, 8, TICK_USEC, allocator, 0);
    ASSERT_EQ(allocator.allocations, 1U);
    ASSERT_EQ(allocator.deallocations, 0U);
    this->component.cleanup();
    this->component.cleanup();
    ASSERT_EQ(allocator.allocations, 1U);
    ASSERT_EQ(allocator.deallocations, 1U);
    CountingAllocator shortAllocator;
    shortAllocator.grantShort = true;
    ASSERT_DEATH(this->component.configure(this->m_defaultFile, 8, TICK_USEC, shortAllocator, 0), "Assert");
    this->component.configure(this->m_defaultFile, this->m_rows, TICK_USEC, this->m_allocator, 0);
}

void SeqSchedulerTester::UnsolicitedDone() {
    // REQ-SeqScheduler-018
    this->startEmpty();
    this->absRow(0, 5, "a.bin");
    this->clearHistory();
    this->done();
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_SeqDoneUnexpected_SIZE(1);
    ASSERT_EVENTS_SeqDoneUnexpected(0, Fw::CmdResponse::OK);
    ASSERT_EQ(this->state(0), State::PENDING);
    ASSERT_from_seqRunOut_SIZE(0);
}

void SeqSchedulerTester::CancelSameTick() {
    // REQ-SeqScheduler-060, 015, 017: with no sequence running the earlier row is skipped and no cancel is sent
    this->startEmpty();
    this->absRow(0, 2, "w.bin");
    this->absRow(1, 2, "c.bin", Policy::CANCEL_RUNNING);
    this->tick(2);
    ASSERT_EVENTS_RowSkippedByCancel_SIZE(1);
    ASSERT_EVENTS_RowSkippedByCancel(0, 0, 1);
    ASSERT_from_seqCancelOut_SIZE(0);
    this->assertRun(0, 1, "c.bin");
    ASSERT_from_seqRunOut_SIZE(1);
}

void SeqSchedulerTester::SecondCancelWaits() {
    // REQ-SeqScheduler-060, 015: a second cancel row skips the first and sends no cancel
    this->startEmpty();
    this->absRow(0, 1, "a.bin");
    this->absRow(1, 2, "c1.bin", Policy::CANCEL_RUNNING);
    this->absRow(2, 3, "c2.bin", Policy::CANCEL_RUNNING);
    this->tick(3);
    ASSERT_from_seqCancelOut_SIZE(1);
    ASSERT_EVENTS_RowSkippedByCancel_SIZE(1);
    ASSERT_EVENTS_RowSkippedByCancel(0, 1, 2);
    this->done(Fw::CmdResponse::EXECUTION_ERROR);
    this->tick();
    this->assertRun(1, 2, "c2.bin");
    ASSERT_from_seqRunOut_SIZE(2);
}

void SeqSchedulerTester::CancelSkipsAhead() {
    // REQ-SeqScheduler-060, 015, 014: waiting and newly due rows ahead are skipped with WARNING_LO
    this->startEmpty();
    this->absRow(0, 1, "a.bin");
    this->absRow(1, 2, "wait.bin");
    this->cmdSetRow(2, Mode::ABSOLUTE, T0 + 3, "new.bin", Policy::WAIT_FOR_RUNNING, 100000);
    this->cmdRowEnabled(2, true);
    this->cmdSetRow(3, Mode::ABSOLUTE, T0 + 3, "c.bin", Policy::CANCEL_RUNNING, 500000);
    this->cmdRowEnabled(3, true);
    this->tick(4);
    ASSERT_EVENTS_RowSkippedByCancel_SIZE(2);
    ASSERT_EVENTS_RowSkippedByCancel(0, 1, 3);
    ASSERT_EVENTS_RowSkippedByCancel(1, 2, 3);
    ASSERT_from_seqCancelOut_SIZE(1);
    this->done(Fw::CmdResponse::EXECUTION_ERROR);
    this->tick();
    this->assertRun(1, 3, "c.bin");
}

void SeqSchedulerTester::NoCompletion() {
    // REQ-SeqScheduler-014, 030: with no completion report waiting rows stay waiting; a load frees no row
    const FileRow rows[] = {
        {TimeBase::TB_WORKSTATION_TIME, T0 + 60, 0, Mode::ABSOLUTE, Policy::WAIT_FOR_RUNNING, 1, "x.bin"}};
    this->startEmpty();
    this->absRow(0, 1, "a.bin");
    this->absRow(1, 2, "b.bin");
    this->tick(50);
    ASSERT_from_seqRunOut_SIZE(1);
    ASSERT_EQ(this->state(1), State::PENDING);
    this->writeFile(this->defaultFile(), rows, 1);
    this->cmdLoad();
    this->tick(11);
    ASSERT_from_seqRunOut_SIZE(1);
    ASSERT_TLM_RowsWaiting(this->tlmHistory_RowsWaiting->size() - 1, 1);
    this->done();
    this->tick();
    this->assertRun(1, 0, "x.bin");
}

void SeqSchedulerTester::RunRefused() {
    // REQ-SeqScheduler-014, 073: a refused run is FAILED once its error report arrives, which frees later rows
    this->startEmpty();
    this->absRow(0, 1, "missing.bin");
    this->absRow(1, 1, "b.bin");
    this->tick();
    ASSERT_EQ(this->state(0), State::EXECUTING);
    this->clearHistory();
    this->done(Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EQ(this->state(0), State::FAILED);
    ASSERT_EVENTS_SIZE(2);
    ASSERT_EVENTS_SeqCompleted_SIZE(1);
    ASSERT_EVENTS_SeqCompleted(0, 0, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EVENTS_SeqFailed_SIZE(1);
    ASSERT_EVENTS_SeqFailed(0, 0, Fw::CmdResponse::EXECUTION_ERROR);
    this->tick();
    this->assertRun(0, 1, "b.bin");
    ASSERT_EQ(this->state(0), State::FAILED);
}

void SeqSchedulerTester::ExecutingReplaced() {
    // REQ-SeqScheduler-020, 028, 030: a replaced EXECUTING row is not changed by the completion report
    this->startEmpty();
    this->absRow(0, 1, "a.bin");
    this->tick();
    ASSERT_EQ(this->state(0), State::EXECUTING);
    this->cmdSetRow(0, Mode::ABSOLUTE, T0 + 500, "b.bin");
    ASSERT_EQ(this->state(0), State::PENDING);
    ASSERT_from_seqCancelOut_SIZE(0);
    this->done();
    ASSERT_EVENTS_SeqCompleted_SIZE(1);
    ASSERT_EQ(this->state(0), State::PENDING);
    ASSERT_TLM_LastExecutedRow_SIZE(0);
}

void SeqSchedulerTester::ToleranceFloor() {
    // REQ-SeqScheduler-044: a tolerance below the tick period acts as one tick period
    this->paramSet_LATE_TOLERANCE_SEC(0, Fw::ParamValid::VALID);
    this->paramSend_LATE_TOLERANCE_SEC(0, 0);
    this->startEmpty();
    this->cmdSetRow(0, Mode::ABSOLUTE, T0, "a.bin", Policy::WAIT_FOR_RUNNING, 100000);
    this->cmdRowEnabled(0, true);
    this->tick();  // 0.9 s past due: inside one tick period
    this->assertRun(0, 0, "a.bin");
    ASSERT_EVENTS_RowLate_SIZE(0);
}

void SeqSchedulerTester::DisabledRowSkipped() {
    // REQ-SeqScheduler-022, 056
    this->startEmpty();
    this->cmdSetRow(0, Mode::ABSOLUTE, T0 + 1, "a.bin");
    this->cmdRowEnabled(0, false);
    this->clearHistory();
    this->tick();
    ASSERT_EVENTS_RowSkippedDisabled_SIZE(1);
    ASSERT_EVENTS_RowSkippedDisabled(0, 0, Svc::SeqScheduler_SkipCause::ROW_DISABLED);
    ASSERT_EQ(this->state(0), State::SKIPPED);
    ASSERT_from_seqRunOut_SIZE(0);
    this->cmdSave();
    this->cmdLoad();
    this->clearHistory();
    this->tick();
    ASSERT_EVENTS_RowSkippedDisabled_SIZE(0);
    ASSERT_EQ(this->state(0), State::SKIPPED);
}

void SeqSchedulerTester::ComponentDisabled() {
    // REQ-SeqScheduler-058
    this->startEmpty();
    this->absRow(0, 1, "a.bin");
    this->absRow(1, 2, "wait.bin");
    this->absRow(2, 4, "later.bin");
    this->absRow(3, 9, "after.bin");
    this->cmdSetRow(4, Mode::ABSOLUTE, T0 + 3, "off.bin");
    this->cmdRowEnabled(4, false);
    this->tick(2);  // row 0 runs, row 1 waits
    // The enabled flags before the disable: rows 0 to 3 enabled, row 4 disabled, the rest empty
    bool flags[SeqScheduler::MAX_ROWS];
    for (FwSizeType i = 0; i < this->m_rows; i++) {
        flags[i] = this->component.m_table[i].get_row().get_enabled() == Fw::Enabled::ENABLED;
        ASSERT_EQ(flags[i], i < 4);
    }
    this->cmdEnabled(false);
    this->assertFlags(flags);
    ASSERT_EVENTS_EnabledSet_SIZE(1);
    ASSERT_EVENTS_EnabledSet(0, Fw::Enabled::DISABLED);
    Fw::Time timeDue;
    Fw::String name;
    ASSERT_FALSE(this->query(0, timeDue, name));
    this->tick(2);
    ASSERT_EQ(this->state(1), State::SKIPPED);
    ASSERT_EQ(this->state(2), State::SKIPPED);
    ASSERT_EQ(this->state(4), State::SKIPPED);
    ASSERT_EVENTS_RowSkippedDisabled_SIZE(3);
    ASSERT_from_seqCancelOut_SIZE(0);
    ASSERT_EQ(this->state(0), State::EXECUTING);
    this->assertFlags(flags);
    this->done();
    this->tick();
    ASSERT_from_seqRunOut_SIZE(1);
    this->assertFlags(flags);
    this->cmdEnabled(true);
    this->assertFlags(flags);
    ASSERT_TRUE(this->query(0, timeDue, name));
    this->tick(4);
    this->assertRun(1, 3, "after.bin");
    this->assertFlags(flags);
}

void SeqSchedulerTester::ReportActiveRow() {
    // REQ-SeqScheduler-057
    this->startEmpty();
    this->cmdReport();
    ASSERT_EVENTS_NoActiveRow_SIZE(1);
    this->absRow(0, 9, "late.bin");
    this->absRow(1, 5, "soon.bin");
    this->cmdReport();
    this->assertLastCmd(SeqScheduler::OPCODE_REPORT_ACTIVE_ROW, Fw::CmdResponse::OK);
    ASSERT_EVENTS_ActiveRow_SIZE(1);
    ASSERT_EVENTS_ActiveRow(0, 1, Fw::TimeValue(TimeBase::TB_WORKSTATION_TIME, 0, T0 + 5, 0), "soon.bin");
}

void SeqSchedulerTester::EnableByIndex() {
    // REQ-SeqScheduler-025, 029
    this->startEmpty();
    this->cmdSetRow(0, Mode::ABSOLUTE, T0 + 50, "a.bin");
    this->cmdRowEnabled(0, true);
    ASSERT_EVENTS_RowEnabledSet_SIZE(1);
    ASSERT_EVENTS_RowEnabledSet(0, 0, Fw::Enabled::ENABLED);
    ASSERT_EQ(this->component.m_table[0].get_row().get_enabled(), Fw::Enabled::ENABLED);
    ASSERT_EQ(this->state(0), State::PENDING);
    this->cmdRowEnabled(0, false);
    ASSERT_EQ(this->component.m_table[0].get_row().get_enabled(), Fw::Enabled::DISABLED);
    ASSERT_EQ(this->state(0), State::PENDING);
}

void SeqSchedulerTester::EnableByName() {
    // REQ-SeqScheduler-026, 029
    this->startEmpty();
    this->cmdSetRow(0, Mode::ABSOLUTE, T0 + 50, "a.bin");
    this->cmdSetRow(1, Mode::ABSOLUTE, T0 + 50, "b.bin");
    this->cmdSetRow(2, Mode::ABSOLUTE, T0 + 50, "a.bin");
    for (FwSizeType i = 0; i < 3; i++) {
        this->cmdRowEnabled(i, false);
    }
    this->cmdSeqEnabled("a.bin", true);
    ASSERT_EVENTS_SeqEnabledSet_SIZE(1);
    ASSERT_EVENTS_SeqEnabledSet(0, "a.bin", Fw::Enabled::ENABLED, 2);
    ASSERT_EQ(this->component.m_table[0].get_row().get_enabled(), Fw::Enabled::ENABLED);
    ASSERT_EQ(this->component.m_table[1].get_row().get_enabled(), Fw::Enabled::DISABLED);
    ASSERT_EQ(this->component.m_table[2].get_row().get_enabled(), Fw::Enabled::ENABLED);
    ASSERT_EQ(this->state(0), State::PENDING);
    this->cmdSeqEnabled("a.bin", false);
    ASSERT_EQ(this->component.m_table[2].get_row().get_enabled(), Fw::Enabled::DISABLED);
}

void SeqSchedulerTester::SetRow() {
    // REQ-SeqScheduler-027, 028
    this->startEmpty();
    this->absRow(0, 1, "a.bin");
    this->tick();
    this->done();
    ASSERT_EQ(this->state(0), State::EXECUTED);
    this->clearHistory();
    this->cmdSetRow(0, Mode::START_RELATIVE, 77, "b.bin", Policy::SKIP_WHEN_RUNNING, 5);
    this->assertLastCmd(SeqScheduler::OPCODE_SET_ROW, Fw::CmdResponse::OK);
    ASSERT_EVENTS_RowSet_SIZE(1);
    ASSERT_EVENTS_RowSet(0, 0, Fw::TimeValue(TimeBase::TB_WORKSTATION_TIME, 0, 77, 5), Mode::START_RELATIVE, "b.bin",
                         Policy::SKIP_WHEN_RUNNING);
    const SeqScheduler_Row& row = this->component.m_table[0].get_row();
    ASSERT_EQ(this->component.m_table[0].get_state(), State::PENDING);
    ASSERT_EQ(row.get_mode(), Mode::START_RELATIVE);
    ASSERT_EQ(row.get_busyPolicy(), Policy::SKIP_WHEN_RUNNING);
    ASSERT_EQ(row.get_time().get_seconds(), 77U);
    ASSERT_EQ(row.get_time().get_useconds(), 5U);
    ASSERT_STREQ(row.get_fileName().toChar(), "b.bin");
    ASSERT_EQ(row.get_enabled(), Fw::Enabled::ENABLED);
    // A disabled row is enabled by the command
    this->cmdRowEnabled(0, false);
    ASSERT_EQ(row.get_enabled(), Fw::Enabled::DISABLED);
    this->cmdSetRow(0, Mode::ABSOLUTE, T0 + 3, "c.bin");
    ASSERT_EQ(row.get_enabled(), Fw::Enabled::ENABLED);
    // An empty row is enabled by the command, and runs when due with no enable command
    ASSERT_EQ(this->component.m_table[1].get_row().get_enabled(), Fw::Enabled::DISABLED);
    this->cmdSetRow(1, Mode::ABSOLUTE, T0 + 4, "d.bin");
    ASSERT_EQ(this->component.m_table[1].get_row().get_enabled(), Fw::Enabled::ENABLED);
    ASSERT_EVENTS_RowEnabledSet_SIZE(1);
    this->clearHistory();
    this->tick(2);
    this->assertRun(0, 0, "c.bin");
    this->done();
    this->tick();
    this->assertRun(1, 1, "d.bin");
}

void SeqSchedulerTester::SetWaitingRow() {
    // REQ-SeqScheduler-028, 022: setting or disabling a waiting row removes it from the due rows
    this->startEmpty();
    this->absRow(0, 1, "a.bin");
    this->absRow(1, 2, "b.bin");
    this->absRow(2, 2, "c.bin");
    this->tick(2);
    ASSERT_EQ(this->component.m_due.getSize(), 2U);
    this->cmdSetRow(1, Mode::ABSOLUTE, T0 + 500, "b.bin");
    ASSERT_EQ(this->component.m_due.getSize(), 1U);
    this->cmdRowEnabled(2, false);
    ASSERT_EQ(this->component.m_due.getSize(), 0U);
    this->tick();
    ASSERT_EQ(this->state(2), State::SKIPPED);
    ASSERT_EQ(this->state(1), State::PENDING);
    this->done();
    this->tick();
    ASSERT_from_seqRunOut_SIZE(1);
}

void SeqSchedulerTester::ArgumentErrors() {
    // REQ-SeqScheduler-034
    this->startEmpty();
    this->absRow(0, 50, "a.bin");
    this->clearHistory();
    this->cmdSetRow(this->m_rows, Mode::ABSOLUTE, T0, "x.bin");
    ASSERT_EVENTS_CmdRejected(0, SeqScheduler::OPCODE_SET_ROW, SeqScheduler_CmdRejection::ROW_INDEX);
    this->assertLastCmd(SeqScheduler::OPCODE_SET_ROW, Fw::CmdResponse::EXECUTION_ERROR);
    this->cmdSetRow(0, Mode::ABSOLUTE, T0, "x.bin", Policy::WAIT_FOR_RUNNING, 1000000);
    ASSERT_EVENTS_CmdRejected(1, SeqScheduler::OPCODE_SET_ROW, SeqScheduler_CmdRejection::TIME);
    this->cmdSetRow(0, Mode::ABSOLUTE, T0, "");
    ASSERT_EVENTS_CmdRejected(2, SeqScheduler::OPCODE_SET_ROW, SeqScheduler_CmdRejection::FILE_NAME);
    this->cmdRowEnabled(this->m_rows, true);
    ASSERT_EVENTS_CmdRejected(3, SeqScheduler::OPCODE_SET_ROW_ENABLED, SeqScheduler_CmdRejection::ROW_INDEX);
    this->cmdRowEnabled(1, true);
    ASSERT_EVENTS_CmdRejected(4, SeqScheduler::OPCODE_SET_ROW_ENABLED, SeqScheduler_CmdRejection::FILE_NAME);
    this->cmdSeqEnabled("", true);
    ASSERT_EVENTS_CmdRejected(5, SeqScheduler::OPCODE_SET_SEQ_ENABLED, SeqScheduler_CmdRejection::FILE_NAME);
    this->cmdSeqEnabled("none.bin", true);
    ASSERT_EVENTS_CmdRejected(6, SeqScheduler::OPCODE_SET_SEQ_ENABLED, SeqScheduler_CmdRejection::NO_MATCH);
    this->assertLastCmd(SeqScheduler::OPCODE_SET_SEQ_ENABLED, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EVENTS_CmdRejected_SIZE(7);
    ASSERT_EVENTS_SIZE(7);
    // Table unchanged
    ASSERT_STREQ(this->component.m_table[0].get_row().get_fileName().toChar(), "a.bin");
    ASSERT_EQ(this->component.m_table[0].get_row().get_time().get_seconds(), T0 + 50);
    ASSERT_EQ(this->component.m_table[1].get_row().get_enabled(), Fw::Enabled::DISABLED);
    // The limits themselves are accepted: the last row, 999999 microseconds, the longest file name a command
    // carries (FW_CMD_STRING_MAX_SIZE characters; a longer argument is cut to it by the framework)
    char longest[FW_CMD_STRING_MAX_SIZE + 1];
    (void)memset(longest, 'n', FW_CMD_STRING_MAX_SIZE);
    longest[FW_CMD_STRING_MAX_SIZE] = 0;
    this->cmdSetRow(this->m_rows - 1, Mode::ABSOLUTE, T0 + 500, longest, Policy::WAIT_FOR_RUNNING, 999999);
    this->assertLastCmd(SeqScheduler::OPCODE_SET_ROW, Fw::CmdResponse::OK);
    ASSERT_EVENTS_CmdRejected_SIZE(7);
    ASSERT_EQ(this->component.m_table[this->m_rows - 1].get_row().get_time().get_useconds(), 999999U);
    ASSERT_EQ(this->component.m_table[this->m_rows - 1].get_row().get_fileName().length(),
              static_cast<FwSizeType>(FW_CMD_STRING_MAX_SIZE));
}

void SeqSchedulerTester::EditsDuringSequence() {
    // REQ-SeqScheduler-030
    const FileRow rows[] = {
        {TimeBase::TB_WORKSTATION_TIME, T0 + 900, 0, Mode::ABSOLUTE, Policy::WAIT_FOR_RUNNING, 1, "x.bin"}};
    this->startEmpty();
    this->absRow(0, 1, "a.bin");
    this->tick();
    this->cmdRowEnabled(0, false);
    this->cmdSeqEnabled("a.bin", true);
    this->cmdSetRow(1, Mode::ABSOLUTE, T0 + 900, "b.bin");
    this->writeFile(this->defaultFile(), rows, 1);
    this->cmdLoad();
    ASSERT_from_seqCancelOut_SIZE(0);
    ASSERT_EQ(this->component.m_seq.state, SeqScheduler::SeqState::RUNNING);
    this->done();
    ASSERT_EVENTS_SeqCompleted_SIZE(1);
    ASSERT_EQ(this->component.m_seq.state, SeqScheduler::SeqState::IDLE);
}

void SeqSchedulerTester::FailedLoadKeepsTable() {
    // REQ-SeqScheduler-003: a failed load command leaves rows, states, due rows and counts as they were
    this->startEmpty();
    this->absRow(0, 1, "a.bin");
    this->absRow(1, 2, "b.bin");
    this->absRow(2, 4, "c.bin");
    this->tick(2);
    const SeqScheduler::LoadState loadState = this->component.m_loadState;
    // Failures found before any row is read (VERSION, CHECKSUM), then after rows were read into the load copy:
    // an invalid mode in row 1 (ROW_CONTENT) and a row fewer than the header counts (SIZE)
    const FileRow rows[] = {
        {TimeBase::TB_WORKSTATION_TIME, T0 + 50, 0, Mode::ABSOLUTE, Policy::WAIT_FOR_RUNNING, 1, "x.bin"},
        {TimeBase::TB_WORKSTATION_TIME, T0 + 60, 0, Mode::ABSOLUTE, Policy::WAIT_FOR_RUNNING, 1, "y.bin"}};
    U8 bytes[256];
    const FwSizeType modeAt = FILE_HEADER_SIZE + FILE_ROW_FIXED_SIZE + 5 + 11;
    const SeqScheduler_LoadFailure::T reasons[] = {
        SeqScheduler_LoadFailure::VERSION, SeqScheduler_LoadFailure::CHECKSUM, SeqScheduler_LoadFailure::ROW_CONTENT,
        SeqScheduler_LoadFailure::SIZE};
    for (U32 i = 0; i < 4; i++) {
        const FwSizeType size = this->buildFile(bytes, sizeof(bytes), rows, 2);
        if (i == 0) {
            bytes[0] = 9;
        } else if (i == 1) {
            bytes[modeAt] = static_cast<U8>(bytes[modeAt] ^ 0xFF);
        } else if (i == 2) {
            bytes[modeAt] = 3;
        } else {
            bytes[2] = 3;
        }
        if (i != 1) {
            rehash(bytes, size);
        }
        this->writeBytes(this->defaultFile(), bytes, size);
        this->clearHistory();
        this->cmdLoad();
        this->assertLastCmd(SeqScheduler::OPCODE_LOAD_TABLE, Fw::CmdResponse::EXECUTION_ERROR);
        ASSERT_EVENTS_TableLoadFailed_SIZE(1);
        ASSERT_EVENTS_TableLoadFailed(0, this->defaultFile(), SeqScheduler_LoadFailure(reasons[i]));
        ASSERT_EQ(this->component.m_loadState, loadState);  // SDD 5.3: unchanged by a failed load command
        ASSERT_EQ(this->state(0), State::EXECUTING);
        ASSERT_EQ(this->component.m_due.getSize(), 1U);
        ASSERT_STREQ(this->component.m_table[0].get_row().get_fileName().toChar(), "a.bin");
        ASSERT_STREQ(this->component.m_table[1].get_row().get_fileName().toChar(), "b.bin");
        ASSERT_STREQ(this->component.m_table[2].get_row().get_fileName().toChar(), "c.bin");
    }
    this->done();
    this->tick();
    this->assertRun(0, 1, "b.bin");
}

void SeqSchedulerTester::SetRowAfterFailedLoad() {
    // REQ-SeqScheduler-003: after a failed start-up load a row set by command is PENDING and runs
    const U8 bad[] = {9, 0, 0, 0, 0, 0, 0};
    this->writeBytes(this->defaultFile(), bad, sizeof(bad));
    this->tick();
    ASSERT_EVENTS_TableLoadFailed_SIZE(1);
    this->absRow(0, 2, "a.bin");
    ASSERT_EQ(this->state(0), State::PENDING);
    this->cmdSave();
    ASSERT_EVENTS_TableSaved_SIZE(1);
    this->tick(2);
    this->assertRun(0, 0, "a.bin");
}

void SeqSchedulerTester::RowFields() {
    // REQ-SeqScheduler-002, 004: each field is read from the file and governs the row
    const FileRow rows[] = {
        {TimeBase::TB_SC_TIME, 123, 456, Mode::ABSOLUTE, Policy::CANCEL_RUNNING, 1, "one.bin"},
        {TimeBase::TB_NONE, 7, 0, Mode::START_RELATIVE, Policy::SKIP_WHEN_RUNNING, 0, "two.bin"},
        {TimeBase::TB_PROC_TIME, 9, 1, Mode::TIME_BASE_RELATIVE, Policy::WAIT_FOR_RUNNING, 1, "three.bin"}};
    this->writeFile(this->defaultFile(), rows, 3);
    this->cmdLoad();
    ASSERT_EVENTS_TableLoaded_SIZE(1);
    ASSERT_EVENTS_TableLoaded(0, this->defaultFile(), 3);
    for (FwSizeType i = 0; i < 3; i++) {
        const SeqScheduler_Row& row = this->component.m_table[i].get_row();
        ASSERT_EQ(row.get_time().get_timeBase(), rows[i].base);
        ASSERT_EQ(row.get_time().get_seconds(), rows[i].seconds);
        ASSERT_EQ(row.get_time().get_useconds(), rows[i].useconds);
        ASSERT_EQ(static_cast<U8>(row.get_mode()), rows[i].mode);
        ASSERT_EQ(static_cast<U8>(row.get_busyPolicy()), rows[i].policy);
        ASSERT_EQ(row.get_enabled() == Fw::Enabled::ENABLED, rows[i].enabled == 1);
        ASSERT_STREQ(row.get_fileName().toChar(), rows[i].fileName);
        ASSERT_EQ(this->component.m_table[i].get_state(), State::PENDING);
    }
    // Rows beyond the file are empty
    ASSERT_EQ(this->component.m_table[3].get_row().get_fileName().length(), 0U);
}

void SeqSchedulerTester::Configure() {
    // REQ-SeqScheduler-004: the table has the configured row count; the memory is returned by cleanup
    ASSERT_EQ(this->component.m_rows, this->m_rows);
    ASSERT_EQ(this->component.m_due.getCapacity(), this->m_rows);
    ASSERT_NE(this->component.m_memory, nullptr);
    SeqSchedulerTester big(300);
    ASSERT_EQ(big.component.m_rows, 300U);
    big.startEmpty();
    big.absRow(299, 1, "last.bin");
    big.tick();
    big.assertRun(0, 299, "last.bin");
    big.component.cleanup();
    ASSERT_EQ(big.component.m_memory, nullptr);
    big.component.cleanup();  // a second cleanup does nothing
    // The limits of the row count: 1 and 65535 are taken
    SeqSchedulerTester one(1);
    ASSERT_EQ(one.component.m_rows, 1U);
    one.startEmpty();
    one.absRow(0, 1, "only.bin");
    one.tick();
    one.assertRun(0, 0, "only.bin");
    SeqSchedulerTester most(65535);
    ASSERT_EQ(most.component.m_rows, 65535U);
    ASSERT_EQ(most.component.m_due.getCapacity(), 65535U);
    // One past each limit, and a tick period of zero, assert
    big.m_defaultFile = "table.tbl";
    ASSERT_DEATH(big.component.configure(big.m_defaultFile, 0, TICK_USEC, big.m_allocator, 0), "Assert");
    ASSERT_DEATH(big.component.configure(big.m_defaultFile, 65536, TICK_USEC, big.m_allocator, 0), "Assert");
    ASSERT_DEATH(big.component.configure(big.m_defaultFile, 8, 0, big.m_allocator, 0), "Assert");
    const Fw::String noName("");
    ASSERT_DEATH(big.component.configure(noName, 8, TICK_USEC, big.m_allocator, 0), "Assert");
    // A second configure without cleanup asserts
    ASSERT_DEATH(this->component.configure(this->m_defaultFile, 8, TICK_USEC, this->m_allocator, 0), "Assert");
}

void SeqSchedulerTester::DefaultTableFile() {
    // REQ-SeqScheduler-001: the configured name is used when TABLE_FILE is not set or is empty
    const FileRow rows[] = {
        {TimeBase::TB_WORKSTATION_TIME, T0 + 9, 0, Mode::ABSOLUTE, Policy::WAIT_FOR_RUNNING, 1, "a.bin"}};
    this->writeFile(this->defaultFile(), rows, 1);
    this->paramSet_TABLE_FILE(Fw::String(""), Fw::ParamValid::VALID);
    this->paramSend_TABLE_FILE(0, 0);
    this->tick();
    ASSERT_EVENTS_TableLoaded_SIZE(1);
    ASSERT_EVENTS_TableLoaded(0, this->defaultFile(), 1);
    SeqSchedulerTester unset;
    unset.writeFile(unset.defaultFile(), rows, 1);
    unset.tick();
    ASSERT_EQ(unset.eventHistory_TableLoaded->size(), 1U);
    ASSERT_STREQ(unset.eventHistory_TableLoaded->at(0).fileName.toChar(), unset.defaultFile());
}

void SeqSchedulerTester::ShortTableFile() {
    // REQ-SeqScheduler-051, 054: fewer rows than the table; the rest are empty and never run
    const FileRow rows[] = {
        {TimeBase::TB_WORKSTATION_TIME, T0 + 1, 0, Mode::ABSOLUTE, Policy::WAIT_FOR_RUNNING, 1, "a.bin"}};
    this->writeFile(this->defaultFile(), rows, 1);
    this->tick();
    ASSERT_EVENTS_TableLoaded(0, this->defaultFile(), 1);
    ASSERT_EVENTS_TableFileRowsDropped_SIZE(0);
    for (FwSizeType i = 1; i < this->m_rows; i++) {
        ASSERT_EQ(this->component.m_table[i].get_row().get_fileName().length(), 0U);
        ASSERT_EQ(this->component.m_table[i].get_row().get_enabled(), Fw::Enabled::DISABLED);
    }
    this->tick(5);
    ASSERT_from_seqRunOut_SIZE(1);
    ASSERT_EVENTS_RowSkippedDisabled_SIZE(0);
    ASSERT_TLM_RowsPending(this->tlmHistory_RowsPending->size() - 1, 0);
    // A file of every row loads
    FileRow all[8];
    ASSERT_EQ(this->m_rows, 8U);
    for (U32 i = 0; i < 8; i++) {
        all[i] = {TimeBase::TB_WORKSTATION_TIME, T0 + 500 + i, 0, Mode::ABSOLUTE, Policy::WAIT_FOR_RUNNING, 1, "f.bin"};
    }
    this->writeFile(this->defaultFile(), all, 8);
    this->clearHistory();
    this->cmdLoad();
    ASSERT_EVENTS_TableLoaded(0, this->defaultFile(), 8);
    ASSERT_EVENTS_TableFileRowsDropped_SIZE(0);
    ASSERT_STREQ(this->component.m_table[7].get_row().get_fileName().toChar(), "f.bin");
    // A file of zero rows replaces the filled table with an empty one
    this->writeFile(this->defaultFile(), nullptr, 0);
    this->clearHistory();
    this->cmdLoad();
    this->assertLastCmd(SeqScheduler::OPCODE_LOAD_TABLE, Fw::CmdResponse::OK);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_TableLoaded(0, this->defaultFile(), 0);
    for (FwSizeType i = 0; i < this->m_rows; i++) {
        ASSERT_EQ(this->component.m_table[i].get_row().get_fileName().length(), 0U);
        ASSERT_EQ(this->component.m_table[i].get_row().get_enabled(), Fw::Enabled::DISABLED);
    }
    for (U32 i = 0; i < 12; i++) {
        this->clearHistory();
        this->tick(50);
        ASSERT_from_seqRunOut_SIZE(0);
    }
    // REQ-SeqScheduler-003: a file of zero bytes is not a table file; the table is unchanged
    this->absRow(0, 5000, "keep.bin");
    const U8 none = 0;
    this->writeBytes(this->defaultFile(), &none, 0);
    this->clearHistory();
    this->cmdLoad();
    this->assertLastCmd(SeqScheduler::OPCODE_LOAD_TABLE, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_TableLoadFailed(0, this->defaultFile(), SeqScheduler_LoadFailure::SIZE);
    ASSERT_STREQ(this->component.m_table[0].get_row().get_fileName().toChar(), "keep.bin");
    // At the start-up load it is a failed load, not a missing file
    SeqSchedulerTester start;
    start.writeBytes(start.defaultFile(), &none, 0);
    start.tick();
    ASSERT_EQ(start.eventHistory_TableLoadFailed->size(), 1U);
    ASSERT_EQ(start.eventHistory_TableLoadFailed->at(0).reason, SeqScheduler_LoadFailure::SIZE);
    ASSERT_EQ(start.eventHistory_TableFileMissing->size(), 0U);
}

void SeqSchedulerTester::LongTableFile() {
    // REQ-SeqScheduler-052: more rows than the table loads the rows that fit, with WARNING_LO
    FileRow rows[10];
    for (U32 i = 0; i < 10; i++) {
        rows[i] = {
            TimeBase::TB_WORKSTATION_TIME, T0 + 100 + i, 0, Mode::ABSOLUTE, Policy::WAIT_FOR_RUNNING, 1, "a.bin"};
    }
    this->writeFile(this->defaultFile(), rows, 10);
    this->tick();
    ASSERT_EVENTS_TableLoaded_SIZE(1);
    ASSERT_EVENTS_TableLoaded(0, this->defaultFile(), this->m_rows);
    ASSERT_EVENTS_TableFileRowsDropped_SIZE(1);
    ASSERT_EVENTS_TableFileRowsDropped(0, this->defaultFile(), 10, this->m_rows);
    ASSERT_EQ(this->component.m_table[this->m_rows - 1].get_row().get_time().get_seconds(), T0 + 100 + 7);
    // REQ-SeqScheduler-071: an unknown mode in a row beyond the table fails the load
    rows[9].mode = 3;
    SeqSchedulerTester bad;
    bad.writeFile(bad.defaultFile(), rows, 10);
    bad.tick();
    ASSERT_EQ(bad.eventHistory_TableLoaded->size(), 0U);
    ASSERT_EQ(bad.eventHistory_TableFileRowsDropped->size(), 0U);
    ASSERT_EQ(bad.eventHistory_TableLoadFailed->size(), 1U);
    ASSERT_EQ(bad.eventHistory_TableLoadFailed->at(0).reason, SeqScheduler_LoadFailure::ROW_CONTENT);
    ASSERT_EQ(bad.component.m_table[0].get_row().get_fileName().length(), 0U);
}

void SeqSchedulerTester::rehash(U8* bytes, FwSizeType size) {
    FW_ASSERT(size >= HASH_DIGEST_LENGTH);
    Utils::HashBuffer digest;
    Utils::Hash::hash(bytes, size - HASH_DIGEST_LENGTH, digest);
    (void)memcpy(&bytes[size - HASH_DIGEST_LENGTH], digest.getBuffAddr(), HASH_DIGEST_LENGTH);
}

FwSizeType SeqSchedulerTester::badFile(FwSizeType index,
                                       U8* bytes,
                                       FwSizeType capacity,
                                       const char* seqName,
                                       SeqScheduler_LoadFailure::T& reason) {
    FileRow row = {TimeBase::TB_WORKSTATION_TIME, T0 + 1, 0, Mode::ABSOLUTE, Policy::WAIT_FOR_RUNNING, 1, seqName};
    const FwSizeType nameAt = FILE_HEADER_SIZE + FILE_NAME_AT;
    static char longName[FileNameStringSize + 2];
    (void)memset(longName, 'x', FileNameStringSize + 1);
    longName[FileNameStringSize + 1] = 0;
    FwSizeType size = 0;
    reason = SeqScheduler_LoadFailure::ROW_CONTENT;
    switch (index) {
        case 0:  // shorter than header and checksum by one byte
            size = this->buildFile(bytes, capacity, nullptr, 0) - 1;
            reason = SeqScheduler_LoadFailure::SIZE;
            break;
        case 1:  // a file of zero bytes
            reason = SeqScheduler_LoadFailure::SIZE;
            break;
        case 2:  // cut by one byte after it was written
            size = this->buildFile(bytes, capacity, &row, 1) - 1;
            reason = SeqScheduler_LoadFailure::CHECKSUM;
            break;
        case 3:  // a byte appended after it was written
            size = this->buildFile(bytes, capacity, &row, 1) + 1;
            FW_ASSERT(size <= capacity);
            bytes[size - 1] = 0;
            reason = SeqScheduler_LoadFailure::CHECKSUM;
            break;
        case 4:  // a row byte changed after it was written
            size = this->buildFile(bytes, capacity, &row, 1);
            bytes[FILE_HEADER_SIZE + 5] = static_cast<U8>(~bytes[FILE_HEADER_SIZE + 5]);
            reason = SeqScheduler_LoadFailure::CHECKSUM;
            break;
        case 5:  // the version byte changed after it was written
            size = this->buildFile(bytes, capacity, &row, 1);
            bytes[0] = 1;
            reason = SeqScheduler_LoadFailure::CHECKSUM;
            break;
        case 6:  // another version, with its checksum
            size = this->buildFile(bytes, capacity, &row, 1);
            bytes[0] = 3;
            rehash(bytes, size);
            reason = SeqScheduler_LoadFailure::VERSION;
            break;
        case 7:  // one row fewer than the header counts
            size = this->buildFile(bytes, capacity, &row, 1);
            bytes[2] = 2;
            rehash(bytes, size);
            reason = SeqScheduler_LoadFailure::SIZE;
            break;
        case 8:  // one byte between the last row and the checksum
            size = this->buildFile(bytes, capacity, &row, 1) + 1;
            FW_ASSERT(size <= capacity);
            bytes[size - HASH_DIGEST_LENGTH - 1] = 0;
            rehash(bytes, size);
            reason = SeqScheduler_LoadFailure::SIZE;
            break;
        case 9:  // mode one above its last member
            row.mode = 3;
            size = this->buildFile(bytes, capacity, &row, 1);
            break;
        case 10:  // busy policy one above its last member
            row.policy = 3;
            size = this->buildFile(bytes, capacity, &row, 1);
            break;
        case 11:  // an enabled byte one above the last member of Fw.Enabled
            row.enabledByte = 0x02;
            size = this->buildFile(bytes, capacity, &row, 1);
            break;
        case 12:  // microseconds of a second or more
            row.useconds = 1000000;
            size = this->buildFile(bytes, capacity, &row, 1);
            break;
        case 13:  // a time base that is no member of TimeBase
            row.base = static_cast<TimeBase::T>(4);
            size = this->buildFile(bytes, capacity, &row, 1);
            break;
        case 14:  // enabled with an empty name
            row.fileName = "";
            size = this->buildFile(bytes, capacity, &row, 1);
            break;
        case 15:  // a name one character longer than a row holds, its characters present
            row.fileName = longName;
            size = this->buildFile(bytes, capacity, &row, 1);
            break;
        case 16:  // a name length greater than the bytes left
            row.lengthField = 1000;
            size = this->buildFile(bytes, capacity, &row, 1);
            break;
        case 17:  // a NUL character inside the name
            size = this->buildFile(bytes, capacity, &row, 1);
            bytes[nameAt + 1] = 0;
            rehash(bytes, size);
            break;
        case 18:  // a last row ending past the start of the checksum
            row.lengthField = static_cast<I64>(strlen(seqName)) + 3;
            size = this->buildFile(bytes, capacity, &row, 1);
            break;
        case 19:  // the enabled byte a bool writes for true
            row.enabledByte = 0xFF;
            size = this->buildFile(bytes, capacity, &row, 1);
            break;
        default:
            FW_ASSERT(0, static_cast<FwAssertArgType>(index));
            break;
    }
    return size;
}

void SeqSchedulerTester::LoadFailures() {
    // REQ-SeqScheduler-003, 071: each load-failure reason warns once; at start-up the table is left empty
    static U8 bytes[4096];
    for (FwSizeType c = 0; c < BAD_FILE_COUNT; c++) {
        SeqSchedulerTester t;
        SeqScheduler_LoadFailure::T reason = SeqScheduler_LoadFailure::OPEN;
        const FwSizeType size = t.badFile(c, bytes, sizeof(bytes), "a.bin", reason);
        t.writeBytes(t.defaultFile(), bytes, size);
        t.tick();
        ASSERT_EQ(t.eventHistory_TableLoadFailed->size(), 1U) << "case " << c;
        ASSERT_EQ(t.eventHistory_TableLoadFailed->at(0).reason, SeqScheduler_LoadFailure(reason)) << "case " << c;
        ASSERT_EQ(t.eventHistory_TableLoaded->size(), 0U);
        ASSERT_EQ(t.component.m_table[0].get_row().get_fileName().length(), 0U) << "case " << c;
        t.tick(3);
        ASSERT_EQ(t.eventHistory_TableLoadFailed->size(), 1U);
        ASSERT_EQ(t.fromPortHistory_seqRunOut->size(), 0U);
        ASSERT_EQ(t.tlmHistory_TableLoaded->at(t.tlmHistory_TableLoaded->size() - 1).arg, false);
    }
    // A file that cannot be opened: the name is a directory
    {
        SeqSchedulerTester t;
        t.paramSet_TABLE_FILE(Fw::String("."), Fw::ParamValid::VALID);
        t.paramSend_TABLE_FILE(0, 0);
        t.tick();
        ASSERT_EQ(t.eventHistory_TableLoadFailed->size(), 1U);
        ASSERT_EQ(t.eventHistory_TableFileMissing->size(), 0U);
    }
}

void SeqSchedulerTester::TableFileForm() {
    // REQ-SeqScheduler-070, 032, 023: the file is the generated serialized form of the header and the rows
    static U8 want[2048];
    static U8 got[2048];
    char longName[FileNameStringSize + 1];
    (void)memset(longName, 'n', FileNameStringSize);
    longName[FileNameStringSize] = 0;
    this->startEmpty();
    this->absRow(0, 1, "a.bin");
    this->cmdSetRow(2, Mode::TIME_BASE_RELATIVE, 500, "c.bin", Policy::SKIP_WHEN_RUNNING, 7, TimeBase::TB_SC_TIME);
    // A command argument is shorter than a row's name: the longest name is set in the table
    this->component.m_table[2].get_row().set_fileName(Fw::FileNameString(longName));
    this->tick();
    this->done();
    ASSERT_EQ(this->state(0), State::EXECUTED);  // a state other than PENDING, which the file does not hold
    this->cmdSave();
    ASSERT_EVENTS_TableSaved_SIZE(1);
    ASSERT_EVENTS_TableSaved(0, this->defaultFile(), 3);
    // The same content through the generated serializers
    Fw::ExternalSerializeBuffer buffer(want, sizeof(want));
    const SeqScheduler_TableFileHeader header(2, 3);
    ASSERT_EQ(header.serializeTo(buffer), Fw::FW_SERIALIZE_OK);
    ASSERT_EQ(buffer.getSize(), 3U);
    const FwSizeType names[] = {5, 0, FileNameStringSize};
    for (FwSizeType i = 0; i < 3; i++) {
        const FwSizeType before = buffer.getSize();
        ASSERT_EQ(this->component.m_table[i].get_row().serializeTo(buffer), Fw::FW_SERIALIZE_OK);
        ASSERT_EQ(buffer.getSize() - before, 22 + names[i]) << "row " << i;  // a row is 22 bytes and its name
    }
    FwSizeType size = buffer.getSize();
    ASSERT_EQ(size, 3U + 27U + 22U + 22U + FileNameStringSize);
    size += HASH_DIGEST_LENGTH;
    rehash(want, size);
    ASSERT_EQ(this->readBytes(this->defaultFile(), got, sizeof(got)), size);
    ASSERT_EQ(memcmp(want, got, size), 0);
    // The name of FileNameStringSize characters is held whole, with its length before it and no terminator
    const FwSizeType longAt = 3 + 27 + 22 + FILE_NAME_AT;
    ASSERT_EQ(got[longAt - 1], FileNameStringSize);
    ASSERT_EQ(memcmp(&got[longAt], longName, FileNameStringSize), 0);
    ASSERT_EQ(got[longAt + FileNameStringSize], Policy::SKIP_WHEN_RUNNING);
    // A file written by the test with the same serializers loads the same table
    SeqSchedulerTester other;
    other.writeBytes(other.defaultFile(), want, size);
    other.tick();
    ASSERT_EQ(other.eventHistory_TableLoaded->size(), 1U);
    for (FwSizeType i = 0; i < this->m_rows; i++) {
        ASSERT_EQ(other.component.m_table[i].get_row(), this->component.m_table[i].get_row()) << "row " << i;
        ASSERT_EQ(other.component.m_table[i].get_state(), State::PENDING) << "row " << i;
    }
}

void SeqSchedulerTester::LoadBadRowBytes() {
    // REQ-SeqScheduler-071, 003, 065: with a valid checksum, row bytes the deserializers refuse fail the load and
    // the validation, and the table is unchanged
    static U8 bytes[4096];
    const char seq[] = "seqsched_ut_bad_row.bin";
    const char name[] = "seqsched_ut_bad_row.tbl";
    this->makeSeqFile(seq);
    this->startEmpty();
    this->absRow(0, 500, "keep.bin");
    const SeqScheduler_RowStatus kept = this->component.m_table[0];
    FwSizeType checked = 0;
    for (FwSizeType c = 0; c < BAD_FILE_COUNT; c++) {
        SeqScheduler_LoadFailure::T reason = SeqScheduler_LoadFailure::OPEN;
        const FwSizeType size = this->badFile(c, bytes, sizeof(bytes), seq, reason);
        if ((reason != SeqScheduler_LoadFailure::ROW_CONTENT) || (c == 12) || (c == 14)) {
            continue;  // not a fault of the serialized bytes
        }
        checked++;
        this->writeBytes(this->defaultFile(), bytes, size);
        this->writeBytes(name, bytes, size);
        this->clearHistory();
        this->cmdLoad();
        this->assertLastCmd(SeqScheduler::OPCODE_LOAD_TABLE, Fw::CmdResponse::EXECUTION_ERROR);
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_TableLoadFailed(0, this->defaultFile(), SeqScheduler_LoadFailure::ROW_CONTENT);
        this->cmdValidate(name);
        this->assertLastCmd(SeqScheduler::OPCODE_VALIDATE_TABLE, Fw::CmdResponse::EXECUTION_ERROR);
        ASSERT_EVENTS_SIZE(2);
        ASSERT_EVENTS_TableValidationFailed(0, name, SeqScheduler_LoadFailure::ROW_CONTENT);
        ASSERT_EQ(this->component.m_table[0], kept) << "case " << c;
        ASSERT_EQ(this->component.m_table[1].get_row().get_fileName().length(), 0U) << "case " << c;
    }
    ASSERT_EQ(checked, 9U);
    // The same row with the fault removed loads and validates
    const FileRow good = {TimeBase::TB_WORKSTATION_TIME, T0 + 1, 0, Mode::ABSOLUTE, Policy::WAIT_FOR_RUNNING, 1, seq};
    this->writeFile(this->defaultFile(), &good, 1);
    this->clearHistory();
    this->cmdValidate();
    this->assertLastCmd(SeqScheduler::OPCODE_VALIDATE_TABLE, Fw::CmdResponse::OK);
    this->cmdLoad();
    this->assertLastCmd(SeqScheduler::OPCODE_LOAD_TABLE, Fw::CmdResponse::OK);
    ASSERT_STREQ(this->component.m_table[0].get_row().get_fileName().toChar(), seq);
    this->removeFile(name);
    this->removeFile(seq);
}

void SeqSchedulerTester::LoadRowsNotEndingAtChecksum() {
    // REQ-SeqScheduler-003, 065: SIZE and CHECKSUM of a file whose length and rows disagree
    static U8 bytes[4096];
    const char seq[] = "seqsched_ut_end.bin";
    const char name[] = "seqsched_ut_end.tbl";
    this->makeSeqFile(seq);
    this->startEmpty();
    const FwSizeType cases[] = {7, 8, 0, 2, 3};
    for (FwSizeType i = 0; i < FW_NUM_ARRAY_ELEMENTS(cases); i++) {
        SeqScheduler_LoadFailure::T reason = SeqScheduler_LoadFailure::OPEN;
        const FwSizeType size = this->badFile(cases[i], bytes, sizeof(bytes), seq, reason);
        ASSERT_EQ(reason, (i < 3) ? SeqScheduler_LoadFailure::SIZE : SeqScheduler_LoadFailure::CHECKSUM);
        this->writeBytes(this->defaultFile(), bytes, size);
        this->writeBytes(name, bytes, size);
        this->clearHistory();
        this->cmdLoad();
        this->assertLastCmd(SeqScheduler::OPCODE_LOAD_TABLE, Fw::CmdResponse::EXECUTION_ERROR);
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_TableLoadFailed(0, this->defaultFile(), SeqScheduler_LoadFailure(reason));
        this->cmdValidate(name);
        this->assertLastCmd(SeqScheduler::OPCODE_VALIDATE_TABLE, Fw::CmdResponse::EXECUTION_ERROR);
        ASSERT_EVENTS_SIZE(2);
        ASSERT_EVENTS_TableValidationFailed(0, name, SeqScheduler_LoadFailure(reason));
    }
    // A last row whose name takes its own last two bytes, and whose busy policy and enabled value would then be the
    // first two bytes of the checksum: the time is searched until those two bytes are a valid policy and a valid
    // enabled value
    FileRow row = {TimeBase::TB_WORKSTATION_TIME, T0 + 1, 0, Mode::ABSOLUTE, 'A', 0, "ab"};
    row.enabledByte = 'B';
    row.lengthField = 4;
    FwSizeType size = 0;
    bool found = false;
    for (U32 tries = 0; (tries < 1000000) && !found; tries++) {
        row.seconds = T0 + 1 + tries;
        size = buildFile(bytes, sizeof(bytes), &row, 1);
        const U8 policy = bytes[size - HASH_DIGEST_LENGTH];
        const U8 enabled = bytes[size - HASH_DIGEST_LENGTH + 1];
        found = (policy <= Policy::SKIP_WHEN_RUNNING) && (enabled <= 0x01);
    }
    ASSERT_TRUE(found);
    this->writeBytes(this->defaultFile(), bytes, size);
    this->clearHistory();
    this->cmdLoad();
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_TableLoadFailed(0, this->defaultFile(), SeqScheduler_LoadFailure::ROW_CONTENT);
    this->removeFile(name);
    this->removeFile(seq);
}

void SeqSchedulerTester::LoadOldVersionFile() {
    // REQ-SeqScheduler-003: a file of another version is not loaded
    static U8 bytes[4096];
    this->startEmpty();
    // The earlier format: version 1, one row of 255 bytes with a padded name
    const FwSizeType oldSize = 3 + 255 + HASH_DIGEST_LENGTH;
    (void)memset(bytes, 0, oldSize);
    bytes[0] = 1;
    bytes[2] = 1;
    bytes[3 + 1] = static_cast<U8>(TimeBase::TB_WORKSTATION_TIME);
    bytes[3 + 13] = 1;
    (void)memcpy(&bytes[3 + 14], "a.bin", 5);
    rehash(bytes, oldSize);
    this->writeBytes(this->defaultFile(), bytes, oldSize);
    this->cmdLoad();
    ASSERT_EVENTS_TableLoadFailed_SIZE(1);
    ASSERT_EVENTS_TableLoadFailed(0, this->defaultFile(), SeqScheduler_LoadFailure::VERSION);
    const FwSizeType cases[] = {6, 5};
    const SeqScheduler_LoadFailure::T reasons[] = {SeqScheduler_LoadFailure::VERSION,
                                                   SeqScheduler_LoadFailure::CHECKSUM};
    for (FwSizeType i = 0; i < 2; i++) {
        SeqScheduler_LoadFailure::T reason = SeqScheduler_LoadFailure::OPEN;
        const FwSizeType size = this->badFile(cases[i], bytes, sizeof(bytes), "a.bin", reason);
        this->writeBytes(this->defaultFile(), bytes, size);
        this->clearHistory();
        this->cmdLoad();
        this->assertLastCmd(SeqScheduler::OPCODE_LOAD_TABLE, Fw::CmdResponse::EXECUTION_ERROR);
        ASSERT_EVENTS_TableLoadFailed_SIZE(1);
        ASSERT_EVENTS_TableLoadFailed(0, this->defaultFile(), SeqScheduler_LoadFailure(reasons[i]));
    }
    ASSERT_EQ(this->component.m_table[0].get_row().get_fileName().length(), 0U);
}

void SeqSchedulerTester::CommandedLoad() {
    // REQ-SeqScheduler-005: a load command replaces the table, discarding unsaved edits
    const FileRow rows[] = {
        {TimeBase::TB_WORKSTATION_TIME, T0 + 50, 0, Mode::ABSOLUTE, Policy::WAIT_FOR_RUNNING, 0, "file.bin"}};
    this->startEmpty();
    this->absRow(0, 60, "edit0.bin");
    this->absRow(3, 60, "edit3.bin");
    this->writeFile(this->defaultFile(), rows, 1);
    this->cmdLoad();
    this->assertLastCmd(SeqScheduler::OPCODE_LOAD_TABLE, Fw::CmdResponse::OK);
    ASSERT_EVENTS_TableLoaded_SIZE(1);
    ASSERT_STREQ(this->component.m_table[0].get_row().get_fileName().toChar(), "file.bin");
    ASSERT_EQ(this->component.m_table[0].get_row().get_enabled(), Fw::Enabled::DISABLED);
    ASSERT_EQ(this->component.m_table[3].get_row().get_fileName().length(), 0U);
}

void SeqSchedulerTester::LoadKeepsOrigins() {
    // REQ-SeqScheduler-008, 011: a load re-evaluates relative rows from the unchanged origin ticks
    const FileRow rows[] = {
        {TimeBase::TB_NONE, 6, 0, Mode::START_RELATIVE, Policy::WAIT_FOR_RUNNING, 1, "s.bin"},
        {TimeBase::TB_WORKSTATION_TIME, 8, 0, Mode::TIME_BASE_RELATIVE, Policy::WAIT_FOR_RUNNING, 1, "b.bin"}};
    this->startEmpty();
    this->tick(3);
    this->writeFile(this->defaultFile(), rows, 2);
    this->cmdLoad();
    this->tick(2);
    ASSERT_from_seqRunOut_SIZE(0);
    this->tick();  // tick 7 = tick 1 + 6
    this->assertRun(0, 0, "s.bin");
    this->done();
    this->tick(2);  // tick 9 = tick 1 + 8
    this->assertRun(1, 1, "b.bin");
}

void SeqSchedulerTester::SaveTable() {
    // REQ-SeqScheduler-031, 032: edits reach the file only on save; no row state; ends at the last used row
    this->startEmpty();
    this->absRow(0, 1, "a.bin");
    this->cmdSetRow(2, Mode::START_RELATIVE, 500, "c.bin", Policy::SKIP_WHEN_RUNNING, 7);
    ASSERT_FALSE(Os::FileSystem::exists(this->defaultFile()));
    this->tick();
    this->done();
    ASSERT_EQ(this->state(0), State::EXECUTED);
    this->cmdEnabled(false);
    this->cmdSave();
    this->assertLastCmd(SeqScheduler::OPCODE_SAVE_TABLE, Fw::CmdResponse::OK);
    ASSERT_EVENTS_TableSaved_SIZE(1);
    ASSERT_EVENTS_TableSaved(0, this->defaultFile(), 3);
    // The file equals the bytes this test builds from the same rows: layout, row count and checksum
    const FileRow expected[] = {
        {TimeBase::TB_WORKSTATION_TIME, T0 + 1, 0, Mode::ABSOLUTE, Policy::WAIT_FOR_RUNNING, 1, "a.bin"},
        {TimeBase::TB_NONE, 0, 0, Mode::ABSOLUTE, Policy::WAIT_FOR_RUNNING, 0, ""},
        {TimeBase::TB_WORKSTATION_TIME, 500, 7, Mode::START_RELATIVE, Policy::SKIP_WHEN_RUNNING, 1, "c.bin"}};
    static U8 want[4096];
    static U8 got[4096];
    const FwSizeType size = this->buildFile(want, sizeof(want), expected, 3);
    FwSizeType fileSize = 0;
    ASSERT_EQ(Os::FileSystem::getFileSize(this->defaultFile(), fileSize), Os::FileSystem::OP_OK);
    ASSERT_EQ(fileSize, size);
    Os::File file;
    ASSERT_EQ(file.open(this->defaultFile(), Os::File::OPEN_READ), Os::File::OP_OK);
    FwSizeType read = size;
    ASSERT_EQ(file.read(got, read), Os::File::OP_OK);
    file.close();
    ASSERT_EQ(memcmp(want, got, size), 0);
    // The component enable is not saved: a fresh instance starts enabled
    ASSERT_EQ(SeqSchedulerTester().component.m_enabled, Fw::Enabled::ENABLED);
}

void SeqSchedulerTester::SaveFailures() {
    // REQ-SeqScheduler-033: a save that cannot write warns and leaves the file as it was
    this->startEmpty();
    this->absRow(0, 50, "a.bin");
    this->paramSet_TABLE_FILE(Fw::String("no_such_dir_seqsched/t.tbl"), Fw::ParamValid::VALID);
    this->paramSend_TABLE_FILE(0, 0);
    this->clearHistory();
    this->cmdSave();
    this->assertLastCmd(SeqScheduler::OPCODE_SAVE_TABLE, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EVENTS_TableSaveFailed_SIZE(1);
    ASSERT_EVENTS_TableSaveFailed(0, "no_such_dir_seqsched/t.tbl", SeqScheduler_SaveFailure::OPEN);
    ASSERT_EVENTS_TableSaved_SIZE(0);
    // Rename onto a directory fails
    (void)Os::FileSystem::createDirectory("seqsched_ut_dir");
    this->paramSet_TABLE_FILE(Fw::String("seqsched_ut_dir"), Fw::ParamValid::VALID);
    this->paramSend_TABLE_FILE(0, 0);
    this->cmdSave();
    ASSERT_EVENTS_TableSaveFailed_SIZE(2);
    ASSERT_EVENTS_TableSaveFailed(1, "seqsched_ut_dir", SeqScheduler_SaveFailure::RENAME);
    ASSERT_FALSE(Os::FileSystem::exists("seqsched_ut_dir.tmp"));  // removed by the failed save
    (void)Os::FileSystem::removeDirectory("seqsched_ut_dir");
}

#define ASSERT_LAST_TLM(NAME, VALUE)                \
    ASSERT_GT(this->tlmHistory_##NAME->size(), 0U); \
    ASSERT_EQ(this->tlmHistory_##NAME->at(this->tlmHistory_##NAME->size() - 1).arg, VALUE)

void SeqSchedulerTester::TimeBaseRecordFull() {
    // REQ-SeqScheduler-009: a base beyond SeqSchedulerTimeBases warns and its rows stay PENDING
    this->startEmpty();  // records TB_WORKSTATION_TIME
    this->cmdSetRow(0, Mode::TIME_BASE_RELATIVE, 0, "a.bin", Policy::WAIT_FOR_RUNNING, 0, TimeBase::TB_DONT_CARE);
    this->cmdRowEnabled(0, true);
    const TimeBase::T fill[] = {TimeBase::TB_PROC_TIME, TimeBase::TB_SC_TIME, TimeBase::TB_NONE};
    ASSERT_EQ(FW_NUM_ARRAY_ELEMENTS(fill) + 1, static_cast<FwSizeType>(SeqSchedulerTimeBases));
    for (FwSizeType i = 0; i < FW_NUM_ARRAY_ELEMENTS(fill); i++) {
        this->setTime(this->m_seconds, 0, fill[i]);
        this->tick();
    }
    ASSERT_EVENTS_TimeBaseNotRecorded_SIZE(0);
    this->setTime(this->m_seconds, 0, TimeBase::TB_DONT_CARE);
    this->tick(3);
    ASSERT_EVENTS_TimeBaseNotRecorded_SIZE(1);  // once while the base stays
    ASSERT_EVENTS_TimeBaseNotRecorded(0, TimeBase::TB_DONT_CARE);
    this->setTime(this->m_seconds, 0, TimeBase::TB_SC_TIME);
    this->tick();
    this->setTime(this->m_seconds, 0, TimeBase::TB_DONT_CARE);
    this->tick();
    ASSERT_EVENTS_TimeBaseNotRecorded_SIZE(1);  // not again: it is still the last base that found the record full
    ASSERT_from_seqRunOut_SIZE(0);
    ASSERT_EQ(this->state(0), State::PENDING);
    Fw::Time timeDue;
    Fw::String name;
    ASSERT_FALSE(this->query(0, timeDue, name));
}

void SeqSchedulerTester::TimeBaseWarningThrottle() {
    // REQ-SeqScheduler-009: TimeBaseNotRecorded is throttled at 8 until a successful load clears the throttle
    this->startEmpty();  // records TB_WORKSTATION_TIME
    const TimeBase::T bases[] = {TimeBase::TB_PROC_TIME, TimeBase::TB_SC_TIME, TimeBase::TB_NONE};
    for (FwSizeType i = 0; i < FW_NUM_ARRAY_ELEMENTS(bases); i++) {
        this->setTime(this->m_seconds, 0, bases[i]);
        this->tick();
    }
    ASSERT_EQ(this->component.m_baseCount, static_cast<FwSizeType>(SeqSchedulerTimeBases));
    // White box: the default TimeBase enumeration leaves one base unrecorded, so three entries are overwritten
    for (FwSizeType i = 1; i < this->component.m_baseCount; i++) {
        this->component.m_bases[i].base = TimeBase::TB_WORKSTATION_TIME;
    }
    this->clearHistory();
    for (U32 i = 0; i < 12; i++) {
        this->setTime(this->m_seconds, 0, bases[i % FW_NUM_ARRAY_ELEMENTS(bases)]);
        this->tick();
    }
    ASSERT_EVENTS_TimeBaseNotRecorded_SIZE(8);
    const FileRow rows[] = {{TimeBase::TB_SC_TIME, 123, 0, Mode::ABSOLUTE, Policy::WAIT_FOR_RUNNING, 0, "one.bin"}};
    this->writeFile(this->defaultFile(), rows, 1);
    this->cmdLoad();
    ASSERT_EVENTS_TableLoaded_SIZE(1);
    for (U32 i = 0; i < 3; i++) {
        this->setTime(this->m_seconds, 0, bases[i % FW_NUM_ARRAY_ELEMENTS(bases)]);
        this->tick();
    }
    ASSERT_EVENTS_TimeBaseNotRecorded_SIZE(11);
}

void SeqSchedulerTester::WaitEndedRejudged() {
    // REQ-SeqScheduler-021, 013: a waiting row returned to PENDING by a load is judged again
    this->startEmpty();
    this->absRow(0, 1, "a.bin");
    this->absRow(1, 2, "b.bin");
    this->absRow(2, 6, "c.bin");
    this->cmdSave();
    this->tick(6);
    ASSERT_EQ(this->component.m_due.getSize(), 2U);
    this->cmdLoad();
    ASSERT_EQ(this->component.m_due.getSize(), 0U);
    ASSERT_EQ(this->state(1), State::PENDING);
    this->clearHistory();
    this->tick();
    ASSERT_EQ(this->state(0), State::SKIPPED);
    ASSERT_EQ(this->state(1), State::SKIPPED);  // late: no longer waiting
    ASSERT_EQ(this->state(2), State::PENDING);  // within tolerance: waits again
    ASSERT_EQ(this->component.m_due.getSize(), 1U);
    ASSERT_from_seqRunOut_SIZE(0);
    this->done();
    this->tick();
    this->assertRun(0, 2, "c.bin");
}

void SeqSchedulerTester::LoadedRowStates() {
    // REQ-SeqScheduler-023, 056: loaded rows start PENDING; past rows are SKIPPED with no event
    this->startEmpty();
    this->absRow(0, 1, "a.bin");
    this->absRow(1, 1, "b.bin", Policy::SKIP_WHEN_RUNNING);
    this->absRow(2, 100, "c.bin");
    this->tick();
    this->done();
    ASSERT_EQ(this->state(0), State::EXECUTED);
    ASSERT_EQ(this->state(1), State::SKIPPED);
    this->cmdSave();
    this->tick(5);
    this->cmdLoad();
    for (FwSizeType i = 0; i < 3; i++) {
        ASSERT_EQ(this->state(i), State::PENDING);
    }
    this->clearHistory();
    this->tick();
    ASSERT_EQ(this->state(0), State::SKIPPED);
    ASSERT_EQ(this->state(1), State::SKIPPED);
    ASSERT_EQ(this->state(2), State::PENDING);
    ASSERT_EVENTS_SIZE(0);
    ASSERT_from_seqRunOut_SIZE(0);
}

void SeqSchedulerTester::ReloadWithinTolerance() {
    // REQ-SeqScheduler-023, 021, 015: a load within the tolerance runs the row again
    this->startEmpty();
    this->absRow(0, 1, "a.bin", Policy::CANCEL_RUNNING);
    this->cmdSave();
    this->tick();
    this->assertRun(0, 0, "a.bin");
    this->cmdLoad();
    ASSERT_EQ(this->state(0), State::PENDING);
    this->tick();
    ASSERT_from_seqCancelOut_SIZE(1);  // it cancels its own first run
    ASSERT_EVENTS_SeqCancelled_SIZE(1);
    ASSERT_from_seqRunOut_SIZE(1);
    this->done();
    this->tick();
    ASSERT_from_seqRunOut_SIZE(2);
    this->assertRun(1, 0, "a.bin");
    // With no sequence running the row simply runs again
    SeqSchedulerTester t;
    t.startEmpty();
    t.absRow(0, 1, "a.bin");
    t.cmdSave();
    t.tick();
    t.done();
    t.cmdLoad();
    t.tick();
    ASSERT_EQ(t.fromPortHistory_seqRunOut->size(), 2U);
}

void SeqSchedulerTester::DumpTable() {
    // REQ-SeqScheduler-019, 035, 059: one record per row, in index order, with each row's state
    this->startEmpty();
    this->absRow(0, 1, "a.bin");
    this->absRow(1, 1, "b.bin", Policy::SKIP_WHEN_RUNNING);
    this->absRow(2, 2, "c.bin");
    this->absRow(3, 50, "d.bin", Policy::CANCEL_RUNNING);
    this->absRow(4, 2, "e.bin");
    this->tick();
    this->done();
    this->tick();
    this->done(Fw::CmdResponse::EXECUTION_ERROR);
    this->tick();
    this->clearHistory();
    this->cmdDump();
    this->assertLastCmd(SeqScheduler::OPCODE_DUMP_TABLE, Fw::CmdResponse::OK);
    ASSERT_EVENTS_TableDumped_SIZE(1);
    ASSERT_EVENTS_TableDumpTruncated_SIZE(0);
    ASSERT_PRODUCT_SEND_SIZE(1);
    Fw::Buffer buffer = this->productSendHistory->at(0).buffer;
    Fw::DpContainer container(this->productSendHistory->at(0).id, buffer);
    ASSERT_EQ(container.deserializeHeader(), Fw::FW_SERIALIZE_OK);
    auto reader = buffer.getDeserializer();
    ASSERT_EQ(reader.deserializeSkip(Fw::DpContainer::DATA_OFFSET), Fw::FW_SERIALIZE_OK);
    const State::T states[] = {State::EXECUTED, State::SKIPPED, State::FAILED, State::PENDING, State::EXECUTING};
    for (FwSizeType i = 0; i < this->m_rows; i++) {
        FwDpIdType id = 0;
        SeqScheduler_RowStatus row;
        ASSERT_EQ(reader.deserializeTo(id), Fw::FW_SERIALIZE_OK);
        ASSERT_EQ(id, this->component.getIdBase() + SeqScheduler::RecordId::RowRecord);
        ASSERT_EQ(reader.deserializeTo(row), Fw::FW_SERIALIZE_OK);
        ASSERT_EQ(row, this->component.m_table[i]) << "row " << i;
        if (i < FW_NUM_ARRAY_ELEMENTS(states)) {
            ASSERT_EQ(row.get_state(), states[i]) << "row " << i;
        } else {
            ASSERT_EQ(row.get_row().get_fileName().length(), 0U);
        }
    }
    ASSERT_EQ(reader.getDeserializeSizeLeft(), HASH_DIGEST_LENGTH);  // only the data hash follows
}

void SeqSchedulerTester::DumpTruncated() {
    // REQ-SeqScheduler-059: a container that fills before the last row is sent with the rows that fit
    this->startEmpty();
    this->absRow(0, 50, "a.bin");
    this->m_dpLimit = Fw::DpContainer::MIN_PACKET_SIZE + 100;
    this->cmdDump();
    this->assertLastCmd(SeqScheduler::OPCODE_DUMP_TABLE, Fw::CmdResponse::OK);
    ASSERT_EVENTS_TableDumped_SIZE(0);
    ASSERT_EVENTS_TableDumpTruncated_SIZE(1);
    ASSERT_PRODUCT_SEND_SIZE(1);
    const FwSizeType sent = this->eventHistory_TableDumpTruncated->at(0).rowsSent;
    ASSERT_GT(sent, 0U);
    ASSERT_LT(sent, this->m_rows);
    ASSERT_EQ(this->eventHistory_TableDumpTruncated->at(0).rows, this->m_rows);
    // A table larger than SeqSchedulerDpMaxBytes asks for no more than that
    SeqSchedulerTester big(300);
    big.startEmpty();
    const char longName[] = "0123456789012345678901234567890123456789012345678901234567890123456789.bin";
    for (FwSizeType i = 0; i < 300; i++) {
        big.cmdSetRow(i, Mode::ABSOLUTE, T0 + 500, longName);
        big.clearHistory();
    }
    big.cmdDump();
    ASSERT_EQ(big.m_dpAsked, static_cast<FwSizeType>(SeqSchedulerDpMaxBytes));
    ASSERT_EQ(big.eventHistory_TableDumpTruncated->size(), 1U);
    ASSERT_LT(big.eventHistory_TableDumpTruncated->at(0).rowsSent, 300U);
    ASSERT_EQ(big.productSendHistory->size(), 1U);
}

void SeqSchedulerTester::DumpNoBuffer() {
    // REQ-SeqScheduler-036: a refused product buffer fails the command with WARNING_HI
    this->startEmpty();
    this->m_dpGrant = false;
    this->cmdDump();
    this->assertLastCmd(SeqScheduler::OPCODE_DUMP_TABLE, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EVENTS_TableDumpFailed_SIZE(1);
    ASSERT_PRODUCT_SEND_SIZE(0);
}

void SeqSchedulerTester::QueryByPosition() {
    // REQ-SeqScheduler-037, 039: the i-th upcoming row, ordered by when it comes due, then index
    this->startEmpty();
    const U32 first = this->m_seconds;
    this->absRow(0, 9, "r0.bin");
    this->absRow(1, 5, "r1.bin");
    this->absRow(2, 5, "r2.bin");
    this->cmdSetRow(3, Mode::START_RELATIVE, 7, "r3.bin");
    this->cmdRowEnabled(3, true);
    const FwSizeType rows[] = {1, 2, 3, 0};
    const U32 due[] = {T0 + 5, T0 + 5, first + 7, T0 + 9};
    const char* const names[] = {"r1.bin", "r2.bin", "r3.bin", "r0.bin"};
    for (FwSizeType i = 0; i < 4; i++) {
        Fw::Time timeDue;
        Fw::String name;
        ASSERT_TRUE(this->query(i, timeDue, name)) << i;
        ASSERT_EQ(timeDue, Fw::Time(TimeBase::TB_WORKSTATION_TIME, 0, due[i], 0)) << rows[i];
        ASSERT_STREQ(name.toChar(), names[i]);
    }
    Fw::Time timeDue;
    Fw::String name;
    ASSERT_FALSE(this->query(4, timeDue, name));
}

void SeqSchedulerTester::QueryLargeTable() {
    // REQ-SeqScheduler-037, 039; SDD 3.6.3: every position of a full table of 2048 rows, in the upcoming order
    this->startEmpty();
    const FwSizeType rows = this->component.m_rows;
    ASSERT_EQ(rows, 2048U);
    for (FwSizeType row = 0; row < rows; row++) {
        // Later rows come due earlier, two rows per second: the order is the reverse of the index, in pairs
        SeqScheduler_Row& entry = this->component.m_table[row].get_row();
        entry.set_time(
            Fw::TimeValue(TimeBase::TB_WORKSTATION_TIME, 0, T0 + 10 + static_cast<U32>((rows - 1 - row) / 2), 0));
        entry.set_mode(Mode::ABSOLUTE);
        entry.set_fileName(Fw::String("q.bin"));
        entry.set_enabled(Fw::Enabled::ENABLED);
    }
    this->tick();
    for (FwSizeType i = 0; i < rows; i++) {
        Fw::Time timeDue;
        Fw::String name;
        ASSERT_TRUE(this->query(i, timeDue, name)) << i;
        ASSERT_EQ(timeDue.getSeconds(), T0 + 10 + static_cast<U32>(i / 2)) << i;
    }
    Fw::Time timeDue;
    Fw::String name;
    ASSERT_FALSE(this->query(rows, timeDue, name));
    ASSERT_TLM_NextRow(this->tlmHistory_NextRow->size() - 1, rows - 2);
}

void SeqSchedulerTester::QueryAfterEdit() {
    // SDD 3.6.3: the upcoming order follows each table command without waiting for a tick
    this->startEmpty();
    Fw::Time timeDue;
    Fw::String name;
    ASSERT_FALSE(this->query(0, timeDue, name));
    this->absRow(0, 9, "r0.bin");
    this->absRow(1, 5, "r1.bin");
    ASSERT_TRUE(this->query(0, timeDue, name));
    ASSERT_STREQ(name.toChar(), "r1.bin");
    this->cmdSetRow(0, Mode::ABSOLUTE, T0 + 3, "new.bin");
    ASSERT_TRUE(this->query(0, timeDue, name));
    ASSERT_STREQ(name.toChar(), "new.bin");
    ASSERT_EQ(timeDue.getSeconds(), T0 + 3);
    this->cmdRowEnabled(0, false);
    ASSERT_TRUE(this->query(0, timeDue, name));
    ASSERT_STREQ(name.toChar(), "r1.bin");
    ASSERT_FALSE(this->query(1, timeDue, name));
    this->cmdSeqEnabled("new.bin", true);
    ASSERT_TRUE(this->query(1, timeDue, name));
    ASSERT_STREQ(name.toChar(), "r1.bin");
    this->cmdEnabled(false);
    ASSERT_FALSE(this->query(0, timeDue, name));
    this->cmdEnabled(true);
    ASSERT_TRUE(this->query(0, timeDue, name));
    ASSERT_STREQ(name.toChar(), "new.bin");
    const FileRow rows[] = {
        {TimeBase::TB_WORKSTATION_TIME, T0 + 70, 0, Mode::ABSOLUTE, Policy::WAIT_FOR_RUNNING, 1, "file.bin"}};
    this->writeFile(this->defaultFile(), rows, 1);
    this->cmdLoad();
    ASSERT_TRUE(this->query(0, timeDue, name));
    ASSERT_STREQ(name.toChar(), "file.bin");
    ASSERT_FALSE(this->query(1, timeDue, name));
    this->cmdClear();
    ASSERT_FALSE(this->query(0, timeDue, name));
}

void SeqSchedulerTester::QueryStaleOrder() {
    // SDD 3.6.3: a row changed since the order was built is passed over; a reply of false leaves the time as given
    this->startEmpty();
    this->absRow(0, 5, "r0.bin");
    this->absRow(1, 9, "r1.bin");
    this->component.m_table[0].get_row().set_enabled(
        Fw::Enabled::DISABLED);  // changed behind the order: no command, no rebuild
    Fw::Time timeDue(TimeBase::TB_SC_TIME, 0, 77, 7);
    Fw::String name;
    ASSERT_TRUE(this->query(0, timeDue, name));
    ASSERT_STREQ(name.toChar(), "r1.bin");
    ASSERT_EQ(timeDue.getSeconds(), T0 + 9);
    timeDue = Fw::Time(TimeBase::TB_SC_TIME, 0, 77, 7);
    ASSERT_FALSE(this->query(1, timeDue, name));
    ASSERT_EQ(timeDue, Fw::Time(TimeBase::TB_SC_TIME, 0, 77, 7));
}

void SeqSchedulerTester::LoadExchange() {
    // SDD 5.3: every load replaces the whole table: rows beyond the file are empty, every state is PENDING,
    // and the upcoming order is that of the new table
    this->startEmpty();
    const FileRow six[] = {
        {TimeBase::TB_WORKSTATION_TIME, T0 + 1, 0, Mode::ABSOLUTE, Policy::WAIT_FOR_RUNNING, 1, "a.bin"},
        {TimeBase::TB_NONE, 0, 0, Mode::ABSOLUTE, Policy::WAIT_FOR_RUNNING, 0, ""},
        {TimeBase::TB_NONE, 0, 0, Mode::ABSOLUTE, Policy::WAIT_FOR_RUNNING, 0, ""},
        {TimeBase::TB_NONE, 0, 0, Mode::ABSOLUTE, Policy::WAIT_FOR_RUNNING, 0, ""},
        {TimeBase::TB_NONE, 0, 0, Mode::ABSOLUTE, Policy::WAIT_FOR_RUNNING, 0, ""},
        {TimeBase::TB_WORKSTATION_TIME, T0 + 90, 0, Mode::ABSOLUTE, Policy::WAIT_FOR_RUNNING, 1, "f.bin"}};
    const FileRow one[] = {
        {TimeBase::TB_WORKSTATION_TIME, T0 + 95, 0, Mode::ABSOLUTE, Policy::WAIT_FOR_RUNNING, 1, "one.bin"}};
    Fw::Time timeDue;
    Fw::String name;
    this->absRow(3, 80, "live.bin");  // in the table before the first load, in no file
    this->writeFile(this->defaultFile(), six, 6);
    this->cmdLoad();
    // Row 5 was in no order before this load
    ASSERT_TRUE(this->query(1, timeDue, name));
    ASSERT_STREQ(name.toChar(), "f.bin");
    ASSERT_FALSE(this->query(2, timeDue, name));
    ASSERT_STREQ(this->component.m_table[3].get_row().get_fileName().toChar(), "");
    this->tick(2);
    this->done();
    ASSERT_EQ(this->state(0), State::EXECUTED);
    // The second load decodes into the copy that holds the first table: its rows 1 to 5 must not come back
    this->writeFile(this->defaultFile(), one, 1);
    this->cmdLoad();
    ASSERT_EQ(this->state(0), State::PENDING);
    ASSERT_STREQ(this->component.m_table[0].get_row().get_fileName().toChar(), "one.bin");
    for (FwSizeType row = 1; row < this->component.m_rows; row++) {
        ASSERT_STREQ(this->component.m_table[row].get_row().get_fileName().toChar(), "") << row;
        ASSERT_EQ(this->component.m_table[row].get_row().get_enabled(), Fw::Enabled::DISABLED) << row;
        ASSERT_EQ(this->state(row), State::PENDING) << row;
    }
    ASSERT_TRUE(this->query(0, timeDue, name));
    ASSERT_STREQ(name.toChar(), "one.bin");
    ASSERT_FALSE(this->query(1, timeDue, name));
    // The third load decodes into the copy that holds the six-row table, with row 0 EXECUTED in it
    this->writeFile(this->defaultFile(), six, 6);
    this->cmdLoad();
    for (FwSizeType row = 0; row < this->component.m_rows; row++) {
        ASSERT_EQ(this->state(row), State::PENDING) << row;
    }
    ASSERT_STREQ(this->component.m_table[5].get_row().get_fileName().toChar(), "f.bin");
}

void SeqSchedulerTester::QueryWaitingAfterBaseChange() {
    // SDD 3.6.3: a waiting ABSOLUTE row is upcoming until it runs, also after system time changes its time base
    this->startEmpty();
    this->absRow(0, 1, "a.bin");
    this->absRow(1, 2, "wait.bin");
    this->tick(2);  // row 0 runs, row 1 waits
    Fw::Time timeDue;
    Fw::String name;
    ASSERT_TRUE(this->query(0, timeDue, name));
    this->setTime(this->m_seconds, 0, TimeBase::TB_SC_TIME);
    this->tick();
    ASSERT_TRUE(this->query(0, timeDue, name));
    ASSERT_STREQ(name.toChar(), "wait.bin");
    ASSERT_EQ(timeDue, Fw::Time(TimeBase::TB_WORKSTATION_TIME, 0, T0 + 2, 0));
    ASSERT_TLM_NextRow(this->tlmHistory_NextRow->size() - 1, 1);
    ASSERT_TLM_RowsWaiting(this->tlmHistory_RowsWaiting->size() - 1, 1);
    this->clearHistory();
    this->cmdReport();
    ASSERT_EVENTS_ActiveRow_SIZE(1);
    this->done();
    this->tick();
    this->assertRun(0, 1, "wait.bin");
    ASSERT_FALSE(this->query(0, timeDue, name));
}

void SeqSchedulerTester::QueryFromSecondThread() {
    // SDD 3.4: queries from another thread while the component thread edits, ticks and loads
    this->startEmpty();
    std::atomic<bool> stop{false};
    std::atomic<U32> answers{0};
    std::atomic<U32> wrong{0};
    std::thread caller([this, &stop, &answers, &wrong]() {
        while (!stop.load()) {
            for (FwSizeType i = 0; i < 4; i++) {
                Fw::Time timeDue;
                Fw::String name;
                if (this->invoke_to_queryIn(0, i, timeDue,
                                            name)) {  // through the port: the guarded entry takes the lock
                    answers++;
                    // Every row the test sets is due after T0 and named
                    if ((name.length() == 0) || (timeDue.getSeconds() <= T0)) {
                        wrong++;
                    }
                }
            }
        }
    });
    for (U32 round = 0; round < 200; round++) {
        this->absRow(round % 8, 1000 + round, "t.bin");
        this->cmdRowEnabled((round + 3) % 8, (round % 2) == 0 ? false : true);
        this->tick();
        if ((round % 50) == 49) {
            this->cmdSave();
            this->cmdLoad();
        }
        this->clearHistory();
    }
    stop.store(true);
    caller.join();
    ASSERT_GT(answers.load(), 0U);
    ASSERT_EQ(wrong.load(), 0U);
}

void SeqSchedulerTester::SkipEventsBounded() {
    // SDD 7: at most four per-row skip events on one tick or disable command; the rest in RowSkipsNotReported
    this->startEmpty();
    const FwSizeType rows = this->component.m_rows;
    ASSERT_EQ(rows, 300U);
    // By a cancel: row 0 runs, 99 rows wait, then a CANCEL_RUNNING row comes due after them
    this->absRow(0, 1, "run.bin");
    for (FwSizeType row = 1; row < 100; row++) {
        this->absRow(row, 2, "wait.bin");
        this->clearHistory();  // the tester histories are bounded
    }
    this->absRow(100, 3, "cancel.bin", Policy::CANCEL_RUNNING);
    this->tick(2);
    ASSERT_EQ(this->component.m_due.getSize(), 99U);
    this->clearHistory();
    this->tick();
    ASSERT_EVENTS_RowSkippedByCancel_SIZE(3);  // one event is kept for a row skipped as busy
    ASSERT_EVENTS_RowSkippedByCancel(0, 1, 100);
    ASSERT_EVENTS_RowSkippedByCancel(2, 3, 100);
    ASSERT_EVENTS_RowSkipsNotReported_SIZE(1);
    ASSERT_EVENTS_RowSkipsNotReported(0, 96);
    ASSERT_EVENTS_SeqCancelled_SIZE(1);
    ASSERT_EVENTS_SIZE(5);
    for (FwSizeType row = 1; row < 100; row++) {
        ASSERT_EQ(this->state(row), State::SKIPPED) << row;
    }
    this->done();
    this->tick();  // the cancel row runs
    // By a disable command: ten rows wait
    for (FwSizeType row = 101; row < 111; row++) {
        this->absRow(row, 6, "wait2.bin");
    }
    this->tick(2);
    ASSERT_EQ(this->component.m_due.getSize(), 10U);
    this->clearHistory();
    this->cmdEnabled(false);
    ASSERT_EVENTS_RowSkippedDisabled_SIZE(4);
    ASSERT_EVENTS_RowSkippedDisabled(0, 101, SeqScheduler_SkipCause::WAITING_AT_DISABLE);
    ASSERT_EVENTS_RowSkipsNotReported_SIZE(1);
    ASSERT_EVENTS_RowSkipsNotReported(0, 6);
    // While disabled: seven rows pass their time on one tick; the count starts again with each tick
    for (FwSizeType row = 111; row < 118; row++) {
        this->absRow(row, 8, "off.bin");
    }
    this->clearHistory();
    this->tick(2);
    ASSERT_EVENTS_RowSkippedDisabled_SIZE(2);  // two events are kept for rows skipped by a cancel or as busy
    ASSERT_EVENTS_RowSkippedDisabled(0, 111, SeqScheduler_SkipCause::SCHEDULER_DISABLED);
    ASSERT_EVENTS_RowSkipsNotReported_SIZE(1);
    ASSERT_EVENTS_RowSkipsNotReported(0, 5);
    // Four skipped rows get an event each and no count
    this->cmdEnabled(true);
    this->done();
    this->absRow(120, 11, "long.bin");
    for (FwSizeType row = 121; row < 125; row++) {
        this->absRow(row, 12, "busy.bin", Policy::SKIP_WHEN_RUNNING);
    }
    this->tick(3);
    this->clearHistory();
    this->tick();
    ASSERT_EVENTS_RowSkippedBusy_SIZE(4);
    ASSERT_EVENTS_RowSkipsNotReported_SIZE(0);
    // Late rows: six found late on one tick
    for (FwSizeType row = 130; row < 136; row++) {
        this->absRow(row, 13, "late.bin");
    }
    this->clearHistory();
    this->tickBatch(5);
    ASSERT_EVENTS_RowLate_SIZE(2);
    ASSERT_EVENTS_RowSkipsNotReported_SIZE(1);
    ASSERT_EVENTS_RowSkipsNotReported(0, 4);
    // Every kind on one tick: three disabled rows pass their time, a cancel row skips three waiting rows, and
    // a SKIP_WHEN_RUNNING row finds the cancelled sequence still running. Each kind gets an event.
    this->done();
    this->tick();
    this->done();
    const U32 now = this->m_seconds - T0;
    this->absRow(140, now + 2, "long2.bin");
    for (FwSizeType row = 141; row < 144; row++) {
        this->absRow(row, now + 3, "wait3.bin");
    }
    for (FwSizeType row = 144; row < 147; row++) {
        this->absRow(row, now + 4, "off3.bin");
        this->cmdRowEnabled(row, false);
    }
    this->absRow(147, now + 4, "cancel3.bin", Policy::CANCEL_RUNNING);
    this->absRow(148, now + 4, "busy3.bin", Policy::SKIP_WHEN_RUNNING);
    this->tick(3);
    ASSERT_EQ(this->state(140), State::EXECUTING);
    ASSERT_EQ(this->component.m_due.getSize(), 3U);
    this->clearHistory();
    this->tick();
    ASSERT_EVENTS_RowSkippedDisabled_SIZE(2);
    ASSERT_EVENTS_RowSkippedDisabled(0, 144, SeqScheduler_SkipCause::ROW_DISABLED);
    ASSERT_EVENTS_RowSkippedByCancel_SIZE(1);
    ASSERT_EVENTS_RowSkippedByCancel(0, 141, 147);
    ASSERT_EVENTS_RowSkippedBusy_SIZE(1);
    ASSERT_EVENTS_RowSkippedBusy(0, 148, 140);
    ASSERT_EVENTS_RowSkipsNotReported_SIZE(1);
    ASSERT_EVENTS_RowSkipsNotReported(0, 3);  // one disabled row and two rows skipped by the cancel
    // Three rows over the maximum wait on one tick: two events and a count of one
    this->done();
    this->tick();
    ASSERT_EQ(this->state(147), State::EXECUTING);
    this->setMaxWait(2);
    const U32 later = this->m_seconds - T0;
    for (FwSizeType row = 150; row < 153; row++) {
        this->absRow(row, later + 1, "wait4.bin");
    }
    this->tick(3);  // 2 s past due
    ASSERT_EQ(this->component.m_due.getSize(), 3U);
    this->clearHistory();
    this->tick();
    ASSERT_EVENTS_RowWaitExceeded_SIZE(2);
    ASSERT_EVENTS_RowWaitExceeded(0, 150);
    ASSERT_EVENTS_RowWaitExceeded(1, 151);
    ASSERT_EVENTS_RowSkipsNotReported_SIZE(1);
    ASSERT_EVENTS_RowSkipsNotReported(0, 1);
    ASSERT_EVENTS_SIZE(3);
    for (FwSizeType row = 150; row < 153; row++) {
        ASSERT_EQ(this->state(row), State::SKIPPED) << row;
    }
}

void SeqSchedulerTester::ToleranceParameterInvalid() {
    // SDD 5.2: a LATE_TOLERANCE_SEC that is not valid counts as the tick period
    this->startEmpty();
    this->absRow(0, 3, "a.bin");
    this->paramSet_LATE_TOLERANCE_SEC(10, Fw::ParamValid::VALID);
    this->paramSend_LATE_TOLERANCE_SEC(0, 0);
    this->component.m_param_LATE_TOLERANCE_SEC_valid = Fw::ParamValid::INVALID;
    this->clearHistory();
    this->tickBatch(5);  // found 2 s late: within 10 s, beyond one tick period
    ASSERT_EVENTS_RowLate_SIZE(1);
    ASSERT_EVENTS_RowLate(0, 0);
    ASSERT_from_seqRunOut_SIZE(0);
}

void SeqSchedulerTester::ToleranceDefault() {
    // SDD 3.5.1, 5.2: the default LATE_TOLERANCE_SEC is 2 s, two periods of the 1 s tick
    this->component.loadParameters();  // no stored value: the default of the model
    this->startEmpty();
    U32 due = (this->m_seconds - T0) + 1;
    this->absRow(0, due, "a.bin");
    this->tickBatch(3);  // found 2 s past due: within the default
    ASSERT_EVENTS_RowLate_SIZE(0);
    this->assertRun(0, 0, "a.bin");
    this->done();
    this->clearHistory();
    due = (this->m_seconds - T0) + 1;
    this->absRow(1, due, "b.bin");
    this->tickBatch(4);  // found 3 s past due: beyond the default
    ASSERT_EVENTS_RowLate_SIZE(1);
    ASSERT_EVENTS_RowLate(0, 1);
    ASSERT_from_seqRunOut_SIZE(0);
}

void SeqSchedulerTester::QueryRelative() {
    // REQ-SeqScheduler-046, 061: relative time due is fixed at the origin tick's system time
    this->startEmpty();
    const U32 first = this->m_seconds;
    this->cmdSetRow(0, Mode::START_RELATIVE, 100, "s.bin", Policy::WAIT_FOR_RUNNING, 5);
    this->cmdRowEnabled(0, true);
    this->cmdSetRow(1, Mode::TIME_BASE_RELATIVE, 200, "b.bin", Policy::WAIT_FOR_RUNNING, 0, TimeBase::TB_SC_TIME);
    this->cmdRowEnabled(1, true);
    this->tick(2);
    this->setTime(50, 0, TimeBase::TB_SC_TIME);
    this->tick();
    const U32 scFirst = this->m_seconds;
    for (U32 pass = 0; pass < 2; pass++) {
        Fw::Time timeDue;
        Fw::String name;
        ASSERT_TRUE(this->query(0, timeDue, name));
        ASSERT_EQ(timeDue, Fw::Time(TimeBase::TB_WORKSTATION_TIME, 0, first + 100, 5));
        ASSERT_STREQ(name.toChar(), "s.bin");
        ASSERT_TRUE(this->query(1, timeDue, name));
        ASSERT_EQ(timeDue, Fw::Time(TimeBase::TB_SC_TIME, 0, scFirst + 200, 0));
        ASSERT_STREQ(name.toChar(), "b.bin");
        // Neither moves when system time or the time base changes
        this->setTime(this->m_seconds + 5000, 0, TimeBase::TB_WORKSTATION_TIME);
        this->tick();
    }
}

void SeqSchedulerTester::QueryNotUpcoming() {
    // REQ-SeqScheduler-039
    this->startEmpty();
    this->cmdSetRow(0, Mode::ABSOLUTE, T0 + 50, "disabled.bin");
    this->cmdRowEnabled(0, false);
    this->absRow(2, 1, "executed.bin");
    this->cmdSetRow(3, Mode::ABSOLUTE, T0 + 50, "otherbase.bin", Policy::WAIT_FOR_RUNNING, 0, TimeBase::TB_SC_TIME);
    this->cmdRowEnabled(3, true);
    this->cmdSetRow(4, Mode::TIME_BASE_RELATIVE, 5, "unknown.bin", Policy::WAIT_FOR_RUNNING, 0, TimeBase::TB_PROC_TIME);
    this->cmdRowEnabled(4, true);
    this->absRow(5, 1, "skipped.bin", Policy::SKIP_WHEN_RUNNING);
    this->tick();
    ASSERT_EQ(this->state(2), State::EXECUTING);
    ASSERT_EQ(this->state(5), State::SKIPPED);
    Fw::Time timeDue;
    Fw::String name;
    ASSERT_FALSE(this->query(0, timeDue, name));
    this->done();
    ASSERT_FALSE(this->query(0, timeDue, name));
    this->absRow(6, 60, "up.bin");
    ASSERT_TRUE(this->query(0, timeDue, name));
    ASSERT_STREQ(name.toChar(), "up.bin");
    ASSERT_FALSE(this->query(1, timeDue, name));
}

void SeqSchedulerTester::QueryInvalid() {
    // REQ-SeqScheduler-038, 039
    Fw::Time timeDue;
    Fw::String name;
    ASSERT_FALSE(this->query(0, timeDue, name));  // empty table, nothing loaded
    this->cmdSetRow(0, Mode::START_RELATIVE, 30, "s.bin");
    this->cmdRowEnabled(0, true);
    ASSERT_FALSE(this->query(0, timeDue, name));  // before the first tick
    this->tick();
    ASSERT_TRUE(this->query(0, timeDue, name));
    ASSERT_FALSE(this->query(1, timeDue, name));
    ASSERT_FALSE(this->query(this->m_rows, timeDue, name));
    ASSERT_FALSE(this->query(std::numeric_limits<FwSizeType>::max(), timeDue, name));
}

void SeqSchedulerTester::Telemetry() {
    // REQ-SeqScheduler-041
    this->tick();
    ASSERT_LAST_TLM(TableLoaded, true);
    ASSERT_LAST_TLM(Enabled, Fw::Enabled::ENABLED);
    ASSERT_LAST_TLM(NextRow, this->m_rows);
    ASSERT_LAST_TLM(NextTimeDue, Fw::TimeValue(TimeBase::TB_NONE, 0, 0, 0));
    ASSERT_LAST_TLM(RunningRow, this->m_rows);
    ASSERT_LAST_TLM(RowsWaiting, 0U);
    ASSERT_LAST_TLM(RowsPending, 0U);
    ASSERT_LAST_TLM(RowsExecuted, 0U);
    ASSERT_LAST_TLM(RowsSkipped, 0U);
    ASSERT_LAST_TLM(RowsFailed, 0U);
    ASSERT_TLM_LastExecutedRow_SIZE(0);
    this->absRow(0, 2, "a.bin");
    this->absRow(1, 2, "b.bin");
    this->absRow(2, 50, "c.bin");
    this->cmdSetRow(3, Mode::ABSOLUTE, T0 + 1, "d.bin");
    this->cmdRowEnabled(3, false);
    this->tick(2);
    ASSERT_LAST_TLM(RunningRow, 0U);
    ASSERT_LAST_TLM(RowsWaiting, 1U);
    ASSERT_LAST_TLM(RowsPending, 2U);
    ASSERT_LAST_TLM(RowsExecuted, 0U);
    ASSERT_LAST_TLM(RowsSkipped, 1U);
    this->done();
    this->tick();
    ASSERT_LAST_TLM(LastExecutedRow, 0U);
    ASSERT_LAST_TLM(RunningRow, 1U);
    ASSERT_LAST_TLM(RowsWaiting, 0U);
    ASSERT_LAST_TLM(RowsPending, 1U);
    ASSERT_LAST_TLM(RowsExecuted, 1U);
    ASSERT_LAST_TLM(NextRow, 2U);
    ASSERT_LAST_TLM(NextTimeDue, Fw::TimeValue(TimeBase::TB_WORKSTATION_TIME, 0, T0 + 50, 0));
    ASSERT_LAST_TLM(RowsFailed, 0U);
    // A FAILED row is counted in RowsFailed, not in RowsExecuted
    this->done(Fw::CmdResponse::BUSY);
    this->tick();
    ASSERT_LAST_TLM(LastExecutedRow, 1U);
    ASSERT_LAST_TLM(RunningRow, this->m_rows);
    ASSERT_LAST_TLM(RowsExecuted, 1U);
    ASSERT_LAST_TLM(RowsFailed, 1U);
    ASSERT_LAST_TLM(RowsSkipped, 1U);
    ASSERT_LAST_TLM(RowsPending, 1U);
    this->cmdEnabled(false);
    ASSERT_LAST_TLM(Enabled, Fw::Enabled::DISABLED);
}

void SeqSchedulerTester::TwoInstances() {
    // REQ-SeqScheduler-042: two instances hold separate tables and run separate sequences
    SeqSchedulerTester other(3);
    this->startEmpty();
    other.startEmpty();
    ASSERT_STRNE(this->defaultFile(), other.defaultFile());
    this->absRow(0, 1, "mine.bin");
    other.absRow(0, 2, "theirs.bin");
    other.absRow(1, 1, "theirs1.bin", Policy::SKIP_WHEN_RUNNING);
    this->cmdSave();
    ASSERT_FALSE(Os::FileSystem::exists(other.defaultFile()));
    this->tick();
    other.tick();
    this->assertRun(0, 0, "mine.bin");
    other.assertRun(0, 1, "theirs1.bin");
    other.tick();  // their row 0 waits for their sequence, not for this one's
    ASSERT_EQ(other.fromPortHistory_seqRunOut->size(), 1U);
    this->done();
    other.tick();
    ASSERT_EQ(other.fromPortHistory_seqRunOut->size(), 1U);
    other.done();
    other.tick();
    other.assertRun(1, 0, "theirs.bin");
    ASSERT_from_seqRunOut_SIZE(1);
    ASSERT_EQ(this->component.m_rows, this->m_rows);
    ASSERT_EQ(other.component.m_rows, 3U);
}

void SeqSchedulerTester::ParamReread() {
    // REQ-SeqScheduler-001, 005, 032: the file name is resolved at each load and save; the tolerance each tick
    const char alt[] = "seqsched_ut_alt.tbl";
    this->removeFile(alt);
    this->startEmpty();
    this->absRow(0, 500, "a.bin");
    this->paramSet_TABLE_FILE(Fw::String(alt), Fw::ParamValid::VALID);
    this->paramSend_TABLE_FILE(0, 0);
    this->cmdSave();
    ASSERT_EVENTS_TableSaved_SIZE(1);
    ASSERT_EVENTS_TableSaved(0, alt, 1);
    ASSERT_TRUE(Os::FileSystem::exists(alt));
    ASSERT_FALSE(Os::FileSystem::exists(this->defaultFile()));
    this->paramSet_TABLE_FILE(Fw::String(""), Fw::ParamValid::VALID);
    this->paramSend_TABLE_FILE(0, 0);
    this->cmdLoad();
    ASSERT_EVENTS_TableLoadFailed_SIZE(1);  // the default file does not exist
    ASSERT_EVENTS_TableLoadFailed(0, this->defaultFile(), SeqScheduler_LoadFailure::OPEN);
    this->paramSet_TABLE_FILE(Fw::String(alt), Fw::ParamValid::VALID);
    this->paramSend_TABLE_FILE(0, 0);
    this->cmdLoad();
    ASSERT_EVENTS_TableLoaded_SIZE(1);
    ASSERT_EVENTS_TableLoaded(0, alt, 1);
    // REQ-SeqScheduler-064: VALIDATE_TABLE with an empty name resolves the name when it is handled
    this->cmdValidate();
    ASSERT_EVENTS_TableValidationSeqFileNotOpened_SIZE(1);  // a.bin does not exist: the file alt was read
    this->paramSet_TABLE_FILE(Fw::String(""), Fw::ParamValid::VALID);
    this->paramSend_TABLE_FILE(0, 0);
    this->cmdValidate();
    ASSERT_EVENTS_TableValidationFailed_SIZE(1);
    ASSERT_EVENTS_TableValidationFailed(0, this->defaultFile(), SeqScheduler_LoadFailure::OPEN);
    this->removeFile(alt);
    this->tick();  // the first tick after the load
    this->paramSet_LATE_TOLERANCE_SEC(10, Fw::ParamValid::VALID);
    this->paramSend_LATE_TOLERANCE_SEC(0, 0);
    this->cmdSetRow(1, Mode::ABSOLUTE, this->m_seconds - 5, "late1.bin");
    this->cmdRowEnabled(1, true);
    this->tick();
    this->assertRun(0, 1, "late1.bin");
    this->done();
    this->paramSet_LATE_TOLERANCE_SEC(2, Fw::ParamValid::VALID);
    this->paramSend_LATE_TOLERANCE_SEC(0, 0);
    this->cmdSetRow(2, Mode::ABSOLUTE, this->m_seconds - 5, "late2.bin");
    this->cmdRowEnabled(2, true);
    this->tick();
    ASSERT_from_seqRunOut_SIZE(1);
    ASSERT_EVENTS_RowLate_SIZE(1);
    ASSERT_EVENTS_RowLate(0, 2);
}

void SeqSchedulerTester::RandomOperations() {
    // REQ-SeqScheduler-004, 013, 020, 029: random commands, ticks and completions against a reference model
    struct Model {
        bool used = false;
        bool enabled = false;
        U32 due = 0;
        char name[16] = "";
    };
    Model model[16];
    ASSERT_LE(this->m_rows, FW_NUM_ARRAY_ELEMENTS(model));
    STest::Random::seed();
    this->startEmpty();
    U32 runs = 0;
    for (U32 step = 0; step < 3000; step++) {
        const U32 op = STest::Pick::lowerUpper(0, 9);
        const FwSizeType row = STest::Pick::lowerUpper(0, static_cast<U32>(this->m_rows - 1));
        if (op <= 1) {
            Model& m = model[row];
            m.used = true;
            m.enabled = true;  // SET_ROW enables the row
            m.due = this->m_seconds + STest::Pick::lowerUpper(0, 6);
            (void)snprintf(m.name, sizeof(m.name), "s%u.bin", STest::Pick::lowerUpper(0, 3));
            const Policy::T policy = static_cast<Policy::T>(STest::Pick::lowerUpper(0, 2));
            this->cmdSetRow(row, Mode::ABSOLUTE, m.due, m.name, policy);
        } else if (op <= 3) {
            const bool enabled = STest::Pick::lowerUpper(0, 3) != 0;
            this->cmdRowEnabled(row, enabled);
            if (model[row].used) {
                model[row].enabled = enabled;
                this->assertLastCmd(SeqScheduler::OPCODE_SET_ROW_ENABLED, Fw::CmdResponse::OK);
            } else if (enabled) {
                this->assertLastCmd(SeqScheduler::OPCODE_SET_ROW_ENABLED, Fw::CmdResponse::EXECUTION_ERROR);
            }
        } else if (op == 4) {
            if (this->component.m_seq.state != SeqScheduler::SeqState::IDLE) {
                this->done();
            }
        } else {
            this->tick();
        }
        runs += static_cast<U32>(this->fromPortHistory_seqRunOut->size());
        // The table equals the model, and the row states are consistent
        FwSizeType executing = 0;
        FwSizeType due = 0;
        for (FwSizeType i = 0; i < this->m_rows; i++) {
            const SeqScheduler_Row& r = this->component.m_table[i].get_row();
            const Model& m = model[i];
            ASSERT_STREQ(r.get_fileName().toChar(), m.name) << "step " << step;
            ASSERT_EQ(r.get_enabled() == Fw::Enabled::ENABLED, m.enabled) << "step " << step << " row " << i;
            if (!m.used) {
                ASSERT_EQ(this->component.m_table[i].get_state(), State::PENDING);
                ASSERT_FALSE(this->component.m_rowDue[i].due);
                continue;
            }
            ASSERT_EQ(r.get_time().get_seconds(), m.due);
            if (this->component.m_rowDue[i].due) {
                due++;
                ASSERT_EQ(this->component.m_table[i].get_state(), State::PENDING) << "step " << step << " row " << i;
                ASSERT_TRUE(m.enabled);
                ASSERT_LE(m.due, this->m_seconds);
            }
            switch (this->component.m_table[i].get_state()) {
                case State::EXECUTING:
                    executing++;
                    ASSERT_NE(this->component.m_seq.state, SeqScheduler::SeqState::IDLE);
                    ASSERT_EQ(this->component.m_seq.row, i);
                    ASSERT_LE(m.due, this->m_seconds);
                    break;
                case State::EXECUTED:
                case State::SKIPPED:
                    ASSERT_LE(m.due, this->m_seconds) << "step " << step << " row " << i;
                    break;
                default:
                    if ((op >= 5) && (!this->component.m_rowDue[i].due)) {
                        // After a tick a PENDING row that is not waiting has not come due
                        ASSERT_GT(m.due, this->m_seconds) << "step " << step << " row " << i;
                    }
                    break;
            }
        }
        ASSERT_LE(executing, 1U);
        ASSERT_EQ(this->component.m_due.getSize(), due);
        for (FwSizeType i = 0; i < this->fromPortHistory_seqRunOut->size(); i++) {
            ASSERT_EQ(this->component.m_seq.state, SeqScheduler::SeqState::RUNNING);
        }
        ASSERT_LE(this->fromPortHistory_seqRunOut->size(), 1U);  // at most one run per step
        this->clearHistory();
    }
    ASSERT_GT(runs, 20U);
}

void SeqSchedulerTester::SaveEmptyTable() {
    // REQ-SeqScheduler-032, 051: a table of empty rows is saved as a file of zero rows, which loads an empty table
    static U8 want[64];
    static U8 got[64];
    const FwSizeType size = this->buildFile(want, sizeof(want), nullptr, 0);
    ASSERT_EQ(size, 3U + HASH_DIGEST_LENGTH);
    // After a missing start-up file
    this->startEmpty();
    this->cmdSave();
    this->assertLastCmd(SeqScheduler::OPCODE_SAVE_TABLE, Fw::CmdResponse::OK);
    ASSERT_EVENTS_CmdRejected_SIZE(0);
    ASSERT_EVENTS_TableSaved_SIZE(1);
    ASSERT_EVENTS_TableSaved(0, this->defaultFile(), 0);
    ASSERT_EQ(this->readBytes(this->defaultFile(), got, sizeof(got)), size);
    ASSERT_EQ(memcmp(want, got, size), 0);
    // After CLEAR_TABLE: the file of zero rows replaces a file with rows
    this->absRow(0, 500, "a.bin");
    this->absRow(2, 600, "c.bin");
    this->cmdSave();
    ASSERT_EVENTS_TableSaved_SIZE(2);
    ASSERT_EVENTS_TableSaved(1, this->defaultFile(), 3);
    this->cmdClear();
    this->cmdSave();
    this->assertLastCmd(SeqScheduler::OPCODE_SAVE_TABLE, Fw::CmdResponse::OK);
    ASSERT_EVENTS_TableSaved_SIZE(3);
    ASSERT_EVENTS_TableSaved(2, this->defaultFile(), 0);
    ASSERT_EQ(this->readBytes(this->defaultFile(), got, sizeof(got)), size);
    ASSERT_EQ(memcmp(want, got, size), 0);
    // That file loads an empty table
    this->absRow(1, 700, "b.bin");
    this->clearHistory();
    this->cmdLoad();
    this->assertLastCmd(SeqScheduler::OPCODE_LOAD_TABLE, Fw::CmdResponse::OK);
    ASSERT_EVENTS_TableLoaded_SIZE(1);
    ASSERT_EVENTS_TableLoaded(0, this->defaultFile(), 0);
    for (FwSizeType i = 0; i < this->m_rows; i++) {
        ASSERT_EQ(this->component.m_table[i].get_row().get_fileName().length(), 0U);
    }
    // After a failed start-up load the save replaces the file that failed
    SeqSchedulerTester failed;
    const U8 bad[] = {9, 0, 0, 0, 0, 0, 0};
    failed.writeBytes(failed.defaultFile(), bad, sizeof(bad));
    failed.tick();
    ASSERT_EQ(failed.eventHistory_TableLoadFailed->size(), 1U);
    failed.cmdSave();
    failed.assertLastCmd(SeqScheduler::OPCODE_SAVE_TABLE, Fw::CmdResponse::OK);
    ASSERT_EQ(failed.eventHistory_TableSaved->size(), 1U);
    ASSERT_EQ(failed.eventHistory_TableSaved->at(0).rows, 0U);
    ASSERT_EQ(failed.readBytes(failed.defaultFile(), got, sizeof(got)), size);
    ASSERT_EQ(memcmp(want, got, size), 0);
}

void SeqSchedulerTester::ClearTable() {
    // REQ-SeqScheduler-063, 054, 031
    static U8 before[4096];
    static U8 after[4096];
    this->startEmpty();
    this->absRow(0, 1, "done.bin");
    this->absRow(1, 2, "run.bin");
    this->absRow(2, 3, "wait.bin");
    this->absRow(3, 3, "skip.bin", Policy::SKIP_WHEN_RUNNING);
    this->absRow(4, 50, "pend.bin");
    this->cmdSetRow(5, Mode::START_RELATIVE, 60, "rel.bin");
    this->cmdRowEnabled(5, false);
    this->absRow(this->m_rows - 1, 80, "last.bin");
    this->cmdSave();
    const FwSizeType size = this->readBytes(this->defaultFile(), before, sizeof(before));
    ASSERT_GT(size, 0U);
    this->tick();
    this->done();
    this->tick(2);
    // A row in each state, and a waiting row
    ASSERT_EQ(this->state(0), State::EXECUTED);
    ASSERT_EQ(this->state(1), State::EXECUTING);
    ASSERT_EQ(this->state(2), State::PENDING);
    ASSERT_EQ(this->state(3), State::SKIPPED);
    ASSERT_EQ(this->component.m_due.getSize(), 1U);
    const SeqScheduler::LoadState loadState = this->component.m_loadState;
    this->clearHistory();
    this->cmdClear();
    this->assertLastCmd(SeqScheduler::OPCODE_CLEAR_TABLE, Fw::CmdResponse::OK);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_TableCleared_SIZE(1);
    ASSERT_EVENTS_TableCleared(0, 7);
    ASSERT_EQ(this->component.m_loadState, loadState);
    const SeqScheduler_Row empty;
    for (FwSizeType i = 0; i < this->m_rows; i++) {
        const SeqScheduler_Row& row = this->component.m_table[i].get_row();
        ASSERT_EQ(row.get_fileName().length(), 0U) << "row " << i;
        ASSERT_EQ(row.get_enabled(), Fw::Enabled::DISABLED) << "row " << i;
        ASSERT_EQ(this->component.m_table[i].get_state(), State::PENDING) << "row " << i;
        ASSERT_EQ(row.get_time(), empty.get_time()) << "row " << i;
        ASSERT_EQ(row.get_time().get_seconds(), 0U);
        ASSERT_EQ(row.get_time().get_useconds(), 0U);
        ASSERT_EQ(row.get_mode(), Mode::ABSOLUTE) << "row " << i;
        ASSERT_EQ(row.get_busyPolicy(), Policy::WAIT_FOR_RUNNING) << "row " << i;
        ASSERT_FALSE(this->component.m_rowDue[i].due) << "row " << i;
    }
    ASSERT_EQ(this->component.m_due.getSize(), 0U);
    Fw::Time timeDue;
    Fw::String name;
    ASSERT_FALSE(this->query(0, timeDue, name));
    // The table file is byte for byte as before
    ASSERT_EQ(this->readBytes(this->defaultFile(), after, sizeof(after)), size);
    ASSERT_EQ(memcmp(before, after, size), 0);
    // No row comes due afterwards; the counts are zero and the load state is kept
    this->done();
    this->clearHistory();
    this->tick(70);
    ASSERT_from_seqRunOut_SIZE(0);
    ASSERT_EVENTS_SIZE(0);
    ASSERT_TLM_RowsPending(this->tlmHistory_RowsPending->size() - 1, 0);
    ASSERT_TLM_RowsWaiting(this->tlmHistory_RowsWaiting->size() - 1, 0);
    ASSERT_TLM_RowsExecuted(this->tlmHistory_RowsExecuted->size() - 1, 0);
    ASSERT_TLM_RowsSkipped(this->tlmHistory_RowsSkipped->size() - 1, 0);
    ASSERT_TLM_TableLoaded(this->tlmHistory_TableLoaded->size() - 1, true);
    ASSERT_TLM_Enabled(this->tlmHistory_Enabled->size() - 1, Fw::Enabled::ENABLED);
    // A row set afterwards runs when due, with no enable command; the start-relative origin is kept
    this->cmdSetRow(0, Mode::START_RELATIVE, 75, "again.bin");
    ASSERT_TRUE(this->query(0, timeDue, name));
    ASSERT_EQ(timeDue.getSeconds(), T0 + 75);
    this->tick(1);
    ASSERT_from_seqRunOut_SIZE(0);
    this->tick(1);
    this->assertRun(0, 0, "again.bin");
    // A clear of an empty table succeeds and reports no row
    this->done();
    this->cmdClear();
    this->cmdClear();
    this->assertLastCmd(SeqScheduler::OPCODE_CLEAR_TABLE, Fw::CmdResponse::OK);
    ASSERT_EVENTS_TableCleared_SIZE(2);
    ASSERT_EVENTS_TableCleared(0, 1);
    ASSERT_EVENTS_TableCleared(1, 0);
    // A clear does not enable a disabled component
    this->cmdEnabled(false);
    this->absRow(0, 90, "off.bin");
    this->cmdClear();
    ASSERT_EVENTS_TableCleared_SIZE(3);
    ASSERT_EVENTS_TableCleared(2, 1);
    ASSERT_EQ(this->component.m_enabled, Fw::Enabled::DISABLED);
    ASSERT_TLM_Enabled(this->tlmHistory_Enabled->size() - 1, Fw::Enabled::DISABLED);
    // As the first command it is preceded by the start-up load
    SeqSchedulerTester first;
    const FileRow rows[] = {
        {TimeBase::TB_WORKSTATION_TIME, T0 + 1, 0, Mode::ABSOLUTE, Policy::WAIT_FOR_RUNNING, 1, "a.bin"}};
    first.writeFile(first.defaultFile(), rows, 1);
    first.cmdClear();
    ASSERT_EQ(first.eventHistory_TableLoaded->size(), 1U);
    ASSERT_EQ(first.eventHistory_TableCleared->size(), 1U);
    ASSERT_EQ(first.eventHistory_TableCleared->at(0).rows, 1U);
    first.tick(3);
    ASSERT_EQ(first.fromPortHistory_seqRunOut->size(), 0U);
}

void SeqSchedulerTester::ClearDuringSequence() {
    // REQ-SeqScheduler-063, 030: a clear does not cancel the running sequence
    this->startEmpty();
    this->absRow(0, 1, "run.bin");
    this->absRow(1, 2, "wait.bin");
    this->absRow(2, 2, "cancel.bin", Policy::WAIT_FOR_RUNNING);
    this->tick(2);
    ASSERT_EQ(this->state(0), State::EXECUTING);
    ASSERT_EQ(this->component.m_due.getSize(), 2U);
    this->clearHistory();
    this->cmdClear();
    ASSERT_EVENTS_TableCleared(0, 3);
    ASSERT_from_seqCancelOut_SIZE(0);
    ASSERT_EQ(this->state(0), State::PENDING);
    // A row set while the sequence still runs waits for it
    this->cmdSetRow(0, Mode::ABSOLUTE, T0 + 3, "new.bin");
    this->tick(2);
    ASSERT_from_seqRunOut_SIZE(0);
    ASSERT_from_seqCancelOut_SIZE(0);
    ASSERT_EQ(this->state(0), State::PENDING);
    // The completion is reported, sets no row state and frees the component
    this->done();
    ASSERT_EVENTS_SeqCompleted_SIZE(1);
    ASSERT_EVENTS_SeqDoneUnexpected_SIZE(0);
    for (FwSizeType i = 0; i < this->m_rows; i++) {
        ASSERT_EQ(this->state(i), State::PENDING) << "row " << i;
    }
    this->tick();
    ASSERT_from_seqRunOut_SIZE(1);
    this->assertRun(0, 0, "new.bin");
    ASSERT_TLM_LastExecutedRow_SIZE(0);
}

void SeqSchedulerTester::makeSeqFile(const char* name) {
    const U8 byte = 0;
    this->writeBytes(name, &byte, 1);
}

void SeqSchedulerTester::ValidateGoodFile() {
    // REQ-SeqScheduler-068, 064
    const char seqA[] = "seqsched_ut_va.bin";
    const char seqB[] = "seqsched_ut_vb.bin";
    const char other[] = "seqsched_ut_validate.tbl";
    this->makeSeqFile(seqA);
    this->makeSeqFile(seqB);
    const FileRow rows[] = {
        {TimeBase::TB_WORKSTATION_TIME, T0 + 100, 0, Mode::ABSOLUTE, Policy::WAIT_FOR_RUNNING, 1, seqA},
        {TimeBase::TB_NONE, 0, 0, Mode::ABSOLUTE, Policy::WAIT_FOR_RUNNING, 0, ""},
        {TimeBase::TB_WORKSTATION_TIME, 5, 0, Mode::START_RELATIVE, Policy::SKIP_WHEN_RUNNING, 0, seqB}};
    this->startEmpty();
    // The file named in the command
    this->writeFile(other, rows, 3);
    this->cmdValidate(other);
    this->assertLastCmd(SeqScheduler::OPCODE_VALIDATE_TABLE, Fw::CmdResponse::OK);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_TableValidated_SIZE(1);
    ASSERT_EVENTS_TableValidated(0, other, 3);
    // With an empty name, the file a load would read
    this->writeFile(this->defaultFile(), rows, 1);
    this->cmdValidate();
    this->assertLastCmd(SeqScheduler::OPCODE_VALIDATE_TABLE, Fw::CmdResponse::OK);
    ASSERT_EVENTS_SIZE(2);
    ASSERT_EVENTS_TableValidated(1, this->defaultFile(), 1);
    // A file of zero rows is valid
    this->writeFile(other, nullptr, 0);
    this->cmdValidate(other);
    this->assertLastCmd(SeqScheduler::OPCODE_VALIDATE_TABLE, Fw::CmdResponse::OK);
    ASSERT_EVENTS_SIZE(3);
    ASSERT_EVENTS_TableValidated(2, other, 0);
    // The table was not loaded from any of them
    for (FwSizeType i = 0; i < this->m_rows; i++) {
        ASSERT_EQ(this->component.m_table[i].get_row().get_fileName().length(), 0U);
    }
    this->removeFile(seqA);
    this->removeFile(seqB);
    this->removeFile(other);
}

void SeqSchedulerTester::ValidateTouchesNothing() {
    // REQ-SeqScheduler-064, 001
    const char seqA[] = "seqsched_ut_ta.bin";
    const char good[] = "seqsched_ut_tgood.tbl";
    const char over[] = "seqsched_ut_tover.tbl";
    const char absent[] = "seqsched_ut_tabsent.tbl";
    const char corrupt[] = "seqsched_ut_tcorrupt.tbl";
    const char missing[] = "seqsched_ut_tmissing.tbl";
    static U8 bytes[8192];
    static U8 fileBefore[5][8192];
    static U8 fileAfter[8192];
    this->makeSeqFile(seqA);
    this->removeFile(missing);
    FileRow rows[10];
    for (U32 i = 0; i < 10; i++) {
        rows[i] = {TimeBase::TB_WORKSTATION_TIME, T0 + 900 + i, 0, Mode::ABSOLUTE, Policy::CANCEL_RUNNING, 1, seqA};
    }
    this->writeFile(good, rows, 3);
    this->writeFile(over, rows, 9);
    rows[1].fileName = "seqsched_ut_no_such.bin";
    this->writeFile(absent, rows, 3);
    FwSizeType size = this->buildFile(bytes, sizeof(bytes), rows, 2);
    bytes[FILE_HEADER_SIZE + 5] = static_cast<U8>(~bytes[FILE_HEADER_SIZE + 5]);
    this->writeBytes(corrupt, bytes, size);

    // A table with a row in each state, a waiting row and a running sequence
    this->startEmpty();
    this->absRow(0, 1, "done.bin");
    this->absRow(1, 2, "run.bin");
    this->absRow(2, 3, "wait.bin");
    this->absRow(3, 3, "skip.bin", Policy::SKIP_WHEN_RUNNING);
    this->absRow(4, 50, "pend.bin");
    this->cmdSetRow(5, Mode::START_RELATIVE, 60, "off.bin");
    this->cmdRowEnabled(5, false);
    this->cmdSave();
    this->tick();
    this->done();
    this->tick(2);
    ASSERT_EQ(this->state(1), State::EXECUTING);
    ASSERT_EQ(this->component.m_due.getSize(), 1U);

    const char* const files[] = {good, over, absent, corrupt, missing};
    const Fw::CmdResponse::T responses[] = {Fw::CmdResponse::OK, Fw::CmdResponse::EXECUTION_ERROR,
                                            Fw::CmdResponse::EXECUTION_ERROR, Fw::CmdResponse::EXECUTION_ERROR,
                                            Fw::CmdResponse::EXECUTION_ERROR};
    FwSizeType fileSizes[5];
    for (FwSizeType f = 0; f < 5; f++) {
        fileSizes[f] = this->readBytes(files[f], fileBefore[f], sizeof(fileBefore[f]));
    }
    static U8 tableFileBefore[8192];
    const FwSizeType tableFileSize = this->readBytes(this->defaultFile(), tableFileBefore, sizeof(tableFileBefore));
    ASSERT_GT(tableFileSize, 0U);
    // What must not change
    SeqScheduler_RowStatus rowsBefore[8];
    bool dueBefore[8];
    ASSERT_EQ(this->m_rows, 8U);
    for (FwSizeType i = 0; i < this->m_rows; i++) {
        rowsBefore[i] = this->component.m_table[i];
        dueBefore[i] = this->component.m_rowDue[i].due;
    }
    const SeqScheduler_RowStatus* const tableBefore = this->component.m_table;
    const SeqScheduler::LoadState loadStateBefore = this->component.m_loadState;
    Fw::Time timeBefore[2];
    Fw::String nameBefore[2];
    ASSERT_TRUE(this->query(0, timeBefore[0], nameBefore[0]));
    ASSERT_TRUE(this->query(1, timeBefore[1], nameBefore[1]));

    for (FwSizeType f = 0; f < 5; f++) {
        this->clearHistory();
        this->cmdValidate(files[f]);
        this->assertLastCmd(SeqScheduler::OPCODE_VALIDATE_TABLE, responses[f]);
        ASSERT_EVENTS_SIZE(1);
        ASSERT_TLM_SIZE(0);
        ASSERT_from_seqRunOut_SIZE(0);
        ASSERT_from_seqCancelOut_SIZE(0);
        ASSERT_EQ(this->component.m_table, tableBefore) << "file " << f;
        ASSERT_EQ(this->component.m_loadState, loadStateBefore) << "file " << f;
        ASSERT_EQ(this->component.m_due.getSize(), 1U) << "file " << f;
        ASSERT_EQ(this->component.m_enabled, Fw::Enabled::ENABLED);
        for (FwSizeType i = 0; i < this->m_rows; i++) {
            ASSERT_EQ(this->component.m_table[i], rowsBefore[i]) << "file " << f << " row " << i;
            ASSERT_EQ(this->component.m_rowDue[i].due, dueBefore[i]) << "file " << f << " row " << i;
        }
        Fw::Time timeDue;
        Fw::String name;
        for (FwSizeType q = 0; q < 2; q++) {
            ASSERT_TRUE(this->query(q, timeDue, name));
            ASSERT_EQ(timeDue, timeBefore[q]);
            ASSERT_EQ(name, nameBefore[q]);
        }
        ASSERT_FALSE(this->query(2, timeDue, name));
        // The file validated and the table file are as before
        ASSERT_EQ(this->readBytes(files[f], fileAfter, sizeof(fileAfter)), fileSizes[f]) << "file " << f;
        ASSERT_EQ(memcmp(fileBefore[f], fileAfter, fileSizes[f]), 0) << "file " << f;
        ASSERT_EQ(this->readBytes(this->defaultFile(), fileAfter, sizeof(fileAfter)), tableFileSize);
        ASSERT_EQ(memcmp(tableFileBefore, fileAfter, tableFileSize), 0);
    }
    ASSERT_FALSE(Os::FileSystem::exists(missing));
    // The schedule goes on: the waiting row runs after the sequence, the pending row later; telemetry counts as usual
    this->clearHistory();
    this->done();
    this->tick();
    this->assertRun(0, 2, "wait.bin");
    ASSERT_TLM_RowsExecuted(this->tlmHistory_RowsExecuted->size() - 1, 2);
    ASSERT_TLM_RowsSkipped(this->tlmHistory_RowsSkipped->size() - 1, 1);
    ASSERT_TLM_RowsPending(this->tlmHistory_RowsPending->size() - 1, 2);

    // As the first command it is preceded by the start-up load, with its own events
    SeqSchedulerTester first;
    const FileRow one[] = {
        {TimeBase::TB_WORKSTATION_TIME, T0 + 3, 0, Mode::ABSOLUTE, Policy::WAIT_FOR_RUNNING, 1, seqA}};
    first.writeFile(first.defaultFile(), one, 1);
    first.cmdValidate(corrupt);
    first.assertLastCmd(SeqScheduler::OPCODE_VALIDATE_TABLE, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EQ(first.eventHistory_TableLoaded->size(), 1U);
    ASSERT_EQ(first.eventHistory_TableValidationFailed->size(), 1U);
    ASSERT_STREQ(first.component.m_table[0].get_row().get_fileName().toChar(), seqA);
    first.tick(4);
    ASSERT_EQ(first.fromPortHistory_seqRunOut->size(), 1U);
    this->removeFile(seqA);
    for (FwSizeType f = 0; f < 4; f++) {
        this->removeFile(files[f]);
    }
}

void SeqSchedulerTester::ValidateCorruptFile() {
    // REQ-SeqScheduler-065: each load-failure reason of SDD 4.2
    static U8 bytes[4096];
    const char seqA[] = "seqsched_ut_ca.bin";
    const char name[] = "seqsched_ut_corrupt.tbl";
    this->makeSeqFile(seqA);
    const FileRow good = {TimeBase::TB_WORKSTATION_TIME, T0 + 1, 0, Mode::ABSOLUTE, Policy::WAIT_FOR_RUNNING, 1, seqA};
    const FwSizeType rowAt = FILE_HEADER_SIZE;
    this->startEmpty();
    for (FwSizeType c = 0; c < BAD_FILE_COUNT; c++) {
        SeqScheduler_LoadFailure::T reason = SeqScheduler_LoadFailure::OPEN;
        const FwSizeType size = this->badFile(c, bytes, sizeof(bytes), seqA, reason);
        this->writeBytes(name, bytes, size);
        this->clearHistory();
        this->cmdValidate(name);
        this->assertLastCmd(SeqScheduler::OPCODE_VALIDATE_TABLE, Fw::CmdResponse::EXECUTION_ERROR);
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_TableValidationFailed_SIZE(1);
        ASSERT_EVENTS_TableValidationFailed(0, name, SeqScheduler_LoadFailure(reason));
    }
    // A missing file, named and by the empty name: reason OPEN, not the WARNING_LO of a start-up load
    this->removeFile(name);
    this->clearHistory();
    this->cmdValidate(name);
    this->assertLastCmd(SeqScheduler::OPCODE_VALIDATE_TABLE, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_TableValidationFailed(0, name, SeqScheduler_LoadFailure::OPEN);
    this->clearHistory();
    this->cmdValidate();
    this->assertLastCmd(SeqScheduler::OPCODE_VALIDATE_TABLE, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_TableValidationFailed(0, this->defaultFile(), SeqScheduler_LoadFailure::OPEN);
    // A name that opens but cannot be read: a directory
    this->clearHistory();
    this->cmdValidate(".");
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_TableValidationFailed(0, ".", SeqScheduler_LoadFailure::READ);
    // A corrupt file whose rows are over the table and name absent sequence files reports the corruption only
    FileRow many[9];
    for (U32 i = 0; i < 9; i++) {
        many[i] = good;
        many[i].fileName = "seqsched_ut_no_such.bin";
    }
    const FwSizeType size = this->buildFile(bytes, sizeof(bytes), many, 9);
    bytes[rowAt + 5] = static_cast<U8>(~bytes[rowAt + 5]);
    this->writeBytes(name, bytes, size);
    this->clearHistory();
    this->cmdValidate(name);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_TableValidationFailed(0, name, SeqScheduler_LoadFailure::CHECKSUM);
    this->removeFile(name);
    this->removeFile(seqA);
}

void SeqSchedulerTester::ValidateRowsOver() {
    // REQ-SeqScheduler-066, 068
    const char seqA[] = "seqsched_ut_oa.bin";
    const char name[] = "seqsched_ut_over.tbl";
    this->makeSeqFile(seqA);
    FileRow rows[9];
    for (U32 i = 0; i < 9; i++) {
        rows[i] = {TimeBase::TB_WORKSTATION_TIME, T0 + 100 + i, 0, Mode::ABSOLUTE, Policy::WAIT_FOR_RUNNING, 1, seqA};
    }
    this->startEmpty();
    ASSERT_EQ(this->m_rows, 8U);
    this->writeFile(name, rows, 9);
    this->cmdValidate(name);
    this->assertLastCmd(SeqScheduler::OPCODE_VALIDATE_TABLE, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_TableValidationRowsOver_SIZE(1);
    ASSERT_EVENTS_TableValidationRowsOver(0, name, 9, 8);
    // Exactly as many rows as the table passes
    this->writeFile(name, rows, 8);
    this->clearHistory();
    this->cmdValidate(name);
    this->assertLastCmd(SeqScheduler::OPCODE_VALIDATE_TABLE, Fw::CmdResponse::OK);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_TableValidated(0, name, 8);
    // The same over-long file loads, with the rows that fit (REQ-SeqScheduler-052)
    this->writeFile(this->defaultFile(), rows, 9);
    this->clearHistory();
    this->cmdLoad();
    this->assertLastCmd(SeqScheduler::OPCODE_LOAD_TABLE, Fw::CmdResponse::OK);
    ASSERT_EVENTS_TableFileRowsDropped_SIZE(1);
    this->removeFile(name);
    this->removeFile(seqA);
}

void SeqSchedulerTester::ValidateSeqFileNotOpened() {
    // REQ-SeqScheduler-067, 066
    const char seqA[] = "seqsched_ut_sa.bin";
    const char name[] = "seqsched_ut_seq.tbl";
    const char* const absent[] = {"seqsched_ut_no0.bin", "seqsched_ut_no1.bin", "seqsched_ut_no2.bin",
                                  "seqsched_ut_no3.bin", "seqsched_ut_no4.bin"};
    this->makeSeqFile(seqA);
    for (FwSizeType i = 0; i < 5; i++) {
        this->removeFile(absent[i]);
    }
    this->startEmpty();
    ASSERT_EQ(this->m_rows, 8U);
    const FileRow present = {TimeBase::TB_WORKSTATION_TIME, T0 + 100, 0,   Mode::ABSOLUTE,
                             Policy::WAIT_FOR_RUNNING,      1,        seqA};
    const FileRow empty = {TimeBase::TB_NONE, 0, 0, Mode::ABSOLUTE, Policy::WAIT_FOR_RUNNING, 0, ""};
    FileRow rows[9];
    // One absent file, in a disabled row; empty rows are not checked
    rows[0] = present;
    rows[1] = empty;
    rows[2] = present;
    rows[2].fileName = absent[0];
    rows[2].enabled = 0;
    this->writeFile(name, rows, 3);
    this->cmdValidate(name);
    this->assertLastCmd(SeqScheduler::OPCODE_VALIDATE_TABLE, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_TableValidationSeqFileNotOpened_SIZE(1);
    ASSERT_EVENTS_TableValidationSeqFileNotOpened(0, 2, absent[0], Os::FileStatus::DOESNT_EXIST);
    // The sequence files are checked while the component is disabled too
    this->cmdEnabled(false);
    this->clearHistory();
    this->cmdValidate(name);
    this->assertLastCmd(SeqScheduler::OPCODE_VALIDATE_TABLE, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_TableValidationSeqFileNotOpened(0, 2, absent[0], Os::FileStatus::DOESNT_EXIST);
    this->cmdEnabled(true);
    // Four absent files, enabled and disabled: four events and no count
    for (U32 i = 0; i < 8; i++) {
        rows[i] = (i % 2 == 0) ? present : empty;
    }
    for (U32 i = 0; i < 4; i++) {
        rows[2 * i].fileName = absent[i];
        rows[2 * i].enabled = static_cast<U8>(i % 2);
    }
    this->writeFile(name, rows, 8);
    this->clearHistory();
    this->cmdValidate(name);
    this->assertLastCmd(SeqScheduler::OPCODE_VALIDATE_TABLE, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EVENTS_SIZE(4);
    ASSERT_EVENTS_TableValidationSeqFileNotOpened_SIZE(4);
    for (U32 i = 0; i < 4; i++) {
        ASSERT_EVENTS_TableValidationSeqFileNotOpened(i, 2 * i, absent[i], Os::FileStatus::DOESNT_EXIST);
    }
    ASSERT_EVENTS_TableValidationSeqFilesNotReported_SIZE(0);
    // Five: four events and a count of one; the same absent file is counted once per row
    rows[1] = present;
    rows[1].fileName = absent[0];
    this->writeFile(name, rows, 8);
    this->clearHistory();
    this->cmdValidate(name);
    this->assertLastCmd(SeqScheduler::OPCODE_VALIDATE_TABLE, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EVENTS_SIZE(5);
    ASSERT_EVENTS_TableValidationSeqFileNotOpened_SIZE(4);
    ASSERT_EVENTS_TableValidationSeqFileNotOpened(0, 0, absent[0], Os::FileStatus::DOESNT_EXIST);
    ASSERT_EVENTS_TableValidationSeqFileNotOpened(1, 1, absent[0], Os::FileStatus::DOESNT_EXIST);
    ASSERT_EVENTS_TableValidationSeqFileNotOpened(2, 2, absent[1], Os::FileStatus::DOESNT_EXIST);
    ASSERT_EVENTS_TableValidationSeqFileNotOpened(3, 4, absent[2], Os::FileStatus::DOESNT_EXIST);
    ASSERT_EVENTS_TableValidationSeqFilesNotReported_SIZE(1);
    ASSERT_EVENTS_TableValidationSeqFilesNotReported(0, 1);
    // An over-long file with an absent sequence file reports both faults; a row beyond the table is not checked
    for (U32 i = 0; i < 9; i++) {
        rows[i] = present;
    }
    rows[7].fileName = absent[3];
    rows[8].fileName = absent[4];
    this->writeFile(name, rows, 9);
    this->clearHistory();
    this->cmdValidate(name);
    this->assertLastCmd(SeqScheduler::OPCODE_VALIDATE_TABLE, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EVENTS_SIZE(2);
    ASSERT_EVENTS_TableValidationRowsOver(0, name, 9, 8);
    ASSERT_EVENTS_TableValidationSeqFileNotOpened_SIZE(1);
    ASSERT_EVENTS_TableValidationSeqFileNotOpened(0, 7, absent[3], Os::FileStatus::DOESNT_EXIST);
    // A sequence file that exists without read permission is reported with its status
    if (geteuid() != 0) {
        ASSERT_EQ(chmod(seqA, 0), 0);
        this->writeFile(name, &present, 1);
        this->clearHistory();
        this->cmdValidate(name);
        this->assertLastCmd(SeqScheduler::OPCODE_VALIDATE_TABLE, Fw::CmdResponse::EXECUTION_ERROR);
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_TableValidationSeqFileNotOpened(0, 0, seqA, Os::FileStatus::NO_PERMISSION);
        ASSERT_EQ(chmod(seqA, 0600), 0);
    }
    this->removeFile(name);
    this->removeFile(seqA);
}

void SeqSchedulerTester::ValidateDelaysTicks() {
    // REQ-SeqScheduler-064, 021, 010: ticks counted while a validation is handled are handled after it
    const char name[] = "seqsched_ut_delay.tbl";
    this->writeFile(name, nullptr, 0);
    this->startEmpty();
    this->paramSet_LATE_TOLERANCE_SEC(3, Fw::ParamValid::VALID);
    this->paramSend_LATE_TOLERANCE_SEC(0, 0);
    this->absRow(0, 2, "late.bin");  // four seconds late when the ticks are handled
    this->absRow(1, 4, "ok.bin");    // two seconds late
    this->clearHistory();
    // The command is queued; six ticks arrive before it is handled
    this->sendCmd_VALIDATE_TABLE(0, ++this->m_cmdSeq, Fw::String(name));
    this->setTime(this->m_seconds + 6, this->m_useconds, this->m_base);
    for (U32 i = 0; i < 6; i++) {
        this->invoke_to_run(0, 0);
    }
    this->component.doDispatch();
    this->assertLastCmd(SeqScheduler::OPCODE_VALIDATE_TABLE, Fw::CmdResponse::OK);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_TableValidated_SIZE(1);
    ASSERT_from_seqRunOut_SIZE(0);
    ASSERT_EQ(this->state(0), State::PENDING);
    this->component.doDispatch();
    ASSERT_EQ(this->state(0), State::SKIPPED);
    ASSERT_EVENTS_RowLate_SIZE(1);
    ASSERT_EQ(this->eventHistory_RowLate->at(0).row, 0U);
    this->assertRun(0, 1, "ok.bin");
    this->removeFile(name);
}

void SeqSchedulerTester::LoadNotionalSeqFiles() {
    // REQ-SeqScheduler-069, 067, 073
    const char notional[] = "seqsched_ut_notional.bin";
    this->removeFile(notional);
    const FileRow rows[] = {
        {TimeBase::TB_WORKSTATION_TIME, T0 + 2, 0, Mode::ABSOLUTE, Policy::WAIT_FOR_RUNNING, 1, notional}};
    this->writeFile(this->defaultFile(), rows, 1);
    // At the start-up load
    this->tick();
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_TableLoaded_SIZE(1);
    ASSERT_EVENTS_TableLoaded(0, this->defaultFile(), 1);
    ASSERT_TLM_TableLoaded(this->tlmHistory_TableLoaded->size() - 1, true);
    // On LOAD_TABLE
    this->clearHistory();
    this->cmdLoad();
    this->assertLastCmd(SeqScheduler::OPCODE_LOAD_TABLE, Fw::CmdResponse::OK);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_TableLoaded_SIZE(1);
    ASSERT_EQ(this->component.m_table[0].get_row().get_enabled(), Fw::Enabled::ENABLED);
    ASSERT_STREQ(this->component.m_table[0].get_row().get_fileName().toChar(), notional);
    // VALIDATE_TABLE of the same file fails
    this->clearHistory();
    this->cmdValidate();
    this->assertLastCmd(SeqScheduler::OPCODE_VALIDATE_TABLE, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_TableValidationSeqFileNotOpened(0, 0, notional, Os::FileStatus::DOESNT_EXIST);
    // The row is run when due and becomes FAILED on the sequencer's error report
    this->clearHistory();
    this->tick(2);
    this->assertRun(0, 0, notional);
    ASSERT_FALSE(Os::FileSystem::exists(notional));
    this->done(Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EQ(this->state(0), State::FAILED);
    ASSERT_EVENTS_SeqCompleted_SIZE(1);
    ASSERT_EVENTS_SeqFailed_SIZE(1);
    ASSERT_EVENTS_SeqFailed(0, 0, Fw::CmdResponse::EXECUTION_ERROR);
}

void SeqSchedulerTester::FailedByEachResponse() {
    // REQ-SeqScheduler-073, 020, 028: every response other than OK makes the row FAILED, with the response reported
    const Fw::CmdResponse::T responses[] = {Fw::CmdResponse::INVALID_OPCODE,
                                            Fw::CmdResponse::VALIDATION_ERROR,
                                            Fw::CmdResponse::FORMAT_ERROR,
                                            Fw::CmdResponse::EXECUTION_ERROR,
                                            Fw::CmdResponse::BUSY,
                                            Fw::CmdResponse::CLEARED,
                                            Fw::CmdResponse::DISPATCHED_UNTRACKED};
    static_assert(FW_NUM_ARRAY_ELEMENTS(responses) + 1 == Fw::CmdResponse::NUM_CONSTANTS,
                  "Every response other than OK is tried");
    this->startEmpty();
    for (FwSizeType i = 0; i < FW_NUM_ARRAY_ELEMENTS(responses); i++) {
        // SET_ROW returns the row to PENDING, also from FAILED, and it runs when due
        this->absRow(0, this->m_seconds - T0 + 1, "a.bin");
        ASSERT_EQ(this->state(0), State::PENDING) << i;
        this->clearHistory();
        this->tick();
        this->assertRun(0, 0, "a.bin");
        this->done(responses[i]);
        ASSERT_EQ(this->state(0), State::FAILED) << i;
        ASSERT_EVENTS_SeqCompleted_SIZE(1);
        ASSERT_EVENTS_SeqCompleted(0, 0, responses[i]);
        ASSERT_EVENTS_SeqFailed_SIZE(1);
        ASSERT_EVENTS_SeqFailed(0, 0, responses[i]);
        // The FAILED row is not run again
        this->tick(3);
        ASSERT_from_seqRunOut_SIZE(1);
        ASSERT_EQ(this->state(0), State::FAILED) << i;
    }
    // A report of OK emits no SeqFailed
    this->absRow(0, this->m_seconds - T0 + 1, "a.bin");
    ASSERT_EQ(this->state(0), State::PENDING);
    this->clearHistory();
    this->tick();
    this->assertRun(0, 0, "a.bin");
    this->done(Fw::CmdResponse::OK);
    ASSERT_EQ(this->state(0), State::EXECUTED);
    ASSERT_EVENTS_SeqCompleted_SIZE(1);
    ASSERT_EVENTS_SeqFailed_SIZE(0);
}

void SeqSchedulerTester::FailedRowReplaced() {
    // REQ-SeqScheduler-073, 030, 020: a non-OK report for a replaced row is reported and changes no row's state
    this->startEmpty();
    // Replaced by SET_ROW
    this->absRow(0, 1, "a.bin");
    this->tick();
    ASSERT_EQ(this->state(0), State::EXECUTING);
    this->cmdSetRow(0, Mode::ABSOLUTE, T0 + 500, "b.bin");
    this->clearHistory();
    this->done(Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EVENTS_SeqFailed_SIZE(1);
    ASSERT_EVENTS_SeqFailed(0, 0, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_TLM_LastExecutedRow_SIZE(0);
    for (FwSizeType row = 0; row < this->m_rows; row++) {
        ASSERT_EQ(this->state(row), State::PENDING) << row;
    }
    // Replaced by a load
    this->absRow(1, 2, "c.bin");
    this->tick();
    ASSERT_EQ(this->state(1), State::EXECUTING);
    this->cmdSave();
    this->cmdLoad();
    this->assertLastCmd(SeqScheduler::OPCODE_LOAD_TABLE, Fw::CmdResponse::OK);
    this->clearHistory();
    this->done(Fw::CmdResponse::BUSY);
    ASSERT_EVENTS_SeqFailed_SIZE(1);
    ASSERT_EVENTS_SeqFailed(0, 1, Fw::CmdResponse::BUSY);
    ASSERT_TLM_LastExecutedRow_SIZE(0);
    for (FwSizeType row = 0; row < this->m_rows; row++) {
        ASSERT_EQ(this->state(row), State::PENDING) << row;
    }
    // Replaced by CLEAR_TABLE
    this->tick();  // row 1, 1 s past its time, is run again
    ASSERT_EQ(this->state(1), State::EXECUTING);
    this->cmdClear();
    this->clearHistory();
    this->done(Fw::CmdResponse::FORMAT_ERROR);
    ASSERT_EVENTS_SeqFailed_SIZE(1);
    ASSERT_EVENTS_SeqFailed(0, 1, Fw::CmdResponse::FORMAT_ERROR);
    ASSERT_TLM_LastExecutedRow_SIZE(0);
    for (FwSizeType row = 0; row < this->m_rows; row++) {
        ASSERT_EQ(this->state(row), State::PENDING) << row;
    }
}

void SeqSchedulerTester::CancelledRowFailed() {
    // REQ-SeqScheduler-073, 015: the cancelled row is FAILED on the cancel's error report; the cancel row then runs
    this->startEmpty();
    this->absRow(0, 1, "a.bin");
    this->absRow(1, 2, "b.bin", Policy::CANCEL_RUNNING);
    this->tick(2);
    ASSERT_from_seqCancelOut_SIZE(1);
    ASSERT_EQ(this->state(0), State::EXECUTING);
    this->done(Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EQ(this->state(0), State::FAILED);
    ASSERT_EVENTS_SeqFailed_SIZE(1);
    ASSERT_EVENTS_SeqFailed(0, 0, Fw::CmdResponse::EXECUTION_ERROR);
    this->tick();
    this->assertRun(1, 1, "b.bin");
    ASSERT_EQ(this->state(0), State::FAILED);
}

void SeqSchedulerTester::RowWaitingEvent() {
    // REQ-SeqScheduler-074: one RowWaiting per wait, with the row and the running row
    this->startEmpty();
    this->absRow(0, 1, "a.bin");
    this->absRow(1, 2, "b.bin");
    this->absRow(2, 2, "skip.bin", Policy::SKIP_WHEN_RUNNING);
    this->absRow(3, 1, "c.bin");
    // Row 0 is run on the tick it is found due; row 3, found due on that tick behind it, waits
    this->tick();
    this->assertRun(0, 0, "a.bin");
    ASSERT_EVENTS_RowWaiting_SIZE(1);
    ASSERT_EVENTS_RowWaiting(0, 3, 0);
    // Row 1 is found due while the sequence runs; the SKIP_WHEN_RUNNING row emits none
    this->tick();
    ASSERT_EVENTS_RowWaiting_SIZE(2);
    ASSERT_EVENTS_RowWaiting(1, 1, 0);
    ASSERT_EQ(this->state(2), State::SKIPPED);
    // None on later ticks of the same wait, also after the running row has changed
    this->tick(3);
    ASSERT_EVENTS_RowWaiting_SIZE(2);
    this->done();
    this->tick();
    this->assertRun(1, 3, "c.bin");
    this->tick(2);
    ASSERT_EQ(this->state(1), State::PENDING);
    ASSERT_EVENTS_RowWaiting_SIZE(2);
    // A CANCEL_RUNNING row emits none
    U32 now = this->m_seconds - T0;
    this->absRow(4, now + 1, "x.bin", Policy::CANCEL_RUNNING);
    this->tick();
    ASSERT_from_seqCancelOut_SIZE(1);
    this->tick();
    ASSERT_EVENTS_RowWaiting_SIZE(2);
    this->done(Fw::CmdResponse::EXECUTION_ERROR);
    this->tick();
    this->assertRun(2, 4, "x.bin");
    // A WAIT_FOR_RUNNING row skipped as late on the tick it is found due emits none
    now = this->m_seconds - T0;
    this->absRow(5, now + 1, "late.bin");
    this->tickBatch(3);
    ASSERT_EQ(this->state(5), State::SKIPPED);
    ASSERT_EVENTS_RowLate_SIZE(1);
    ASSERT_EVENTS_RowWaiting_SIZE(2);
    // A waiting row returned to PENDING by a load and found due again emits it again
    now = this->m_seconds - T0;
    this->absRow(6, now + 1, "w.bin");
    this->tick();
    ASSERT_EVENTS_RowWaiting_SIZE(3);
    ASSERT_EVENTS_RowWaiting(2, 6, 4);
    this->cmdSave();
    this->cmdLoad();
    this->assertLastCmd(SeqScheduler::OPCODE_LOAD_TABLE, Fw::CmdResponse::OK);
    ASSERT_EQ(this->component.m_due.getSize(), 0U);
    this->tick();
    ASSERT_EVENTS_RowWaiting_SIZE(4);
    ASSERT_EVENTS_RowWaiting(3, 6, 4);
    this->tick(2);
    ASSERT_EVENTS_RowWaiting_SIZE(4);
}

void SeqSchedulerTester::RowWaitingBounded() {
    // REQ-SeqScheduler-079, 074: at most four RowWaiting per tick, the rest on the following ticks
    this->startEmpty();
    this->absRow(0, 1, "run.bin");
    for (FwSizeType row = 1; row < 7; row++) {
        this->absRow(row, 2, "wait.bin");
    }
    this->tick();
    this->assertRun(0, 0, "run.bin");
    this->clearHistory();
    this->tick();
    ASSERT_EVENTS_RowWaiting_SIZE(4);
    for (U32 i = 0; i < 4; i++) {
        ASSERT_EVENTS_RowWaiting(i, i + 1, 0);
    }
    // Before the second tick: row 5 is disabled, the sequence is reported complete; the tick runs row 1
    this->cmdRowEnabled(5, false);
    this->done();
    this->clearHistory();
    this->tick();
    this->assertRun(0, 1, "wait.bin");
    ASSERT_EVENTS_RowWaiting_SIZE(1);
    ASSERT_EVENTS_RowWaiting(0, 6, 1);
    this->tick(2);
    ASSERT_EVENTS_RowWaiting_SIZE(1);  // each row once
    // Ten rows: four, four, two
    const U32 now = this->m_seconds - T0;
    for (FwSizeType row = 10; row < 20; row++) {
        this->absRow(row, now + 1, "ten.bin");
    }
    this->clearHistory();
    this->tick();
    ASSERT_EVENTS_RowWaiting_SIZE(4);
    ASSERT_EVENTS_RowWaiting(0, 10, 1);
    ASSERT_EVENTS_RowWaiting(3, 13, 1);
    this->clearHistory();
    this->tick();
    ASSERT_EVENTS_RowWaiting_SIZE(4);
    ASSERT_EVENTS_RowWaiting(0, 14, 1);
    ASSERT_EVENTS_RowWaiting(3, 17, 1);
    this->clearHistory();
    this->tick();
    ASSERT_EVENTS_RowWaiting_SIZE(2);
    ASSERT_EVENTS_RowWaiting(0, 18, 1);
    ASSERT_EVENTS_RowWaiting(1, 19, 1);
    this->clearHistory();
    this->tick(2);
    ASSERT_EVENTS_RowWaiting_SIZE(0);
}

void SeqSchedulerTester::MaxWaitSkips() {
    // REQ-SeqScheduler-075, 014, 015: a waiting row over MAX_WAIT_SEC past due is SKIPPED
    this->setMaxWait(5);
    this->startEmpty();
    this->absRow(0, 1, "long.bin");
    this->absRow(1, 2, "abs.bin");
    this->cmdSetRow(2, Mode::START_RELATIVE, 2, "rel.bin");  // due on the same tick as row 1
    this->tick(2);
    ASSERT_EQ(this->component.m_due.getSize(), 2U);
    this->tick(5);  // 5 s past due: not above the limit
    ASSERT_EQ(this->state(1), State::PENDING);
    ASSERT_EQ(this->state(2), State::PENDING);
    ASSERT_EVENTS_RowWaitExceeded_SIZE(0);
    this->tick();  // 6 s past due
    ASSERT_EQ(this->state(1), State::SKIPPED);
    ASSERT_EQ(this->state(2), State::SKIPPED);
    ASSERT_EVENTS_RowWaitExceeded_SIZE(2);
    ASSERT_EVENTS_RowWaitExceeded(0, 1);
    ASSERT_EVENTS_RowWaitExceeded(1, 2);
    this->done();
    this->tick(2);
    ASSERT_from_seqRunOut_SIZE(1);  // the completion report runs no row
    // A row that has waited for less is run on the tick after the completion report
    U32 now = this->m_seconds - T0;
    this->absRow(3, now + 1, "long2.bin");
    this->absRow(4, now + 2, "less.bin");
    this->tick(5);  // row 4 is 3 s past due
    ASSERT_EQ(this->state(4), State::PENDING);
    this->done();
    this->tick();
    this->assertRun(2, 4, "less.bin");
    ASSERT_EVENTS_RowWaitExceeded_SIZE(2);
    // A CANCEL_RUNNING row waiting for its cancel report is not skipped
    now = this->m_seconds - T0;
    this->absRow(5, now + 1, "cancel.bin", Policy::CANCEL_RUNNING);
    this->clearHistory();
    this->tick(101);
    ASSERT_from_seqCancelOut_SIZE(1);
    ASSERT_EQ(this->state(5), State::PENDING);
    ASSERT_EVENTS_RowWaitExceeded_SIZE(0);
    this->done(Fw::CmdResponse::EXECUTION_ERROR);
    this->tick();
    this->assertRun(0, 5, "cancel.bin");
}

void SeqSchedulerTester::MaxWaitFirstTick() {
    // REQ-SeqScheduler-075: a row is not judged against MAX_WAIT_SEC on the tick that finds it due
    this->paramSet_LATE_TOLERANCE_SEC(3, Fw::ParamValid::VALID);
    this->paramSend_LATE_TOLERANCE_SEC(0, 0);
    this->setMaxWait(1);
    this->startEmpty();
    this->absRow(0, 1, "a.bin");
    this->tickBatch(3);  // first found 2 s past due, no sequence running
    this->assertRun(0, 0, "a.bin");
    ASSERT_EQ(this->eventHistory_SeqRun->at(0).lateMs, 2000U);
    const U32 now = this->m_seconds - T0;
    this->absRow(1, now + 1, "b.bin");
    this->tickBatch(3);  // first found 2 s past due while the sequence runs
    ASSERT_EQ(this->state(1), State::PENDING);
    ASSERT_EVENTS_RowWaiting_SIZE(1);
    ASSERT_EVENTS_RowWaitExceeded_SIZE(0);
    this->tick();
    ASSERT_EQ(this->state(1), State::SKIPPED);
    ASSERT_EVENTS_RowWaitExceeded_SIZE(1);
    ASSERT_EVENTS_RowWaitExceeded(0, 1);
    ASSERT_from_seqRunOut_SIZE(1);
}

void SeqSchedulerTester::MaxWaitTimeChange() {
    // REQ-SeqScheduler-078, 075, 077: time past due is counted on ticks, whatever system time does
    this->setMaxWait(5);
    this->startEmpty();
    this->absRow(0, 1, "long.bin");
    this->absRow(1, 2, "w.bin");
    this->tick(2);
    ASSERT_EQ(this->component.m_due.getSize(), 1U);
    // System time jumps forward an hour: the row is not skipped early
    this->setTime(this->m_seconds + 3600, 0);
    this->tick(3);
    ASSERT_EQ(this->state(1), State::PENDING);
    ASSERT_EVENTS_RowWaitExceeded_SIZE(0);
    this->done();
    this->tick();  // four ticks after the tick that found it due, at its time
    this->assertRun(1, 1, "w.bin");
    ASSERT_EQ(this->eventHistory_SeqRun->at(1).lateMs, 4000U);
    // A change of time base does not keep a waiting ABSOLUTE row
    const U32 now = this->m_seconds - T0;
    this->absRow(2, now + 1, "kept.bin");
    this->tick();
    ASSERT_EQ(this->component.m_due.getSize(), 1U);
    this->setTime(this->m_seconds, 0, TimeBase::TB_SC_TIME);
    this->tick(5);
    ASSERT_EQ(this->state(2), State::PENDING);
    ASSERT_EVENTS_RowWaitExceeded_SIZE(0);
    this->tick();
    ASSERT_EQ(this->state(2), State::SKIPPED);
    ASSERT_EVENTS_RowWaitExceeded_SIZE(1);
    ASSERT_EVENTS_RowWaitExceeded(0, 2);
}

void SeqSchedulerTester::MaxWaitBeforeRun() {
    // REQ-SeqScheduler-075, 017: a row over the limit on the tick after the completion report is skipped, not run
    this->setMaxWait(5);
    this->startEmpty();
    this->absRow(0, 1, "long.bin");
    this->absRow(1, 2, "old.bin");
    this->absRow(2, 6, "new.bin");
    this->tick(7);  // row 1 is 5 s past due, row 2 is 1 s
    ASSERT_EQ(this->state(1), State::PENDING);
    ASSERT_EQ(this->component.m_due.getSize(), 2U);
    this->done();
    this->clearHistory();
    this->tick();
    ASSERT_EQ(this->state(1), State::SKIPPED);
    ASSERT_EVENTS_RowWaitExceeded_SIZE(1);
    ASSERT_EVENTS_RowWaitExceeded(0, 1);
    ASSERT_from_seqRunOut_SIZE(1);
    this->assertRun(0, 2, "new.bin");
    ASSERT_EQ(this->eventHistory_SeqRun->at(0).lateMs, 2000U);
}

void SeqSchedulerTester::MaxWaitReread() {
    // REQ-SeqScheduler-075, 076: MAX_WAIT_SEC is read each tick
    this->setMaxWait(0);
    this->startEmpty();
    this->absRow(0, 1, "long.bin");
    this->absRow(1, 2, "w.bin");
    this->tick(12);  // row 1 has waited 10 s
    ASSERT_EQ(this->state(1), State::PENDING);
    this->setMaxWait(5);
    ASSERT_EQ(this->state(1), State::PENDING);
    this->tick();
    ASSERT_EQ(this->state(1), State::SKIPPED);
    ASSERT_EVENTS_RowWaitExceeded_SIZE(1);
    ASSERT_EVENTS_RowWaitExceeded(0, 1);
    // Set back to 0, a row waiting longer is kept
    const U32 now = this->m_seconds - T0;
    this->absRow(2, now + 1, "kept.bin");
    this->tick(6);  // 5 s past due
    ASSERT_EQ(this->state(2), State::PENDING);
    this->setMaxWait(0);
    this->tick(20);
    ASSERT_EQ(this->state(2), State::PENDING);
    ASSERT_EVENTS_RowWaitExceeded_SIZE(1);
    this->done();
    this->tick();
    this->assertRun(1, 2, "kept.bin");
}

void SeqSchedulerTester::SeqRunLateness() {
    // REQ-SeqScheduler-077, 078: SeqRun gives the time past due on the tick count in whole milliseconds
    this->paramSet_LATE_TOLERANCE_SEC(3, Fw::ParamValid::VALID);
    this->paramSend_LATE_TOLERANCE_SEC(0, 0);
    this->startEmpty();
    // A relative row run on its due tick
    this->cmdSetRow(0, Mode::START_RELATIVE, 3, "rel.bin");
    this->tick(2);
    ASSERT_from_seqRunOut_SIZE(0);
    this->tick();
    this->assertRun(0, 0, "rel.bin");
    ASSERT_EQ(this->eventHistory_SeqRun->at(0).lateMs, 0U);
    this->done();
    // An ABSOLUTE row found 1.5 s past its time
    this->cmdSetRow(1, Mode::ABSOLUTE, this->m_seconds, "abs.bin", Policy::WAIT_FOR_RUNNING, 500000);
    this->tickBatch(2);
    this->assertRun(1, 1, "abs.bin");
    ASSERT_EQ(this->eventHistory_SeqRun->at(1).lateMs, 1500U);
    this->done();
    // One found 1999 microseconds past its time: rounded down
    this->cmdSetRow(2, Mode::ABSOLUTE, this->m_seconds + 1, "usec.bin");
    this->setTime(this->m_seconds, 1999);
    this->tick();
    this->assertRun(2, 2, "usec.bin");
    ASSERT_EQ(this->eventHistory_SeqRun->at(2).lateMs, 1U);
    this->done();
    // A row run after waiting seven ticks past its due tick
    this->setTime(this->m_seconds, 0);
    const U32 now = this->m_seconds - T0;
    this->absRow(3, now + 1, "long.bin");
    this->absRow(4, now + 2, "w.bin");
    this->tick(8);
    ASSERT_EQ(this->state(4), State::PENDING);
    this->done();
    this->tick();
    this->assertRun(4, 4, "w.bin");
    ASSERT_EQ(this->eventHistory_SeqRun->at(4).lateMs, 7000U);
}

// TESTS-END

}  // namespace Svc

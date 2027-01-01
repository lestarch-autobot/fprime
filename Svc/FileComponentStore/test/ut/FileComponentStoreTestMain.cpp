// ======================================================================
// \title  FileComponentStoreTestMain.cpp
// \brief  cpp file for FileComponentStore component test main function
//
// One test for each row of the unit-test list of the SDD, with the same name. A test that applies to both
// write modes runs once in each.
// ======================================================================

#include "STest/Random/Random.hpp"
#include "Svc/FileComponentStore/test/ut/FileComponentStoreTester.hpp"
#include "Svc/FileComponentStore/test/ut/Rules.hpp"

namespace {

using Tester = Svc::FileComponentStoreTester;
using Mode = Svc::FileComponentStore_WriteMode;

//! Run a test on a fresh directory and component, once in each of the given write modes
void run(void (Tester::*test)(), std::initializer_list<Mode::T> modes) {
    for (const Mode::T mode : modes) {
        SCOPED_TRACE((mode == Mode::ON_REQUEST) ? "ON_REQUEST" : "ON_SCHEDULE");
        Svc::TestEnvironment environment;
        Tester tester(environment, mode);
        (tester.*test)();
    }
}

const std::initializer_list<Mode::T> BOTH = {Mode::ON_REQUEST, Mode::ON_SCHEDULE};
const std::initializer_list<Mode::T> REQUEST = {Mode::ON_REQUEST};
const std::initializer_list<Mode::T> SCHEDULE = {Mode::ON_SCHEDULE};

}  // namespace

// SVC-FCS-001, SVC-FCS-002, SVC-FCS-003, SVC-FCS-005, SVC-FCS-037
TEST(FileComponentStore, StoreLoad) {
    run(&Tester::StoreLoad, BOTH);
}

// SVC-FCS-004
TEST(FileComponentStore, AsyncReturn) {
    run(&Tester::AsyncReturn, BOTH);
}

// SVC-FCS-006
TEST(FileComponentStore, LoadReadsStorage) {
    run(&Tester::LoadReadsStorage, BOTH);
}

// SVC-FCS-008
TEST(FileComponentStore, Restart) {
    Tester::Restart(Mode::ON_REQUEST);
    Tester::Restart(Mode::ON_SCHEDULE);
}

// SVC-FCS-007
TEST(FileComponentStore, ClientIsolation) {
    run(&Tester::ClientIsolation, BOTH);
}

// SVC-FCS-009, SVC-FCS-010
TEST(FileComponentStore, TwoCopies) {
    run(&Tester::TwoCopies, BOTH);
}

// SVC-FCS-011
TEST(FileComponentStore, ReplaceOrder) {
    run(&Tester::ReplaceOrder, BOTH);
}

// SVC-FCS-011, SVC-FCS-014
TEST(FileComponentStore, GenerationWrap) {
    run(&Tester::GenerationWrap, BOTH);
}

// SVC-FCS-012
TEST(FileComponentStore, AtomicReplace) {
    run(&Tester::AtomicReplace, BOTH);
}

// SVC-FCS-013, SVC-FCS-040
TEST(FileComponentStore, InterruptedStore) {
    for (const Mode::T mode : BOTH) {
        // SVC-FCS-040: an Os call fails
        Tester::InterruptedStore(mode, false);
        // SVC-FCS-013: the process is killed at an Os call
        Tester::InterruptedStore(mode, true);
    }
}

// SVC-FCS-014
TEST(FileComponentStore, NewestValidCopy) {
    run(&Tester::NewestValidCopy, BOTH);
}

// SVC-FCS-015, SVC-FCS-016
TEST(FileComponentStore, OneCopyBad) {
    run(&Tester::OneCopyBad, REQUEST);
}

// SVC-FCS-017, SVC-FCS-022
TEST(FileComponentStore, BothCopiesBad) {
    run(&Tester::BothCopiesBad, REQUEST);
}

// SVC-FCS-018, SVC-FCS-022
TEST(FileComponentStore, NotFound) {
    run(&Tester::NotFound, BOTH);
}

// SVC-FCS-019, SVC-FCS-022
TEST(FileComponentStore, TagMismatch) {
    run(&Tester::TagMismatch, BOTH);
}

// SVC-FCS-020, SVC-FCS-022
TEST(FileComponentStore, BufferTooSmall) {
    run(&Tester::BufferTooSmall, BOTH);
}

// SVC-FCS-021
TEST(FileComponentStore, FailurePrecedence) {
    run(&Tester::FailurePrecedence, BOTH);
}

// SVC-FCS-023
TEST(FileComponentStore, StorageError) {
    run(&Tester::StorageError, BOTH);
}

// SVC-FCS-024
TEST(FileComponentStore, WriteOnRequest) {
    run(&Tester::WriteOnRequest, REQUEST);
}

// SVC-FCS-025
TEST(FileComponentStore, WriteOnSchedule) {
    run(&Tester::WriteOnSchedule, SCHEDULE);
}

// SVC-FCS-026
TEST(FileComponentStore, Superseded) {
    run(&Tester::Superseded, SCHEDULE);
}

// SVC-FCS-027
TEST(FileComponentStore, ModeIgnoresConnection) {
    Tester::ModeIgnoresConnection(true);
    Tester::ModeIgnoresConnection(false);
}

// SVC-FCS-044, SVC-FCS-005
TEST(FileComponentStore, LoadHeldStore) {
    run(&Tester::LoadHeldStore, SCHEDULE);
}

// SVC-FCS-044, SVC-FCS-019, SVC-FCS-020
TEST(FileComponentStore, LoadHeldStoreChecks) {
    run(&Tester::LoadHeldStoreChecks, SCHEDULE);
}

// SVC-FCS-028, SVC-FCS-022
TEST(FileComponentStore, InvalidRecord) {
    run(&Tester::InvalidRecord, BOTH);
}

// SVC-FCS-029
TEST(FileComponentStore, InvalidBuffer) {
    run(&Tester::InvalidBuffer, BOTH);
}

// SVC-FCS-030
TEST(FileComponentStore, TooLarge) {
    run(&Tester::TooLarge, BOTH);
}

// SVC-FCS-031, SVC-FCS-022
TEST(FileComponentStore, QueueFull) {
    run(&Tester::QueueFull, BOTH);
}

// SVC-FCS-032
TEST(FileComponentStore, EraseRecord) {
    run(&Tester::EraseRecord, BOTH);
}

// SVC-FCS-033
TEST(FileComponentStore, EraseAll) {
    run(&Tester::EraseAll, BOTH);
}

// SVC-FCS-034, SVC-FCS-042
TEST(FileComponentStore, EraseValidation) {
    run(&Tester::EraseValidation, BOTH);
}

// SVC-FCS-035
TEST(FileComponentStore, EraseStorageError) {
    run(&Tester::EraseStorageError, BOTH);
}

// SVC-FCS-036
TEST(FileComponentStore, EraseHeldStore) {
    run(&Tester::EraseHeldStore, SCHEDULE);
}

// SVC-FCS-043
TEST(FileComponentStore, EraseQueueFull) {
    run(&Tester::EraseQueueFull, BOTH);
}

// SVC-FCS-037, SVC-FCS-038
TEST(FileComponentStore, Telemetry) {
    run(&Tester::Telemetry, SCHEDULE);
}

// SVC-FCS-041
TEST(FileComponentStore, RequestRejected) {
    run(&Tester::RequestRejected, BOTH);
}

// SVC-FCS-045
TEST(FileComponentStore, EventLimit) {
    run(&Tester::EventLimit, BOTH);
}

// SVC-FCS-023, SVC-FCS-018
TEST(FileComponentStore, Unconfigured) {
    Tester::Unconfigured(Mode::ON_REQUEST);
    Tester::Unconfigured(Mode::ON_SCHEDULE);
}

// SVC-FCS-023
TEST(FileComponentStore, DirectoryFailure) {
    Tester::DirectoryFailure();
}

// No requirement: health ping
TEST(FileComponentStore, Ping) {
    run(&Tester::Ping, BOTH);
}

// SVC-FCS-003, SVC-FCS-005, SVC-FCS-007, SVC-FCS-013, SVC-FCS-014, SVC-FCS-026, SVC-FCS-044
TEST(FileComponentStore, RandomRules) {
    Svc::FileComponentStoreRules::run(2000);
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    STest::Random::seed();
    return RUN_ALL_TESTS();
}

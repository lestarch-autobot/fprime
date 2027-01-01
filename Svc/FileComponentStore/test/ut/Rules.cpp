// ======================================================================
// \title  Rules.cpp
// \brief  Rules and model store of the RandomRules test of FileComponentStore
//
// SVC-FCS-003, SVC-FCS-005, SVC-FCS-007, SVC-FCS-013, SVC-FCS-014, SVC-FCS-026, SVC-FCS-044
// ======================================================================

#include "Svc/FileComponentStore/test/ut/Rules.hpp"

#include <unistd.h>

#include "STest/Pick/Pick.hpp"
#include "STest/Scenario/BoundedScenario.hpp"
#include "STest/Scenario/RandomScenario.hpp"
#include "Svc/FileComponentStore/FppConstantsAc.hpp"

namespace Svc {
namespace FileComponentStoreRules {

using Status = ComponentStoreStatus;
using Mode = FileComponentStore_WriteMode;

namespace {

U16 pickClient() {
    return static_cast<U16>(STest::Pick::startLength(0, Tester::NUM_CLIENTS));
}

// Few records, so that the rules meet on the same record often
U16 pickRecord() {
    return static_cast<U16>(STest::Pick::startLength(0, 3));
}

Value pickValue() {
    Value value;
    value.tag = STest::Pick::lowerUpper(1, 3);
    // Mostly small, sometimes larger than a chunk, sometimes the largest
    const U32 kind = STest::Pick::startLength(0, 10);
    const U32 size = (kind == 0)   ? static_cast<U32>(Tester::MAX_SIZE)
                     : (kind == 1) ? STest::Pick::lowerUpper(513, 2000)
                                   : STest::Pick::lowerUpper(1, 64);
    value.data = Tester::pattern(size, STest::Pick::any());
    return value;
}

}  // namespace

// ----------------------------------------------------------------------
// State
// ----------------------------------------------------------------------

State::State() {
    this->restart();
}

void State::restart() {
    // Held stores are lost with the process: their completions never come
    for (U16 client = 0; client < Tester::NUM_CLIENTS; client++) {
        for (U16 record = 0; record < Tester::NUM_RECORDS; record++) {
            if (this->slots[client][record].held) {
                this->slots[client][record].held = false;
                this->lost++;
            }
        }
    }
    this->mode = (STest::Pick::startLength(0, 2) == 0) ? Mode::ON_REQUEST : Mode::ON_SCHEDULE;
    this->tester.reset();
    this->tester.reset(new Tester(this->env, this->mode));
}

void State::expectStoreDone(const std::vector<std::pair<U32, Status>>& expected) {
    // SVC-FCS-003: each request completes once: exactly the expected completions arrived
    ASSERT_EQ(this->tester->storeDone.size(), expected.size());
    for (size_t i = 0; i < expected.size(); i++) {
        ASSERT_EQ(this->tester->storeDone[i].data.getContext(), expected[i].first) << i;
        ASSERT_EQ(this->tester->storeDone[i].status, expected[i].second) << i;
    }
    this->completions += static_cast<U32>(expected.size());
    this->tester->storeDone.clear();
}

void State::checkLoad(U16 client, U16 record) {
    Slot& slot = this->slots[client][record];
    const bool hasValue = slot.held || slot.onStorage;
    const Value& value = slot.held ? slot.heldValue : slot.stored;
    this->requests++;
    this->completions++;
    if (slot.uncertain && (not slot.held)) {
        // After an interrupted store: the previous or the new value, which have the same tag (SVC-FCS-013)
        const Tester::Done done = this->tester->load(client, record, slot.interrupted.tag, Tester::MAX_SIZE);
        if (done.status == Status::OK) {
            const Tester::Bytes bytes = Tester::bytesOf(done.data);
            if (bytes == slot.interrupted.data) {
                slot.stored = slot.interrupted;
                slot.onStorage = true;
            } else {
                ASSERT_TRUE(slot.onStorage);
                ASSERT_EQ(bytes, slot.stored.data);
            }
        } else {
            ASSERT_EQ(done.status, Status::NOT_FOUND);
            ASSERT_FALSE(slot.onStorage);
        }
        // Loads change nothing: the answer stays
        slot.uncertain = false;
        return;
    }
    if (not hasValue) {
        this->tester->expectLoadFails(client, record, 1, 100, Status::NOT_FOUND);
        return;
    }
    // The latest value held or stored (SVC-FCS-005, SVC-FCS-044), with the checks of a load
    const U32 kind = STest::Pick::startLength(0, 6);
    if (kind == 0) {
        this->tester->expectLoadFails(client, record, value.tag + 1, Tester::MAX_SIZE, Status::TAG_MISMATCH);
    } else if ((kind == 1) && (value.data.size() > 1)) {
        this->tester->expectLoadFails(client, record, value.tag, value.data.size() - 1, Status::BUFFER_TOO_SMALL);
    } else if (kind == 2) {
        const Tester::Done done = this->tester->load(client, record, value.tag, value.data.size());
        ASSERT_EQ(done.status, Status::OK);
        ASSERT_EQ(Tester::bytesOf(done.data), value.data);
    } else {
        this->tester->expectLoad(client, record, value.tag, value.data);
    }
}

U32 State::numHeld() const {
    U32 count = 0;
    for (U16 client = 0; client < Tester::NUM_CLIENTS; client++) {
        for (U16 record = 0; record < Tester::NUM_RECORDS; record++) {
            count += this->slots[client][record].held ? 1 : 0;
        }
    }
    return count;
}

void State::checkInvariants() {
    // No completion is left unexplained
    ASSERT_EQ(this->tester->storeDone.size(), 0U);
    // Every request has completed once, except the stores held and those lost at a restart
    ASSERT_EQ(this->requests, this->completions + this->numHeld() + this->lost);
    // The component's count of held stores agrees
    U32 pending = 0;
    if (this->tester->lastStoresPending(pending)) {
        ASSERT_EQ(pending, this->numHeld());
    }
    this->tester->clearAll();
}

// ----------------------------------------------------------------------
// Rules
// ----------------------------------------------------------------------

namespace {

//! A store request
struct Store : public STest::Rule<State> {
    Store() : Rule("Store") {}
    bool precondition(const State& state) override { return true; }
    void action(State& state) override {
        const U16 client = pickClient();
        const U16 record = pickRecord();
        Slot& slot = state.slots[client][record];
        const Value value = pickValue();
        Fw::Buffer buffer = state.tester->newBuffer(value.data);
        state.requests++;
        state.tester->sendStore(client, record, value.tag, buffer);
        state.tester->dispatchAll();
        if (state.mode == Mode::ON_REQUEST) {
            state.expectStoreDone({{buffer.getContext(), Status::OK}});
            slot.onStorage = true;
            slot.stored = value;
            slot.uncertain = false;
        } else {
            // SVC-FCS-026: a held store of the record is completed SUPERSEDED
            if (slot.held) {
                state.expectStoreDone({{slot.heldRequest, Status::SUPERSEDED}});
            } else {
                state.expectStoreDone({});
            }
            slot.held = true;
            slot.heldValue = value;
            slot.heldRequest = buffer.getContext();
        }
        state.checkInvariants();
    }
};

//! A load request
struct Load : public STest::Rule<State> {
    Load() : Rule("Load") {}
    bool precondition(const State& state) override { return true; }
    void action(State& state) override {
        state.checkLoad(pickClient(), pickRecord());
        state.checkInvariants();
    }
};

//! A schedule call: every held store is written and completed OK, in client and record order
struct Sched : public STest::Rule<State> {
    Sched() : Rule("Sched") {}
    bool precondition(const State& state) override { return state.mode == Mode::ON_SCHEDULE; }
    void action(State& state) override {
        std::vector<std::pair<U32, Status>> expected;
        for (U16 client = 0; client < Tester::NUM_CLIENTS; client++) {
            for (U16 record = 0; record < Tester::NUM_RECORDS; record++) {
                Slot& slot = state.slots[client][record];
                if (slot.held) {
                    expected.push_back({slot.heldRequest, Status::OK});
                    slot.held = false;
                    slot.onStorage = true;
                    slot.stored = slot.heldValue;
                    slot.uncertain = false;
                }
            }
        }
        state.tester->sched();
        state.expectStoreDone(expected);
        state.checkInvariants();
    }
};

//! ERASE_RECORD
struct EraseRecord : public STest::Rule<State> {
    EraseRecord() : Rule("EraseRecord") {}
    bool precondition(const State& state) override { return true; }
    void action(State& state) override {
        const U16 client = pickClient();
        const U16 record = pickRecord();
        Slot& slot = state.slots[client][record];
        state.tester->eraseRecord(client, record, Fw::CmdResponse::OK);
        if (slot.held) {
            state.expectStoreDone({{slot.heldRequest, Status::SUPERSEDED}});
        } else {
            state.expectStoreDone({});
        }
        slot = Slot();
        state.checkInvariants();
    }
};

//! ERASE_ALL
struct EraseAll : public STest::Rule<State> {
    EraseAll() : Rule("EraseAll") {}
    bool precondition(const State& state) override { return true; }
    void action(State& state) override {
        std::vector<std::pair<U32, Status>> expected;
        for (U16 client = 0; client < Tester::NUM_CLIENTS; client++) {
            for (U16 record = 0; record < Tester::NUM_RECORDS; record++) {
                Slot& slot = state.slots[client][record];
                if (slot.held) {
                    expected.push_back({slot.heldRequest, Status::SUPERSEDED});
                }
                slot = Slot();
            }
        }
        state.tester->eraseAll(FileComponentStore_ERASE_ALL_KEY, Fw::CmdResponse::OK);
        state.expectStoreDone(expected);
        ASSERT_EQ(state.env.listFiles().size(), 0U);
        state.checkInvariants();
    }
};

//! A software restart
struct Restart : public STest::Rule<State> {
    Restart() : Rule("Restart") {}
    bool precondition(const State& state) override { return true; }
    void action(State& state) override {
        state.restart();
        state.checkInvariants();
    }
};

//! A store during which one Os call fails, or the process is killed at one Os call and restarts
struct InterruptedStore : public STest::Rule<State> {
    InterruptedStore() : Rule("InterruptedStore") {}
    // With no store held, the schedule call writes this store only
    bool precondition(const State& state) override { return state.numHeld() == 0; }
    void action(State& state) override {
        const U16 client = pickClient();
        const U16 record = pickRecord();
        Slot& slot = state.slots[client][record];
        if (slot.uncertain) {
            // Settle the earlier interrupted store first, so that two values remain possible, not three
            state.checkLoad(client, record);
        }
        Value value = pickValue();
        if (slot.onStorage) {
            value.tag = slot.stored.tag;
        }
        const bool kill = STest::Pick::startLength(0, 2) == 0;
        Fw::Buffer buffer = state.tester->newBuffer(value.data);
        state.requests++;
        state.env.storage.failCall(STest::Pick::startLength(0, 40), kill);
        state.tester->sendStore(client, record, value.tag, buffer);
        state.tester->dispatchAll();
        if (state.mode == Mode::ON_SCHEDULE) {
            state.tester->sched();
        }
        state.env.storage.revive();
        ASSERT_EQ(state.tester->storeDone.size(), 1U);
        const Status status = state.tester->storeDone[0].status;
        state.expectStoreDone({{buffer.getContext(), status}});
        if ((status == Status::OK) && (not kill)) {
            slot.onStorage = true;
            slot.stored = value;
        } else {
            ASSERT_TRUE(kill || (status == Status::STORAGE_ERROR));
            // SVC-FCS-013: the previous or the new value
            slot.uncertain = true;
            slot.interrupted = value;
        }
        if (kill) {
            state.restart();
        }
        state.checkInvariants();
    }
};

//! Damage of the record copy that does not hold the current value: the value still loads (SVC-FCS-014)
struct DamageCopy : public STest::Rule<State> {
    DamageCopy() : Rule("DamageCopy") {}
    bool precondition(const State& state) override { return true; }
    void action(State& state) override {
        const U16 client = pickClient();
        const U16 record = pickRecord();
        Slot& slot = state.slots[client][record];
        if (slot.uncertain) {
            state.checkLoad(client, record);
        }
        if (slot.onStorage && (not slot.held)) {
            // The copies that can be damaged: those whose other copy is valid and holds the current value
            std::vector<char> candidates;
            for (const char copy : {'a', 'b'}) {
                Tester::Record other;
                if (Tester::parseFile(state.tester->recordPath(client, record, (copy == 'a') ? 'b' : 'a'), other) &&
                    (other.data == slot.stored.data) && (other.typeTag == slot.stored.tag)) {
                    candidates.push_back(copy);
                }
            }
            // The value is on storage in at least one valid copy
            ASSERT_GT(candidates.size(), 0U);
            const char copy = candidates[STest::Pick::startLength(0, static_cast<U32>(candidates.size()))];
            const std::string path = state.tester->recordPath(client, record, copy);
            Tester::Bytes bytes = Tester::readFile(path);
            const U32 kind = STest::Pick::startLength(0, 3);
            if ((kind == 0) || bytes.empty()) {
                static_cast<void>(::unlink(path.c_str()));
            } else if (kind == 1) {
                bytes[STest::Pick::startLength(0, static_cast<U32>(bytes.size()))] ^= 0x04;
                Tester::writeFile(path, bytes);
            } else {
                bytes.resize(STest::Pick::startLength(0, static_cast<U32>(bytes.size())));
                Tester::writeFile(path, bytes);
            }
            state.requests++;
            state.completions++;
            state.tester->clearAll();
            state.tester->expectLoad(client, record, slot.stored.tag, slot.stored.data);
            ASSERT_EQ(state.tester->numCopyInvalidEvents(), 1U);
        }
        state.checkInvariants();
    }
};

}  // namespace

void run(U32 numSteps) {
    State state;
    Store store;
    Load load;
    Sched sched;
    EraseRecord eraseRecord;
    EraseAll eraseAll;
    Restart restart;
    InterruptedStore interruptedStore;
    DamageCopy damageCopy;
    // Stores and loads are listed more than once, so that they are chosen more often than erases and restarts
    STest::Rule<State>* rules[] = {&store,       &store,
                                   &store,       &load,
                                   &load,        &load,
                                   &load,        &sched,
                                   &eraseRecord, &eraseAll,
                                   &restart,     &interruptedStore,
                                   &damageCopy,  &interruptedStore,
                                   &damageCopy,  &sched};
    STest::RandomScenario<State> random("Random rules", rules, FW_NUM_ARRAY_ELEMENTS(rules));
    STest::BoundedScenario<State> bounded("Bounded random rules", random, numSteps);
    const U32 numApplied = bounded.run(state);
    ASSERT_EQ(numApplied, numSteps);
    printf("RandomRules: %u rules, %u requests, %u completions\n", numApplied, state.requests, state.completions);
}

}  // namespace FileComponentStoreRules
}  // namespace Svc

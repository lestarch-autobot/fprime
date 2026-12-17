// ======================================================================
// \title  SortedArraySetOrMapImplTest.cpp
// \author lestarch-autobot
// \brief  cpp file for SortedArraySetOrMapImpl tests
// ======================================================================

#include <gtest/gtest.h>
#include <limits>

#include "Fw/DataStructures/SortedArraySetOrMapImpl.hpp"
#include "Fw/DataStructures/test/ut/STest/SortedArraySetOrMapImplTestRules.hpp"
#include "Fw/DataStructures/test/ut/STest/SortedArraySetOrMapImplTestScenarios.hpp"
#include "Fw/DataStructures/test/ut/SortedArraySetOrMapImplTester.hpp"

namespace Fw {

namespace SortedArraySetOrMapImplTest {

TEST(SortedArraySetOrMapImpl, ZeroArgConstructor) {
    State::Impl impl;
    ASSERT_EQ(impl.getCapacity(), 0);
    ASSERT_EQ(impl.getSize(), 0);
}

TEST(SortedArraySetOrMapImpl, TypedStorageConstructor) {
    State::Entry entries[State::capacity];
    State::Impl impl(entries, State::capacity);
    State::Tester tester(impl);
    ASSERT_EQ(tester.getEntries().getElements(), entries);
    ASSERT_EQ(impl.getCapacity(), static_cast<FwSizeType>(State::capacity));
    ASSERT_EQ(impl.getSize(), 0);
}

TEST(SortedArraySetOrMapImpl, UntypedStorageConstructor) {
    constexpr auto alignment = State::Impl::getByteArrayAlignment();
    constexpr auto byteArraySize = State::Impl::getByteArraySize(State::capacity);
    alignas(alignment) U8 bytes[byteArraySize] = {};
    State::Impl impl(ByteArray(&bytes[0], sizeof bytes), State::capacity);
    State::Tester tester(impl);
    ASSERT_EQ(static_cast<const void*>(tester.getEntries().getElements()), static_cast<const void*>(bytes));
    ASSERT_EQ(impl.getCapacity(), static_cast<FwSizeType>(State::capacity));
    ASSERT_EQ(impl.getSize(), 0);
}

TEST(SortedArraySetOrMapImpl, CopyConstructor) {
    State::Entry entries[State::capacity];
    // Call the constructor providing backing storage
    State::Impl impl1(entries, State::capacity);
    // Insert an item
    const State::KeyType key = 0;
    const State::ValueType value = 42;
    const auto status = impl1.insert(key, value);
    ASSERT_EQ(status, Success::SUCCESS);
    // Call the copy constructor
    State::Impl impl2(impl1);
    State::Tester tester2(impl2);
    ASSERT_EQ(tester2.getEntries().getElements(), entries);
    ASSERT_EQ(tester2.getEntries().getSize(), static_cast<FwSizeType>(State::capacity));
    ASSERT_EQ(impl2.getSize(), 1);
    State::ValueType copiedValue = 0;
    ASSERT_EQ(impl2.find(key, copiedValue), Success::SUCCESS);
    ASSERT_EQ(copiedValue, value);
}

TEST(SortedArraySetOrMapImpl, CopyAssignmentOperator) {
    State::Entry entries[State::capacity];
    // Call the constructor providing backing storage
    State::Impl impl1(entries, State::capacity);
    // Insert an item
    const State::KeyType key = 0;
    const State::ValueType value = 42;
    const auto status = impl1.insert(key, value);
    ASSERT_EQ(status, Success::SUCCESS);
    // Call the default constructor
    State::Impl impl2;
    ASSERT_EQ(impl2.getSize(), 0);
    // Call the copy assignment operator
    impl2 = impl1;
    ASSERT_EQ(impl2.getSize(), 1);
    State::Tester tester2(impl2);
    ASSERT_EQ(tester2.getEntries().getElements(), entries);
    State::ValueType copiedValue = 0;
    ASSERT_EQ(impl2.find(key, copiedValue), Success::SUCCESS);
    ASSERT_EQ(copiedValue, value);
}

TEST(SortedArraySetOrMapImpl, IteratorConstruction) {
    // An iterator over an empty implementation is at the end
    State::Impl impl;
    State::Impl::ConstIterator it(impl);
    ASSERT_FALSE(it.isInRange());
    ASSERT_TRUE(it.compareEqual(impl.begin()));
    ASSERT_TRUE(it.compareEqual(impl.end()));
    // An iterator over a nonempty implementation points to the first entry
    State::Entry entries[State::capacity];
    State::Impl impl1(entries, State::capacity);
    const State::KeyType key = 7;
    const State::ValueType value = 42;
    ASSERT_EQ(impl1.insert(key, value), Success::SUCCESS);
    State::Impl::ConstIterator it1(impl1);
    ASSERT_TRUE(it1.isInRange());
    ASSERT_EQ(it1.getEntry().getKey(), key);
    ASSERT_EQ(it1.getEntry().getValue(), value);
    ASSERT_TRUE(it1.compareEqual(impl1.begin()));
    ASSERT_FALSE(it1.compareEqual(impl1.end()));
}

TEST(SortedArraySetOrMapImpl, IteratorComparison) {
    // Test comparison in default case
    State::Impl::ConstIterator it1;
    State::Impl::ConstIterator it2;
    ASSERT_TRUE(it1.compareEqual(it2));
}

TEST(SortedArraySetOrMapImpl, IteratorComparisonNullAndNonNull) {
    State::Entry entries[State::capacity];
    State::Impl impl(entries, State::capacity);
    State::Impl::ConstIterator nullIt;
    ASSERT_FALSE(nullIt.compareEqual(impl.begin()));
    ASSERT_FALSE(impl.begin().compareEqual(nullIt));
}

TEST(SortedArraySetOrMapImpl, IteratorAssertions) {
    State::Entry entries[State::capacity];
    State::Impl impl(entries, State::capacity);
    ASSERT_EQ(impl.insert(1, 10), Success::SUCCESS);
    // An out-of-range iterator
    ASSERT_DEATH(impl.end().getEntry(), "Assert");
    // An iterator with no implementation
    State::Impl::ConstIterator nullIt;
    ASSERT_DEATH(nullIt.getEntry(), "Assert");
    ASSERT_DEATH(nullIt.isInRange(), "Assert");
    ASSERT_DEATH(nullIt.increment(), "Assert");
    ASSERT_DEATH(nullIt.setToEnd(), "Assert");
}

TEST(SortedArraySetOrMapImpl, IteratorComparisonStaleEnd) {
    State::Entry entries[State::capacity];
    State::Impl impl(entries, State::capacity);
    ASSERT_EQ(impl.insert(1, 10), Success::SUCCESS);
    ASSERT_EQ(impl.insert(2, 20), Success::SUCCESS);
    ASSERT_EQ(impl.insert(3, 30), Success::SUCCESS);
    // An end iterator taken before a removal equals the new end iterator,
    // although its index is past the new size
    const auto oldEnd = impl.end();
    State::ValueType value = 0;
    ASSERT_EQ(impl.remove(3, value), Success::SUCCESS);
    ASSERT_FALSE(oldEnd.isInRange());
    ASSERT_TRUE(oldEnd.compareEqual(impl.end()));
    ASSERT_TRUE(impl.end().compareEqual(oldEnd));
    ASSERT_FALSE(oldEnd.compareEqual(impl.begin()));
    impl.clear();
    ASSERT_TRUE(oldEnd.compareEqual(impl.end()));
    ASSERT_TRUE(oldEnd.compareEqual(impl.begin()));
}

TEST(SortedArraySetOrMapImpl, IteratorCopyAssignment) {
    State::Entry entries[State::capacity];
    State::Impl impl(entries, State::capacity);
    ASSERT_EQ(impl.insert(1, 10), Success::SUCCESS);
    ASSERT_EQ(impl.insert(2, 20), Success::SUCCESS);
    auto it1 = impl.begin();
    it1.increment();
    State::Impl::ConstIterator it2;
    it2 = it1;
    ASSERT_TRUE(it2.compareEqual(it1));
    ASSERT_FALSE(it2.compareEqual(impl.begin()));
    ASSERT_TRUE(it2.isInRange());
    ASSERT_EQ(it2.getEntry().getKey(), 2);
    ASSERT_EQ(it2.getEntry().getValue(), 20);
}

TEST(SortedArraySetOrMapImpl, IteratorImplKind) {
    State::Impl impl;
    State::Impl::ConstIterator it(impl);
    ASSERT_EQ(it.implKind(), State::Impl::ConstIterator::ImplKind::SORTED_ARRAY);
}

TEST(SortedArraySetOrMapImpl, IteratorEnd) {
    State::Entry entries[State::capacity];
    State::Impl impl(entries, State::capacity);
    // Begin and end are equal for an empty container
    ASSERT_TRUE(impl.begin().compareEqual(impl.end()));
    ASSERT_EQ(impl.insert(1, 10), Success::SUCCESS);
    ASSERT_EQ(impl.insert(2, 20), Success::SUCCESS);
    auto it = impl.begin();
    ASSERT_FALSE(it.compareEqual(impl.end()));
    it.increment();
    it.increment();
    ASSERT_FALSE(it.isInRange());
    ASSERT_TRUE(it.compareEqual(impl.end()));
    // Incrementing an out-of-range iterator leaves it at the end
    it.increment();
    ASSERT_TRUE(it.compareEqual(impl.end()));
    // The index did not move past the size: the iterator points to the next entry appended
    ASSERT_EQ(impl.insert(3, 30), Success::SUCCESS);
    ASSERT_TRUE(it.isInRange());
    ASSERT_EQ(it.getEntry().getKey(), 3);
    // Iterators over different containers are not equal
    State::Impl impl2(entries, State::capacity);
    ASSERT_FALSE(impl.begin().compareEqual(impl2.begin()));
}

TEST(SortedArraySetOrMapImpl, InsertAscending) {
    State::Entry entries[State::capacity];
    State::Impl impl(entries, State::capacity);
    State state(impl);
    for (FwSizeType i = 0; i < State::capacity; i++) {
        const auto key = static_cast<State::KeyType>(i);
        const auto value = static_cast<State::ValueType>(2 * i);
        ASSERT_EQ(impl.insert(key, value), Success::SUCCESS);
        state.modelMap[key] = value;
    }
    state.checkAgainstModel();
}

TEST(SortedArraySetOrMapImpl, InsertDescending) {
    State::Entry entries[State::capacity];
    State::Impl impl(entries, State::capacity);
    State state(impl);
    for (FwSizeType i = State::capacity; i > 0; i--) {
        const auto key = static_cast<State::KeyType>(i);
        const auto value = static_cast<State::ValueType>(2 * i);
        ASSERT_EQ(impl.insert(key, value), Success::SUCCESS);
        state.modelMap[key] = value;
    }
    state.checkAgainstModel();
}

TEST(SortedArraySetOrMapImpl, InsertFrontMiddleBack) {
    State::Entry entries[State::capacity];
    State::Impl impl(entries, State::capacity);
    State state(impl);
    const State::KeyType keys[] = {100, 300, 200, 50, 400, 150, 350};
    for (const auto key : keys) {
        const auto value = static_cast<State::ValueType>(key) + 1;
        ASSERT_EQ(impl.insert(key, value), Success::SUCCESS);
        state.modelMap[key] = value;
        state.checkAgainstModel();
    }
    const State::KeyType expected[] = {50, 100, 150, 200, 300, 350, 400};
    const auto& stored = state.tester.getEntries();
    for (FwSizeType i = 0; i < FW_NUM_ARRAY_ELEMENTS(expected); i++) {
        ASSERT_EQ(stored[i].getKey(), expected[i]);
        ASSERT_EQ(stored[i].getValue(), static_cast<State::ValueType>(expected[i]) + 1);
    }
}

TEST(SortedArraySetOrMapImpl, InsertExistingKeepsPositionAndSize) {
    State::Entry entries[State::capacity];
    State::Impl impl(entries, State::capacity);
    State state(impl);
    for (U32 i = 1; i <= 5; i++) {
        const auto key = static_cast<State::KeyType>(10 * i);
        ASSERT_EQ(impl.insert(key, key), Success::SUCCESS);
        state.modelMap[key] = key;
    }
    // Update the first, a middle, and the last key
    const State::KeyType keys[] = {10, 30, 50};
    for (const auto key : keys) {
        ASSERT_EQ(impl.insert(key, 999), Success::SUCCESS);
        state.modelMap[key] = 999;
        ASSERT_EQ(impl.getSize(), 5);
        state.checkAgainstModel();
    }
}

TEST(SortedArraySetOrMapImpl, BoundaryKeys) {
    State::Entry entries[State::capacity];
    State::Impl impl(entries, State::capacity);
    State state(impl);
    const State::KeyType minKey = std::numeric_limits<State::KeyType>::min();
    const State::KeyType maxKey = std::numeric_limits<State::KeyType>::max();
    const State::KeyType keys[] = {maxKey, minKey, 1, static_cast<State::KeyType>(maxKey - 1)};
    for (const auto key : keys) {
        ASSERT_EQ(impl.insert(key, key), Success::SUCCESS);
        state.modelMap[key] = key;
    }
    state.checkAgainstModel();
    for (const auto key : keys) {
        State::ValueType value = 0;
        ASSERT_EQ(impl.find(key, value), Success::SUCCESS);
        ASSERT_EQ(value, key);
    }
    State::ValueType value = 0;
    ASSERT_EQ(impl.remove(minKey, value), Success::SUCCESS);
    ASSERT_EQ(value, minKey);
    ASSERT_EQ(impl.remove(maxKey, value), Success::SUCCESS);
    ASSERT_EQ(value, maxKey);
    (void)state.modelMap.erase(minKey);
    (void)state.modelMap.erase(maxKey);
    state.checkAgainstModel();
}

TEST(SortedArraySetOrMapImpl, FindMissing) {
    State::Entry entries[State::capacity];
    State::Impl impl(entries, State::capacity);
    State::ValueType value = 7;
    // Empty container
    ASSERT_EQ(impl.find(5, value), Success::FAILURE);
    ASSERT_EQ(impl.insert(10, 1), Success::SUCCESS);
    ASSERT_EQ(impl.insert(20, 2), Success::SUCCESS);
    ASSERT_EQ(impl.insert(30, 3), Success::SUCCESS);
    // Below the least key, between keys, and above the greatest key
    const State::KeyType missing[] = {5, 15, 25, 35};
    for (const auto key : missing) {
        ASSERT_EQ(impl.find(key, value), Success::FAILURE);
        // The output is not modified on failure
        ASSERT_EQ(value, 7);
    }
}

TEST(SortedArraySetOrMapImpl, LowerBound) {
    State::Entry entries[State::capacity];
    State::Impl impl(entries, State::capacity);
    State::Tester tester(impl);
    ASSERT_EQ(tester.lowerBound(0), 0);
    ASSERT_EQ(impl.insert(10, 1), Success::SUCCESS);
    ASSERT_EQ(impl.insert(20, 2), Success::SUCCESS);
    ASSERT_EQ(impl.insert(30, 3), Success::SUCCESS);
    ASSERT_EQ(tester.lowerBound(5), 0);
    ASSERT_EQ(tester.lowerBound(10), 0);
    ASSERT_EQ(tester.lowerBound(11), 1);
    ASSERT_EQ(tester.lowerBound(20), 1);
    ASSERT_EQ(tester.lowerBound(21), 2);
    ASSERT_EQ(tester.lowerBound(30), 2);
    ASSERT_EQ(tester.lowerBound(31), 3);
}

TEST(SortedArraySetOrMapImpl, RemoveFrontMiddleBack) {
    State::Entry entries[State::capacity];
    State::Impl impl(entries, State::capacity);
    State state(impl);
    for (State::KeyType key = 1; key <= 7; key++) {
        ASSERT_EQ(impl.insert(key, key * 10U), Success::SUCCESS);
        state.modelMap[key] = key * 10U;
    }
    // Remove the first, a middle, and the last key, then the rest
    const State::KeyType keys[] = {1, 4, 7, 3, 5, 2, 6};
    for (const auto key : keys) {
        State::ValueType value = 0;
        ASSERT_EQ(impl.remove(key, value), Success::SUCCESS);
        ASSERT_EQ(value, key * 10U);
        (void)state.modelMap.erase(key);
        state.checkAgainstModel();
        // A second removal fails and does not modify the output
        value = 7;
        ASSERT_EQ(impl.remove(key, value), Success::FAILURE);
        ASSERT_EQ(value, 7);
        state.checkAgainstModel();
    }
    ASSERT_EQ(impl.getSize(), 0);
}

TEST(SortedArraySetOrMapImpl, InsertNewKeyWhenFull) {
    // The new keys below include the capacity, which must not be one of the odd keys
    static_assert(State::capacity % 2 == 0, "test requires an even capacity");
    State::Entry entries[State::capacity];
    State::Impl impl(entries, State::capacity);
    State state(impl);
    // Fill with the odd keys so that new keys fall below, between, and above
    for (FwSizeType i = 0; i < State::capacity; i++) {
        const auto key = static_cast<State::KeyType>((2 * i) + 1);
        ASSERT_EQ(impl.insert(key, key), Success::SUCCESS);
        state.modelMap[key] = key;
    }
    const State::KeyType newKeys[] = {0, 2, State::capacity, static_cast<State::KeyType>(2 * State::capacity)};
    for (const auto key : newKeys) {
        ASSERT_EQ(impl.insert(key, 0), Success::FAILURE);
        state.checkAgainstModel();
    }
    // An existing key can still be updated
    ASSERT_EQ(impl.insert(1, 42), Success::SUCCESS);
    state.modelMap[1] = 42;
    state.checkAgainstModel();
}

TEST(SortedArraySetOrMapImpl, CapacityOne) {
    State::Entry entries[1];
    State::Impl impl(entries, 1);
    State::ValueType value = 0;
    ASSERT_EQ(impl.insert(5, 50), Success::SUCCESS);
    ASSERT_EQ(impl.insert(4, 40), Success::FAILURE);
    ASSERT_EQ(impl.insert(6, 60), Success::FAILURE);
    ASSERT_EQ(impl.find(5, value), Success::SUCCESS);
    ASSERT_EQ(value, 50);
    ASSERT_EQ(impl.remove(5, value), Success::SUCCESS);
    ASSERT_EQ(impl.getSize(), 0);
    ASSERT_EQ(impl.insert(4, 40), Success::SUCCESS);
}

TEST(SortedArraySetOrMapImpl, NoStorage) {
    // A default-constructed container has capacity zero and rejects all operations
    State::Impl impl;
    State::ValueType value = 0;
    ASSERT_EQ(impl.insert(1, 1), Success::FAILURE);
    ASSERT_EQ(impl.find(1, value), Success::FAILURE);
    ASSERT_EQ(impl.remove(1, value), Success::FAILURE);
    ASSERT_FALSE(impl.begin().isInRange());
}

TEST(SortedArraySetOrMapImpl, SetStorageClears) {
    State::Entry entries1[State::capacity];
    State::Entry entries2[State::capacity];
    State::Impl impl(entries1, State::capacity);
    State::ValueType value = 0;
    ASSERT_EQ(impl.insert(1, 1), Success::SUCCESS);
    // Typed storage
    impl.setStorage(entries2, State::capacity / 2);
    ASSERT_EQ(impl.getSize(), 0);
    ASSERT_EQ(impl.getCapacity(), State::capacity / 2);
    ASSERT_EQ(impl.find(1, value), Success::FAILURE);
    // Untyped storage
    ASSERT_EQ(impl.insert(1, 1), Success::SUCCESS);
    constexpr FwSizeType capacity = 4;
    alignas(State::Impl::getByteArrayAlignment()) U8 bytes[State::Impl::getByteArraySize(capacity)] = {};
    impl.setStorage(ByteArray(&bytes[0], sizeof bytes), capacity);
    ASSERT_EQ(impl.getSize(), 0);
    ASSERT_EQ(impl.getCapacity(), capacity);
    ASSERT_EQ(impl.find(1, value), Success::FAILURE);
}

TEST(SortedArraySetOrMapImpl, InsertValueAliasingStoredEntry) {
    State::Entry entries[State::capacity];
    State::Impl impl(entries, State::capacity);
    ASSERT_EQ(impl.insert(10, 100), Success::SUCCESS);
    ASSERT_EQ(impl.insert(20, 200), Success::SUCCESS);
    ASSERT_EQ(impl.insert(30, 300), Success::SUCCESS);
    // Take a reference to the value stored with key 20
    auto it = impl.begin();
    it.increment();
    const State::ValueType& storedValue = it.getEntry().getValue();
    ASSERT_EQ(storedValue, 200);
    // Insert a new lowest key with that reference: the insertion shifts the referent
    ASSERT_EQ(impl.insert(5, storedValue), Success::SUCCESS);
    State::ValueType value = 0;
    ASSERT_EQ(impl.find(5, value), Success::SUCCESS);
    ASSERT_EQ(value, 200);
    ASSERT_EQ(impl.find(20, value), Success::SUCCESS);
    ASSERT_EQ(value, 200);
}

//! A key that counts the calls to operator<
struct CountingKey {
    CountingKey() = default;
    explicit CountingKey(U16 a_value) : value(a_value) {}
    bool operator==(const CountingKey& other) const { return this->value == other.value; }
    bool operator<(const CountingKey& other) const {
        numLessThan++;
        return this->value < other.value;
    }
    U16 value = 0;
    static FwSizeType numLessThan;
};

FwSizeType CountingKey::numLessThan = 0;

TEST(SortedArraySetOrMapImpl, LookupComparisonBound) {
    using CountingImpl = SortedArraySetOrMapImpl<CountingKey, U32>;
    static CountingImpl::Entry entries[State::capacity];
    CountingImpl impl(entries, State::capacity);
    // The bound is floor(log2(capacity)) + 1
    FwSizeType bound = 0;
    for (FwSizeType n = State::capacity; n > 0; n /= 2) {
        bound++;
    }
    // Fill with the odd keys
    for (FwSizeType i = 0; i < State::capacity; i++) {
        ASSERT_EQ(impl.insert(CountingKey(static_cast<U16>((2 * i) + 1)), 0), Success::SUCCESS);
    }
    // Look up every stored key and every key between two stored keys
    for (FwSizeType k = 0; k <= 2 * State::capacity; k++) {
        U32 value = 0;
        CountingKey::numLessThan = 0;
        const auto status = impl.find(CountingKey(static_cast<U16>(k)), value);
        ASSERT_EQ(status, ((k % 2) == 1) ? Success::SUCCESS : Success::FAILURE);
        ASSERT_LE(CountingKey::numLessThan, bound);
    }
    // Insert every stored key again
    for (FwSizeType i = 0; i < State::capacity; i++) {
        CountingKey::numLessThan = 0;
        ASSERT_EQ(impl.insert(CountingKey(static_cast<U16>((2 * i) + 1)), 1), Success::SUCCESS);
        ASSERT_LE(CountingKey::numLessThan, bound);
    }
    ASSERT_EQ(impl.getSize(), static_cast<FwSizeType>(State::capacity));
    // Remove every stored key and every key between two stored keys
    for (FwSizeType k = 0; k <= 2 * State::capacity; k++) {
        U32 value = 0;
        CountingKey::numLessThan = 0;
        const auto status = impl.remove(CountingKey(static_cast<U16>(k)), value);
        ASSERT_EQ(status, ((k % 2) == 1) ? Success::SUCCESS : Success::FAILURE);
        ASSERT_LE(CountingKey::numLessThan, bound);
    }
    ASSERT_EQ(impl.getSize(), 0U);
}

TEST(SortedArraySetOrMapImplScenarios, Clear) {
    State::Entry entries[State::capacity];
    State::Impl impl(entries, State::capacity);
    State state(impl);
    Rules::insertNotFull.apply(state);
    ASSERT_EQ(state.impl.getSize(), 1);
    Rules::clear.apply(state);
    ASSERT_EQ(state.impl.getSize(), 0);
}

TEST(SortedArraySetOrMapImplScenarios, Find) {
    State::Entry entries[State::capacity];
    State::Impl impl(entries, State::capacity);
    State state(impl);
    Rules::find.apply(state);
    state.useStoredKey = true;
    Rules::insertNotFull.apply(state);
    Rules::find.apply(state);
}

TEST(SortedArraySetOrMapImplScenarios, FindExisting) {
    State::Entry entries[State::capacity];
    State::Impl impl(entries, State::capacity);
    State state(impl);
    Rules::insertNotFull.apply(state);
    Rules::findExisting.apply(state);
}

TEST(SortedArraySetOrMapImplScenarios, InsertExisting) {
    State::Entry entries[State::capacity];
    State::Impl impl(entries, State::capacity);
    State state(impl);
    Rules::insertNotFull.apply(state);
    Rules::insertExisting.apply(state);
}

TEST(SortedArraySetOrMapImplScenarios, InsertFull) {
    State::Entry entries[State::capacity];
    State::Impl impl(entries, State::capacity);
    State state(impl);
    state.useStoredKey = true;
    for (FwSizeType i = 0; i < State::capacity; i++) {
        state.storedKey = static_cast<State::KeyType>(i);
        Rules::insertNotFull.apply(state);
    }
    state.useStoredKey = false;
    Rules::insertFull.apply(state);
}

TEST(SortedArraySetOrMapImplScenarios, InsertNotFull) {
    State::Entry entries[State::capacity];
    State::Impl impl(entries, State::capacity);
    State state(impl);
    Rules::insertNotFull.apply(state);
}

TEST(SortedArraySetOrMapImplScenarios, Remove) {
    State::Entry entries[State::capacity];
    State::Impl impl(entries, State::capacity);
    State state(impl);
    state.useStoredKey = true;
    Rules::insertNotFull.apply(state);
    Rules::remove.apply(state);
    Rules::remove.apply(state);
}

TEST(SortedArraySetOrMapImplScenarios, RemoveExisting) {
    State::Entry entries[State::capacity];
    State::Impl impl(entries, State::capacity);
    State state(impl);
    Rules::insertNotFull.apply(state);
    Rules::removeExisting.apply(state);
}

TEST(SortedArraySetOrMapImplScenarios, Random) {
    State::Entry entries[State::capacity];
    State::Impl impl(entries, State::capacity);
    State state(impl);
    Scenarios::random(Fw::String("SortedArraySetOrMapImplRandom"), state, 1000);
}

TEST(SortedArraySetOrMapImplScenarios, RandomDense) {
    State::Entry entries[State::capacity];
    State::Impl impl(entries, State::capacity);
    State state(impl);
    Scenarios::randomDense(Fw::String("SortedArraySetOrMapImplRandomDense"), state, 5000);
    // The container must still be large at the end
    ASSERT_GT(impl.getSize(), State::capacity / 2);
}

}  // namespace SortedArraySetOrMapImplTest
}  // namespace Fw

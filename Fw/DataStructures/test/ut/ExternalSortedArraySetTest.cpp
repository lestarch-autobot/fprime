// ======================================================================
// \title  ExternalSortedArraySetTest.cpp
// \author lestarch-autobot
// \brief  cpp file for ExternalSortedArraySet tests
// ======================================================================

#include "Fw/DataStructures/ArraySet.hpp"
#include "Fw/DataStructures/ExternalSortedArraySet.hpp"
#include "Fw/DataStructures/test/ut/STest/SetTestRules.hpp"
#include "Fw/DataStructures/test/ut/STest/SetTestScenarios.hpp"
#include "Fw/DataStructures/test/ut/SortedArraySetOrMapImplTester.hpp"

namespace Fw {

template <typename T>
class ExternalSortedArraySetTester {
  public:
    explicit ExternalSortedArraySetTester(const ExternalSortedArraySet<T>& set) : m_set(set) {}

    const SortedArraySetOrMapImpl<T, Nil>& getImpl() const { return this->m_set.m_impl; }

  private:
    const ExternalSortedArraySet<T>& m_set;
};

namespace SetTest {

using Entry = SetOrMapImplEntry<State::ElementType, Nil>;
using Set = ExternalSortedArraySet<State::ElementType>;
using SetTester = ExternalSortedArraySetTester<State::ElementType>;
using ImplTester = SortedArraySetOrMapImplTester<State::ElementType, Nil>;

TEST(ExternalSortedArraySet, ZeroArgConstructor) {
    Set set;
    ASSERT_EQ(set.getCapacity(), 0);
    ASSERT_EQ(set.getSize(), 0);
}

TEST(ExternalSortedArraySet, TypedStorageConstructor) {
    Entry entries[State::capacity];
    Set set(entries, State::capacity);
    SetTester setTester(set);
    ImplTester implTester(setTester.getImpl());
    ASSERT_EQ(implTester.getEntries().getElements(), entries);
    ASSERT_EQ(set.getCapacity(), static_cast<FwSizeType>(State::capacity));
    ASSERT_EQ(set.getSize(), 0);
}

TEST(ExternalSortedArraySet, UntypedStorageConstructor) {
    constexpr auto alignment = Set::getByteArrayAlignment();
    constexpr auto byteArraySize = Set::getByteArraySize(State::capacity);
    alignas(alignment) U8 bytes[byteArraySize] = {};
    Set set(ByteArray(&bytes[0], sizeof bytes), State::capacity);
    SetTester setTester(set);
    ImplTester implTester(setTester.getImpl());
    ASSERT_EQ(static_cast<const void*>(implTester.getEntries().getElements()), static_cast<const void*>(bytes));
    ASSERT_EQ(set.getCapacity(), static_cast<FwSizeType>(State::capacity));
    ASSERT_EQ(set.getSize(), 0);
}

TEST(ExternalSortedArraySet, CopyConstructor) {
    Entry entries[State::capacity];
    // Call the constructor providing backing storage
    Set set1(entries, State::capacity);
    // Insert an item
    const State::ElementType e = 42;
    const auto status = set1.insert(e);
    ASSERT_EQ(status, Success::SUCCESS);
    // Call the copy constructor
    Set set2(set1);
    SetTester setTester1(set1);
    ImplTester implTester1(setTester1.getImpl());
    SetTester setTester2(set2);
    ImplTester implTester2(setTester2.getImpl());
    // The copy shares the storage of the original
    ASSERT_EQ(implTester1.getEntries().getElements(), entries);
    ASSERT_EQ(implTester2.getEntries().getElements(), entries);
    ASSERT_EQ(implTester2.getEntries().getSize(), static_cast<FwSizeType>(State::capacity));
    ASSERT_EQ(set2.getSize(), 1);
    ASSERT_EQ(set2.find(e), Success::SUCCESS);
}

TEST(ExternalSortedArraySet, CopyAssignmentOperator) {
    Entry entries[State::capacity];
    // Call the constructor providing backing storage
    Set set1(entries, State::capacity);
    // Insert an item
    const State::ElementType e = 42;
    const auto status = set1.insert(e);
    ASSERT_EQ(status, Success::SUCCESS);
    // Call the default constructor
    Set set2;
    ASSERT_EQ(set2.getSize(), 0);
    // Call the copy assignment operator
    set2 = set1;
    ASSERT_EQ(set2.getSize(), 1);
    SetTester setTester2(set2);
    ImplTester implTester2(setTester2.getImpl());
    ASSERT_EQ(implTester2.getEntries().getElements(), entries);
    ASSERT_EQ(set2.find(e), Success::SUCCESS);
}

TEST(ExternalSortedArraySet, CopyDataFrom) {
    constexpr FwSizeType maxSize = 10;
    constexpr FwSizeType smallSize = maxSize / 2;
    Entry entries1[maxSize];
    Entry entries2[maxSize];
    Set s1(entries1, maxSize);
    // size1 < capacity2
    {
        Set s2(entries2, maxSize);
        State::testCopyDataFrom(s1, smallSize, s2);
    }
    // size1 == capacity2
    {
        Set s2(entries2, maxSize);
        State::testCopyDataFrom(s1, maxSize, s2);
    }
    // size1 > capacity2
    {
        Set s2(entries2, smallSize);
        State::testCopyDataFrom(s1, maxSize, s2);
    }
}

TEST(ExternalSortedArraySet, AscendingIteration) {
    Entry entries[State::capacity];
    Set set(entries, State::capacity);
    const State::ElementType elements[] = {40, 10, 30, 50, 20};
    for (const auto e : elements) {
        ASSERT_EQ(set.insert(e), Success::SUCCESS);
    }
    ASSERT_EQ(set.remove(30), Success::SUCCESS);
    const State::ElementType expected[] = {10, 20, 40, 50};
    // Iterate through the base class interface
    const SetBase<State::ElementType>& base = set;
    FwSizeType i = 0;
    for (auto it = base.begin(); it != base.end(); ++it) {
        ASSERT_LT(i, FW_NUM_ARRAY_ELEMENTS(expected));
        ASSERT_EQ(*it, expected[i]);
        i++;
    }
    ASSERT_EQ(i, FW_NUM_ARRAY_ELEMENTS(expected));
}

TEST(ExternalSortedArraySet, IteratorCopyAndCompare) {
    Entry entries[State::capacity];
    Set set(entries, State::capacity);
    ASSERT_EQ(set.insert(2), Success::SUCCESS);
    ASSERT_EQ(set.insert(1), Success::SUCCESS);
    auto it1 = set.begin();
    // Copy constructor
    auto it2(it1);
    ASSERT_EQ(it1, it2);
    ASSERT_EQ(*it2, 1);
    it2++;
    ASSERT_NE(it1, it2);
    ASSERT_EQ(*it2, 2);
    ++it2;
    ASSERT_EQ(it2, set.end());
    // An iterator of a different implementation kind is not equal
    ArraySet<State::ElementType, 1> arraySet;
    ASSERT_NE(set.begin(), arraySet.begin());
}

TEST(ExternalSortedArraySetScenarios, Clear) {
    Entry entries[State::capacity];
    Set set(entries, State::capacity);
    State state(set);
    Scenarios::clear(state);
}

TEST(ExternalSortedArraySetScenarios, Find) {
    Entry entries[State::capacity];
    Set set(entries, State::capacity);
    State state(set);
    Scenarios::find(state);
}

TEST(ExternalSortedArraySetScenarios, FindExisting) {
    Entry entries[State::capacity];
    Set set(entries, State::capacity);
    State state(set);
    Scenarios::findExisting(state);
}

TEST(ExternalSortedArraySetScenarios, InsertExisting) {
    Entry entries[State::capacity];
    Set set(entries, State::capacity);
    State state(set);
    Scenarios::insertExisting(state);
}

TEST(ExternalSortedArraySetScenarios, InsertFull) {
    Entry entries[State::capacity];
    Set set(entries, State::capacity);
    State state(set);
    Scenarios::insertFull(state);
}

TEST(ExternalSortedArraySetScenarios, InsertNotFull) {
    Entry entries[State::capacity];
    Set set(entries, State::capacity);
    State state(set);
    Scenarios::insertNotFull(state);
}

TEST(ExternalSortedArraySetScenarios, Remove) {
    Entry entries[State::capacity];
    Set set(entries, State::capacity);
    State state(set);
    Scenarios::remove(state);
}

TEST(ExternalSortedArraySetScenarios, RemoveExisting) {
    Entry entries[State::capacity];
    Set set(entries, State::capacity);
    State state(set);
    Scenarios::removeExisting(state);
}

TEST(ExternalSortedArraySetScenarios, Random) {
    Entry entries[State::capacity];
    Set set(entries, State::capacity);
    State state(set);
    Scenarios::random(Fw::String("ExternalSortedArraySetRandom"), state, 1000);
}

}  // namespace SetTest
}  // namespace Fw

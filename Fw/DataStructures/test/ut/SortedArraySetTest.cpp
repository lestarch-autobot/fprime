// ======================================================================
// \title  SortedArraySetTest.cpp
// \author lestarch-autobot
// \brief  cpp file for SortedArraySet tests
// ======================================================================

#include "Fw/DataStructures/ArraySet.hpp"
#include "Fw/DataStructures/SortedArraySet.hpp"
#include "Fw/DataStructures/test/ut/STest/SetTestRules.hpp"
#include "Fw/DataStructures/test/ut/STest/SetTestScenarios.hpp"

namespace Fw {

template <typename T, FwSizeType C>
class SortedArraySetTester {
  public:
    explicit SortedArraySetTester(const SortedArraySet<T, C>& set) : m_set(set) {}

    const ExternalSortedArraySet<T>& getExtSet() const { return this->m_set.m_extSet; }

    const typename SortedArraySet<T, C>::Entries& getEntries() const { return this->m_set.m_entries; }

  private:
    const SortedArraySet<T, C>& m_set;
};

namespace SetTest {

using Set = SortedArraySet<State::ElementType, State::capacity>;
using SetTester = SortedArraySetTester<State::ElementType, State::capacity>;

TEST(SortedArraySet, ZeroArgConstructor) {
    Set set;
    ASSERT_EQ(set.getCapacity(), static_cast<FwSizeType>(State::capacity));
    ASSERT_EQ(set.getSize(), 0);
}

TEST(SortedArraySet, InternalStorage) {
    Set set;
    SetTester tester(set);
    ASSERT_EQ(tester.getExtSet().getCapacity(), static_cast<FwSizeType>(State::capacity));
    // An inserted element is stored in the internal entries
    const State::ElementType e = 42;
    ASSERT_EQ(set.insert(e), Success::SUCCESS);
    ASSERT_EQ(tester.getExtSet().getSize(), 1);
    ASSERT_EQ(tester.getEntries()[0].getKey(), e);
}

TEST(SortedArraySet, CopyConstructor) {
    Set s1;
    // Insert an item
    const State::ElementType e = 42;
    const auto status = s1.insert(e);
    ASSERT_EQ(status, Success::SUCCESS);
    // Call the copy constructor
    Set s2(s1);
    ASSERT_EQ(s2.getSize(), 1);
    ASSERT_EQ(s2.find(e), Success::SUCCESS);
    // The copy has its own storage
    ASSERT_EQ(s1.remove(e), Success::SUCCESS);
    ASSERT_EQ(s1.insert(7), Success::SUCCESS);
    ASSERT_EQ(s2.find(e), Success::SUCCESS);
}

TEST(SortedArraySet, CopyAssignmentOperator) {
    Set s1;
    // Insert an item
    const State::ElementType e = 42;
    auto status = s1.insert(e);
    ASSERT_EQ(status, Success::SUCCESS);
    // Call the default constructor
    Set s2;
    ASSERT_EQ(s2.getSize(), 0);
    // Call the copy assignment operator
    s2 = s1;
    ASSERT_EQ(s2.getSize(), 1);
    status = s2.find(e);
    ASSERT_EQ(status, Success::SUCCESS);
    // The copy has its own storage
    ASSERT_EQ(s1.remove(e), Success::SUCCESS);
    ASSERT_EQ(s1.insert(7), Success::SUCCESS);
    ASSERT_EQ(s2.find(e), Success::SUCCESS);
}

TEST(SortedArraySet, SelfAssignment) {
    Set s1;
    const State::ElementType elements[] = {30, 10, 20};
    for (const auto e : elements) {
        ASSERT_EQ(s1.insert(e), Success::SUCCESS);
    }
    // Assign the set to itself through a reference
    const Set& ref = s1;
    s1 = ref;
    ASSERT_EQ(s1.getSize(), FW_NUM_ARRAY_ELEMENTS(elements));
    for (const auto e : elements) {
        ASSERT_EQ(s1.find(e), Success::SUCCESS);
    }
}

TEST(SortedArraySet, CopyDataFrom) {
    constexpr FwSizeType maxSize = State::capacity;
    constexpr FwSizeType smallSize = maxSize / 2;
    Set s1;
    // size1 < capacity2
    {
        Set s2;
        State::testCopyDataFrom(s1, smallSize, s2);
    }
    // size1 == capacity2
    {
        Set s2;
        State::testCopyDataFrom(s1, maxSize, s2);
    }
    // size1 > capacity2
    {
        SortedArraySet<State::ElementType, smallSize> s2;
        State::testCopyDataFrom(s1, maxSize, s2);
    }
}

TEST(SortedArraySet, AscendingIteration) {
    Set set;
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

TEST(SortedArraySet, IteratorCopyAndCompare) {
    Set set;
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

TEST(SortedArraySetScenarios, Clear) {
    Set set;
    State state(set);
    Scenarios::clear(state);
}

TEST(SortedArraySetScenarios, Find) {
    Set set;
    State state(set);
    Scenarios::find(state);
}

TEST(SortedArraySetScenarios, FindExisting) {
    Set set;
    State state(set);
    Scenarios::findExisting(state);
}

TEST(SortedArraySetScenarios, InsertExisting) {
    Set set;
    State state(set);
    Scenarios::insertExisting(state);
}

TEST(SortedArraySetScenarios, InsertFull) {
    Set set;
    State state(set);
    Scenarios::insertFull(state);
}

TEST(SortedArraySetScenarios, InsertNotFull) {
    Set set;
    State state(set);
    Scenarios::insertNotFull(state);
}

TEST(SortedArraySetScenarios, Remove) {
    Set set;
    State state(set);
    Scenarios::remove(state);
}

TEST(SortedArraySetScenarios, RemoveExisting) {
    Set set;
    State state(set);
    Scenarios::removeExisting(state);
}

TEST(SortedArraySetScenarios, Random) {
    Set set;
    State state(set);
    Scenarios::random(Fw::String("SortedArraySetRandom"), state, 1000);
}

}  // namespace SetTest
}  // namespace Fw

// ======================================================================
// \title  SortedArrayMapTest.cpp
// \author lestarch-autobot
// \brief  cpp file for SortedArrayMap tests
// ======================================================================

#include "Fw/DataStructures/ArrayMap.hpp"
#include "Fw/DataStructures/SortedArrayMap.hpp"
#include "Fw/DataStructures/test/ut/STest/MapTestRules.hpp"
#include "Fw/DataStructures/test/ut/STest/MapTestScenarios.hpp"

namespace Fw {

template <typename K, typename V, FwSizeType C>
class SortedArrayMapTester {
  public:
    explicit SortedArrayMapTester(const SortedArrayMap<K, V, C>& map) : m_map(map) {}

    const ExternalSortedArrayMap<K, V>& getExtMap() const { return this->m_map.m_extMap; }

    const typename SortedArrayMap<K, V, C>::Entries& getEntries() const { return this->m_map.m_entries; }

  private:
    const SortedArrayMap<K, V, C>& m_map;
};

namespace MapTest {

using Map = SortedArrayMap<State::KeyType, State::ValueType, State::capacity>;
using MapTester = SortedArrayMapTester<State::KeyType, State::ValueType, State::capacity>;

TEST(SortedArrayMap, ZeroArgConstructor) {
    Map map;
    ASSERT_EQ(map.getCapacity(), static_cast<FwSizeType>(State::capacity));
    ASSERT_EQ(map.getSize(), 0);
}

TEST(SortedArrayMap, InternalStorage) {
    Map map;
    MapTester tester(map);
    ASSERT_EQ(tester.getExtMap().getCapacity(), static_cast<FwSizeType>(State::capacity));
    // An inserted entry is stored in the internal entries
    const State::KeyType key = 7;
    const State::ValueType value = 42;
    ASSERT_EQ(map.insert(key, value), Success::SUCCESS);
    ASSERT_EQ(tester.getExtMap().getSize(), 1);
    ASSERT_EQ(tester.getEntries()[0].getKey(), key);
    ASSERT_EQ(tester.getEntries()[0].getValue(), value);
}

TEST(SortedArrayMap, CopyConstructor) {
    Map m1;
    // Insert an item
    const State::KeyType key = 0;
    const State::ValueType value = 42;
    const auto status = m1.insert(key, value);
    ASSERT_EQ(status, Success::SUCCESS);
    // Call the copy constructor
    Map m2(m1);
    ASSERT_EQ(m2.getSize(), 1);
    State::ValueType copiedValue = 0;
    ASSERT_EQ(m2.find(key, copiedValue), Success::SUCCESS);
    ASSERT_EQ(copiedValue, value);
    // The copy has its own storage
    ASSERT_EQ(m1.insert(key, 43), Success::SUCCESS);
    ASSERT_EQ(m2.find(key, copiedValue), Success::SUCCESS);
    ASSERT_EQ(copiedValue, value);
}

TEST(SortedArrayMap, CopyAssignmentOperator) {
    Map m1;
    // Insert an item
    const State::KeyType key = 0;
    State::ValueType value = 42;
    auto status = m1.insert(key, value);
    ASSERT_EQ(status, Success::SUCCESS);
    // Call the default constructor
    Map m2;
    ASSERT_EQ(m2.getSize(), 0);
    // Call the copy assignment operator
    m2 = m1;
    ASSERT_EQ(m2.getSize(), 1);
    value = 0;
    status = m2.find(key, value);
    ASSERT_EQ(status, Success::SUCCESS);
    ASSERT_EQ(value, 42);
    // The copy has its own storage
    ASSERT_EQ(m1.insert(key, 43), Success::SUCCESS);
    ASSERT_EQ(m2.find(key, value), Success::SUCCESS);
    ASSERT_EQ(value, 42);
}

TEST(SortedArrayMap, SelfAssignment) {
    Map m1;
    const State::KeyType keys[] = {30, 10, 20};
    for (const auto key : keys) {
        ASSERT_EQ(m1.insert(key, key + 1U), Success::SUCCESS);
    }
    // Assign the map to itself through a reference
    const Map& ref = m1;
    m1 = ref;
    ASSERT_EQ(m1.getSize(), FW_NUM_ARRAY_ELEMENTS(keys));
    for (const auto key : keys) {
        State::ValueType value = 0;
        ASSERT_EQ(m1.find(key, value), Success::SUCCESS);
        ASSERT_EQ(value, key + 1U);
    }
}

TEST(SortedArrayMap, InsertValueAliasingStoredEntry) {
    Map map;
    ASSERT_EQ(map.insert(10, 100), Success::SUCCESS);
    ASSERT_EQ(map.insert(20, 200), Success::SUCCESS);
    ASSERT_EQ(map.insert(30, 300), Success::SUCCESS);
    auto it = map.begin();
    it++;
    // Insert a new lowest key with a reference to the value stored with key 20
    ASSERT_EQ(map.insert(5, it->getValue()), Success::SUCCESS);
    State::ValueType value = 0;
    ASSERT_EQ(map.find(5, value), Success::SUCCESS);
    ASSERT_EQ(value, 200);
}

TEST(SortedArrayMap, CopyDataFrom) {
    constexpr FwSizeType maxSize = State::capacity;
    constexpr FwSizeType smallSize = maxSize / 2;
    Map m1;
    // size1 < capacity2
    {
        Map m2;
        State::testCopyDataFrom(m1, smallSize, m2);
    }
    // size1 == capacity2
    {
        Map m2;
        State::testCopyDataFrom(m1, maxSize, m2);
    }
    // size1 > capacity2
    {
        SortedArrayMap<State::KeyType, State::ValueType, smallSize> m2;
        State::testCopyDataFrom(m1, maxSize, m2);
    }
}

TEST(SortedArrayMap, AscendingIteration) {
    Map map;
    const State::KeyType keys[] = {40, 10, 30, 50, 20};
    for (const auto key : keys) {
        ASSERT_EQ(map.insert(key, key + 1U), Success::SUCCESS);
    }
    State::ValueType value = 0;
    ASSERT_EQ(map.remove(30, value), Success::SUCCESS);
    const State::KeyType expected[] = {10, 20, 40, 50};
    // Iterate through the base class interface
    const MapBase<State::KeyType, State::ValueType>& base = map;
    FwSizeType i = 0;
    for (auto it = base.begin(); it != base.end(); ++it) {
        ASSERT_LT(i, FW_NUM_ARRAY_ELEMENTS(expected));
        ASSERT_EQ(it->getKey(), expected[i]);
        ASSERT_EQ(it->getValue(), expected[i] + 1U);
        i++;
    }
    ASSERT_EQ(i, FW_NUM_ARRAY_ELEMENTS(expected));
}

TEST(SortedArrayMap, IteratorCopyAndCompare) {
    Map map;
    ASSERT_EQ(map.insert(2, 20), Success::SUCCESS);
    ASSERT_EQ(map.insert(1, 10), Success::SUCCESS);
    auto it1 = map.begin();
    // Copy constructor
    auto it2(it1);
    ASSERT_EQ(it1, it2);
    ASSERT_EQ(it2->getKey(), 1);
    it2++;
    ASSERT_NE(it1, it2);
    ASSERT_EQ(it2->getKey(), 2);
    ++it2;
    ASSERT_EQ(it2, map.end());
    // An iterator of a different implementation kind is not equal
    ArrayMap<State::KeyType, State::ValueType, 1> arrayMap;
    ASSERT_NE(map.begin(), arrayMap.begin());
}

TEST(SortedArrayMapScenarios, Clear) {
    Map map;
    State state(map);
    Scenarios::clear(state);
}

TEST(SortedArrayMapScenarios, Find) {
    Map map;
    State state(map);
    Scenarios::find(state);
}

TEST(SortedArrayMapScenarios, FindExisting) {
    Map map;
    State state(map);
    Scenarios::findExisting(state);
}

TEST(SortedArrayMapScenarios, InsertExisting) {
    Map map;
    State state(map);
    Scenarios::insertExisting(state);
}

TEST(SortedArrayMapScenarios, InsertFull) {
    Map map;
    State state(map);
    Scenarios::insertFull(state);
}

TEST(SortedArrayMapScenarios, InsertNotFull) {
    Map map;
    State state(map);
    Scenarios::insertNotFull(state);
}

TEST(SortedArrayMapScenarios, Remove) {
    Map map;
    State state(map);
    Scenarios::remove(state);
}

TEST(SortedArrayMapScenarios, RemoveExisting) {
    Map map;
    State state(map);
    Scenarios::removeExisting(state);
}

TEST(SortedArrayMapScenarios, Random) {
    Map map;
    State state(map);
    Scenarios::random(Fw::String("SortedArrayMapRandom"), state, 1000);
}

}  // namespace MapTest
}  // namespace Fw

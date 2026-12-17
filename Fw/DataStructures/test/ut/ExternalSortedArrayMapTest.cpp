// ======================================================================
// \title  ExternalSortedArrayMapTest.cpp
// \author lestarch-autobot
// \brief  cpp file for ExternalSortedArrayMap tests
// ======================================================================

#include "Fw/DataStructures/ArrayMap.hpp"
#include "Fw/DataStructures/ExternalSortedArrayMap.hpp"
#include "Fw/DataStructures/test/ut/STest/MapTestRules.hpp"
#include "Fw/DataStructures/test/ut/STest/MapTestScenarios.hpp"
#include "Fw/DataStructures/test/ut/SortedArraySetOrMapImplTester.hpp"

namespace Fw {

template <typename K, typename V>
class ExternalSortedArrayMapTester {
  public:
    explicit ExternalSortedArrayMapTester(const ExternalSortedArrayMap<K, V>& map) : m_map(map) {}

    const SortedArraySetOrMapImpl<K, V>& getImpl() const { return this->m_map.m_impl; }

  private:
    const ExternalSortedArrayMap<K, V>& m_map;
};

namespace MapTest {

using Entry = SetOrMapImplEntry<State::KeyType, State::ValueType>;
using Map = ExternalSortedArrayMap<State::KeyType, State::ValueType>;
using MapTester = ExternalSortedArrayMapTester<State::KeyType, State::ValueType>;
using ImplTester = SortedArraySetOrMapImplTester<State::KeyType, State::ValueType>;

TEST(ExternalSortedArrayMap, ZeroArgConstructor) {
    Map map;
    ASSERT_EQ(map.getCapacity(), 0);
    ASSERT_EQ(map.getSize(), 0);
}

TEST(ExternalSortedArrayMap, TypedStorageConstructor) {
    Entry entries[State::capacity];
    Map map(entries, State::capacity);
    MapTester mapTester(map);
    ImplTester implTester(mapTester.getImpl());
    ASSERT_EQ(implTester.getEntries().getElements(), entries);
    ASSERT_EQ(map.getCapacity(), static_cast<FwSizeType>(State::capacity));
    ASSERT_EQ(map.getSize(), 0);
}

TEST(ExternalSortedArrayMap, UntypedStorageConstructor) {
    constexpr auto alignment = Map::getByteArrayAlignment();
    constexpr auto byteArraySize = Map::getByteArraySize(State::capacity);
    alignas(alignment) U8 bytes[byteArraySize] = {};
    Map map(ByteArray(&bytes[0], sizeof bytes), State::capacity);
    MapTester mapTester(map);
    ImplTester implTester(mapTester.getImpl());
    ASSERT_EQ(static_cast<const void*>(implTester.getEntries().getElements()), static_cast<const void*>(bytes));
    ASSERT_EQ(map.getCapacity(), static_cast<FwSizeType>(State::capacity));
    ASSERT_EQ(map.getSize(), 0);
}

TEST(ExternalSortedArrayMap, CopyConstructor) {
    Entry entries[State::capacity];
    // Call the constructor providing backing storage
    Map map1(entries, State::capacity);
    // Insert an item
    const State::KeyType key = 0;
    const State::ValueType value = 42;
    const auto status = map1.insert(key, value);
    ASSERT_EQ(status, Success::SUCCESS);
    // Call the copy constructor
    Map map2(map1);
    MapTester mapTester1(map1);
    ImplTester implTester1(mapTester1.getImpl());
    MapTester mapTester2(map2);
    ImplTester implTester2(mapTester2.getImpl());
    // The copy shares the storage of the original
    ASSERT_EQ(implTester1.getEntries().getElements(), entries);
    ASSERT_EQ(implTester2.getEntries().getElements(), entries);
    ASSERT_EQ(implTester2.getEntries().getSize(), static_cast<FwSizeType>(State::capacity));
    ASSERT_EQ(map2.getSize(), 1);
    State::ValueType copiedValue = 0;
    ASSERT_EQ(map2.find(key, copiedValue), Success::SUCCESS);
    ASSERT_EQ(copiedValue, value);
}

TEST(ExternalSortedArrayMap, CopyAssignmentOperator) {
    Entry entries[State::capacity];
    // Call the constructor providing backing storage
    Map map1(entries, State::capacity);
    // Insert an item
    const State::KeyType key = 0;
    const State::ValueType value = 42;
    const auto status = map1.insert(key, value);
    ASSERT_EQ(status, Success::SUCCESS);
    // Call the default constructor
    Map map2;
    ASSERT_EQ(map2.getSize(), 0);
    // Call the copy assignment operator
    map2 = map1;
    ASSERT_EQ(map2.getSize(), 1);
    MapTester mapTester2(map2);
    ImplTester implTester2(mapTester2.getImpl());
    ASSERT_EQ(implTester2.getEntries().getElements(), entries);
    State::ValueType copiedValue = 0;
    ASSERT_EQ(map2.find(key, copiedValue), Success::SUCCESS);
    ASSERT_EQ(copiedValue, value);
}

TEST(ExternalSortedArrayMap, CopyDataFrom) {
    constexpr FwSizeType maxSize = 10;
    constexpr FwSizeType smallSize = maxSize / 2;
    Entry entries1[maxSize];
    Entry entries2[maxSize];
    Map m1(entries1, maxSize);
    // size1 < capacity2
    {
        Map m2(entries2, maxSize);
        State::testCopyDataFrom(m1, smallSize, m2);
    }
    // size1 == capacity2
    {
        Map m2(entries2, maxSize);
        State::testCopyDataFrom(m1, maxSize, m2);
    }
    // size1 > capacity2
    {
        Map m2(entries2, smallSize);
        State::testCopyDataFrom(m1, maxSize, m2);
    }
}

TEST(ExternalSortedArrayMap, AscendingIteration) {
    Entry entries[State::capacity];
    Map map(entries, State::capacity);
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

TEST(ExternalSortedArrayMap, IteratorCopyAndCompare) {
    Entry entries[State::capacity];
    Map map(entries, State::capacity);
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

TEST(ExternalSortedArrayMapScenarios, Clear) {
    Entry entries[State::capacity];
    Map map(entries, State::capacity);
    State state(map);
    Scenarios::clear(state);
}

TEST(ExternalSortedArrayMapScenarios, Find) {
    Entry entries[State::capacity];
    Map map(entries, State::capacity);
    State state(map);
    Scenarios::find(state);
}

TEST(ExternalSortedArrayMapScenarios, FindExisting) {
    Entry entries[State::capacity];
    Map map(entries, State::capacity);
    State state(map);
    Scenarios::findExisting(state);
}

TEST(ExternalSortedArrayMapScenarios, InsertExisting) {
    Entry entries[State::capacity];
    Map map(entries, State::capacity);
    State state(map);
    Scenarios::insertExisting(state);
}

TEST(ExternalSortedArrayMapScenarios, InsertFull) {
    Entry entries[State::capacity];
    Map map(entries, State::capacity);
    State state(map);
    Scenarios::insertFull(state);
}

TEST(ExternalSortedArrayMapScenarios, InsertNotFull) {
    Entry entries[State::capacity];
    Map map(entries, State::capacity);
    State state(map);
    Scenarios::insertNotFull(state);
}

TEST(ExternalSortedArrayMapScenarios, Remove) {
    Entry entries[State::capacity];
    Map map(entries, State::capacity);
    State state(map);
    Scenarios::remove(state);
}

TEST(ExternalSortedArrayMapScenarios, RemoveExisting) {
    Entry entries[State::capacity];
    Map map(entries, State::capacity);
    State state(map);
    Scenarios::removeExisting(state);
}

TEST(ExternalSortedArrayMapScenarios, Random) {
    Entry entries[State::capacity];
    Map map(entries, State::capacity);
    State state(map);
    Scenarios::random(Fw::String("ExternalSortedArrayMapRandom"), state, 1000);
}

}  // namespace MapTest
}  // namespace Fw

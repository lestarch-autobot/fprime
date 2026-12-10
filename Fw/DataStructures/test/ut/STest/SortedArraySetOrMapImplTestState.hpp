// ======================================================================
// \title  SortedArraySetOrMapImplTestState.hpp
// \author lestarch-autobot
// \brief  hpp file for SortedArraySetOrMapImpl test state
// ======================================================================

#ifndef SortedArraySetOrMapImplTestState_HPP
#define SortedArraySetOrMapImplTestState_HPP

#include <gtest/gtest.h>
#include <map>

#include "Fw/DataStructures/SortedArraySetOrMapImpl.hpp"
#include "Fw/DataStructures/test/ut/SortedArraySetOrMapImplTester.hpp"
#include "STest/STest/Pick/Pick.hpp"

namespace Fw {

namespace SortedArraySetOrMapImplTest {

struct State {
    //! The key type
    using KeyType = U16;
    //! The value type
    using ValueType = U32;
    //! The sorted array set or map capacity
    static constexpr FwSizeType capacity = 1024;
    //! The Impl type
    using Impl = SortedArraySetOrMapImpl<KeyType, ValueType>;
    //! The Tester type
    using Tester = SortedArraySetOrMapImplTester<KeyType, ValueType>;
    //! The entry type
    using Entry = SetOrMapImplEntry<U16, U32>;
    //! Constructor
    explicit State(Impl& a_impl) : impl(a_impl), tester(a_impl) {}
    //! The sorted array set or map under test
    Impl& impl;
    //! The tester
    Tester tester;
    //! The map for modeling correct behavior
    //! This is a test oracle outside flight code: it is a standard library
    //! container so that it is independent of the containers under test
    std::map<KeyType, ValueType> modelMap;
    //! Whether to use the stored key
    bool useStoredKey = false;
    //! The stored key
    KeyType storedKey = 0;
    //! Whether to pick keys from a range of twice the capacity, so that
    //! picked keys are often already stored
    bool useSmallKeys = false;
    //! Get a key
    KeyType getKey() const {
        KeyType key = storedKey;
        if (!useStoredKey) {
            key = static_cast<KeyType>(useSmallKeys ? STest::Pick::startLength(0, 2 * capacity) : STest::Pick::any());
        }
        return key;
    }
    //! Get a value
    ValueType getValue() const { return static_cast<ValueType>(STest::Pick::any()); }
    //! Check whether the model map contains the specified key
    bool modelMapContains(KeyType key) const { return modelMap.count(key) != 0; }
    //! Check that the implementation holds exactly the entries of the model map,
    //! in ascending key order
    void checkAgainstModel() const {
        ASSERT_TRUE(tester.isSorted());
        ASSERT_EQ(impl.getSize(), modelMap.size());
        auto it = impl.begin();
        for (const auto& pair : modelMap) {
            ASSERT_TRUE(it.isInRange());
            ASSERT_EQ(it.getEntry().getKey(), pair.first);
            ASSERT_EQ(it.getEntry().getValue(), pair.second);
            it.increment();
        }
        ASSERT_FALSE(it.isInRange());
    }
};

}  // namespace SortedArraySetOrMapImplTest

}  // namespace Fw

#endif

// ======================================================================
// \file   SortedArrayMap.hpp
// \author lestarch-autobot
// \brief  A sorted-array-based map with internal storage
// ======================================================================

#ifndef Fw_SortedArrayMap_HPP
#define Fw_SortedArrayMap_HPP

#include "Fw/DataStructures/ExternalSortedArrayMap.hpp"

namespace Fw {

//! A sorted-array-based map with internal storage.
//! Entries are kept and iterated in ascending key order.
//! K must provide operator== and operator<, and operator< must be a
//! strict total order consistent with operator== (a floating-point key
//! that can be NaN is not, nor is Fw::Time across time bases). See docs/SortedArrayMap.md.
template <typename K, typename V, FwSizeType C>
class SortedArrayMap final : public MapBase<K, V> {
    // ----------------------------------------------------------------------
    // Static assertions
    // ----------------------------------------------------------------------

    static_assert(C > 0, "capacity must be greater than zero");

    // ----------------------------------------------------------------------
    // Friend class for testing
    // ----------------------------------------------------------------------

    template <typename KK, typename VV, FwSizeType CC>
    friend class SortedArrayMapTester;

  public:
    // ----------------------------------------------------------------------
    // Public types
    // ----------------------------------------------------------------------

    //! The type of a const iterator
    using ConstIterator = MapConstIterator<K, V>;

    //! The type of an implementation entry
    using Entry = SetOrMapImplEntry<K, V>;

    //! The type of the implementation entries
    using Entries = Entry[C];

  public:
    // ----------------------------------------------------------------------
    // Public constructors and destructors
    // ----------------------------------------------------------------------

    //! Zero-argument constructor
    SortedArrayMap() : MapBase<K, V>(), m_extMap(m_entries, C) {}

    //! Copy constructor
    SortedArrayMap(const SortedArrayMap<K, V, C>& map) : MapBase<K, V>(), m_extMap(m_entries, C) { *this = map; }

    //! Destructor
    ~SortedArrayMap() override = default;

  public:
    // ----------------------------------------------------------------------
    // Public member functions
    // ----------------------------------------------------------------------

    //! operator=
    SortedArrayMap<K, V, C>& operator=(const SortedArrayMap<K, V, C>& map) {
        // m_extMap.copyDataFrom compares map with m_extMap, not with this,
        // so check for self-assignment here
        if (&map != this) {
            this->m_extMap.copyDataFrom(map);
        }
        return *this;
    }

    //! Get the begin iterator
    //! \return The iterator
    ConstIterator begin() const override { return this->m_extMap.begin(); }

    //! Clear the map
    void clear() override { this->m_extMap.clear(); }

    //! Get the end iterator
    //! \return The iterator
    ConstIterator end() const override { return this->m_extMap.end(); }

    //! Find a value associated with a key in the map
    //! \return SUCCESS if the item was found
    Success find(const K& key,  //!< The key
                 V& value       //!< The value
    ) const override {
        return this->m_extMap.find(key, value);
    }

    //! Get the capacity of the map (max number of entries)
    //! \return The capacity
    FwSizeType getCapacity() const override { return this->m_extMap.getCapacity(); }

    //! Get the size (number of entries)
    //! \return The size
    FwSizeType getSize() const override { return this->m_extMap.getSize(); }

    //! Insert a (key, value) pair in the map
    //! \return SUCCESS if the key is already present or there is room in the map
    Success insert(const K& key,   //!< The key
                   const V& value  //!< The value
                   ) override {
        return this->m_extMap.insert(key, value);
    }

    //! Remove a (key, value) pair from the map
    //! \return SUCCESS if the key was there
    Success remove(const K& key,  //!< The key
                   V& value       //!< The value
                   ) override {
        return this->m_extMap.remove(key, value);
    }

  private:
    // ----------------------------------------------------------------------
    // Private member variables
    // ----------------------------------------------------------------------

    //! The external map implementation
    ExternalSortedArrayMap<K, V> m_extMap = {};

    //! The array providing the backing memory for m_extMap
    Entries m_entries = {};
};

}  // namespace Fw

#endif

// ======================================================================
// \file   ExternalSortedArrayMap.hpp
// \author lestarch-autobot
// \brief  A sorted-array-based map with external storage
// ======================================================================

#ifndef Fw_ExternalSortedArrayMap_HPP
#define Fw_ExternalSortedArrayMap_HPP

#include "Fw/DataStructures/MapBase.hpp"
#include "Fw/DataStructures/SortedArraySetOrMapImpl.hpp"
#include "Fw/Types/Assert.hpp"

namespace Fw {

//! A sorted-array-based map with external storage.
//! Entries are kept and iterated in ascending key order.
//! K must provide operator== and operator<, and operator< must be a
//! strict total order consistent with operator== (a floating-point key
//! that can be NaN is not, nor is Fw::Time across time bases). See docs/ExternalSortedArrayMap.md.
template <typename K, typename V>
class ExternalSortedArrayMap final : public MapBase<K, V> {
    // ----------------------------------------------------------------------
    // Friend class for testing
    // ----------------------------------------------------------------------

    template <typename KK, typename VV>
    friend class ExternalSortedArrayMapTester;

  public:
    // ----------------------------------------------------------------------
    // Public types
    // ----------------------------------------------------------------------

    //! The type of a const iterator
    using ConstIterator = MapConstIterator<K, V>;

    //! The type of a map entry
    using Entry = SetOrMapImplEntry<K, V>;

  public:
    // ----------------------------------------------------------------------
    // Public constructors and destructors
    // ----------------------------------------------------------------------

    //! Zero-argument constructor
    ExternalSortedArrayMap() = default;

    //! Constructor providing typed backing storage.
    //! entries must point to at least capacity elements of type Entry.
    ExternalSortedArrayMap(Entry* entries,      //!< The entries
                           FwSizeType capacity  //!< The capacity
                           )
        : MapBase<K, V>() {
        this->setStorage(entries, capacity);
    }

    //! Constructor providing untyped backing storage.
    //! data must be aligned according to getByteArrayAlignment().
    //! data must contain at least getByteArraySize(capacity) bytes.
    ExternalSortedArrayMap(ByteArray data,      //!< The data,
                           FwSizeType capacity  //!< The capacity
                           )
        : MapBase<K, V>() {
        this->setStorage(data, capacity);
    }

    //! Copy constructor
    //! The copy shares the backing storage of the original and has its own size.
    //! It is not a snapshot. After either object is modified, do not use the
    //! other one: its entries have been shifted or overwritten.
    //! Use copyDataFrom to copy the entries into separate storage.
    //! The copy does not own the storage. If the original was given untyped
    //! (ByteArray) storage, it destroys the entries when it is destroyed or
    //! given other storage; do not use the copy after that.
    ExternalSortedArrayMap(const ExternalSortedArrayMap<K, V>& map) : MapBase<K, V>() { *this = map; }

    //! Destructor
    ~ExternalSortedArrayMap() override = default;

  public:
    // ----------------------------------------------------------------------
    // Public member functions
    // ----------------------------------------------------------------------

    //! operator=
    //! The copy shares the backing storage of the original and has its own size.
    //! It is not a snapshot. After either object is modified, do not use the
    //! other one: its entries have been shifted or overwritten.
    //! Use copyDataFrom to copy the entries into separate storage.
    //! The copy does not own the storage. If the original was given untyped
    //! (ByteArray) storage, it destroys the entries when it is destroyed or
    //! given other storage; do not use the copy after that.
    ExternalSortedArrayMap<K, V>& operator=(const ExternalSortedArrayMap<K, V>& map) {
        if (&map != this) {
            this->m_impl = map.m_impl;
        }
        return *this;
    }

    //! Get the begin iterator
    //! \return The iterator
    ConstIterator begin() const override { return ConstIterator(this->m_impl.begin()); }

    //! Clear the map
    void clear() override { this->m_impl.clear(); }

    //! Get the end iterator
    //! \return The iterator
    ConstIterator end() const override { return ConstIterator(this->m_impl.end()); }

    //! Find a value associated with a key in the map
    //! \return SUCCESS if the item was found
    Success find(const K& key,  //!< The key
                 V& value       //!< The value
    ) const override {
        return this->m_impl.find(key, value);
    }

    //! Get the capacity of the map (max number of entries)
    //! \return The capacity
    FwSizeType getCapacity() const override { return this->m_impl.getCapacity(); }

    //! Get the size (number of entries)
    //! \return The size
    FwSizeType getSize() const override { return this->m_impl.getSize(); }

    //! Insert a (key, value) pair in the map
    //! \return SUCCESS if the key is already present or there is room in the map
    Success insert(const K& key,   //!< The key
                   const V& value  //!< The value
                   ) override {
        return this->m_impl.insert(key, value);
    }

    //! Remove a (key, value) pair from the map
    //! \return SUCCESS if the key was there
    Success remove(const K& key,  //!< The key
                   V& value       //!< The value
                   ) override {
        return this->m_impl.remove(key, value);
    }

    //! Set the backing storage (typed data)
    //! entries must point to at least capacity elements of type Entry.
    void setStorage(Entry* entries,      //!< The entries
                    FwSizeType capacity  //!< The capacity
    ) {
        this->m_impl.setStorage(entries, capacity);
    }

    //! Set the backing storage (untyped data)
    //! data must be aligned according to getByteArrayAlignment().
    //! data must contain at least getByteArraySize(capacity) bytes.
    void setStorage(ByteArray data,      //!< The data
                    FwSizeType capacity  //!< The capacity
    ) {
        this->m_impl.setStorage(data, capacity);
    }

  public:
    // ----------------------------------------------------------------------
    // Public static functions
    // ----------------------------------------------------------------------

    //! Get the alignment of the storage for a SortedArraySetOrMapImpl
    //! \return The alignment
    static constexpr U8 getByteArrayAlignment() { return SortedArraySetOrMapImpl<K, V>::getByteArrayAlignment(); }

    //! Get the size of the storage for an ExternalArray of the specified capacity,
    //! as a byte array
    //! \return The byte array size
    static constexpr FwSizeType getByteArraySize(FwSizeType capacity  //!< The capacity
    ) {
        return SortedArraySetOrMapImpl<K, V>::getByteArraySize(capacity);
    }

  private:
    // ----------------------------------------------------------------------
    // Private member variables
    // ----------------------------------------------------------------------

    //! The map implementation
    SortedArraySetOrMapImpl<K, V> m_impl = {};
};

}  // namespace Fw

#endif

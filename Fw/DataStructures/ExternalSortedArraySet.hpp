// ======================================================================
// \file   ExternalSortedArraySet.hpp
// \author lestarch-autobot
// \brief  A sorted-array-based set with external storage
// ======================================================================

#ifndef Fw_ExternalSortedArraySet_HPP
#define Fw_ExternalSortedArraySet_HPP

#include "Fw/DataStructures/Nil.hpp"
#include "Fw/DataStructures/SetBase.hpp"
#include "Fw/DataStructures/SortedArraySetOrMapImpl.hpp"
#include "Fw/Types/Assert.hpp"

namespace Fw {

//! A sorted-array-based set with external storage.
//! Entries are kept and iterated in ascending element order.
//! T must provide operator== and operator<, and operator< must be a
//! strict total order consistent with operator== (a floating-point element
//! that can be NaN is not, nor is Fw::Time across time bases). See docs/ExternalSortedArraySet.md.
template <typename T>
class ExternalSortedArraySet final : public SetBase<T> {
    // ----------------------------------------------------------------------
    // Friend class for testing
    // ----------------------------------------------------------------------

    template <typename TT>
    friend class ExternalSortedArraySetTester;

  public:
    // ----------------------------------------------------------------------
    // Public types
    // ----------------------------------------------------------------------

    //! The type of a const iterator
    using ConstIterator = SetConstIterator<T>;

    //! The type of a set entry
    using Entry = SetOrMapImplEntry<T, Nil>;

  public:
    // ----------------------------------------------------------------------
    // Public constructors and destructors
    // ----------------------------------------------------------------------

    //! Zero-argument constructor
    ExternalSortedArraySet() = default;

    //! Constructor providing typed backing storage.
    //! entries must point to at least capacity elements of type Entry.
    ExternalSortedArraySet(Entry* entries,      //!< The entries
                           FwSizeType capacity  //!< The capacity
                           )
        : SetBase<T>() {
        this->setStorage(entries, capacity);
    }

    //! Constructor providing untyped backing storage.
    //! data must be aligned according to getByteArrayAlignment().
    //! data must contain at least getByteArraySize(capacity) bytes.
    ExternalSortedArraySet(ByteArray data,      //!< The data,
                           FwSizeType capacity  //!< The capacity
                           )
        : SetBase<T>() {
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
    ExternalSortedArraySet(const ExternalSortedArraySet<T>& set) : SetBase<T>() { *this = set; }

    //! Destructor
    ~ExternalSortedArraySet() override = default;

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
    ExternalSortedArraySet<T>& operator=(const ExternalSortedArraySet<T>& set) {
        if (&set != this) {
            this->m_impl = set.m_impl;
        }
        return *this;
    }

    //! Get the begin iterator
    //! \return The iterator
    ConstIterator begin() const override { return ConstIterator(this->m_impl.begin()); }

    //! Clear the set
    void clear() override { this->m_impl.clear(); }

    //! Get the end iterator
    //! \return The iterator
    ConstIterator end() const override { return ConstIterator(this->m_impl.end()); }

    //! Find an element in the set
    //! \return SUCCESS if the element was found
    Success find(const T& element  //!< The element
    ) const override {
        Nil nil = {};
        return this->m_impl.find(element, nil);
    }

    //! Get the capacity of the set (max number of entries)
    //! \return The capacity
    FwSizeType getCapacity() const override { return this->m_impl.getCapacity(); }

    //! Get the size (number of entries)
    //! \return The size
    FwSizeType getSize() const override { return this->m_impl.getSize(); }

    //! Insert an element in the set
    //! \return SUCCESS if the element is already present or there is room in the set
    Success insert(const T& element  //!< The element
                   ) override {
        return this->m_impl.insert(element, Nil());
    }

    //! Remove an element from the set
    //! \return SUCCESS if the element was there
    Success remove(const T& element  //!< The element
                   ) override {
        Nil nil = {};
        return this->m_impl.remove(element, nil);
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
    static constexpr U8 getByteArrayAlignment() { return SortedArraySetOrMapImpl<T, Nil>::getByteArrayAlignment(); }

    //! Get the size of the storage for an ExternalArray of the specified capacity,
    //! as a byte array
    //! \return The byte array size
    static constexpr FwSizeType getByteArraySize(FwSizeType capacity  //!< The capacity
    ) {
        return SortedArraySetOrMapImpl<T, Nil>::getByteArraySize(capacity);
    }

  private:
    // ----------------------------------------------------------------------
    // Private member variables
    // ----------------------------------------------------------------------

    //! The set implementation
    SortedArraySetOrMapImpl<T, Nil> m_impl = {};
};

}  // namespace Fw

#endif

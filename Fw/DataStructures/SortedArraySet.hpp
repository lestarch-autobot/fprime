// ======================================================================
// \file   SortedArraySet.hpp
// \author lestarch-autobot
// \brief  A sorted-array-based set with internal storage
// ======================================================================

#ifndef Fw_SortedArraySet_HPP
#define Fw_SortedArraySet_HPP

#include "Fw/DataStructures/ExternalSortedArraySet.hpp"

namespace Fw {

//! A sorted-array-based set with internal storage.
//! Entries are kept and iterated in ascending element order.
//! T must provide operator== and operator<, and operator< must be a
//! strict total order consistent with operator== (a floating-point element
//! that can be NaN is not, nor is Fw::Time across time bases). See docs/SortedArraySet.md.
template <typename T, FwSizeType C>
class SortedArraySet final : public SetBase<T> {
    // ----------------------------------------------------------------------
    // Static assertions
    // ----------------------------------------------------------------------

    static_assert(C > 0, "capacity must be greater than zero");

    // ----------------------------------------------------------------------
    // Friend class for testing
    // ----------------------------------------------------------------------

    template <typename TT, FwSizeType CC>
    friend class SortedArraySetTester;

  public:
    // ----------------------------------------------------------------------
    // Public types
    // ----------------------------------------------------------------------

    //! The type of a const iterator
    using ConstIterator = SetConstIterator<T>;

    //! The type of an implementation entry
    using Entry = SetOrMapImplEntry<T, Nil>;

    //! The type of the implementation entries
    using Entries = Entry[C];

  public:
    // ----------------------------------------------------------------------
    // Public constructors and destructors
    // ----------------------------------------------------------------------

    //! Zero-argument constructor
    SortedArraySet() : SetBase<T>(), m_extSet(m_entries, C) {}

    //! Copy constructor
    SortedArraySet(const SortedArraySet<T, C>& set) : SetBase<T>(), m_extSet(m_entries, C) { *this = set; }

    //! Destructor
    ~SortedArraySet() override = default;

  public:
    // ----------------------------------------------------------------------
    // Public member functions
    // ----------------------------------------------------------------------

    //! operator=
    SortedArraySet<T, C>& operator=(const SortedArraySet<T, C>& set) {
        // m_extSet.copyDataFrom compares set with m_extSet, not with this,
        // so check for self-assignment here
        if (&set != this) {
            this->m_extSet.copyDataFrom(set);
        }
        return *this;
    }

    //! Get the begin iterator
    //! \return The iterator
    ConstIterator begin() const override { return this->m_extSet.begin(); }

    //! Clear the set
    void clear() override { this->m_extSet.clear(); }

    //! Get the end iterator
    //! \return The iterator
    ConstIterator end() const override { return this->m_extSet.end(); }

    //! Find an element in the set
    //! \return SUCCESS if the element was found
    Success find(const T& element  //!< The element
    ) const override {
        return this->m_extSet.find(element);
    }

    //! Get the capacity of the set (max number of entries)
    //! \return The capacity
    FwSizeType getCapacity() const override { return this->m_extSet.getCapacity(); }

    //! Get the size (number of entries)
    //! \return The size
    FwSizeType getSize() const override { return this->m_extSet.getSize(); }

    //! Insert an element in the set
    //! \return SUCCESS if the element is already present or there is room in the set
    Success insert(const T& element  //!< The element
                   ) override {
        return this->m_extSet.insert(element);
    }

    //! Remove an element from the set
    //! \return SUCCESS if the element was there
    Success remove(const T& element  //!< The element
                   ) override {
        return this->m_extSet.remove(element);
    }

  private:
    // ----------------------------------------------------------------------
    // Private member variables
    // ----------------------------------------------------------------------

    //! The external set implementation
    ExternalSortedArraySet<T> m_extSet = {};

    //! The array providing the backing memory for m_extSet
    Entries m_entries = {};
};

}  // namespace Fw

#endif

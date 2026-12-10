// ======================================================================
// \title  SortedArraySetOrMapImpl
// \author lestarch-autobot
// \brief  A sorted-array-based implementation of a set or map
//         Entries are kept in ascending key order; lookup is a binary search
// ======================================================================

#ifndef Fw_SortedArraySetOrMapImpl_HPP
#define Fw_SortedArraySetOrMapImpl_HPP

#include "Fw/DataStructures/ExternalArray.hpp"
#include "Fw/DataStructures/SetOrMapImplConstIterator.hpp"
#include "Fw/DataStructures/SetOrMapImplEntry.hpp"
#include "Fw/Types/Assert.hpp"
#include "Fw/Types/SuccessEnumAc.hpp"

namespace Fw {

//! A sorted-array-based implementation of a set or map.
//! KE must provide operator== and operator<, and operator< must be a
//! strict total order consistent with operator==. If it is not (for example
//! a floating-point key that can be NaN, or Fw::Time across time bases),
//! entries can become unreachable.
template <typename KE, typename VN>
class SortedArraySetOrMapImpl final {
    // ----------------------------------------------------------------------
    // Friend class for testing
    // ----------------------------------------------------------------------

    template <typename KK, typename VV>
    friend class SortedArraySetOrMapImplTester;

  public:
    // ----------------------------------------------------------------------
    // Public types
    // ----------------------------------------------------------------------

    //! The type of an entry in the set or map
    using Entry = SetOrMapImplEntry<KE, VN>;

    //! Const iterator
    class ConstIterator final : public SetOrMapImplConstIterator<KE, VN> {
      public:
        using ImplKind = typename SetOrMapImplConstIterator<KE, VN>::ImplKind;

      public:
        //! Default constructor
        ConstIterator() : SetOrMapImplConstIterator<KE, VN>() {}

        //! Constructor providing the implementation
        explicit ConstIterator(const SortedArraySetOrMapImpl<KE, VN>& impl)
            : SetOrMapImplConstIterator<KE, VN>(), m_impl(&impl) {}

        //! Copy constructor
        ConstIterator(const ConstIterator& it)
            : SetOrMapImplConstIterator<KE, VN>(), m_impl(it.m_impl), m_index(it.m_index) {}

        //! Destructor
        ~ConstIterator() override = default;

      public:
        //! Copy assignment operator
        ConstIterator& operator=(const ConstIterator& it) {
            this->m_impl = it.m_impl;
            this->m_index = it.m_index;
            return *this;
        }

        //! Equality comparison operator
        bool compareEqual(const ConstIterator& it) const {
            bool result = false;
            if ((this->m_impl == nullptr) && (it.m_impl == nullptr)) {
                result = true;
            } else if (this->m_impl == it.m_impl) {
                result |= (this->m_index == it.m_index);
                result |= (!this->isInRange() && !it.isInRange());
            }
            return result;
        }

        //! Return the impl kind
        //! \return The impl kind
        ImplKind implKind() const override { return ImplKind::SORTED_ARRAY; }

        //! Get the set or map impl entry pointed to by this iterator
        //! \return The set or map impl entry
        const Entry& getEntry() const override {
            FW_ASSERT(this->m_impl != nullptr);
            FW_ASSERT(this->isInRange(), static_cast<FwAssertArgType>(this->m_index),
                      static_cast<FwAssertArgType>(this->m_impl->m_size));
            return this->m_impl->m_entries[this->m_index];
        }

        //! Increment operator
        void increment() override {
            if (this->isInRange()) {
                this->m_index++;
            }
        }

        //! Check whether the iterator is in range
        bool isInRange() const override {
            FW_ASSERT(this->m_impl != nullptr);
            return this->m_index < this->m_impl->m_size;
        }

        //! Set the iterator to the end value
        void setToEnd() {
            FW_ASSERT(this->m_impl != nullptr);
            this->m_index = this->m_impl->m_size;
        }

      private:
        //! The implementation over which to iterate
        const SortedArraySetOrMapImpl<KE, VN>* m_impl = nullptr;

        //! The current iteration index
        FwSizeType m_index = 0;
    };

  public:
    // ----------------------------------------------------------------------
    // Public constructors and destructors
    // ----------------------------------------------------------------------

    //! Zero-argument constructor
    SortedArraySetOrMapImpl() = default;

    //! Constructor providing typed backing storage.
    //! entries must point to at least capacity elements of type Entry.
    SortedArraySetOrMapImpl(Entry* entries,      //!< The entries
                            FwSizeType capacity  //!< The capacity
    ) {
        this->setStorage(entries, capacity);
    }

    //! Constructor providing untyped backing storage.
    //! data must be aligned according to getByteArrayAlignment().
    //! data must contain at least getByteArraySize(capacity) bytes.
    SortedArraySetOrMapImpl(ByteArray data,      //!< The data
                            FwSizeType capacity  //!< The capacity
    ) {
        this->setStorage(data, capacity);
    }

    //! Copy constructor
    //! The copy shares the backing storage of the original and has its own size.
    //! It is not a snapshot. After either object is modified, do not use the
    //! other one: its entries have been shifted or overwritten.
    //! The copy does not own the storage. If the original was given untyped
    //! (ByteArray) storage, it destroys the entries when it is destroyed or
    //! given other storage; do not use the copy after that.
    SortedArraySetOrMapImpl(const SortedArraySetOrMapImpl<KE, VN>& impl) { *this = impl; }

    //! Destructor
    ~SortedArraySetOrMapImpl() = default;

  public:
    // ----------------------------------------------------------------------
    // Public member functions
    // ----------------------------------------------------------------------

    //! operator=
    //! The copy shares the backing storage of the original and has its own size.
    //! It is not a snapshot. After either object is modified, do not use the
    //! other one: its entries have been shifted or overwritten.
    //! The copy does not own the storage. If the original was given untyped
    //! (ByteArray) storage, it destroys the entries when it is destroyed or
    //! given other storage; do not use the copy after that.
    SortedArraySetOrMapImpl<KE, VN>& operator=(const SortedArraySetOrMapImpl<KE, VN>& impl) {
        if (&impl != this) {
            m_entries = impl.m_entries;
            m_size = impl.m_size;
        }
        return *this;
    }

    //! Get the begin iterator
    ConstIterator begin() const { return ConstIterator(*this); }

    //! Clear the set or map
    void clear() { this->m_size = 0; }

    //! Get the end iterator
    ConstIterator end() const {
        auto it = begin();
        it.setToEnd();
        return it;
    }

    //! Find a value associated with a key in the map or an element in a set
    //! \return SUCCESS if the item was found
    Success find(const KE& keyOrElement,  //!< The key or element
                 VN& valueOrNil           //!< The value or Nil
    ) const {
        auto status = Success::FAILURE;
        const FwSizeType index = this->lowerBound(keyOrElement);
        if (this->matchesAt(index, keyOrElement)) {
            valueOrNil = this->m_entries[index].getValue();
            status = Success::SUCCESS;
        }
        return status;
    }

    //! Get the capacity of the set or map (max number of entries)
    //! \return The capacity
    FwSizeType getCapacity() const { return this->m_entries.getSize(); }

    //! Get the size (number of entries)
    //! \return The size
    FwSizeType getSize() const { return this->m_size; }

    //! Insert an element in the set or a (key, value) pair in the map
    //! \return SUCCESS if the key or element is already present or there is room
    //! in the set or map
    Success insert(const KE& keyOrElement,  //!< The key or element
                   const VN& valueOrNil     //!< The value or Nil
    ) {
        auto status = Success::FAILURE;
        const FwSizeType index = this->lowerBound(keyOrElement);
        if (this->matchesAt(index, keyOrElement)) {
            this->m_entries[index].setValueOrNil(valueOrNil);
            status = Success::SUCCESS;
        } else if (this->m_size < this->getCapacity()) {
            // Copy the arguments first: they may refer to entries that the shift moves
            const Entry entry(keyOrElement, valueOrNil);
            // Shift the entries at and above index up by one position
            for (FwSizeType i = this->m_size; i > index; i--) {
                this->m_entries[i] = this->m_entries[i - 1];
            }
            this->m_entries[index] = entry;
            this->m_size++;
            status = Success::SUCCESS;
        }
        return status;
    }

    //! Remove an element from the set or a (key, value) pair from the map
    //! \return SUCCESS if the key or element was there
    Success remove(const KE& keyOrElement,  //!< The key or element
                   VN& valueOrNil           //!< The value or Nil
    ) {
        auto status = Success::FAILURE;
        const FwSizeType index = this->lowerBound(keyOrElement);
        if (this->matchesAt(index, keyOrElement)) {
            valueOrNil = this->m_entries[index].getValue();
            // Shift the entries above index down by one position
            const FwSizeType last = this->m_size - 1;
            for (FwSizeType i = index; i < last; i++) {
                this->m_entries[i] = this->m_entries[i + 1];
            }
            this->m_size--;
            status = Success::SUCCESS;
        }
        return status;
    }

    //! Set the backing storage (typed data)
    //! entries must point to at least capacity elements of type Entry.
    void setStorage(Entry* entries,      //!< The entries
                    FwSizeType capacity  //!< The capacity
    ) {
        this->m_entries.setStorage(entries, capacity);
        this->clear();
    }

    //! Set the backing storage (untyped data)
    //! data must be aligned according to getByteArrayAlignment().
    //! data must contain at least getByteArraySize(capacity) bytes.
    void setStorage(ByteArray data,      //!< The data
                    FwSizeType capacity  //!< The capacity
    ) {
        this->m_entries.setStorage(data, capacity);
        this->clear();
    }

  public:
    // ----------------------------------------------------------------------
    // Public static functions
    // ----------------------------------------------------------------------

    //! Get the alignment of the storage for a SortedArraySetOrMapImpl
    //! \return The alignment
    static constexpr U8 getByteArrayAlignment() { return ExternalArray<Entry>::getByteArrayAlignment(); }

    //! Get the size of the storage for an ExternalArray of the specified capacity,
    //! as a byte array
    //! \return The byte array size
    static constexpr FwSizeType getByteArraySize(FwSizeType capacity  //!< The capacity
    ) {
        return ExternalArray<Entry>::getByteArraySize(capacity);
    }

  private:
    // ----------------------------------------------------------------------
    // Private helper functions
    // ----------------------------------------------------------------------

    //! Find the lower bound of a key or element by binary search
    //! \return The least index i in [0, m_size] such that no entry at an
    //! index in [i, m_size) has a key less than keyOrElement
    FwSizeType lowerBound(const KE& keyOrElement  //!< The key or element
    ) const {
        FwSizeType low = 0;
        FwSizeType high = this->m_size;
        // Each iteration at least halves high - low, so size iterations suffice
        const FwSizeType size = this->m_size;
        for (FwSizeType i = 0; (i < size) && (low < high); i++) {
            const FwSizeType mid = low + ((high - low) / 2);
            if (this->m_entries[mid].getKey() < keyOrElement) {
                low = mid + 1;
            } else {
                high = mid;
            }
        }
        FW_ASSERT(low == high, static_cast<FwAssertArgType>(low), static_cast<FwAssertArgType>(high));
        return low;
    }

    //! Check whether the entry at an index holds a key or element
    //! \return true if index is in [0, m_size) and the key matches
    bool matchesAt(FwSizeType index,       //!< The index
                   const KE& keyOrElement  //!< The key or element
    ) const {
        return (index < this->m_size) && (this->m_entries[index].getKey() == keyOrElement);
    }

  private:
    // ----------------------------------------------------------------------
    // Private member variables
    // ----------------------------------------------------------------------

    //! The array for storing the set or map entries in ascending key order
    ExternalArray<Entry> m_entries = {};

    //! The number of entries in the set or map
    FwSizeType m_size = 0;
};

}  // namespace Fw

#endif

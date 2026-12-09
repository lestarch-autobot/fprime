// ======================================================================
// \title  SortedArraySetOrMapImplTester.hpp
// \author lestarch-autobot
// \brief  Class template for access to SortedArraySetOrMapImpl members
// ======================================================================

#ifndef SortedArraySetOrMapImplTester_HPP
#define SortedArraySetOrMapImplTester_HPP

#include <map>

#include "Fw/DataStructures/SortedArraySetOrMapImpl.hpp"
#include "STest/STest/Pick/Pick.hpp"

namespace Fw {

template <typename KE, typename VN>
class SortedArraySetOrMapImplTester {
  public:
    using Entry = SetOrMapImplEntry<KE, VN>;

    SortedArraySetOrMapImplTester(const SortedArraySetOrMapImpl<KE, VN>& impl) : m_impl(impl) {}

    const ExternalArray<Entry>& getEntries() const { return this->m_impl.m_entries; }

    //! Check that the stored keys are in strictly ascending order
    //! \return true if the invariant holds
    bool isSorted() const {
        bool result = true;
        const FwSizeType size = this->m_impl.m_size;
        for (FwSizeType i = 1; i < size; i++) {
            if (!(this->m_impl.m_entries[i - 1].getKey() < this->m_impl.m_entries[i].getKey())) {
                result = false;
                break;
            }
        }
        return result;
    }

    //! Get the lower bound of a key
    FwSizeType lowerBound(const KE& key) const { return this->m_impl.lowerBound(key); }

  private:
    const SortedArraySetOrMapImpl<KE, VN>& m_impl;
};

}  // namespace Fw

#endif

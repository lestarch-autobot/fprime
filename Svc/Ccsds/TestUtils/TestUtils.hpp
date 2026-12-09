// ======================================================================
// \title  CcsdsTestUtils.hpp
// \author bocchino
// \brief  Test utilities for CCSDS
// ======================================================================

#ifndef Svc_Ccsds_TestUtils_TestUtils_HPP
#define Svc_Ccsds_TestUtils_TestUtils_HPP

#include "Fw/Types/Optional.hpp"
#include "config/ApidEnumAc.hpp"

namespace Svc {

namespace CcsdsTestUtils {

//! Get a random APID for CCSDS testing
//! If possible, randomly choose from among the set of configured constants for
//! ComCfg::APID that fit in 11 bits.
//! If not possible, return NONE.
//! \return SOME(apid) or NONE
Fw::Optional<ComCfg::Apid::T> getRandomApid();

//! Every member of ComCfg.Apid, read from the enumeration so that a project's own members are included
struct ApidList {
    ComCfg::Apid::T apids[ComCfg::Apid::NUM_CONSTANTS];  //!< The members, in increasing value
    FwSizeType size;                                     //!< The number of members in apids
};

//! Get the members of ComCfg.Apid
//! \return all members when both arguments are false
ApidList getApids(bool skipIdle = false,    //!< Leave out SPP_IDLE_PACKET
                  bool skipInvalid = false  //!< Leave out INVALID_UNINITIALIZED
);

//! Number of values returned by getNonMemberApid
constexpr FwSizeType NUM_NON_MEMBER_APIDS = 2;

//! Get an APID object whose value is not a member of ComCfg.Apid.
//! The enumeration's constructors assert on such a value, so it is set on the object directly.
//! \return index 0: the lowest non-member value; index 1: the lowest non-member value above every member
ComCfg::Apid getNonMemberApid(FwSizeType index  //!< 0 to NUM_NON_MEMBER_APIDS - 1
);

}  // namespace CcsdsTestUtils

}  // namespace Svc

#endif

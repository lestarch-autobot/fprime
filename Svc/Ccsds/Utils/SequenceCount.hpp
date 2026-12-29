// ======================================================================
// \title  SequenceCount.hpp
// \brief  Packet Sequence Count arithmetic shared by the APID sequence components
// ======================================================================

#ifndef SVC_CCSDS_UTILS_SEQUENCECOUNT_HPP
#define SVC_CCSDS_UTILS_SEQUENCECOUNT_HPP

#include <limits>
#include "Fw/FPrimeBasicTypes.hpp"
#include "Svc/Ccsds/Types/FppConstantsAc.hpp"

namespace Svc {
namespace Ccsds {
namespace Utils {
namespace SequenceCount {

//! Number of distinct Packet Sequence Count values (CCSDS 133.0-B-2: a 14-bit field)
constexpr U32 MODULUS = static_cast<U32>(1) << SpacePacketSubfields::SeqCountWidth;

static_assert(MODULUS <= (static_cast<U32>(std::numeric_limits<U16>::max()) + 1U),
              "Packet Sequence Count must fit in a U16");

//! The count that follows `count`: plus one, modulo MODULUS
//! \return the next count, 0 to MODULUS - 1
constexpr U16 next(const U16 count  //!< A sequence count; bits above the field width are ignored
) {
    return static_cast<U16>((static_cast<U32>(count) + 1U) % MODULUS);
}

}  // namespace SequenceCount
}  // namespace Utils
}  // namespace Ccsds
}  // namespace Svc

#endif

// ======================================================================
// \title  ApidSequenceGenerator.cpp
// \brief  cpp file for ApidSequenceGenerator component implementation class
// ======================================================================

#include "Svc/Ccsds/ApidSequenceGenerator/ApidSequenceGenerator.hpp"
#include "Svc/Ccsds/Utils/SequenceCount.hpp"

namespace Svc {

namespace Ccsds {

// ----------------------------------------------------------------------
// Component construction and destruction
// ----------------------------------------------------------------------

ApidSequenceGenerator ::ApidSequenceGenerator(const char* const compName)
    : ApidSequenceGeneratorComponentBase(compName) {}

// ----------------------------------------------------------------------
// Handler implementations for typed input ports
// ----------------------------------------------------------------------

U16 ApidSequenceGenerator ::getApidSeqCountIn_handler(FwIndexType portNum,
                                                      const ComCfg::Apid& apid,
                                                      U16 sequenceCount) {
    static_cast<void>(portNum);
    static_cast<void>(sequenceCount);
    // The APID comes from flight software (the framer), never straight from the ground
    FW_ASSERT(apid.isValid(), static_cast<FwAssertArgType>(apid.e));
    U16 count = 0;
    // Not found leaves count at 0: the first count issued for an APID
    static_cast<void>(this->m_nextCounts.find(apid.e, count));
    // Cannot fail: the table has one slot per member and only members are admitted
    const Fw::Success status = this->m_nextCounts.insert(apid.e, Utils::SequenceCount::next(count));
    FW_ASSERT(status == Fw::Success::SUCCESS, static_cast<FwAssertArgType>(apid.e));
    return count;
}

}  // namespace Ccsds

}  // namespace Svc

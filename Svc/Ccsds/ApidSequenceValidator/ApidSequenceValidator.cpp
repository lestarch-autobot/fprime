// ======================================================================
// \title  ApidSequenceValidator.cpp
// \brief  cpp file for ApidSequenceValidator component implementation class
// ======================================================================

#include "Svc/Ccsds/ApidSequenceValidator/ApidSequenceValidator.hpp"
#include <limits>
#include "Svc/Ccsds/Utils/SequenceCount.hpp"

namespace Svc {

namespace Ccsds {

// ----------------------------------------------------------------------
// Component construction and destruction
// ----------------------------------------------------------------------

ApidSequenceValidator ::ApidSequenceValidator(const char* const compName)
    : ApidSequenceValidatorComponentBase(compName) {}

// ----------------------------------------------------------------------
// Handler implementations for typed input ports
// ----------------------------------------------------------------------

U16 ApidSequenceValidator ::validateApidSeqCountIn_handler(FwIndexType portNum,
                                                           const ComCfg::Apid& apid,
                                                           U16 sequenceCount) {
    static_cast<void>(portNum);
    // The deframer maps every APID it does not know to INVALID_UNINITIALIZED, so a non-member
    // value is a flight software error, not something the ground can send
    FW_ASSERT(apid.isValid(), static_cast<FwAssertArgType>(apid.e));
    const U16 received = static_cast<U16>(sequenceCount % Utils::SequenceCount::MODULUS);
    if ((apid == ComCfg::Apid::INVALID_UNINITIALIZED) || (apid == ComCfg::Apid::SPP_IDLE_PACKET)) {
        return received;
    }
    U16 expected = 0;
    // No entry: the first count for this APID. It is accepted with no event and the throttle is left
    // as it is (SDD 3.5.1)
    if (this->m_expectedCounts.find(apid.e, expected) == Fw::Success::SUCCESS) {
        if (received == expected) {
            this->log_WARNING_LO_SequenceCountMismatch_ThrottleClear();
        } else {
            if (this->m_mismatchCount < std::numeric_limits<U32>::max()) {
                this->m_mismatchCount++;
            }
            if (this->m_reporting == Fw::Enabled::ENABLED) {
                this->log_WARNING_LO_SequenceCountMismatch(apid, received, expected);
            }
        }
    }
    // Cannot fail: the table has one slot per member and only members are admitted
    const Fw::Success status = this->m_expectedCounts.insert(apid.e, Utils::SequenceCount::next(received));
    FW_ASSERT(status == Fw::Success::SUCCESS, static_cast<FwAssertArgType>(apid.e));
    this->tlmWrite_MismatchCount(this->m_mismatchCount);
    this->tlmWrite_ReportingEnabled(this->m_reporting);
    return received;
}

// ----------------------------------------------------------------------
// Handler implementations for commands
// ----------------------------------------------------------------------

void ApidSequenceValidator ::SET_REPORTING_cmdHandler(FwOpcodeType opCode, U32 cmdSeq, const Fw::Enabled& enabled) {
    this->m_reporting = enabled;
    this->tlmWrite_ReportingEnabled(this->m_reporting);
    this->log_ACTIVITY_HI_ReportingSet(this->m_reporting);
    this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
}

}  // namespace Ccsds

}  // namespace Svc

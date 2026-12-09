// ======================================================================
// \title  ApidSequenceTester.cpp
// \brief  cpp file for ApidSequenceTester component implementation class
// ======================================================================

#include "Ref/ApidSequenceTester/ApidSequenceTester.hpp"

namespace Ref {

// ----------------------------------------------------------------------
// Component construction and destruction
// ----------------------------------------------------------------------

ApidSequenceTester::ApidSequenceTester(const char* const compName) : ApidSequenceTesterComponentBase(compName) {}

// ----------------------------------------------------------------------
// Handler implementations for commands
// ----------------------------------------------------------------------

void ApidSequenceTester::VALIDATE_cmdHandler(FwOpcodeType opCode,
                                             U32 cmdSeq,
                                             const ComCfg::Apid& apid,
                                             U16 first,
                                             U16 length) {
    this->validate(opCode, cmdSeq, apid, first, 1, length);
}

void ApidSequenceTester::VALIDATE_STEP_cmdHandler(FwOpcodeType opCode,
                                                  U32 cmdSeq,
                                                  const ComCfg::Apid& apid,
                                                  U16 first,
                                                  U16 step,
                                                  U16 length) {
    this->validate(opCode, cmdSeq, apid, first, step, length);
}

void ApidSequenceTester::REQUEST_cmdHandler(FwOpcodeType opCode, U32 cmdSeq, const ComCfg::Apid& apid, U16 length) {
    if (length == 0) {
        this->log_WARNING_LO_LengthInvalid(opCode);
        this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::VALIDATION_ERROR);
        return;
    }
    const U16 firstCount = this->requestOut_out(0, apid, 0);
    U16 lastCount = firstCount;
    U16 breaks = 0;
    for (U16 i = 1; i < length; i++) {
        const U16 count = this->requestOut_out(0, apid, 0);
        // The expected count is written out here and not taken from Svc/Ccsds/Utils/SequenceCount.hpp:
        // this component judges the unit under test, which uses that helper
        if (count != static_cast<U16>((lastCount + 1) & 0x3FFF)) {
            breaks++;
        }
        lastCount = count;
    }
    this->log_ACTIVITY_HI_RequestDone(apid, length, firstCount, lastCount, breaks);
    this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
}

// ----------------------------------------------------------------------
// Helper functions
// ----------------------------------------------------------------------

void ApidSequenceTester::validate(FwOpcodeType opCode,
                                  U32 cmdSeq,
                                  const ComCfg::Apid& apid,
                                  U16 first,
                                  U16 step,
                                  U16 length) {
    if (length == 0) {
        this->log_WARNING_LO_LengthInvalid(opCode);
        this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::VALIDATION_ERROR);
        return;
    }
    U16 count = first;
    U16 lastReturned = 0;
    for (U16 i = 0; i < length; i++) {
        lastReturned = this->validateOut_out(0, apid, count);
        count = static_cast<U16>(count + step);
    }
    this->log_ACTIVITY_HI_ValidateDone(apid, first, length, lastReturned);
    this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
}

}  // namespace Ref

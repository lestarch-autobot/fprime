// ======================================================================
// \title  ApidSequenceValidator.hpp
// \brief  hpp file for ApidSequenceValidator component implementation class
// ======================================================================

#ifndef Svc_Ccsds_ApidSequenceValidator_HPP
#define Svc_Ccsds_ApidSequenceValidator_HPP

#include "Fw/DataStructures/ArrayMap.hpp"
#include "Svc/Ccsds/ApidSequenceValidator/ApidSequenceValidatorComponentAc.hpp"

namespace Svc {

namespace Ccsds {

class ApidSequenceValidator final : public ApidSequenceValidatorComponentBase {
    friend class ApidSequenceValidatorTester;  //!< Friend class for testing

  public:
    //! Number of APIDs that can hold an expected count: one per ComCfg.Apid member
    static constexpr FwSizeType MAX_APIDS = ComCfg::Apid::NUM_CONSTANTS;

    // ----------------------------------------------------------------------
    // Component construction and destruction
    // ----------------------------------------------------------------------

    //! Construct ApidSequenceValidator object
    explicit ApidSequenceValidator(const char* const compName  //!< The component name
    );

    //! Destroy ApidSequenceValidator object
    ~ApidSequenceValidator() = default;

    ApidSequenceValidator(const ApidSequenceValidator&) = delete;
    ApidSequenceValidator& operator=(const ApidSequenceValidator&) = delete;
    ApidSequenceValidator(ApidSequenceValidator&&) = delete;
    ApidSequenceValidator& operator=(ApidSequenceValidator&&) = delete;

  private:
    // ----------------------------------------------------------------------
    // Handler implementations for typed input ports
    // ----------------------------------------------------------------------

    //! Handler implementation for validateApidSeqCountIn
    //! \return the low 14 bits of the received count
    U16 validateApidSeqCountIn_handler(FwIndexType portNum,       //!< The port number
                                       const ComCfg::Apid& apid,  //!< APID of the received packet
                                       U16 sequenceCount          //!< Sequence count of the received packet
                                       ) override;

  private:
    // ----------------------------------------------------------------------
    // Handler implementations for commands
    // ----------------------------------------------------------------------

    //! Handler implementation for command SET_REPORTING
    void SET_REPORTING_cmdHandler(FwOpcodeType opCode,        //!< The opcode
                                  U32 cmdSeq,                 //!< The command sequence number
                                  const Fw::Enabled& enabled  //!< Whether mismatches are reported as events
                                  ) override;

  private:
    // ----------------------------------------------------------------------
    // Member variables
    // ----------------------------------------------------------------------

    //! Expected count per APID; an APID has no entry until its first count is received
    Fw::ArrayMap<ComCfg::Apid::T, U16, MAX_APIDS> m_expectedCounts;

    //! Mismatches since startup; holds at its maximum
    U32 m_mismatchCount = 0;

    //! Whether a mismatch emits SequenceCountMismatch
    Fw::Enabled m_reporting = Fw::Enabled::ENABLED;
};

}  // namespace Ccsds

}  // namespace Svc

#endif

// ======================================================================
// \title  ApidSequenceTester.hpp
// \brief  hpp file for ApidSequenceTester component implementation class
// ======================================================================

#ifndef Ref_ApidSequenceTester_HPP
#define Ref_ApidSequenceTester_HPP

#include "Ref/ApidSequenceTester/ApidSequenceTesterComponentAc.hpp"

namespace Ref {

class ApidSequenceTester final : public ApidSequenceTesterComponentBase {
    friend class ApidSequenceTesterTester;  //!< Friend class for testing

  public:
    // ----------------------------------------------------------------------
    // Component construction and destruction
    // ----------------------------------------------------------------------

    //! Construct ApidSequenceTester object
    explicit ApidSequenceTester(const char* const compName  //!< The component name
    );

    //! Destroy ApidSequenceTester object
    ~ApidSequenceTester() = default;

    ApidSequenceTester(const ApidSequenceTester&) = delete;
    ApidSequenceTester& operator=(const ApidSequenceTester&) = delete;
    ApidSequenceTester(ApidSequenceTester&&) = delete;
    ApidSequenceTester& operator=(ApidSequenceTester&&) = delete;

  private:
    // ----------------------------------------------------------------------
    // Handler implementations for commands
    // ----------------------------------------------------------------------

    //! Handler implementation for command VALIDATE
    void VALIDATE_cmdHandler(FwOpcodeType opCode,       //!< The opcode
                             U32 cmdSeq,                //!< The command sequence number
                             const ComCfg::Apid& apid,  //!< APID the counts are validated for
                             U16 first,                 //!< First count sent, all 16 bits
                             U16 length                 //!< Number of counts sent, 1 or more
                             ) override;

    //! Handler implementation for command VALIDATE_STEP
    void VALIDATE_STEP_cmdHandler(FwOpcodeType opCode,       //!< The opcode
                                  U32 cmdSeq,                //!< The command sequence number
                                  const ComCfg::Apid& apid,  //!< APID the counts are validated for
                                  U16 first,                 //!< First count sent, all 16 bits
                                  U16 step,                  //!< Added to the count after each call, modulo 65536
                                  U16 length                 //!< Number of counts sent, 1 or more
                                  ) override;

    //! Handler implementation for command REQUEST
    void REQUEST_cmdHandler(FwOpcodeType opCode,       //!< The opcode
                            U32 cmdSeq,                //!< The command sequence number
                            const ComCfg::Apid& apid,  //!< APID the counts are requested for
                            U16 length                 //!< Number of counts requested, 1 or more
                            ) override;

  private:
    // ----------------------------------------------------------------------
    // Helper functions
    // ----------------------------------------------------------------------

    //! Send `length` counts first, first + step, ... to the validation port, report, and answer the command
    void validate(FwOpcodeType opCode,       //!< The opcode
                  U32 cmdSeq,                //!< The command sequence number
                  const ComCfg::Apid& apid,  //!< APID the counts are validated for
                  U16 first,                 //!< First count sent
                  U16 step,                  //!< Added to the count after each call, modulo 65536
                  U16 length                 //!< Number of counts sent
    );
};

}  // namespace Ref

#endif

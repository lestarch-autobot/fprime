// ======================================================================
// \title  ApidSequenceGenerator.hpp
// \brief  hpp file for ApidSequenceGenerator component implementation class
// ======================================================================

#ifndef Svc_Ccsds_ApidSequenceGenerator_HPP
#define Svc_Ccsds_ApidSequenceGenerator_HPP

#include "Fw/DataStructures/ArrayMap.hpp"
#include "Svc/Ccsds/ApidSequenceGenerator/ApidSequenceGeneratorComponentAc.hpp"

namespace Svc {

namespace Ccsds {

class ApidSequenceGenerator final : public ApidSequenceGeneratorComponentBase {
    friend class ApidSequenceGeneratorTester;  //!< Friend class for testing

  public:
    //! Number of APIDs that can hold a count: one per ComCfg.Apid member
    static constexpr FwSizeType MAX_APIDS = ComCfg::Apid::NUM_CONSTANTS;

    // ----------------------------------------------------------------------
    // Component construction and destruction
    // ----------------------------------------------------------------------

    //! Construct ApidSequenceGenerator object
    explicit ApidSequenceGenerator(const char* const compName  //!< The component name
    );

    //! Destroy ApidSequenceGenerator object
    ~ApidSequenceGenerator() = default;

    ApidSequenceGenerator(const ApidSequenceGenerator&) = delete;
    ApidSequenceGenerator& operator=(const ApidSequenceGenerator&) = delete;
    ApidSequenceGenerator(ApidSequenceGenerator&&) = delete;
    ApidSequenceGenerator& operator=(ApidSequenceGenerator&&) = delete;

  private:
    // ----------------------------------------------------------------------
    // Handler implementations for typed input ports
    // ----------------------------------------------------------------------

    //! Handler implementation for getApidSeqCountIn
    //! \return the count issued for the APID, 0 to 16383
    U16 getApidSeqCountIn_handler(FwIndexType portNum,       //!< The port number
                                  const ComCfg::Apid& apid,  //!< APID the count is requested for
                                  U16 sequenceCount          //!< Unused
                                  ) override;

  private:
    // ----------------------------------------------------------------------
    // Member variables
    // ----------------------------------------------------------------------

    //! Next count to issue per APID; an APID with no entry is issued 0
    Fw::ArrayMap<ComCfg::Apid::T, U16, MAX_APIDS> m_nextCounts;
};

}  // namespace Ccsds

}  // namespace Svc

#endif

// ======================================================================
// \title  SeqQueryReporter.hpp
// \brief  Test component reporting the upcoming rows of a sequence scheduler, read through its query port
// ======================================================================

#ifndef Ref_SeqQueryReporter_HPP
#define Ref_SeqQueryReporter_HPP

#include "Ref/SeqQueryReporter/SeqQueryReporterComponentAc.hpp"

namespace Ref {

class SeqQueryReporter final : public SeqQueryReporterComponentBase {
  public:
    //! Construct SeqQueryReporter object
    explicit SeqQueryReporter(const char* const compName  //!< The component name
    );

    //! Destroy SeqQueryReporter object
    ~SeqQueryReporter();

  private:
    //! Handler implementation for command QUERY_UPCOMING: the loop ends at the first invalid reply, so it is
    //! bounded by the rows of the attached scheduler's table as well as by count
    void QUERY_UPCOMING_cmdHandler(FwOpcodeType opCode,  //!< The opcode
                                   U32 cmdSeq,           //!< The command sequence number
                                   FwSizeType count      //!< Number of positions to query
                                   ) override;
};

}  // namespace Ref

#endif

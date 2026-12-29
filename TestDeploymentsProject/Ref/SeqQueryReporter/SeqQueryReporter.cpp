// ======================================================================
// \title  SeqQueryReporter.cpp
// \brief  Test component reporting the upcoming rows of a sequence scheduler, read through its query port
// ======================================================================

#include "Ref/SeqQueryReporter/SeqQueryReporter.hpp"

#include "Fw/Types/FileNameString.hpp"

namespace Ref {

SeqQueryReporter::SeqQueryReporter(const char* const compName) : SeqQueryReporterComponentBase(compName) {}

SeqQueryReporter::~SeqQueryReporter() {}

void SeqQueryReporter::QUERY_UPCOMING_cmdHandler(FwOpcodeType opCode, U32 cmdSeq, FwSizeType count) {
    FwSizeType found = 0;
    bool valid = true;
    while (valid && (found < count)) {
        Fw::Time timeDue;
        Fw::FileNameString fileName;
        valid = this->queryOut_out(0, found, timeDue, fileName);
        if (valid) {
            this->log_ACTIVITY_HI_UpcomingRow(found, timeDue.asTimeValue(), fileName);
            found++;
        }
    }
    this->log_ACTIVITY_HI_QueryDone(found, count);
    this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
}

}  // namespace Ref

// ======================================================================
// \title  SeqQueryReporterTester.cpp
// \brief  Test harness of the SeqQueryReporter test component
// ======================================================================

#include "SeqQueryReporterTester.hpp"

namespace Ref {

SeqQueryReporterTester::SeqQueryReporterTester()
    : SeqQueryReporterGTestBase("SeqQueryReporterTester", MAX_HISTORY_SIZE),
      component("SeqQueryReporter"),
      m_upcoming(0),
      m_queries(0),
      m_inOrder(true) {
    this->initComponents();
    this->connectPorts();
}

SeqQueryReporterTester::~SeqQueryReporterTester() {}

Fw::Time SeqQueryReporterTester::timeOf(FwSizeType i) {
    return Fw::Time(TimeBase::TB_SC_TIME, 3, 1000 + static_cast<U32>(i), 7 * static_cast<U32>(i));
}

Fw::FileNameString SeqQueryReporterTester::fileOf(FwSizeType i) {
    Fw::FileNameString name;
    name.format("seq%u.bin", static_cast<unsigned>(i));
    return name;
}

bool SeqQueryReporterTester::from_queryOut_handler(FwIndexType portNum,
                                                   FwSizeType i,
                                                   Fw::Time& timeDue,
                                                   Fw::StringBase& fileName) {
    this->m_inOrder = this->m_inOrder && (i == this->m_queries);
    this->m_queries++;
    if (i >= this->m_upcoming) {
        return false;
    }
    timeDue = timeOf(i);
    fileName = fileOf(i);
    return true;
}

void SeqQueryReporterTester::query(FwSizeType count, FwSizeType upcoming) {
    const FwSizeType found = (count < upcoming) ? count : upcoming;
    const FwSizeType history = MAX_HISTORY_SIZE;
    ASSERT_LE(found + 1, history);
    this->m_upcoming = upcoming;
    this->m_queries = 0;
    this->m_inOrder = true;
    this->clearHistory();
    const U32 cmdSeq = 17;
    this->sendCmd_QUERY_UPCOMING(0, cmdSeq, count);

    // One query per valid reply, and one more only when the count asked for exceeds the upcoming rows
    ASSERT_EQ(this->m_queries, (count > upcoming) ? upcoming + 1 : count);
    ASSERT_TRUE(this->m_inOrder);
    ASSERT_EVENTS_SIZE(static_cast<U32>(found) + 1);
    ASSERT_EVENTS_UpcomingRow_SIZE(static_cast<U32>(found));
    for (U32 i = 0; i < found; i++) {
        ASSERT_EVENTS_UpcomingRow(i, i, timeOf(i).asTimeValue(), fileOf(i).toChar());
    }
    ASSERT_EVENTS_QueryDone_SIZE(1);
    ASSERT_EVENTS_QueryDone(0, found, count);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, SeqQueryReporter::OPCODE_QUERY_UPCOMING, cmdSeq, Fw::CmdResponse::OK);
}

}  // namespace Ref

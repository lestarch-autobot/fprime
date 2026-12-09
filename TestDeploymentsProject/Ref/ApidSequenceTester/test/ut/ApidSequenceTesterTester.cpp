// ======================================================================
// \title  ApidSequenceTesterTester.cpp
// \brief  cpp file for ApidSequenceTester component test harness implementation class
// ======================================================================

#include "ApidSequenceTesterTester.hpp"

namespace Ref {

// ----------------------------------------------------------------------
// Construction and destruction
// ----------------------------------------------------------------------

ApidSequenceTesterTester::ApidSequenceTesterTester()
    : ApidSequenceTesterGTestBase("ApidSequenceTesterTester", ApidSequenceTesterTester::MAX_HISTORY_SIZE),
      component("ApidSequenceTester"),
      m_answers{},
      m_answerSize(0),
      m_answerNext(0) {
    this->initComponents();
    this->connectPorts();
}

ApidSequenceTesterTester::~ApidSequenceTesterTester() {}

// ----------------------------------------------------------------------
// Tests
// ----------------------------------------------------------------------

void ApidSequenceTesterTester::testValidateSequence() {
    this->sendCmd_VALIDATE(0, 7, ComCfg::Apid::FW_PACKET_HAND, 100, 3);
    ASSERT_from_validateOut_SIZE(3);
    ASSERT_from_validateOut(0, ComCfg::Apid::FW_PACKET_HAND, 100);
    ASSERT_from_validateOut(1, ComCfg::Apid::FW_PACKET_HAND, 101);
    ASSERT_from_validateOut(2, ComCfg::Apid::FW_PACKET_HAND, 102);
    ASSERT_from_requestOut_SIZE(0);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_ValidateDone(0, ComCfg::Apid::FW_PACKET_HAND, 100, 3, 102);
    this->checkResponse(ApidSequenceTester::OPCODE_VALIDATE, Fw::CmdResponse::OK);
}

void ApidSequenceTesterTester::testValidateRawWrap() {
    // Counts are sent with all 16 bits and wrap at 65536, not at 16384
    this->sendCmd_VALIDATE(0, 7, ComCfg::Apid::FW_PACKET_DP, 65535, 2);
    ASSERT_from_validateOut_SIZE(2);
    ASSERT_from_validateOut(0, ComCfg::Apid::FW_PACKET_DP, 65535);
    ASSERT_from_validateOut(1, ComCfg::Apid::FW_PACKET_DP, 0);
    ASSERT_EVENTS_ValidateDone(0, ComCfg::Apid::FW_PACKET_DP, 65535, 2, 0);
    this->clearHistory();
    // The event carries what the port returned for the last call, not the count sent
    this->sendCmd_VALIDATE(0, 8, ComCfg::Apid::FW_PACKET_DP, 32769, 1);
    ASSERT_from_validateOut(0, ComCfg::Apid::FW_PACKET_DP, 32769);
    ASSERT_EVENTS_ValidateDone(0, ComCfg::Apid::FW_PACKET_DP, 32769, 1, 1);
}

void ApidSequenceTesterTester::testValidateStep() {
    this->sendCmd_VALIDATE_STEP(0, 7, ComCfg::Apid::FW_PACKET_IDLE, 10, 10, 7);
    ASSERT_from_validateOut_SIZE(7);
    for (U32 i = 0; i < 7; i++) {
        ASSERT_from_validateOut(i, ComCfg::Apid::FW_PACKET_IDLE, static_cast<U16>(10 + 10 * i));
    }
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_ValidateDone(0, ComCfg::Apid::FW_PACKET_IDLE, 10, 7, 70);
    this->checkResponse(ApidSequenceTester::OPCODE_VALIDATE_STEP, Fw::CmdResponse::OK);
    this->clearHistory();
    // A step of 0 repeats the count; the sum wraps at 65536
    this->sendCmd_VALIDATE_STEP(0, 8, ComCfg::Apid::FW_PACKET_IDLE, 5, 0, 2);
    ASSERT_from_validateOut(0, ComCfg::Apid::FW_PACKET_IDLE, 5);
    ASSERT_from_validateOut(1, ComCfg::Apid::FW_PACKET_IDLE, 5);
    this->clearHistory();
    this->sendCmd_VALIDATE_STEP(0, 9, ComCfg::Apid::FW_PACKET_IDLE, 40000, 30000, 2);
    ASSERT_from_validateOut(1, ComCfg::Apid::FW_PACKET_IDLE, 4464);
}

void ApidSequenceTesterTester::testValidateZeroLength() {
    this->sendCmd_VALIDATE(0, 7, ComCfg::Apid::FW_PACKET_HAND, 100, 0);
    ASSERT_from_validateOut_SIZE(0);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_LengthInvalid_SIZE(1);
    ASSERT_EVENTS_LengthInvalid(0, ApidSequenceTester::OPCODE_VALIDATE);
    this->checkResponse(ApidSequenceTester::OPCODE_VALIDATE, Fw::CmdResponse::VALIDATION_ERROR);
    this->clearHistory();
    this->sendCmd_VALIDATE_STEP(0, 8, ComCfg::Apid::FW_PACKET_HAND, 100, 2, 0);
    ASSERT_from_validateOut_SIZE(0);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_LengthInvalid_SIZE(1);
    ASSERT_EVENTS_LengthInvalid(0, ApidSequenceTester::OPCODE_VALIDATE_STEP);
    this->checkResponse(ApidSequenceTester::OPCODE_VALIDATE_STEP, Fw::CmdResponse::VALIDATION_ERROR);
}

void ApidSequenceTesterTester::testRequestConsecutive() {
    const U16 answers[] = {5, 6, 7};
    this->setAnswers(answers, 3);
    this->sendCmd_REQUEST(0, 7, ComCfg::Apid::FW_PACKET_PARAM, 3);
    ASSERT_from_requestOut_SIZE(3);
    ASSERT_from_requestOut(2, ComCfg::Apid::FW_PACKET_PARAM, 0);
    ASSERT_from_validateOut_SIZE(0);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_RequestDone(0, ComCfg::Apid::FW_PACKET_PARAM, 3, 5, 7, 0);
    this->checkResponse(ApidSequenceTester::OPCODE_REQUEST, Fw::CmdResponse::OK);
    this->clearHistory();
    // One count: first and last are that count
    const U16 single[] = {9};
    this->setAnswers(single, 1);
    this->sendCmd_REQUEST(0, 8, ComCfg::Apid::FW_PACKET_PARAM, 1);
    ASSERT_EVENTS_RequestDone(0, ComCfg::Apid::FW_PACKET_PARAM, 1, 9, 9, 0);
}

void ApidSequenceTesterTester::testRequestWrap() {
    // 16383 is followed by 0: no break
    const U16 answers[] = {16383, 0, 1};
    this->setAnswers(answers, 3);
    this->sendCmd_REQUEST(0, 7, ComCfg::Apid::FW_PACKET_IDLE, 3);
    ASSERT_EVENTS_RequestDone(0, ComCfg::Apid::FW_PACKET_IDLE, 3, 16383, 1, 0);
}

void ApidSequenceTesterTester::testRequestBreaks() {
    // A skip (2 to 4), a repeat (4, 4), a count above the 14-bit range (16384 after 16383) and a wrap
    // taken at 65536 instead of 16384 (0 after 16384) are each one break
    const U16 answers[] = {2, 4, 4, 16383, 16384, 0};
    this->setAnswers(answers, 6);
    this->sendCmd_REQUEST(0, 7, ComCfg::Apid::FW_PACKET_IDLE, 6);
    ASSERT_EVENTS_RequestDone(0, ComCfg::Apid::FW_PACKET_IDLE, 6, 2, 0, 5);
}

void ApidSequenceTesterTester::testRequestZeroLength() {
    this->sendCmd_REQUEST(0, 7, ComCfg::Apid::FW_PACKET_PARAM, 0);
    ASSERT_from_requestOut_SIZE(0);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_LengthInvalid_SIZE(1);
    ASSERT_EVENTS_LengthInvalid(0, ApidSequenceTester::OPCODE_REQUEST);
    this->checkResponse(ApidSequenceTester::OPCODE_REQUEST, Fw::CmdResponse::VALIDATION_ERROR);
}

// ----------------------------------------------------------------------
// Handlers for typed from ports
// ----------------------------------------------------------------------

U16 ApidSequenceTesterTester::from_validateOut_handler(FwIndexType portNum,
                                                       const ComCfg::Apid& apid,
                                                       U16 sequenceCount) {
    this->pushFromPortEntry_validateOut(apid, sequenceCount);
    return static_cast<U16>(sequenceCount % 16384);
}

U16 ApidSequenceTesterTester::from_requestOut_handler(FwIndexType portNum,
                                                      const ComCfg::Apid& apid,
                                                      U16 sequenceCount) {
    this->pushFromPortEntry_requestOut(apid, sequenceCount);
    FW_ASSERT(this->m_answerNext < this->m_answerSize, static_cast<FwAssertArgType>(this->m_answerNext));
    return this->m_answers[this->m_answerNext++];
}

// ----------------------------------------------------------------------
// Helper functions
// ----------------------------------------------------------------------

void ApidSequenceTesterTester::setAnswers(const U16* answers, FwSizeType size) {
    FW_ASSERT(size <= MAX_ANSWERS, static_cast<FwAssertArgType>(size));
    for (FwSizeType i = 0; i < size; i++) {
        this->m_answers[i] = answers[i];
    }
    this->m_answerSize = size;
    this->m_answerNext = 0;
}

void ApidSequenceTesterTester::checkResponse(FwOpcodeType opCode, Fw::CmdResponse response) {
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, opCode, this->cmdResponseHistory->at(0).cmdSeq, response);
}

}  // namespace Ref

// ======================================================================
// \title  FpySequencerRulesTester.cpp
// \brief  Black-box, rules-based tests for FpySequencer
//
// The component is driven only through its commands and ports, with
// sequence files that the test writes, and observed only through its
// events, telemetry, command responses, port calls and the stack file
// that the DUMP_STACK_TO_FILE command writes.
//
// Expected behavior comes from a shadow model: where the sequencer is
// (idle, validated, paused, waiting for a command), and a second stack
// machine that runs each program the test writes.
// ======================================================================

#include <gtest/gtest.h>
#include <unistd.h>
#include <cmath>
#include <cstring>
#include <limits>
#include <vector>

#include "FpySequencerGTestBase.hpp"
#include "Fw/Com/ComPacket.hpp"
#include "Fw/Test/UnitTest.hpp"
#include "Fw/Types/MallocAllocator.hpp"
#include "Os/File.hpp"
#include "Os/FileSystem.hpp"
#include "STest/Pick/Pick.hpp"
#include "STest/Random/Random.hpp"
#include "STest/Scenario/BoundedScenario.hpp"
#include "STest/Scenario/RandomScenario.hpp"
#include "Svc/FpySequencer/FpySequencer.hpp"
#include "TestUtils/RuleBasedTesting.hpp"
#include "Utils/Hash/Hash.hpp"

namespace Svc {

namespace {

constexpr FwSizeType RULES_QUEUE_DEPTH = 10;
constexpr FwEnumStoreType RULES_INSTANCE = 0;
constexpr FwSizeType RULES_MAX_HISTORY = 100;
constexpr FwEnumStoreType RULES_ALLOCATOR_ID = 3;
constexpr FwSizeType RULES_SEQUENCE_BYTES = 16 * 1024;
constexpr U32 RULES_MAX_DISPATCH = 100000;

const char* const SEQUENCE_FILE = "FpySequencerRules_seq.bin";
const char* const STACK_FILE = "FpySequencerRules_stack.bin";
const char* const MISSING_FILE = "FpySequencerRules_missing.bin";

//! What the test makes wrong in a sequence file
enum Damage : U32 {
    DAMAGE_NONE,    //!< Nothing
    DAMAGE_COUNT,   //!< The header has one statement more than the file
    DAMAGE_CRC,     //!< The footer has another checksum
    DAMAGE_SCHEMA,  //!< The header has another version of the format
    DAMAGE_SHORT,   //!< The file has one byte less
    DAMAGE_EXTRA,   //!< The file has one byte more
    DAMAGE_OPCODE   //!< The first statement has a directive that is not one
};

//! The opcodes of the commands, as the model of the component gives them
enum CommandOpcode : FwOpcodeType {
    OPCODE_RUN = 0,
    OPCODE_RUN_ARGS = 1,
    OPCODE_VALIDATE = 2,
    OPCODE_VALIDATE_ARGS = 3,
    OPCODE_RUN_VALIDATED = 4,
    OPCODE_CANCEL = 5,
    OPCODE_SET_BREAKPOINT = 6,
    OPCODE_BREAK = 7,
    OPCODE_CONTINUE = 8,
    OPCODE_CLEAR_BREAKPOINT = 9,
    OPCODE_STEP = 10,
    OPCODE_DUMP_STACK_TO_FILE = 11
};

//! An operation on the stack, and the operands it takes
//! b: a byte, q: 64 bits of integer, d: any double, e: a finite double,
//! n: a finite double that is not zero, p: a finite double above zero,
//! f: a finite float, 1, 2, 4: an integer of that many bytes
struct StackOp {
    Fpy::DirectiveId::T id;
    const char* operands;
};

const StackOp STACK_OPS[] = {
    {Fpy::DirectiveId::OR, "bb"},         {Fpy::DirectiveId::AND, "bb"},         {Fpy::DirectiveId::IEQ, "qq"},
    {Fpy::DirectiveId::INE, "qq"},        {Fpy::DirectiveId::ULT, "qq"},         {Fpy::DirectiveId::ULE, "qq"},
    {Fpy::DirectiveId::UGT, "qq"},        {Fpy::DirectiveId::UGE, "qq"},         {Fpy::DirectiveId::SLT, "qq"},
    {Fpy::DirectiveId::SLE, "qq"},        {Fpy::DirectiveId::SGT, "qq"},         {Fpy::DirectiveId::SGE, "qq"},
    {Fpy::DirectiveId::FEQ, "dd"},        {Fpy::DirectiveId::FNE, "dd"},         {Fpy::DirectiveId::FLT, "dd"},
    {Fpy::DirectiveId::FLE, "dd"},        {Fpy::DirectiveId::FGT, "dd"},         {Fpy::DirectiveId::FGE, "dd"},
    {Fpy::DirectiveId::NOT, "b"},         {Fpy::DirectiveId::FPTOSI, "d"},       {Fpy::DirectiveId::FPTOUI, "d"},
    {Fpy::DirectiveId::SITOFP, "q"},      {Fpy::DirectiveId::UITOFP, "q"},       {Fpy::DirectiveId::ADD, "qq"},
    {Fpy::DirectiveId::SUB, "qq"},        {Fpy::DirectiveId::MUL, "qq"},         {Fpy::DirectiveId::UDIV, "qq"},
    {Fpy::DirectiveId::SDIV, "qq"},       {Fpy::DirectiveId::UMOD, "qq"},        {Fpy::DirectiveId::SMOD, "qq"},
    {Fpy::DirectiveId::FADD, "ee"},       {Fpy::DirectiveId::FSUB, "ee"},        {Fpy::DirectiveId::FMUL, "ee"},
    {Fpy::DirectiveId::FDIV, "en"},       {Fpy::DirectiveId::FPOW, "pe"},        {Fpy::DirectiveId::FLOG, "e"},
    {Fpy::DirectiveId::FMOD, "en"},       {Fpy::DirectiveId::FPEXT, "f"},        {Fpy::DirectiveId::FPTRUNC, "e"},
    {Fpy::DirectiveId::SIEXT_8_64, "1"},  {Fpy::DirectiveId::SIEXT_16_64, "2"},  {Fpy::DirectiveId::SIEXT_32_64, "4"},
    {Fpy::DirectiveId::ZIEXT_8_64, "1"},  {Fpy::DirectiveId::ZIEXT_16_64, "2"},  {Fpy::DirectiveId::ZIEXT_32_64, "4"},
    {Fpy::DirectiveId::ITRUNC_64_8, "q"}, {Fpy::DirectiveId::ITRUNC_64_16, "q"}, {Fpy::DirectiveId::ITRUNC_64_32, "q"},
    {Fpy::DirectiveId::FFLOOR, "e"},      {Fpy::DirectiveId::IABS, "q"},         {Fpy::DirectiveId::FABS, "e"},
};

//! The stack of the model: bytes, with the most significant byte of each value first
class ModelStack {
  public:
    std::vector<U8> bytes;

    void pushBytes(const U8* data, FwSizeType size) { this->bytes.insert(this->bytes.end(), data, data + size); }

    void pushInt(U64 value, U32 size) {
        for (U32 i = 0; i < size; i++) {
            this->bytes.push_back(static_cast<U8>(value >> (8 * (size - 1 - i))));
        }
    }

    U64 popInt(U32 size) {
        U64 value = 0;
        const FwSizeType start = this->bytes.size() - size;
        for (U32 i = 0; i < size; i++) {
            value = (value << 8) | this->bytes[start + i];
        }
        this->bytes.resize(start);
        return value;
    }

    void pushBool(bool value) {
        this->pushInt(value ? static_cast<U64>(FW_SERIALIZE_TRUE_VALUE) : static_cast<U64>(FW_SERIALIZE_FALSE_VALUE),
                      1);
    }
    void pushU64(U64 value) { this->pushInt(value, 8); }
    void pushI64(I64 value) { this->pushInt(static_cast<U64>(value), 8); }
    void pushF64(F64 value) {
        U64 bits = 0;
        (void)memcpy(&bits, &value, sizeof(bits));
        this->pushInt(bits, 8);
    }
    void pushF32(F32 value) {
        U32 bits = 0;
        (void)memcpy(&bits, &value, sizeof(bits));
        this->pushInt(bits, 4);
    }
    U64 popU64() { return this->popInt(8); }
    I64 popI64() { return static_cast<I64>(this->popInt(8)); }
    F64 popF64() {
        const U64 bits = this->popInt(8);
        F64 value = 0.0;
        (void)memcpy(&value, &bits, sizeof(value));
        return value;
    }
    F32 popF32() {
        const U32 bits = static_cast<U32>(this->popInt(4));
        F32 value = 0.0F;
        (void)memcpy(&value, &bits, sizeof(value));
        return value;
    }
};

//! An integer wide enough for any sum, difference or product of two 64 bit integers
__extension__ typedef __int128 Wide;

//! Whether a value is in the range of the signed 64 bit integers
bool fitsI64(Wide value) {
    return (value >= std::numeric_limits<I64>::min()) && (value <= std::numeric_limits<I64>::max());
}

//! Apply an operation to the stack of the model, as the documents of the directives say
//! \return The error of the directive
Fpy::DirectiveErrorCode::T applyStackOp(Fpy::DirectiveId::T op, ModelStack& stack) {
    typedef Fpy::DirectiveErrorCode Error;
    // The bytes that the operation takes
    FwSizeType needed = 0;
    for (const StackOp& entry : STACK_OPS) {
        if (entry.id == op) {
            for (const char* operand = entry.operands; *operand != '\0'; operand++) {
                switch (*operand) {
                    case 'b':
                    case '1':
                        needed += 1;
                        break;
                    case '2':
                        needed += 2;
                        break;
                    case '4':
                    case 'f':
                        needed += 4;
                        break;
                    default:
                        needed += 8;
                        break;
                }
            }
        }
    }
    if (stack.bytes.size() < needed) {
        return Error::STACK_UNDERFLOW;
    }
    switch (op) {
        case Fpy::DirectiveId::OR:
        case Fpy::DirectiveId::AND: {
            const U8 rhs = static_cast<U8>(stack.popInt(1));
            const U8 lhs = static_cast<U8>(stack.popInt(1));
            stack.pushInt((op == Fpy::DirectiveId::OR) ? (lhs | rhs) : (lhs & rhs), 1);
            break;
        }
        case Fpy::DirectiveId::NOT:
            stack.pushBool(stack.popInt(1) == 0);
            break;
        case Fpy::DirectiveId::IEQ:
        case Fpy::DirectiveId::INE:
        case Fpy::DirectiveId::ULT:
        case Fpy::DirectiveId::ULE:
        case Fpy::DirectiveId::UGT:
        case Fpy::DirectiveId::UGE: {
            const U64 rhs = stack.popU64();
            const U64 lhs = stack.popU64();
            stack.pushBool((op == Fpy::DirectiveId::IEQ)   ? (lhs == rhs)
                           : (op == Fpy::DirectiveId::INE) ? (lhs != rhs)
                           : (op == Fpy::DirectiveId::ULT) ? (lhs < rhs)
                           : (op == Fpy::DirectiveId::ULE) ? (lhs <= rhs)
                           : (op == Fpy::DirectiveId::UGT) ? (lhs > rhs)
                                                           : (lhs >= rhs));
            break;
        }
        case Fpy::DirectiveId::SLT:
        case Fpy::DirectiveId::SLE:
        case Fpy::DirectiveId::SGT:
        case Fpy::DirectiveId::SGE: {
            const I64 rhs = stack.popI64();
            const I64 lhs = stack.popI64();
            stack.pushBool((op == Fpy::DirectiveId::SLT)   ? (lhs < rhs)
                           : (op == Fpy::DirectiveId::SLE) ? (lhs <= rhs)
                           : (op == Fpy::DirectiveId::SGT) ? (lhs > rhs)
                                                           : (lhs >= rhs));
            break;
        }
        case Fpy::DirectiveId::FEQ:
        case Fpy::DirectiveId::FNE:
        case Fpy::DirectiveId::FLT:
        case Fpy::DirectiveId::FLE:
        case Fpy::DirectiveId::FGT:
        case Fpy::DirectiveId::FGE: {
            const F64 rhs = stack.popF64();
            const F64 lhs = stack.popF64();
            // A comparison with a value that is not a number is false, but for "not equal"
            const bool ordered = !std::isnan(lhs) && !std::isnan(rhs);
            stack.pushBool((op == Fpy::DirectiveId::FNE)   ? (!ordered || (lhs < rhs) || (lhs > rhs))
                           : (op == Fpy::DirectiveId::FEQ) ? (ordered && !(lhs < rhs) && !(lhs > rhs))
                           : (op == Fpy::DirectiveId::FLT) ? (ordered && (lhs < rhs))
                           : (op == Fpy::DirectiveId::FLE) ? (ordered && !(lhs > rhs))
                           : (op == Fpy::DirectiveId::FGT) ? (ordered && (lhs > rhs))
                                                           : (ordered && !(lhs < rhs)));
            break;
        }
        case Fpy::DirectiveId::FPTOSI: {
            const F64 value = stack.popF64();
            // Not a number gives zero. A value out of range gives the nearest integer.
            I64 result = 0;
            if (std::isnan(value)) {
                result = 0;
            } else if (value >= 9223372036854775808.0) {
                result = std::numeric_limits<I64>::max();
            } else if (value < -9223372036854775808.0) {
                result = std::numeric_limits<I64>::min();
            } else {
                result = static_cast<I64>(std::trunc(value));
            }
            stack.pushI64(result);
            break;
        }
        case Fpy::DirectiveId::FPTOUI: {
            const F64 value = stack.popF64();
            U64 result = 0;
            if (std::isnan(value) || (value < 0.0)) {
                result = 0;
            } else if (value >= 18446744073709551616.0) {
                result = std::numeric_limits<U64>::max();
            } else {
                result = static_cast<U64>(std::trunc(value));
            }
            stack.pushU64(result);
            break;
        }
        case Fpy::DirectiveId::SITOFP:
            stack.pushF64(static_cast<F64>(stack.popI64()));
            break;
        case Fpy::DirectiveId::UITOFP:
            stack.pushF64(static_cast<F64>(stack.popU64()));
            break;
        case Fpy::DirectiveId::ADD:
        case Fpy::DirectiveId::SUB:
        case Fpy::DirectiveId::MUL: {
            const Wide rhs = stack.popI64();
            const Wide lhs = stack.popI64();
            const Wide result = (op == Fpy::DirectiveId::ADD)   ? (lhs + rhs)
                                : (op == Fpy::DirectiveId::SUB) ? (lhs - rhs)
                                                                : (lhs * rhs);
            if (!fitsI64(result)) {
                return (result > 0) ? Error::ARITHMETIC_OVERFLOW : Error::ARITHMETIC_UNDERFLOW;
            }
            stack.pushI64(static_cast<I64>(result));
            break;
        }
        case Fpy::DirectiveId::UDIV:
        case Fpy::DirectiveId::UMOD: {
            const U64 rhs = stack.popU64();
            const U64 lhs = stack.popU64();
            if (rhs == 0) {
                return Error::DOMAIN_ERROR;
            }
            stack.pushU64((op == Fpy::DirectiveId::UDIV) ? (lhs / rhs) : (lhs % rhs));
            break;
        }
        case Fpy::DirectiveId::SDIV:
        case Fpy::DirectiveId::SMOD: {
            const Wide rhs = stack.popI64();
            const Wide lhs = stack.popI64();
            if (rhs == 0) {
                return Error::DOMAIN_ERROR;
            }
            // The quotient goes down to the integer below, and the remainder has the sign of the divisor
            Wide quotient = lhs / rhs;
            if (((lhs % rhs) != 0) && ((lhs < 0) != (rhs < 0))) {
                quotient -= 1;
            }
            const Wide remainder = lhs - quotient * rhs;
            if (op == Fpy::DirectiveId::SMOD) {
                stack.pushI64(static_cast<I64>(remainder));
            } else if (!fitsI64(quotient)) {
                return Error::ARITHMETIC_OVERFLOW;
            } else {
                stack.pushI64(static_cast<I64>(quotient));
            }
            break;
        }
        case Fpy::DirectiveId::FADD:
        case Fpy::DirectiveId::FSUB:
        case Fpy::DirectiveId::FMUL:
        case Fpy::DirectiveId::FDIV:
        case Fpy::DirectiveId::FPOW: {
            const F64 rhs = stack.popF64();
            const F64 lhs = stack.popF64();
            stack.pushF64((op == Fpy::DirectiveId::FADD)   ? (lhs + rhs)
                          : (op == Fpy::DirectiveId::FSUB) ? (lhs - rhs)
                          : (op == Fpy::DirectiveId::FMUL) ? (lhs * rhs)
                          : (op == Fpy::DirectiveId::FDIV) ? (lhs / rhs)
                                                           : std::pow(lhs, rhs));
            break;
        }
        case Fpy::DirectiveId::FLOG: {
            const F64 value = stack.popF64();
            if (value <= 0.0) {
                return Error::DOMAIN_ERROR;
            }
            stack.pushF64(std::log(value));
            break;
        }
        case Fpy::DirectiveId::FMOD: {
            const F64 rhs = stack.popF64();
            const F64 lhs = stack.popF64();
            // The remainder has the sign of the divisor
            F64 result = lhs - rhs * std::floor(lhs / rhs);
            const F64 exact = std::fmod(lhs, rhs);
            result =
                (exact == 0.0) ? std::copysign(0.0, rhs) : (((exact < 0.0) != (rhs < 0.0)) ? (exact + rhs) : exact);
            stack.pushF64(result);
            break;
        }
        case Fpy::DirectiveId::FPEXT:
            stack.pushF64(static_cast<F64>(stack.popF32()));
            break;
        case Fpy::DirectiveId::FPTRUNC:
            stack.pushF32(static_cast<F32>(stack.popF64()));
            break;
        case Fpy::DirectiveId::SIEXT_8_64:
            stack.pushI64(static_cast<I8>(stack.popInt(1)));
            break;
        case Fpy::DirectiveId::SIEXT_16_64:
            stack.pushI64(static_cast<I16>(stack.popInt(2)));
            break;
        case Fpy::DirectiveId::SIEXT_32_64:
            stack.pushI64(static_cast<I32>(stack.popInt(4)));
            break;
        case Fpy::DirectiveId::ZIEXT_8_64:
            stack.pushU64(stack.popInt(1));
            break;
        case Fpy::DirectiveId::ZIEXT_16_64:
            stack.pushU64(stack.popInt(2));
            break;
        case Fpy::DirectiveId::ZIEXT_32_64:
            stack.pushU64(stack.popInt(4));
            break;
        case Fpy::DirectiveId::ITRUNC_64_8:
            stack.pushInt(stack.popU64() & 0xFF, 1);
            break;
        case Fpy::DirectiveId::ITRUNC_64_16:
            stack.pushInt(stack.popU64() & 0xFFFF, 2);
            break;
        case Fpy::DirectiveId::ITRUNC_64_32:
            stack.pushInt(stack.popU64() & 0xFFFFFFFF, 4);
            break;
        case Fpy::DirectiveId::FFLOOR:
            stack.pushF64(std::floor(stack.popF64()));
            break;
        case Fpy::DirectiveId::IABS: {
            const I64 value = stack.popI64();
            if (value == std::numeric_limits<I64>::min()) {
                return Error::ARITHMETIC_OVERFLOW;
            }
            stack.pushI64((value < 0) ? -value : value);
            break;
        }
        case Fpy::DirectiveId::FABS:
            stack.pushF64(std::fabs(stack.popF64()));
            break;
        default:
            ADD_FAILURE() << "The model does not know operation " << op;
            break;
    }
    return Error::NO_ERROR;
}

}  // namespace

class FpySequencerRulesTester : public FpySequencerGTestBase {
  public:
    FpySequencerRulesTester() : FpySequencerGTestBase("Tester", RULES_MAX_HISTORY), component("FpySequencer") {
        this->init();
        this->component.init(RULES_QUEUE_DEPTH, RULES_INSTANCE);
        this->connect_to_cmdIn(0, this->component.get_cmdIn_InputPort(0));
        this->connect_to_checkTimers(0, this->component.get_checkTimers_InputPort(0));
        this->connect_to_cmdResponseIn(0, this->component.get_cmdResponseIn_InputPort(0));
        this->connect_to_pingIn(0, this->component.get_pingIn_InputPort(0));
        this->connect_to_seqCancelIn(0, this->component.get_seqCancelIn_InputPort(0));
        this->connect_to_seqRunIn(0, this->component.get_seqRunIn_InputPort(0));
        this->connect_to_tlmWrite(0, this->component.get_tlmWrite_InputPort(0));
        this->component.set_cmdRegOut_OutputPort(0, this->get_from_cmdRegOut(0));
        this->component.set_cmdResponseOut_OutputPort(0, this->get_from_cmdResponseOut(0));
        this->component.set_logOut_OutputPort(0, this->get_from_logOut(0));
        this->component.set_logTextOut_OutputPort(0, this->get_from_logTextOut(0));
        this->component.set_prmGet_OutputPort(0, this->get_from_prmGet(0));
        this->component.set_prmSet_OutputPort(0, this->get_from_prmSet(0));
        this->component.set_timeCaller_OutputPort(0, this->get_from_timeCaller(0));
        this->component.set_tlmOut_OutputPort(0, this->get_from_tlmOut(0));
        this->component.set_cmdOut_OutputPort(0, this->get_from_cmdOut(0));
        this->component.set_pingOut_OutputPort(0, this->get_from_pingOut(0));
        this->component.set_seqDoneOut_OutputPort(0, this->get_from_seqDoneOut(0));
        this->component.set_seqStartOut_OutputPort(0, this->get_from_seqStartOut(0));
        // The ports for the channels and the parameters of other components stay open:
        // a deployment may leave them open, and the directives that need them say so.
        this->component.allocateBuffer(RULES_ALLOCATOR_ID, this->m_allocator, RULES_SEQUENCE_BYTES);
        this->setTestTime(Fw::Time(TimeBase::TB_WORKSTATION_TIME, 100, 0));
        this->clearHistory();
    }

    ~FpySequencerRulesTester() {
        this->component.deallocateBuffer(this->m_allocator);
        this->component.deinit();
        (void)Os::FileSystem::removeFile(SEQUENCE_FILE);
        (void)Os::FileSystem::removeFile(STACK_FILE);
    }

    // ----------------------------------------------------------------------
    // Rules (group: Sequencer)
    // ----------------------------------------------------------------------

    //! Run a program of stack operations up to a breakpoint on its last statement
    FW_RBT_DEFINE_RULE(FpySequencerRulesTester, Sequencer, RunProgram);

    //! Write the stack of a paused sequence to a file
    FW_RBT_DEFINE_RULE(FpySequencerRulesTester, Sequencer, DumpStack);

    //! Let a paused sequence run to its end
    FW_RBT_DEFINE_RULE(FpySequencerRulesTester, Sequencer, Continue);

    //! Cancel a sequence, by command or by port
    FW_RBT_DEFINE_RULE(FpySequencerRulesTester, Sequencer, Cancel);

    //! Send a command that the state does not take
    FW_RBT_DEFINE_RULE(FpySequencerRulesTester, Sequencer, InvalidCommand);

    //! Ping the component
    FW_RBT_DEFINE_RULE(FpySequencerRulesTester, Sequencer, Ping);

  public:
    //! Apply the Sequencer rules in a random order
    void runRandomScenario(U32 steps) {
        Sequencer__RunProgram runProgram;
        Sequencer__DumpStack dumpStack;
        Sequencer__Continue continueRule;
        Sequencer__Cancel cancel;
        Sequencer__InvalidCommand invalidCommand;
        Sequencer__Ping ping;
        STest::Rule<FpySequencerRulesTester>* rules[] = {&runProgram, &runProgram,     &dumpStack, &continueRule,
                                                         &cancel,     &invalidCommand, &ping};
        STest::RandomScenario<FpySequencerRulesTester> random("Random Sequencer rules", rules,
                                                              FW_NUM_ARRAY_ELEMENTS(rules));
        STest::BoundedScenario<FpySequencerRulesTester> bounded("Bounded random Sequencer rules", random, steps);
        const U32 applied = bounded.run(*this);
        ASSERT_EQ(steps, applied);
    }

    // ----------------------------------------------------------------------
    // Tests with a fixed order
    // ----------------------------------------------------------------------

    //! Statements with arguments that are cut short, or that do not make sense
    void testDirectiveArguments() {
        const U8 fills[] = {0xFF, 0x00};
        U32 deserializeErrors = 0;
        U32 ended = 0;
        for (const U8 fill : fills) {
            for (U32 id = Fpy::DirectiveId::WAIT_REL; id <= Fpy::DirectiveId::FABS; id++) {
                if ((fill == 0x00) && (id == Fpy::DirectiveId::GOTO)) {
                    // A jump to the first statement never ends
                    continue;
                }
                for (U32 size = 0; size <= 20; size++) {
                    this->clearHistory();
                    this->m_statements.clear();
                    const std::vector<U8> args(size, fill);
                    this->addStatement(static_cast<Fpy::DirectiveId::T>(id), args.data(), size);
                    ASSERT_NO_FATAL_FAILURE(this->writeSequence());
                    this->sendCmd_RUN(RULES_INSTANCE, ++this->m_seq, Fw::CmdStringArg(SEQUENCE_FILE),
                                      BlockState::BLOCK);
                    ASSERT_NO_FATAL_FAILURE(this->drain());
                    ASSERT_from_seqStartOut_SIZE(1);
                    ASSERT_LE(this->eventHistory_DirectiveDeserializeError->size(), 1U);
                    if (this->eventHistory_DirectiveDeserializeError->size() == 1) {
                        // A statement that the sequencer cannot read fails the sequence
                        ASSERT_EQ(id, this->eventHistory_DirectiveDeserializeError->at(0).opcode);
                        ASSERT_EQ(0U, this->eventHistory_DirectiveDeserializeError->at(0).stmtIdx);
                        ASSERT_from_seqDoneOut_SIZE(1);
                        ASSERT_from_seqDoneOut(0, 0U, 0U, Fw::CmdResponse(Fw::CmdResponse::EXECUTION_ERROR));
                        ASSERT_NO_FATAL_FAILURE(
                            this->checkResponse(OPCODE_RUN, this->m_seq, Fw::CmdResponse::EXECUTION_ERROR));
                        deserializeErrors++;
                    }
                    if (this->fromPortHistory_seqDoneOut->size() == 0) {
                        // The statement waits: for a time, or for the response of a command
                        ASSERT_CMD_RESPONSE_SIZE(0);
                        this->invoke_to_seqCancelIn(0);
                        ASSERT_NO_FATAL_FAILURE(this->drain());
                        ASSERT_EVENTS_SequenceCancelled_SIZE(1);
                        ASSERT_NO_FATAL_FAILURE(
                            this->checkResponse(OPCODE_RUN, this->m_seq, Fw::CmdResponse::EXECUTION_ERROR));
                    } else {
                        ended++;
                    }
                    // The sequence has one end, and the sequencer takes the next sequence
                    ASSERT_from_seqDoneOut_SIZE(1);
                }
            }
        }
        ASSERT_GT(deserializeErrors, 0U);
        ASSERT_GT(ended, deserializeErrors);
    }

    //! Statements with a directive that the sequencer does not know
    void testUnknownDirectives() {
        // The other values that are not directives do not pass the read of the file
        const U8 ids[] = {Fpy::DirectiveId::INVALID};
        for (const U8 id : ids) {
            this->clearHistory();
            this->m_statements.clear();
            this->addStatement(Fpy::DirectiveId::NO_OP, nullptr, 0);
            this->addStatement(static_cast<Fpy::DirectiveId::T>(id), nullptr, 0);
            ASSERT_NO_FATAL_FAILURE(this->writeSequence());
            this->sendCmd_RUN(RULES_INSTANCE, ++this->m_seq, Fw::CmdStringArg(SEQUENCE_FILE), BlockState::BLOCK);
            ASSERT_NO_FATAL_FAILURE(this->drain());
            ASSERT_EVENTS_SIZE(1);
            ASSERT_EVENTS_UnknownSequencerDirective_SIZE(1);
            ASSERT_EVENTS_UnknownSequencerDirective(0, id, 1, SEQUENCE_FILE);
            ASSERT_from_seqDoneOut_SIZE(1);
            ASSERT_from_seqDoneOut(0, 0U, 0U, Fw::CmdResponse(Fw::CmdResponse::EXECUTION_ERROR));
            ASSERT_NO_FATAL_FAILURE(this->checkResponse(OPCODE_RUN, this->m_seq, Fw::CmdResponse::EXECUTION_ERROR));
        }
    }

    //! The telemetry of a paused sequence says what the next statement is
    void testDebugTelemetry() {
        const FwOpcodeType command = 0x1234;
        // Paused before a command
        this->m_statements.clear();
        this->addCommand(command);
        this->addStatement(Fpy::DirectiveId::NO_OP, nullptr, 0);
        ASSERT_NO_FATAL_FAILURE(this->writeSequence());
        this->sendCmd_SET_BREAKPOINT(RULES_INSTANCE, ++this->m_seq, 0, true);
        this->sendCmd_RUN(RULES_INSTANCE, ++this->m_seq, Fw::CmdStringArg(SEQUENCE_FILE), BlockState::NO_BLOCK);
        ASSERT_NO_FATAL_FAILURE(this->drain());
        ASSERT_EVENTS_SequencePaused_SIZE(1);
        this->clearHistory();
        this->invoke_to_tlmWrite(0, 0);
        ASSERT_NO_FATAL_FAILURE(this->drain());
        ASSERT_TLM_Debug_NextCmdOpcode_SIZE(1);
        ASSERT_TLM_Debug_NextCmdOpcode(0, command);
        ASSERT_TLM_Debug_NextStatementOpcode_SIZE(1);
        ASSERT_TLM_Debug_NextStatementOpcode(0, Fpy::DirectiveId::CONST_CMD);
        ASSERT_TLM_Debug_NextStatementReadSuccess_SIZE(1);
        ASSERT_TLM_Debug_NextStatementReadSuccess(0, true);
        ASSERT_TLM_BreakpointInUse_SIZE(1);
        this->invoke_to_seqCancelIn(0);
        ASSERT_NO_FATAL_FAILURE(this->drain());

        // Paused before a statement that the sequencer cannot read
        this->m_statements.clear();
        const U8 shortArgs[] = {0};
        this->addStatement(Fpy::DirectiveId::GOTO, shortArgs, sizeof(shortArgs));
        ASSERT_NO_FATAL_FAILURE(this->writeSequence());
        this->sendCmd_SET_BREAKPOINT(RULES_INSTANCE, ++this->m_seq, 0, true);
        this->sendCmd_RUN(RULES_INSTANCE, ++this->m_seq, Fw::CmdStringArg(SEQUENCE_FILE), BlockState::NO_BLOCK);
        ASSERT_NO_FATAL_FAILURE(this->drain());
        this->clearHistory();
        this->invoke_to_tlmWrite(0, 0);
        ASSERT_NO_FATAL_FAILURE(this->drain());
        ASSERT_TLM_Debug_NextCmdOpcode_SIZE(1);
        ASSERT_TLM_Debug_NextCmdOpcode(0, 0);
        ASSERT_TLM_Debug_NextStatementOpcode_SIZE(1);
        ASSERT_TLM_Debug_NextStatementOpcode(0, Fpy::DirectiveId::GOTO);
        ASSERT_TLM_Debug_NextStatementReadSuccess_SIZE(1);
        ASSERT_TLM_Debug_NextStatementReadSuccess(0, false);
        // The sequence fails when it goes on
        this->clearHistory();
        this->sendCmd_CONTINUE(RULES_INSTANCE, ++this->m_seq);
        ASSERT_NO_FATAL_FAILURE(this->drain());
        ASSERT_EVENTS_DirectiveDeserializeError_SIZE(1);
        ASSERT_from_seqDoneOut_SIZE(1);
        ASSERT_from_seqDoneOut(0, 0U, 0U, Fw::CmdResponse(Fw::CmdResponse::EXECUTION_ERROR));
    }

    //! Run a sequence of two commands, up to the first command
    //! \return The context of the command, to send with the response
    void runCommands(FwOpcodeType command, U32& context) {
        this->clearHistory();
        this->m_statements.clear();
        this->addCommand(command);
        this->addCommand(command + 1);
        ASSERT_NO_FATAL_FAILURE(this->writeSequence());
        this->sendCmd_RUN(RULES_INSTANCE, ++this->m_seq, Fw::CmdStringArg(SEQUENCE_FILE), BlockState::BLOCK);
        ASSERT_NO_FATAL_FAILURE(this->drain());
        ASSERT_NO_FATAL_FAILURE(this->checkCommand(command, context));
        ASSERT_from_seqDoneOut_SIZE(0);
        ASSERT_CMD_RESPONSE_SIZE(0);
        ASSERT_EVENTS_SIZE(0);
        this->clearHistory();
    }

    //! Check that the sequencer sent one command
    void checkCommand(FwOpcodeType command, U32& context) {
        ASSERT_from_cmdOut_SIZE(1);
        Fw::ComBuffer data = this->fromPortHistory_cmdOut->at(0).data;
        context = this->fromPortHistory_cmdOut->at(0).context;
        FwPacketDescriptorType descriptor = 0;
        FwOpcodeType opcode = 0;
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, data.deserializeTo(descriptor));
        ASSERT_EQ(Fw::ComPacketType::FW_PACKET_COMMAND, descriptor);
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, data.deserializeTo(opcode));
        ASSERT_EQ(command, opcode);
        ASSERT_EQ(0U, data.getDeserializeSizeLeft());
    }

    //! Check the ports after a file that the sequencer does not take
    void checkRejected() {
        // The sequencer says that a sequence starts before it reads the file, and that it is done
        // after: also for a command that only validates the file
        ASSERT_from_seqStartOut_SIZE(1);
        ASSERT_from_seqDoneOut_SIZE(1);
        ASSERT_from_seqDoneOut(0, 0U, 0U, Fw::CmdResponse(Fw::CmdResponse::EXECUTION_ERROR));
        ASSERT_from_cmdOut_SIZE(0);
    }

    //! Check that the sequence failed, with one event
    void checkFailed() {
        ASSERT_EVENTS_SIZE(1);
        ASSERT_from_seqDoneOut_SIZE(1);
        ASSERT_from_seqDoneOut(0, 0U, 0U, Fw::CmdResponse(Fw::CmdResponse::EXECUTION_ERROR));
        ASSERT_NO_FATAL_FAILURE(this->checkResponse(OPCODE_RUN, this->m_seq, Fw::CmdResponse::EXECUTION_ERROR));
        ASSERT_from_cmdOut_SIZE(0);
    }

    //! The responses of the commands of a sequence
    void testCommandResponses() {
        const FwOpcodeType command = 0x4321;
        U32 context = 0;
        // A response from another command fails the sequence
        ASSERT_NO_FATAL_FAILURE(this->runCommands(command, context));
        this->invoke_to_cmdResponseIn(0, command + 7, context, Fw::CmdResponse::OK);
        ASSERT_NO_FATAL_FAILURE(this->drain());
        ASSERT_EVENTS_WrongCmdResponseOpcode_SIZE(1);
        ASSERT_EVENTS_WrongCmdResponseOpcode(0, command + 7, Fw::CmdResponse::OK, command);
        ASSERT_NO_FATAL_FAILURE(this->checkFailed());

        // A response from another statement of the sequence fails the sequence
        ASSERT_NO_FATAL_FAILURE(this->runCommands(command, context));
        this->invoke_to_cmdResponseIn(0, command, context + 1, Fw::CmdResponse::OK);
        ASSERT_NO_FATAL_FAILURE(this->drain());
        ASSERT_EVENTS_WrongCmdResponseIndex_SIZE(1);
        ASSERT_EVENTS_WrongCmdResponseIndex(0, command, Fw::CmdResponse::OK, static_cast<U16>(context + 1),
                                            static_cast<U16>(context));
        ASSERT_NO_FATAL_FAILURE(this->checkFailed());

        // A response from an earlier sequence changes nothing
        ASSERT_NO_FATAL_FAILURE(this->runCommands(command, context));
        this->invoke_to_cmdResponseIn(0, command, context - 0x10000, Fw::CmdResponse::OK);
        ASSERT_NO_FATAL_FAILURE(this->drain());
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_CmdResponseFromOldSequence_SIZE(1);
        ASSERT_EVENTS_CmdResponseFromOldSequence(0, command, Fw::CmdResponse::OK, static_cast<U16>((context >> 16) - 1),
                                                 static_cast<U16>(context >> 16));
        ASSERT_from_seqDoneOut_SIZE(0);
        ASSERT_from_cmdOut_SIZE(0);
        ASSERT_CMD_RESPONSE_SIZE(0);
        // The response that the sequencer waits for sends the next command
        this->clearHistory();
        this->invoke_to_cmdResponseIn(0, command, context, Fw::CmdResponse::OK);
        ASSERT_NO_FATAL_FAILURE(this->drain());
        ASSERT_EVENTS_SIZE(0);
        U32 second = 0;
        ASSERT_NO_FATAL_FAILURE(this->checkCommand(command + 1, second));
        ASSERT_EQ(context + 1, second);
        // A command that fails does not fail the sequence: the sequence has the response on its stack
        this->clearHistory();
        this->invoke_to_cmdResponseIn(0, command + 1, second, Fw::CmdResponse::EXECUTION_ERROR);
        ASSERT_NO_FATAL_FAILURE(this->drain());
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_SequenceDone_SIZE(1);
        ASSERT_from_seqDoneOut_SIZE(1);
        ASSERT_from_seqDoneOut(0, 0U, 0U, Fw::CmdResponse(Fw::CmdResponse::OK));
        ASSERT_NO_FATAL_FAILURE(this->checkResponse(OPCODE_RUN, this->m_seq, Fw::CmdResponse::OK));

        // A response to a sequence that is paused fails the sequence
        this->sendCmd_SET_BREAKPOINT(RULES_INSTANCE, ++this->m_seq, 1, true);
        ASSERT_NO_FATAL_FAILURE(this->drain());
        ASSERT_NO_FATAL_FAILURE(this->runCommands(command, context));
        this->invoke_to_cmdResponseIn(0, command, context, Fw::CmdResponse::OK);
        ASSERT_NO_FATAL_FAILURE(this->drain());
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_SequencePaused_SIZE(1);
        this->clearHistory();
        this->invoke_to_cmdResponseIn(0, command, context, Fw::CmdResponse::OK);
        ASSERT_NO_FATAL_FAILURE(this->drain());
        ASSERT_EVENTS_CmdResponseWhileNotAwaiting_SIZE(1);
        ASSERT_EVENTS_CmdResponseWhileNotAwaiting(0, command, Fw::CmdResponse::OK);
        ASSERT_NO_FATAL_FAILURE(this->checkFailed());
    }

    //! Set the time that a statement may take
    void setTimeout(F32 seconds) {
        this->clearHistory();
        this->paramSet_STATEMENT_TIMEOUT_SECS(seconds, Fw::ParamValid::VALID);
        this->paramSend_STATEMENT_TIMEOUT_SECS(RULES_INSTANCE, ++this->m_seq);
        ASSERT_NO_FATAL_FAILURE(this->drain());
        ASSERT_CMD_RESPONSE_SIZE(1);
        ASSERT_TLM_PRM_STATEMENT_TIMEOUT_SECS_SIZE(1);
        ASSERT_TLM_PRM_STATEMENT_TIMEOUT_SECS(0, seconds);
    }

    //! Call the timer port, and run the component
    void checkTimers() {
        this->invoke_to_checkTimers(0, 0);
        ASSERT_NO_FATAL_FAILURE(this->drain());
    }

    //! The time that a statement may take
    void testTimeouts() {
        const FwOpcodeType command = 0x77;
        U32 context = 0;
        // The parameters have their defaults, and the telemetry says so
        this->component.loadParameters();
        ASSERT_TLM_PRM_STATEMENT_TIMEOUT_SECS_SIZE(1);
        ASSERT_TLM_PRM_SEQ_BASE_DIR_SIZE(1);
        ASSERT_NO_FATAL_FAILURE(this->setTimeout(2.0F));

        // The command has two seconds
        ASSERT_NO_FATAL_FAILURE(this->runCommands(command, context));
        ASSERT_NO_FATAL_FAILURE(this->checkTimers());
        // A clock that goes back is no timeout
        this->setTestTime(Fw::Time(TimeBase::TB_WORKSTATION_TIME, 99, 0));
        ASSERT_NO_FATAL_FAILURE(this->checkTimers());
        this->setTestTime(Fw::Time(TimeBase::TB_WORKSTATION_TIME, 101, 999999));
        ASSERT_NO_FATAL_FAILURE(this->checkTimers());
        ASSERT_EVENTS_SIZE(0);
        ASSERT_from_seqDoneOut_SIZE(0);
        this->setTestTime(Fw::Time(TimeBase::TB_WORKSTATION_TIME, 102, 0));
        ASSERT_NO_FATAL_FAILURE(this->checkTimers());
        ASSERT_EVENTS_CommandTimedOut_SIZE(1);
        ASSERT_EVENTS_CommandTimedOut(0, command, 0, SEQUENCE_FILE);
        ASSERT_NO_FATAL_FAILURE(this->checkFailed());

        // A clock with another base fails the sequence
        this->setTestTime(Fw::Time(TimeBase::TB_WORKSTATION_TIME, 100, 0));
        ASSERT_NO_FATAL_FAILURE(this->runCommands(command, context));
        this->setTestTime(Fw::Time(TimeBase::TB_PROC_TIME, 100, 0));
        ASSERT_NO_FATAL_FAILURE(this->checkTimers());
        ASSERT_EVENTS_MismatchedTimeBase_SIZE(1);
        ASSERT_NO_FATAL_FAILURE(this->checkFailed());

        // No timeout: the command has all the time
        this->setTestTime(Fw::Time(TimeBase::TB_WORKSTATION_TIME, 100, 0));
        ASSERT_NO_FATAL_FAILURE(this->setTimeout(0.0F));
        ASSERT_NO_FATAL_FAILURE(this->runCommands(command, context));
        this->setTestTime(Fw::Time(TimeBase::TB_WORKSTATION_TIME, 100000, 0));
        ASSERT_NO_FATAL_FAILURE(this->checkTimers());
        ASSERT_EVENTS_SIZE(0);
        ASSERT_from_seqDoneOut_SIZE(0);
        this->invoke_to_seqCancelIn(0);
        ASSERT_NO_FATAL_FAILURE(this->drain());
        ASSERT_EVENTS_SequenceCancelled_SIZE(1);

        // A sequence that waits for one second
        this->setTestTime(Fw::Time(TimeBase::TB_WORKSTATION_TIME, 100, 0));
        this->clearHistory();
        this->m_statements.clear();
        const U8 wait[] = {0, 0, 0, 1, 0, 0, 0, 0};
        this->addStatement(Fpy::DirectiveId::PUSH_VAL, wait, sizeof(wait));
        this->addStatement(Fpy::DirectiveId::WAIT_REL, nullptr, 0);
        ASSERT_NO_FATAL_FAILURE(this->writeSequence());
        this->sendCmd_RUN(RULES_INSTANCE, ++this->m_seq, Fw::CmdStringArg(SEQUENCE_FILE), BlockState::BLOCK);
        ASSERT_NO_FATAL_FAILURE(this->drain());
        this->setTestTime(Fw::Time(TimeBase::TB_WORKSTATION_TIME, 100, 999999));
        ASSERT_NO_FATAL_FAILURE(this->checkTimers());
        ASSERT_EVENTS_SIZE(0);
        ASSERT_from_seqDoneOut_SIZE(0);
        this->setTestTime(Fw::Time(TimeBase::TB_WORKSTATION_TIME, 101, 0));
        ASSERT_NO_FATAL_FAILURE(this->checkTimers());
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_SequenceDone_SIZE(1);
        ASSERT_NO_FATAL_FAILURE(this->checkResponse(OPCODE_RUN, this->m_seq, Fw::CmdResponse::OK));

        // A clock with another base fails a sequence that waits
        this->setTestTime(Fw::Time(TimeBase::TB_WORKSTATION_TIME, 100, 0));
        this->clearHistory();
        this->sendCmd_RUN(RULES_INSTANCE, ++this->m_seq, Fw::CmdStringArg(SEQUENCE_FILE), BlockState::BLOCK);
        ASSERT_NO_FATAL_FAILURE(this->drain());
        this->setTestTime(Fw::Time(TimeBase::TB_PROC_TIME, 100, 0));
        ASSERT_NO_FATAL_FAILURE(this->checkTimers());
        ASSERT_EVENTS_MismatchedTimeBase_SIZE(1);
        ASSERT_NO_FATAL_FAILURE(this->checkFailed());
    }

    //! A request for telemetry when the queue is full
    void testTelemetryWithFullQueue() {
        this->clearHistory();
        for (FwSizeType i = 0; i < RULES_QUEUE_DEPTH; i++) {
            this->sendCmd_CLEAR_BREAKPOINT(RULES_INSTANCE, ++this->m_seq);
        }
        // There is no room for the request: the component drops it
        this->invoke_to_tlmWrite(0, 0);
        ASSERT_NO_FATAL_FAILURE(this->drain());
        ASSERT_CMD_RESPONSE_SIZE(RULES_QUEUE_DEPTH);
        ASSERT_EVENTS_BreakpointCleared_SIZE(RULES_QUEUE_DEPTH);
        ASSERT_TLM_SIZE(0);
        // The next request has its telemetry
        this->sendCmd_SET_BREAKPOINT(RULES_INSTANCE, ++this->m_seq, 7, false);
        this->invoke_to_tlmWrite(0, 0);
        ASSERT_NO_FATAL_FAILURE(this->drain());
        ASSERT_TLM_BreakpointIndex_SIZE(1);
        ASSERT_TLM_BreakpointIndex(0, 7);
        ASSERT_TLM_BreakpointInUse_SIZE(1);
        ASSERT_TLM_BreakpointInUse(0, true);
    }

    //! Files that the sequencer cannot write
    void testStackFileErrors() {
        // Pause a sequence with a value on its stack
        this->m_statements.clear();
        const U8 value[] = {1, 2, 3, 4};
        this->addStatement(Fpy::DirectiveId::PUSH_VAL, value, sizeof(value));
        this->addStatement(Fpy::DirectiveId::NO_OP, nullptr, 0);
        ASSERT_NO_FATAL_FAILURE(this->writeSequence());
        this->sendCmd_SET_BREAKPOINT(RULES_INSTANCE, ++this->m_seq, 1, true);
        this->sendCmd_RUN(RULES_INSTANCE, ++this->m_seq, Fw::CmdStringArg(SEQUENCE_FILE), BlockState::NO_BLOCK);
        ASSERT_NO_FATAL_FAILURE(this->drain());
        ASSERT_EVENTS_SequencePaused_SIZE(1);
        // A device with no room, on the platforms that have one
        if (access("/dev/full", W_OK) == 0) {
            this->clearHistory();
            this->sendCmd_DUMP_STACK_TO_FILE(RULES_INSTANCE, ++this->m_seq, Fw::CmdStringArg("/dev/full"));
            ASSERT_NO_FATAL_FAILURE(this->drain());
            ASSERT_EVENTS_SIZE(1);
            ASSERT_EVENTS_FileWriteError_SIZE(1);
            ASSERT_NO_FATAL_FAILURE(
                this->checkResponse(OPCODE_DUMP_STACK_TO_FILE, this->m_seq, Fw::CmdResponse::EXECUTION_ERROR));
        }
        // A directory
        this->clearHistory();
        this->sendCmd_DUMP_STACK_TO_FILE(RULES_INSTANCE, ++this->m_seq, Fw::CmdStringArg("."));
        ASSERT_NO_FATAL_FAILURE(this->drain());
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_FileOpenError_SIZE(1);
        ASSERT_NO_FATAL_FAILURE(
            this->checkResponse(OPCODE_DUMP_STACK_TO_FILE, this->m_seq, Fw::CmdResponse::EXECUTION_ERROR));
        // The sequence is still paused
        this->clearHistory();
        this->sendCmd_CONTINUE(RULES_INSTANCE, ++this->m_seq);
        ASSERT_NO_FATAL_FAILURE(this->drain());
        ASSERT_EVENTS_SequenceDone_SIZE(1);
    }

    //! Sequence files that the sequencer cannot take
    void testSequenceFileErrors() {
        this->m_statements.clear();
        this->addStatement(Fpy::DirectiveId::NO_OP, nullptr, 0);
        // A file that is not there, and a directory
        const char* const paths[] = {MISSING_FILE, "."};
        for (const char* const path : paths) {
            this->clearHistory();
            this->sendCmd_RUN(RULES_INSTANCE, ++this->m_seq, Fw::CmdStringArg(path), BlockState::BLOCK);
            ASSERT_NO_FATAL_FAILURE(this->drain());
            ASSERT_EVENTS_SIZE(1);
            ASSERT_NO_FATAL_FAILURE(this->checkResponse(OPCODE_RUN, this->m_seq, Fw::CmdResponse::EXECUTION_ERROR));
            ASSERT_NO_FATAL_FAILURE(this->checkRejected());
        }
        // Files with something wrong in them
        for (U32 damage = DAMAGE_COUNT; damage <= DAMAGE_OPCODE; damage++) {
            this->clearHistory();
            ASSERT_NO_FATAL_FAILURE(this->writeSequence(damage));
            const bool validate = (damage % 2) == 0;
            if (validate) {
                this->sendCmd_VALIDATE(RULES_INSTANCE, ++this->m_seq, Fw::CmdStringArg(SEQUENCE_FILE));
            } else {
                this->sendCmd_RUN(RULES_INSTANCE, ++this->m_seq, Fw::CmdStringArg(SEQUENCE_FILE), BlockState::BLOCK);
            }
            ASSERT_NO_FATAL_FAILURE(this->drain());
            ASSERT_EVENTS_SIZE(1);
            switch (damage) {
                case DAMAGE_COUNT:
                case DAMAGE_OPCODE:
                    ASSERT_EVENTS_FileReadDeserializeError_SIZE(1);
                    break;
                case DAMAGE_CRC:
                    ASSERT_EVENTS_WrongCRC_SIZE(1);
                    break;
                case DAMAGE_SCHEMA:
                    ASSERT_EVENTS_WrongSchemaVersion_SIZE(1);
                    ASSERT_EVENTS_WrongSchemaVersion(0, Fpy::SCHEMA_VERSION, Fpy::SCHEMA_VERSION + 1);
                    break;
                case DAMAGE_SHORT:
                    ASSERT_EVENTS_EndOfFileError_SIZE(1);
                    break;
                case DAMAGE_EXTRA:
                    ASSERT_EVENTS_ExtraBytesInSequence_SIZE(1);
                    ASSERT_EVENTS_ExtraBytesInSequence(0, 1);
                    break;
                default:
                    FAIL() << "The test does not know damage " << damage;
                    break;
            }
            ASSERT_NO_FATAL_FAILURE(this->checkResponse(validate ? OPCODE_VALIDATE : OPCODE_RUN, this->m_seq,
                                                        Fw::CmdResponse::EXECUTION_ERROR));
            ASSERT_NO_FATAL_FAILURE(this->checkRejected());
        }
        // A size of the arguments that is not the size that the file has
        ASSERT_NO_FATAL_FAILURE(this->writeSequence());
        {
            Svc::SeqArgs args;
            args.set_size(1);
            this->clearHistory();
            this->sendCmd_RUN_ARGS(RULES_INSTANCE, ++this->m_seq, Fw::CmdStringArg(SEQUENCE_FILE), BlockState::BLOCK,
                                   args);
            ASSERT_NO_FATAL_FAILURE(this->drain());
            ASSERT_EVENTS_SIZE(1);
            ASSERT_EVENTS_ArgSizeMismatch_SIZE(1);
            ASSERT_EVENTS_ArgSizeMismatch(0, 0, 1, SEQUENCE_FILE);
            ASSERT_NO_FATAL_FAILURE(
                this->checkResponse(OPCODE_RUN_ARGS, this->m_seq, Fw::CmdResponse::EXECUTION_ERROR));
            ASSERT_NO_FATAL_FAILURE(this->checkRejected());
        }
        // A size of the arguments that is the size that the file has, and more than the arguments can hold
        const FwSizeType sizes[] = {SequenceArgumentsMaxSize + 1, static_cast<FwSizeType>(Fpy::MAX_STACK_SIZE) + 1};
        for (const FwSizeType size : sizes) {
            this->m_argumentSize = static_cast<Fpy::StackSizeType>(size);
            ASSERT_NO_FATAL_FAILURE(this->writeSequence());
            Svc::SeqArgs args;
            args.set_size(size);
            this->clearHistory();
            this->sendCmd_RUN_ARGS(RULES_INSTANCE, ++this->m_seq, Fw::CmdStringArg(SEQUENCE_FILE), BlockState::BLOCK,
                                   args);
            ASSERT_NO_FATAL_FAILURE(this->drain());
            ASSERT_EVENTS_SIZE(1);
            if (size > Fpy::MAX_STACK_SIZE) {
                ASSERT_EVENTS_ArgTotalSizeExceedsStackLimit_SIZE(1);
            } else {
                ASSERT_EVENTS_ArgSizeExceedsCapacity_SIZE(1);
                ASSERT_EVENTS_ArgSizeExceedsCapacity(0, size, SequenceArgumentsMaxSize);
            }
            ASSERT_NO_FATAL_FAILURE(
                this->checkResponse(OPCODE_RUN_ARGS, this->m_seq, Fw::CmdResponse::EXECUTION_ERROR));
            ASSERT_NO_FATAL_FAILURE(this->checkRejected());
        }
        // The sequencer takes a good file after all of these
        this->m_argumentSize = 0;
        ASSERT_NO_FATAL_FAILURE(this->writeSequence());
        this->clearHistory();
        this->sendCmd_VALIDATE(RULES_INSTANCE, ++this->m_seq, Fw::CmdStringArg(SEQUENCE_FILE));
        ASSERT_NO_FATAL_FAILURE(this->drain());
        ASSERT_EVENTS_SIZE(0);
        ASSERT_NO_FATAL_FAILURE(this->checkResponse(OPCODE_VALIDATE, this->m_seq, Fw::CmdResponse::OK));
        // The sequencer says that the sequence starts when it validates the file, not when it runs it
        ASSERT_from_seqStartOut_SIZE(1);
        ASSERT_from_seqDoneOut_SIZE(0);
        this->clearHistory();
        this->sendCmd_RUN_VALIDATED(RULES_INSTANCE, ++this->m_seq, BlockState::BLOCK);
        ASSERT_NO_FATAL_FAILURE(this->drain());
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_SequenceDone_SIZE(1);
        ASSERT_from_seqStartOut_SIZE(0);
        ASSERT_from_seqDoneOut_SIZE(1);
        ASSERT_from_seqDoneOut(0, 0U, 0U, Fw::CmdResponse(Fw::CmdResponse::OK));
        ASSERT_NO_FATAL_FAILURE(this->checkResponse(OPCODE_RUN_VALIDATED, this->m_seq, Fw::CmdResponse::OK));
    }

  private:
    //! Where the sequencer is, when its queue is empty
    enum class State {
        IDLE,   //!< No sequence
        PAUSED  //!< A sequence, paused before its last statement
    };

    // ----------------------------------------------------------------------
    // Helpers
    // ----------------------------------------------------------------------

    //! Run the component task until its queue is empty
    void drain() {
        U32 count = 0;
        // The harness call takes the messages that wait, and returns "empty" when none did
        while ((dispatchCurrentMessages(this->component) == Fw::QueuedComponentBase::MSG_DISPATCH_OK) &&
               (count < RULES_MAX_DISPATCH)) {
            count++;
        }
        ASSERT_LT(count, RULES_MAX_DISPATCH);
    }

    //! Add a statement to the program
    void addStatement(Fpy::DirectiveId::T id, const U8* args, FwSizeType size) {
        Fw::StatementArgBuffer buffer;
        if (size > 0) {
            ASSERT_EQ(Fw::FW_SERIALIZE_OK, buffer.serializeFrom(args, size, Fw::Serialization::OMIT_LENGTH));
        }
        this->m_statements.push_back(Fpy::Statement(id, buffer));
    }

    //! Add a statement that sends a command with no arguments
    void addCommand(FwOpcodeType opcode) {
        U8 args[sizeof(FwOpcodeType)];
        Fw::ExternalSerializeBuffer buffer(args, sizeof(args));
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, buffer.serializeFrom(opcode));
        this->addStatement(Fpy::DirectiveId::CONST_CMD, args, sizeof(args));
    }

    //! Add a statement that pushes the top of the model stack, from a given size on
    void addPush(FwSizeType from) {
        this->addStatement(Fpy::DirectiveId::PUSH_VAL, this->m_stack.bytes.data() + from,
                           this->m_stack.bytes.size() - from);
    }

    //! Pick 64 bits of integer: often a value at an end of a range
    U64 pickInteger() const {
        const U64 ends[] = {0,
                            1,
                            2,
                            3,
                            static_cast<U64>(-1),
                            static_cast<U64>(-2),
                            static_cast<U64>(-3),
                            static_cast<U64>(std::numeric_limits<I64>::max()),
                            static_cast<U64>(std::numeric_limits<I64>::min()),
                            static_cast<U64>(std::numeric_limits<I64>::min()) + 1,
                            0x100000000ULL,
                            0xFFFFFFFFULL};
        const U32 kind = STest::Pick::lowerUpper(0, 3);
        if (kind == 0) {
            return ends[STest::Pick::lowerUpper(0, FW_NUM_ARRAY_ELEMENTS(ends) - 1)];
        }
        if (kind == 1) {
            return static_cast<U64>(static_cast<I64>(STest::Pick::lowerUpper(0, 2000)) - 1000);
        }
        return (static_cast<U64>(STest::Pick::any()) << 32) | STest::Pick::any();
    }

    //! Pick a finite double: often a whole number
    F64 pickFinite() const {
        const F64 whole = static_cast<F64>(STest::Pick::lowerUpper(0, 40)) - 20.0;
        if (STest::Pick::lowerUpper(0, 1) == 0) {
            return whole;
        }
        return whole + static_cast<F64>(STest::Pick::lowerUpper(1, 999)) / 1000.0;
    }

    //! Pick any double
    F64 pickDouble() const {
        const F64 special[] = {std::numeric_limits<F64>::quiet_NaN(),
                               std::numeric_limits<F64>::infinity(),
                               -std::numeric_limits<F64>::infinity(),
                               0.0,
                               -0.0,
                               1.0e19,
                               -1.0e19,
                               1.0e20,
                               9223372036854775808.0,
                               -9223372036854775808.0,
                               18446744073709551616.0,
                               -0.5};
        if (STest::Pick::lowerUpper(0, 1) == 0) {
            return special[STest::Pick::lowerUpper(0, FW_NUM_ARRAY_ELEMENTS(special) - 1)];
        }
        return this->pickFinite();
    }

    //! Add an operation to the program, with statements that push its operands, and run it in the model
    //! \return The error of the operation in the model
    Fpy::DirectiveErrorCode::T addOp(Fpy::DirectiveId::T id) {
        const FwSizeType before = this->m_stack.bytes.size();
        for (const StackOp& entry : STACK_OPS) {
            if (entry.id != id) {
                continue;
            }
            for (const char* operand = entry.operands; *operand != '\0'; operand++) {
                switch (*operand) {
                    case 'b':
                        this->m_stack.pushInt(STest::Pick::lowerUpper(0, 3) == 0 ? STest::Pick::lowerUpper(0, 255)
                                                                                 : STest::Pick::lowerUpper(0, 1),
                                              1);
                        break;
                    case '1':
                        this->m_stack.pushInt(STest::Pick::lowerUpper(0, 255), 1);
                        break;
                    case '2':
                        this->m_stack.pushInt(STest::Pick::lowerUpper(0, 65535), 2);
                        break;
                    case '4':
                        this->m_stack.pushInt(STest::Pick::any(), 4);
                        break;
                    case 'f':
                        this->m_stack.pushF32(static_cast<F32>(this->pickFinite()));
                        break;
                    case 'q':
                        this->m_stack.pushU64(this->pickInteger());
                        break;
                    case 'd':
                        this->m_stack.pushF64(this->pickDouble());
                        break;
                    case 'e':
                        this->m_stack.pushF64(this->pickFinite());
                        break;
                    case 'n': {
                        const F64 value = this->pickFinite();
                        this->m_stack.pushF64((value == 0.0) ? 3.0 : value);
                        break;
                    }
                    default: {
                        const F64 value = std::fabs(this->pickFinite());
                        this->m_stack.pushF64((value == 0.0) ? 2.0 : value);
                        break;
                    }
                }
            }
        }
        if (id == Fpy::DirectiveId::SUB) {
            // Zero minus the least integer is more than the greatest integer. The component has
            // no check for a left operand of zero, so the test does not ask for it: the left
            // operand is one, which the component rejects.
            ModelStack operands;
            operands.bytes.assign(this->m_stack.bytes.begin() + static_cast<std::ptrdiff_t>(before),
                                  this->m_stack.bytes.end());
            const I64 rhs = operands.popI64();
            const I64 lhs = operands.popI64();
            if ((lhs == 0) && (rhs == std::numeric_limits<I64>::min())) {
                this->m_stack.bytes[before + 7] = 1;
            }
        }
        if (this->m_stack.bytes.size() > before) {
            this->addPush(before);
        }
        this->addStatement(id, nullptr, 0);
        return applyStackOp(id, this->m_stack);
    }

    //! Write the program to the sequence file
    //! \param damage What to make wrong in the file
    void writeSequence(U32 damage = DAMAGE_NONE) {
        std::vector<U8> data(RULES_SEQUENCE_BYTES);
        Fw::ExternalSerializeBuffer buffer(data.data(), data.size());
        // The body is first in the buffer for its size, and then after the header
        Fpy::Header header;
        for (U32 pass = 0; pass < 2; pass++) {
            if (this->m_argumentSize > 0) {
                // The sequence takes one argument
                const Fpy::ArgSpec argument(Fw::String("argument"), Fw::String("type"), this->m_argumentSize);
                ASSERT_EQ(Fw::FW_SERIALIZE_OK, buffer.serializeFrom(argument));
            }
            for (const Fpy::Statement& statement : this->m_statements) {
                ASSERT_EQ(Fw::FW_SERIALIZE_OK, buffer.serializeFrom(statement));
            }
            if (pass == 0) {
                header.set_schemaVersion(static_cast<U8>(Fpy::SCHEMA_VERSION + ((damage == DAMAGE_SCHEMA) ? 1 : 0)));
                header.set_argumentCount((this->m_argumentSize > 0) ? 1 : 0);
                header.set_statementCount(
                    static_cast<U16>(this->m_statements.size() + ((damage == DAMAGE_COUNT) ? 1 : 0)));
                header.set_bodySize(static_cast<U32>(buffer.getSize()));
                buffer.resetSer();
                ASSERT_EQ(Fw::FW_SERIALIZE_OK, buffer.serializeFrom(header));
            }
        }
        if (damage == DAMAGE_OPCODE) {
            ASSERT_EQ(0U, this->m_argumentSize);
            data[Fpy::Header::SERIALIZED_SIZE] = static_cast<U8>(Fpy::DirectiveId::FABS) + 1;
        }
        Utils::Hash hash;
        hash.update(buffer.getBuffAddr(), buffer.getSize());
        U32 crc = 0;
        hash.finalize(crc);
        Fpy::Footer footer;
        footer.set_crc((damage == DAMAGE_CRC) ? ~crc : crc);
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, buffer.serializeFrom(footer));
        if (damage == DAMAGE_EXTRA) {
            ASSERT_EQ(Fw::FW_SERIALIZE_OK, buffer.serializeFrom(static_cast<U8>(0)));
        }
        Os::File file;
        ASSERT_EQ(Os::File::OP_OK, file.open(SEQUENCE_FILE, Os::File::OPEN_CREATE, Os::File::OVERWRITE));
        const FwSizeType fileSize = buffer.getSize() - ((damage == DAMAGE_SHORT) ? 1 : 0);
        FwSizeType size = fileSize;
        ASSERT_EQ(Os::File::OP_OK, file.write(buffer.getBuffAddr(), size));
        ASSERT_EQ(fileSize, size);
        file.close();
    }

    //! Check a channel that the component sends when its value changes
    template <typename History, typename T>
    void checkChannel(const History& history, const T& expected, bool& known, T& last, bool check = true) {
        if (history.size() > 0) {
            ASSERT_EQ(1U, history.size());
            last = history.at(0).arg;
            known = true;
        }
        if (check) {
            ASSERT_TRUE(known);
            ASSERT_EQ(expected, last);
        }
    }

    //! Ask for the telemetry, and check it with the model
    void checkTelemetry() {
        this->clearHistory();
        this->invoke_to_tlmWrite(0, 0);
        ASSERT_NO_FATAL_FAILURE(this->drain());
        ASSERT_EVENTS_SIZE(0);
        const bool paused = this->m_state == State::PAUSED;
        ASSERT_NO_FATAL_FAILURE(
            this->checkChannel(*this->tlmHistory_Debug_StackSize,
                               paused ? static_cast<Fpy::StackSizeType>(this->m_stack.bytes.size()) : 0U,
                               this->m_tlm.stackKnown, this->m_tlm.stack));
        ASSERT_NO_FATAL_FAILURE(this->checkChannel(*this->tlmHistory_SequencesSucceeded, this->m_succeeded,
                                                   this->m_tlm.succeededKnown, this->m_tlm.succeeded));
        ASSERT_NO_FATAL_FAILURE(this->checkChannel(*this->tlmHistory_SequencesFailed, this->m_failed,
                                                   this->m_tlm.failedKnown, this->m_tlm.failed));
        ASSERT_NO_FATAL_FAILURE(this->checkChannel(*this->tlmHistory_SequencesCancelled, this->m_cancelled,
                                                   this->m_tlm.cancelledKnown, this->m_tlm.cancelled));
        // The error channels have a meaning after the first failure
        const bool failed = this->m_failed > 0;
        ASSERT_NO_FATAL_FAILURE(this->checkChannel(*this->tlmHistory_LastDirectiveError,
                                                   Fpy::DirectiveErrorCode(this->m_error), this->m_tlm.errorKnown,
                                                   this->m_tlm.error, this->m_ran));
        ASSERT_NO_FATAL_FAILURE(this->checkChannel(*this->tlmHistory_DirectiveErrorIndex, this->m_errorIndex,
                                                   this->m_tlm.errorIndexKnown, this->m_tlm.errorIndex, failed));
        ASSERT_NO_FATAL_FAILURE(this->checkChannel(*this->tlmHistory_DirectiveErrorId,
                                                   Fpy::DirectiveId(this->m_errorId), this->m_tlm.errorIdKnown,
                                                   this->m_tlm.errorId, failed));
    }

    //! Check that the last command gave one response
    void checkResponse(FwOpcodeType opcode, U32 seq, Fw::CmdResponse response) {
        ASSERT_CMD_RESPONSE_SIZE(1);
        ASSERT_CMD_RESPONSE(0, opcode, seq, response);
    }

  private:
    FpySequencer component;                    //!< The component under test
    Fw::MallocAllocator m_allocator;           //!< The memory of the sequence
    std::vector<Fpy::Statement> m_statements;  //!< The program that the test writes

    Fpy::StackSizeType m_argumentSize = 0;  //!< The size of the argument that the sequence file takes

    // The model
    State m_state = State::IDLE;  //!< Where the sequencer is
    ModelStack m_stack;           //!< The stack of the program
    U32 m_seq = 0;                //!< The sequence number of the last command
    bool m_blocked = false;       //!< Whether the command that ran the sequence waits for its end
    U32 m_runSeq = 0;             //!< The sequence number of the command that ran the sequence
    bool m_ran = false;           //!< Whether a statement has run
    U32 m_last = 0;               //!< The index of the last statement of the sequence
    bool m_atEnd = false;         //!< Whether the paused sequence is after its last statement
    U64 m_succeeded = 0;          //!< The sequences that came to their end
    U64 m_failed = 0;             //!< The sequences that failed
    U64 m_cancelled = 0;          //!< The sequences that were cancelled
    Fpy::DirectiveErrorCode::T m_error = Fpy::DirectiveErrorCode::NO_ERROR;  //!< The error of the last failure
    U64 m_errorIndex = 0;                                                    //!< The statement of the last failure
    Fpy::DirectiveId::T m_errorId = Fpy::DirectiveId::NO_OP;                 //!< The directive of the last failure

    //! The last value that each channel sent: a channel sends when its value changes
    struct LastTelemetry {
        bool stackKnown = false;
        Fpy::StackSizeType stack = 0;
        bool succeededKnown = false;
        U64 succeeded = 0;
        bool failedKnown = false;
        U64 failed = 0;
        bool cancelledKnown = false;
        U64 cancelled = 0;
        bool errorKnown = false;
        Fpy::DirectiveErrorCode error;
        bool errorIndexKnown = false;
        U64 errorIndex = 0;
        bool errorIdKnown = false;
        Fpy::DirectiveId errorId;
    } m_tlm;
};

bool FpySequencerRulesTester::Sequencer__RunProgram__precondition() const {
    return this->m_state == State::IDLE;
}

void FpySequencerRulesTester::Sequencer__RunProgram__action() {
    this->clearHistory();
    this->m_statements.clear();
    this->m_stack.bytes.clear();
    // Operations, up to the first that fails in the model
    Fpy::DirectiveErrorCode::T error = Fpy::DirectiveErrorCode::NO_ERROR;
    Fpy::DirectiveId::T failed = Fpy::DirectiveId::NO_OP;
    const U32 count = STest::Pick::lowerUpper(0, 8);
    for (U32 i = 0; (i < count) && (error == Fpy::DirectiveErrorCode::NO_ERROR); i++) {
        failed = STACK_OPS[STest::Pick::lowerUpper(0, FW_NUM_ARRAY_ELEMENTS(STACK_OPS) - 1)].id;
        error = this->addOp(failed);
    }
    const U32 failedIndex = static_cast<U32>(this->m_statements.size()) - 1;
    this->addStatement(Fpy::DirectiveId::NO_OP, nullptr, 0);
    const U32 last = static_cast<U32>(this->m_statements.size()) - 1;
    ASSERT_NO_FATAL_FAILURE(this->writeSequence());

    const bool byPort = STest::Pick::lowerUpper(0, 3) == 0;
    if (error == Fpy::DirectiveErrorCode::NO_ERROR) {
        // The sequence stops before its last statement
        this->sendCmd_SET_BREAKPOINT(RULES_INSTANCE, ++this->m_seq, last, true);
        ASSERT_NO_FATAL_FAILURE(this->drain());
        ASSERT_NO_FATAL_FAILURE(this->checkResponse(OPCODE_SET_BREAKPOINT, this->m_seq, Fw::CmdResponse::OK));
        ASSERT_EVENTS_BreakpointSet_SIZE(1);
        ASSERT_EVENTS_BreakpointSet(0, last, true);
        this->clearHistory();
    }
    const BlockState block = (STest::Pick::lowerUpper(0, 1) == 0) ? BlockState::BLOCK : BlockState::NO_BLOCK;
    if (byPort) {
        this->invoke_to_seqRunIn(0, Fw::String(SEQUENCE_FILE), Svc::SeqArgs());
    } else {
        this->sendCmd_RUN(RULES_INSTANCE, ++this->m_seq, Fw::CmdStringArg(SEQUENCE_FILE), block);
    }
    ASSERT_NO_FATAL_FAILURE(this->drain());
    ASSERT_from_seqStartOut_SIZE(1);
    ASSERT_EQ(Fw::String(SEQUENCE_FILE), this->fromPortHistory_seqStartOut->at(0).filename);

    if (error == Fpy::DirectiveErrorCode::NO_ERROR) {
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_SequencePaused_SIZE(1);
        ASSERT_EVENTS_SequencePaused(0, last);
        ASSERT_from_seqDoneOut_SIZE(0);
        if (byPort || (block == BlockState::BLOCK)) {
            // A command that blocks has its response when the sequence ends
            ASSERT_CMD_RESPONSE_SIZE(0);
        } else {
            ASSERT_NO_FATAL_FAILURE(this->checkResponse(OPCODE_RUN, this->m_seq, Fw::CmdResponse::OK));
        }
        this->m_blocked = !byPort && (block == BlockState::BLOCK);
        this->m_runSeq = this->m_seq;
        this->m_last = last;
        this->m_atEnd = false;
        if (last > 0) {
            // Each statement that runs gives the last error its result
            this->m_error = Fpy::DirectiveErrorCode::NO_ERROR;
            this->m_ran = true;
        }
        this->m_state = State::PAUSED;
    } else {
        // The sequence fails at the operation, and the telemetry says where and why
        ASSERT_from_seqDoneOut_SIZE(1);
        ASSERT_from_seqDoneOut(0, 0U, 0U, Fw::CmdResponse(Fw::CmdResponse::EXECUTION_ERROR));
        if (byPort) {
            ASSERT_CMD_RESPONSE_SIZE(0);
        } else if (block == BlockState::BLOCK) {
            ASSERT_NO_FATAL_FAILURE(this->checkResponse(OPCODE_RUN, this->m_seq, Fw::CmdResponse::EXECUTION_ERROR));
        } else {
            ASSERT_NO_FATAL_FAILURE(this->checkResponse(OPCODE_RUN, this->m_seq, Fw::CmdResponse::OK));
        }
        this->m_failed++;
        this->m_error = error;
        this->m_ran = true;
        this->m_errorIndex = failedIndex;
        this->m_errorId = failed;
    }
    ASSERT_NO_FATAL_FAILURE(this->checkTelemetry());
}

bool FpySequencerRulesTester::Sequencer__DumpStack__precondition() const {
    return this->m_state == State::PAUSED;
}

void FpySequencerRulesTester::Sequencer__DumpStack__action() {
    this->clearHistory();
    // The command does not cut a file that is there
    (void)Os::FileSystem::removeFile(STACK_FILE);
    this->sendCmd_DUMP_STACK_TO_FILE(RULES_INSTANCE, ++this->m_seq, Fw::CmdStringArg(STACK_FILE));
    ASSERT_NO_FATAL_FAILURE(this->drain());
    ASSERT_NO_FATAL_FAILURE(this->checkResponse(OPCODE_DUMP_STACK_TO_FILE, this->m_seq, Fw::CmdResponse::OK));
    ASSERT_EVENTS_SIZE(0);
    // The file holds the stack that the model has
    FwSizeType fileSize = 0;
    ASSERT_EQ(Os::FileSystem::OP_OK, Os::FileSystem::getFileSize(STACK_FILE, fileSize));
    ASSERT_EQ(this->m_stack.bytes.size(), fileSize);
    std::vector<U8> data(fileSize + 1);
    Os::File file;
    ASSERT_EQ(Os::File::OP_OK, file.open(STACK_FILE, Os::File::OPEN_READ));
    FwSizeType size = fileSize;
    ASSERT_EQ(Os::File::OP_OK, file.read(data.data(), size));
    file.close();
    ASSERT_EQ(fileSize, size);
    data.resize(fileSize);
    ASSERT_EQ(this->m_stack.bytes, data);
    ASSERT_NO_FATAL_FAILURE(this->checkTelemetry());
}

bool FpySequencerRulesTester::Sequencer__Continue__precondition() const {
    return this->m_state == State::PAUSED;
}

void FpySequencerRulesTester::Sequencer__Continue__action() {
    this->clearHistory();
    // The last statement does nothing
    const bool step = STest::Pick::lowerUpper(0, 1) == 0;
    if (step) {
        this->sendCmd_STEP(RULES_INSTANCE, ++this->m_seq);
    } else {
        this->sendCmd_CONTINUE(RULES_INSTANCE, ++this->m_seq);
    }
    ASSERT_NO_FATAL_FAILURE(this->drain());
    if (step && !this->m_atEnd) {
        // A step runs the last statement, and the sequence is paused again at its end
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_SequencePaused_SIZE(1);
        ASSERT_EVENTS_SequencePaused(0, this->m_last + 1);
        ASSERT_NO_FATAL_FAILURE(this->checkResponse(OPCODE_STEP, this->m_seq, Fw::CmdResponse::OK));
        ASSERT_from_seqDoneOut_SIZE(0);
        this->m_atEnd = true;
        this->m_error = Fpy::DirectiveErrorCode::NO_ERROR;
        this->m_ran = true;
        ASSERT_NO_FATAL_FAILURE(this->checkTelemetry());
        return;
    }
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_SequenceDone_SIZE(1);
    ASSERT_EVENTS_SequenceDone(0, SEQUENCE_FILE);
    ASSERT_from_seqDoneOut_SIZE(1);
    ASSERT_from_seqDoneOut(0, 0U, 0U, Fw::CmdResponse(Fw::CmdResponse::OK));
    ASSERT_CMD_RESPONSE_SIZE(this->m_blocked ? 2 : 1);
    ASSERT_CMD_RESPONSE(0, step ? OPCODE_STEP : OPCODE_CONTINUE, this->m_seq, Fw::CmdResponse::OK);
    if (this->m_blocked) {
        ASSERT_CMD_RESPONSE(1, OPCODE_RUN, this->m_runSeq, Fw::CmdResponse::OK);
    }
    this->m_succeeded++;
    if (!this->m_atEnd) {
        this->m_error = Fpy::DirectiveErrorCode::NO_ERROR;
        this->m_ran = true;
    }
    this->m_state = State::IDLE;
    ASSERT_NO_FATAL_FAILURE(this->checkTelemetry());
}

bool FpySequencerRulesTester::Sequencer__Cancel__precondition() const {
    return true;
}

void FpySequencerRulesTester::Sequencer__Cancel__action() {
    this->clearHistory();
    const bool byPort = STest::Pick::lowerUpper(0, 1) == 0;
    if (byPort) {
        this->invoke_to_seqCancelIn(0);
    } else {
        this->sendCmd_CANCEL(RULES_INSTANCE, ++this->m_seq);
    }
    ASSERT_NO_FATAL_FAILURE(this->drain());
    ASSERT_EVENTS_SIZE(1);
    if (this->m_state == State::IDLE) {
        // There is no sequence to cancel
        ASSERT_from_seqDoneOut_SIZE(0);
        if (byPort) {
            ASSERT_EVENTS_InvalidSeqCancelCall_SIZE(1);
            ASSERT_CMD_RESPONSE_SIZE(0);
        } else {
            ASSERT_EVENTS_InvalidCommand_SIZE(1);
            ASSERT_NO_FATAL_FAILURE(this->checkResponse(OPCODE_CANCEL, this->m_seq, Fw::CmdResponse::EXECUTION_ERROR));
        }
        return;
    }
    ASSERT_EVENTS_SequenceCancelled_SIZE(1);
    ASSERT_EVENTS_SequenceCancelled(0, SEQUENCE_FILE);
    ASSERT_from_seqDoneOut_SIZE(1);
    ASSERT_from_seqDoneOut(0, 0U, 0U, Fw::CmdResponse(Fw::CmdResponse::EXECUTION_ERROR));
    // The command that ran the sequence, when it waits for the end, has its response now
    U32 responses = 0;
    if (!byPort) {
        ASSERT_CMD_RESPONSE(responses, OPCODE_CANCEL, this->m_seq, Fw::CmdResponse::OK);
        responses++;
    }
    if (this->m_blocked) {
        ASSERT_CMD_RESPONSE(responses, OPCODE_RUN, this->m_runSeq, Fw::CmdResponse::EXECUTION_ERROR);
        responses++;
    }
    ASSERT_CMD_RESPONSE_SIZE(responses);
    this->m_cancelled++;
    this->m_state = State::IDLE;
    ASSERT_NO_FATAL_FAILURE(this->checkTelemetry());
}

bool FpySequencerRulesTester::Sequencer__InvalidCommand__precondition() const {
    return true;
}

void FpySequencerRulesTester::Sequencer__InvalidCommand__action() {
    this->clearHistory();
    const U32 seq = ++this->m_seq;
    FwOpcodeType opcode = 0;
    if (this->m_state == State::IDLE) {
        // These need a sequence that runs
        switch (STest::Pick::lowerUpper(0, 5)) {
            case 0:
                opcode = OPCODE_CONTINUE;
                this->sendCmd_CONTINUE(RULES_INSTANCE, seq);
                break;
            case 1:
                opcode = OPCODE_STEP;
                this->sendCmd_STEP(RULES_INSTANCE, seq);
                break;
            case 2:
                opcode = OPCODE_BREAK;
                this->sendCmd_BREAK(RULES_INSTANCE, seq);
                break;
            case 3:
                opcode = OPCODE_DUMP_STACK_TO_FILE;
                this->sendCmd_DUMP_STACK_TO_FILE(RULES_INSTANCE, seq, Fw::CmdStringArg(STACK_FILE));
                break;
            case 4:
                opcode = OPCODE_RUN_VALIDATED;
                this->sendCmd_RUN_VALIDATED(RULES_INSTANCE, seq, BlockState::NO_BLOCK);
                break;
            default: {
                // A response, with no command that waits for one
                const FwOpcodeType other = STest::Pick::any();
                this->invoke_to_cmdResponseIn(0, other, STest::Pick::any(), Fw::CmdResponse::OK);
                ASSERT_NO_FATAL_FAILURE(this->drain());
                ASSERT_EVENTS_SIZE(1);
                ASSERT_EVENTS_CmdResponseWhileNotRunningSequence_SIZE(1);
                ASSERT_CMD_RESPONSE_SIZE(0);
                return;
            }
        }
    } else {
        // These need a sequencer with no sequence, or a sequence that is not paused
        switch (STest::Pick::lowerUpper(0, 5)) {
            case 0:
                opcode = OPCODE_RUN;
                this->sendCmd_RUN(RULES_INSTANCE, seq, Fw::CmdStringArg(SEQUENCE_FILE), BlockState::NO_BLOCK);
                break;
            case 1:
                opcode = OPCODE_VALIDATE;
                this->sendCmd_VALIDATE(RULES_INSTANCE, seq, Fw::CmdStringArg(SEQUENCE_FILE));
                break;
            case 2:
                opcode = OPCODE_BREAK;
                this->sendCmd_BREAK(RULES_INSTANCE, seq);
                break;
            case 3:
                opcode = OPCODE_RUN_VALIDATED;
                this->sendCmd_RUN_VALIDATED(RULES_INSTANCE, seq, BlockState::NO_BLOCK);
                break;
            case 4:
                opcode = OPCODE_RUN_ARGS;
                this->sendCmd_RUN_ARGS(RULES_INSTANCE, seq, Fw::CmdStringArg(SEQUENCE_FILE), BlockState::BLOCK,
                                       Svc::SeqArgs());
                break;
            default:
                this->invoke_to_seqRunIn(0, Fw::String(SEQUENCE_FILE), Svc::SeqArgs());
                ASSERT_NO_FATAL_FAILURE(this->drain());
                ASSERT_EVENTS_SIZE(1);
                ASSERT_EVENTS_InvalidSeqRunCall_SIZE(1);
                ASSERT_CMD_RESPONSE_SIZE(0);
                ASSERT_from_seqStartOut_SIZE(0);
                return;
        }
    }
    ASSERT_NO_FATAL_FAILURE(this->drain());
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_InvalidCommand_SIZE(1);
    ASSERT_NO_FATAL_FAILURE(this->checkResponse(opcode, seq, Fw::CmdResponse::EXECUTION_ERROR));
    ASSERT_from_seqStartOut_SIZE(0);
    ASSERT_from_seqDoneOut_SIZE(0);
}

bool FpySequencerRulesTester::Sequencer__Ping__precondition() const {
    return true;
}

void FpySequencerRulesTester::Sequencer__Ping__action() {
    this->clearHistory();
    const U32 key = STest::Pick::any();
    this->invoke_to_pingIn(0, key);
    ASSERT_NO_FATAL_FAILURE(this->drain());
    ASSERT_from_pingOut_SIZE(1);
    ASSERT_from_pingOut(0, key);
    ASSERT_EVENTS_SIZE(0);
    ASSERT_CMD_RESPONSE_SIZE(0);
}

TEST(FpySequencerRules, Random) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-012");
    REQUIREMENT("FPY-SEQ-015");
    REQUIREMENT("FPY-SEQ-018");
    REQUIREMENT("FPY-SEQ-021");
    STest::Random::seed();
    FpySequencerRulesTester tester;
    tester.runRandomScenario(20000);
}

TEST(FpySequencerRules, DirectiveArguments) {
    REQUIREMENT("FPY-SEQ-021");
    FpySequencerRulesTester tester;
    tester.testDirectiveArguments();
}

TEST(FpySequencerRules, UnknownDirectives) {
    FpySequencerRulesTester tester;
    tester.testUnknownDirectives();
}

TEST(FpySequencerRules, DebugTelemetry) {
    FpySequencerRulesTester tester;
    tester.testDebugTelemetry();
}

TEST(FpySequencerRules, CommandResponses) {
    REQUIREMENT("FPY-SEQ-010");
    REQUIREMENT("FPY-SEQ-013");
    FpySequencerRulesTester tester;
    tester.testCommandResponses();
}

TEST(FpySequencerRules, Timeouts) {
    REQUIREMENT("FPY-SEQ-007");
    REQUIREMENT("FPY-SEQ-008");
    FpySequencerRulesTester tester;
    tester.testTimeouts();
}

TEST(FpySequencerRules, TelemetryWithFullQueue) {
    FpySequencerRulesTester tester;
    tester.testTelemetryWithFullQueue();
}

TEST(FpySequencerRules, StackFileErrors) {
    FpySequencerRulesTester tester;
    tester.testStackFileErrors();
}

TEST(FpySequencerRules, SequenceFileErrors) {
    REQUIREMENT("FPY-SEQ-011");
    REQUIREMENT("FPY-SEQ-012");
    FpySequencerRulesTester tester;
    tester.testSequenceFileErrors();
}

}  // namespace Svc

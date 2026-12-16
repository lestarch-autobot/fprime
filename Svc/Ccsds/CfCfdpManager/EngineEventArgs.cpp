// ======================================================================
// \title  EngineEventArgs.cpp
// \brief  The arguments of an event of the CF engine, read from the variable argument list it passes
// ======================================================================
#include <Fw/Types/Assert.hpp>
#include <Svc/Ccsds/CfCfdpManager/EngineEventArgs.hpp>

namespace Svc {
namespace Ccsds {
namespace Cfdp {

namespace {

// Printable ASCII
constexpr U8 FIRST_PRINTABLE = 0x20;
constexpr U8 LAST_PRINTABLE = 0x7E;

bool isDigit(U8 c) {
    return (c >= '0') && (c <= '9');
}

bool isFlag(U8 c) {
    return (c == '-') || (c == '0') || (c == ' ');
}

}  // namespace

// C++14: a static constexpr member that is bound to a reference needs a definition
constexpr U8 EngineEventArgs::MAX_ARGS;
constexpr FwSizeType EngineEventArgs::MAX_SPEC_SIZE;
constexpr FwSizeType EngineEventArgs::MAX_TEXT_SIZE;

EngineEventArgs ::EngineEventArgs() : m_values(), m_count(0) {}

bool EngineEventArgs ::add(I64 integer, const char* text, FwSizeType textSize) {
    if (this->m_count >= MAX_ARGS) {
        return false;
    }
    this->m_values[this->m_count].integer = integer;
    this->m_values[this->m_count].text = text;
    this->m_values[this->m_count].textSize = textSize;
    this->m_count++;
    return true;
}

bool EngineEventArgs ::parse(const char* spec, va_list args) {
    FW_ASSERT(spec != nullptr);
    this->m_count = 0;
    bool supported = true;
    // Parts of the conversion being read: "%", flags and width, ".*", "l", and the conversion character
    bool inConversion = false;
    bool sawDot = false;
    bool precision = false;
    bool isLong = false;
    FwSizeType textSize = MAX_TEXT_SIZE;
    FwSizeType i = 0;
    // One character of the text in each pass
    for (; supported && (i < MAX_SPEC_SIZE) && (spec[i] != 0); i++) {
        const U8 c = static_cast<U8>(spec[i]);
        if (!inConversion) {
            if (c == '%') {
                inConversion = true;
                sawDot = false;
                precision = false;
                isLong = false;
                textSize = MAX_TEXT_SIZE;
            }
        } else if (sawDot && !precision) {
            // the precision is the argument before the string
            supported = (c == '*');
            if (supported) {
                const int given = va_arg(args, int);
                textSize = (given < 0) ? 0 : static_cast<FwSizeType>(given);
                precision = true;
            }
        } else if (!sawDot && !isLong && (isFlag(c) || isDigit(c))) {
            // flags and width: they change how a value is printed, not what it is
        } else if (!sawDot && !isLong && (c == '.')) {
            sawDot = true;
        } else if (!isLong && (c == 'l')) {
            isLong = true;
        } else {
            inConversion = false;
            if (c == 's') {
                const char* const text = va_arg(args, const char*);
                supported = !isLong && this->add(0, (text == nullptr) ? "" : text, textSize);
            } else if (precision) {
                // a precision from the arguments is read for a string only
                supported = false;
            } else if (c == 'd') {
                const I64 value = isLong ? static_cast<I64>(va_arg(args, long)) : static_cast<I64>(va_arg(args, int));
                supported = this->add(value, nullptr, 0);
            } else if ((c == 'u') || (c == 'x')) {
                const U64 value = isLong ? static_cast<U64>(va_arg(args, unsigned long))
                                         : static_cast<U64>(va_arg(args, unsigned int));
                supported = this->add(static_cast<I64>(value), nullptr, 0);
            } else {
                supported = false;
            }
        }
    }
    // A text that does not end within MAX_SPEC_SIZE, or that ends inside a conversion, is not one of the engine's
    return supported && (i < MAX_SPEC_SIZE) && !inConversion;
}

U8 EngineEventArgs ::count() const {
    return this->m_count;
}

I64 EngineEventArgs ::integer(U8 index) const {
    FW_ASSERT(index < this->m_count, static_cast<FwAssertArgType>(index), static_cast<FwAssertArgType>(this->m_count));
    FW_ASSERT(this->m_values[index].text == nullptr, static_cast<FwAssertArgType>(index));
    return this->m_values[index].integer;
}

Fw::String EngineEventArgs ::text(U8 index) const {
    FW_ASSERT(index < this->m_count, static_cast<FwAssertArgType>(index), static_cast<FwAssertArgType>(this->m_count));
    FW_ASSERT(this->m_values[index].text != nullptr, static_cast<FwAssertArgType>(index));
    return printable(this->m_values[index].text, this->m_values[index].textSize);
}

Fw::String EngineEventArgs ::printable(const char* text, FwSizeType size) {
    FW_ASSERT(text != nullptr);
    char copy[MAX_TEXT_SIZE + 1];
    const FwSizeType limit = FW_MIN(size, MAX_TEXT_SIZE);
    FwSizeType i = 0;
    for (; (i < limit) && (text[i] != 0); i++) {
        const U8 octet = static_cast<U8>(text[i]);
        copy[i] = ((octet < FIRST_PRINTABLE) || (octet > LAST_PRINTABLE)) ? '?' : text[i];
    }
    copy[i] = 0;
    return Fw::String(copy);
}

}  // namespace Cfdp
}  // namespace Ccsds
}  // namespace Svc

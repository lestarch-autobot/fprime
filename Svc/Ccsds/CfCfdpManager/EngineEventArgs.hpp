// ======================================================================
// \title  EngineEventArgs.hpp
// \brief  The arguments of an event of the CF engine, read from the variable argument list it passes
// ======================================================================
#ifndef Svc_Ccsds_Cfdp_EngineEventArgs_HPP
#define Svc_Ccsds_Cfdp_EngineEventArgs_HPP

#include <Fw/FPrimeBasicTypes.hpp>
#include <Fw/Types/String.hpp>
#include <cstdarg>

namespace Svc {
namespace Ccsds {
namespace Cfdp {

//! The engine raises an event with a printf text and its arguments. The text says what type each
//! argument has; this reads them so that a typed F Prime event can be raised (EngineEventDispatch.cpp).
class EngineEventArgs {
  public:
    //! Most arguments of an engine event text (tools/gen_engine_events.py reads it and refuses a text with more)
    static constexpr U8 MAX_ARGS = 8;
    //! Longest engine event text, terminator included (tools/gen_engine_events.py reads it and refuses a longer text)
    static constexpr FwSizeType MAX_SPEC_SIZE = 256;
    //! Most characters of a string argument that are kept: what an event string argument holds
    //! (tools/gen_engine_events.py reads it for the size of the string arguments)
    static constexpr FwSizeType MAX_TEXT_SIZE = 200;

    EngineEventArgs();

    //! Read the arguments named by the conversions of `spec`: %d, %u and %x, each also with l, and %s,
    //! also as %.*s; flags and a width are skipped. False, with the arguments not to be used, when the
    //! text holds another conversion or more than MAX_ARGS of them.
    bool parse(const char* spec, va_list args);

    //! Number of arguments read
    U8 count() const;

    //! An integer argument; index below count()
    I64 integer(U8 index) const;

    //! A string argument, cut at its precision and at MAX_TEXT_SIZE, octets outside 0x20 to 0x7E
    //! replaced by '?'; index below count()
    Fw::String text(U8 index) const;

    //! `text`, cut at `size` characters and at MAX_TEXT_SIZE, octets outside 0x20 to 0x7E replaced by '?'
    static Fw::String printable(const char* text, FwSizeType size = MAX_TEXT_SIZE);

  private:
    struct Value {
        I64 integer;          //!< Value of %d, %u or %x
        const char* text;     //!< Value of %s, else nullptr
        FwSizeType textSize;  //!< Most characters of text to take
    };

    //! Append a value; false when MAX_ARGS are held
    bool add(I64 integer, const char* text, FwSizeType textSize);

    Value m_values[MAX_ARGS];
    U8 m_count;
};

}  // namespace Cfdp
}  // namespace Ccsds
}  // namespace Svc

#endif

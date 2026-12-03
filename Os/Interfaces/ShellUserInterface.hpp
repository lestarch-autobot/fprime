// ======================================================================
// \title Os/Interfaces/ShellUserInterface.hpp
// \brief types shared by Os::Shell users and implementations
//
// Includes no other Os service header, so both Os/Shell.hpp and the Os::Shell implementations may include it.
// ======================================================================
#ifndef OS_INTERFACES_SHELLUSERINTERFACE_HPP_
#define OS_INTERFACES_SHELLUSERINTERFACE_HPP_

#include <Fw/FPrimeBasicTypes.hpp>
#include <Fw/Types/Assert.hpp>
#include <Os/Os.hpp>

namespace Os {

//! \brief Base class for storing implementation specific handle information
struct ShellHandle {};

//! \brief types and constants shared by users of Os::Shell and by its implementations
struct ShellUserInterface {
    //! \brief status of Os::Shell operations
    enum Status {
        OP_OK,              //!< Operation was successful
        NOT_OPENED,         //!< No command has been started on this shell, or it was closed
        INVALID_STATE,      //!< A command is already started on this shell
        INVALID_ARGUMENT,   //!< Invalid argument passed in (e.g. read of size 0)
        WOULD_BLOCK,        //!< NO_WAIT read found no output, and the stream has not ended
        NOT_SUPPORTED,      //!< The platform does not run shell commands
        NO_MORE_RESOURCES,  //!< An OS resource limit prevented starting the command
        OTHER_ERROR,        //!< A catch-all for other errors
        MAX_STATUS          //!< Maximum value of status
    };

    //! \brief wait behavior of a read
    enum WaitType {
        NO_WAIT,       //!< Return WOULD_BLOCK when no output is available
        WAIT,          //!< Block until at least one byte is read, or the stream ends
        MAX_WAIT_TYPE  //!< Maximum value of wait type
    };

    //! \brief output stream of the command
    enum Stream {
        STDOUT,     //!< Standard output of the command
        STDERR,     //!< Standard error of the command
        MAX_STREAM  //!< Maximum value of stream
    };
};

}  // namespace Os

#endif  // OS_INTERFACES_SHELLUSERINTERFACE_HPP_

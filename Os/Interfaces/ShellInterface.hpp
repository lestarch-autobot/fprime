// ======================================================================
// \title Os/Interfaces/ShellInterface.hpp
// \brief pure-virtual interface implemented by Os::Shell implementations
// ======================================================================
#ifndef OS_INTERFACES_SHELLINTERFACE_HPP_
#define OS_INTERFACES_SHELLINTERFACE_HPP_

#include <Os/Interfaces/ShellUserInterface.hpp>

namespace Os {

//! \brief Interface defining the properties of a shell: one instance runs one command at a time
//!
//! Implementations must not allocate dynamic memory: all output storage is supplied by the caller of `read`.
class ShellInterface : public ShellUserInterface {
  public:
    //! \brief Default constructor
    ShellInterface() = default;

    //! \brief Default destructor: has the effect of `close` when a command is started
    virtual ~ShellInterface() = default;

    //! \brief a shell owns a running command and cannot be copied
    ShellInterface(const ShellInterface& other) = delete;

    //! \brief a shell owns a running command and cannot be copied
    ShellInterface& operator=(const ShellInterface& other) = delete;

    //! \brief start a command in the platform command interpreter
    //!
    //! The command string is opaque to this layer: it is neither parsed nor filtered. The standard output and
    //! standard error of the command are captured separately for `read`. The command reads end-of-file from its
    //! standard input.
    //!
    //! \param command: NUL-terminated command string. Must not be nullptr.
    //! \return OP_OK when started, INVALID_STATE when a command is already started, NO_MORE_RESOURCES when an OS
    //!         resource limit was reached, NOT_SUPPORTED when the platform has no shell, OTHER_ERROR otherwise
    virtual Status start(const CHAR* command) = 0;

    //! \brief read output of the started command into a caller-supplied buffer
    //!
    //! Copies at most `size` bytes of the selected stream into `buffer`, and sets `size` to the count copied.
    //! OP_OK with a `size` of 0 means, and only means, that the stream has ended. A stream that ended stays ended.
    //!
    //! \param stream: stream to read
    //! \param buffer: destination of the output. Must not be nullptr.
    //! \param size: (in) capacity of buffer, (out) bytes copied
    //! \param wait: WAIT to block until at least one byte is read or the stream ends, NO_WAIT to return
    //!              WOULD_BLOCK when no output is available
    //! \return OP_OK, WOULD_BLOCK, NOT_OPENED when no command is started, INVALID_ARGUMENT when size is 0,
    //!         OTHER_ERROR otherwise
    virtual Status read(Stream stream, U8* buffer, FwSizeType& size, WaitType wait) = 0;

    //! \brief stop the command when it is still running, release its resources and report its exit status
    //!
    //! \param exit_status: (out) exit status of the command (0-255), or the negative of the number of the signal
    //!                     that terminated it. Unchanged unless OP_OK is returned.
    //! \return OP_OK, NOT_OPENED when no command is started, OTHER_ERROR when the command could not be stopped
    //!         in bounded time: the command remains started and `close` may be called again
    virtual Status close(I32& exit_status) = 0;

    //! \brief returns the raw shell handle
    //!
    //! Gets the raw shell handle from the implementation. Note: users must include the implementation specific
    //! header to make any real use of this handle. Otherwise it will be as an opaque type.
    //!
    //! \return raw shell handle
    virtual ShellHandle* getHandle() = 0;
};

}  // namespace Os

#endif  // OS_INTERFACES_SHELLINTERFACE_HPP_

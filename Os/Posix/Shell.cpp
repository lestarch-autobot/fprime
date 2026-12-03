// ======================================================================
// \title Os/Posix/Shell.cpp
// \brief posix implementation for Os::Shell
// ======================================================================
#include <Os/Posix/Shell.hpp>

#include <fcntl.h>
#include <poll.h>
#include <sys/resource.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include <cerrno>
#include <csignal>
#include <ctime>
#include <limits>
#ifdef __linux__
#include <sys/syscall.h>
#endif

namespace Os {
namespace Posix {
namespace Shell {

namespace {

constexpr int READ_END = 0;
constexpr int WRITE_END = 1;
//! Period at which a WAIT read checks whether the interpreter exited, and `close` whether it terminated
constexpr int POLL_PERIOD_MS = 10;
//! Exit status of a command that could not be executed, as `sh` reports it
constexpr int EXIT_NOT_EXECUTABLE = 127;

static_assert(sizeof(pid_t) <= sizeof(int), "pid_t must fit the handle");

//! Close a descriptor when set, and mark it unused
void closeDescriptor(int& descriptor) {
    if (descriptor != PosixShellHandle::INVALID) {
        (void)::close(descriptor);
        descriptor = PosixShellHandle::INVALID;
    }
}

//! Create a pipe whose ends are closed on exec
bool createPipe(int ends[2]) {
    if (::pipe(ends) != 0) {
        ends[READ_END] = PosixShellHandle::INVALID;
        ends[WRITE_END] = PosixShellHandle::INVALID;
        return false;
    }
    (void)::fcntl(ends[READ_END], F_SETFD, FD_CLOEXEC);
    (void)::fcntl(ends[WRITE_END], F_SETFD, FD_CLOEXEC);
    return true;
}

//! Map the errno of a failed pipe/fork to a status
ShellInterface::Status creationStatus(int error) {
    switch (error) {
        case EAGAIN:
        case EMFILE:
        case ENFILE:
        case ENOMEM:
            return ShellInterface::NO_MORE_RESOURCES;
        default:
            return ShellInterface::OTHER_ERROR;
    }
}

//! Child only: close every descriptor above standard error. Async-signal-safe.
void closeInheritedDescriptors() {
#if defined(__linux__) && defined(SYS_close_range)
    if (::syscall(SYS_close_range, STDERR_FILENO + 1, ~0U, 0) == 0) {
        return;
    }
#endif
    struct rlimit limit;
    long maximum = ::sysconf(_SC_OPEN_MAX);
    if ((::getrlimit(RLIMIT_NOFILE, &limit) == 0) && (limit.rlim_cur != RLIM_INFINITY) &&
        (limit.rlim_cur <= static_cast<rlim_t>(std::numeric_limits<int>::max()))) {
        maximum = static_cast<long>(limit.rlim_cur);
    }
    for (long descriptor = STDERR_FILENO + 1; descriptor < maximum; descriptor++) {
        (void)::close(static_cast<int>(descriptor));
    }
}

//! Child only: set up the standard streams and the process group, then become the interpreter. Never returns.
//! Only async-signal-safe functions are called: the parent may be multi-threaded.
[[noreturn]] void runInterpreter(const CHAR* command, int output_write, int error_write) {
    (void)::setpgid(0, 0);
    const int input = ::open("/dev/null", O_RDONLY);
    if ((input < 0) || (::dup2(input, STDIN_FILENO) < 0) || (::dup2(output_write, STDOUT_FILENO) < 0) ||
        (::dup2(error_write, STDERR_FILENO) < 0)) {
        ::_exit(EXIT_NOT_EXECUTABLE);
    }
    closeInheritedDescriptors();
    (void)::execl(INTERPRETER_PATH, "sh", "-c", command, static_cast<char*>(nullptr));
    ::_exit(EXIT_NOT_EXECUTABLE);
}

//! Check whether the interpreter has exited, without reaping it: its process (group) id stays reserved
bool interpreterExited(int pid) {
    siginfo_t info;
    info.si_pid = 0;
    const int status = ::waitid(P_PID, static_cast<id_t>(pid), &info, WEXITED | WNOHANG | WNOWAIT);
    return (status == 0) && (info.si_pid != 0);
}

//! Reap the interpreter when it has terminated
//! \return true when reaped: exit_status is then set
bool reapInterpreter(int pid, I32& exit_status) {
    siginfo_t info;
    info.si_pid = 0;
    const int status = ::waitid(P_PID, static_cast<id_t>(pid), &info, WEXITED | WNOHANG);
    if ((status != 0) || (info.si_pid == 0)) {
        return false;
    }
    exit_status = (info.si_code == CLD_EXITED) ? static_cast<I32>(info.si_status) : -static_cast<I32>(info.si_status);
    return true;
}

//! Sleep for a poll period
void pollDelay() {
    struct timespec delay;
    delay.tv_sec = 0;
    delay.tv_nsec = static_cast<long>(POLL_PERIOD_MS) * 1000 * 1000;
    (void)::nanosleep(&delay, nullptr);
}

}  // namespace

PosixShell::~PosixShell() {
    if (this->m_handle.m_pid != PosixShellHandle::INVALID) {
        I32 exit_status = 0;
        if (this->close(exit_status) != OP_OK) {
            // The process cannot be killed: release what can be released and abandon it
            this->releaseDescriptors();
            this->m_handle.m_pid = PosixShellHandle::INVALID;
        }
    }
}

void PosixShell::releaseDescriptors() {
    closeDescriptor(this->m_handle.m_descriptors[STDOUT]);
    closeDescriptor(this->m_handle.m_descriptors[STDERR]);
}

PosixShell::Status PosixShell::start(const CHAR* command) {
    if (this->m_handle.m_pid != PosixShellHandle::INVALID) {
        return INVALID_STATE;
    }
    int output_pipe[2] = {PosixShellHandle::INVALID, PosixShellHandle::INVALID};
    int error_pipe[2] = {PosixShellHandle::INVALID, PosixShellHandle::INVALID};
    Status status = OP_OK;
    pid_t pid = -1;
    if (not createPipe(output_pipe) || not createPipe(error_pipe)) {
        status = creationStatus(errno);
    } else {
        // Reads never block in the OS: waiting is done by read() below
        (void)::fcntl(output_pipe[READ_END], F_SETFL, O_NONBLOCK);
        (void)::fcntl(error_pipe[READ_END], F_SETFL, O_NONBLOCK);
        pid = ::fork();
        if (pid == 0) {
            runInterpreter(command, output_pipe[WRITE_END], error_pipe[WRITE_END]);
        } else if (pid < 0) {
            status = creationStatus(errno);
        }
    }
    // The parent never holds the write ends: a stream then ends when the command's side closes it
    closeDescriptor(output_pipe[WRITE_END]);
    closeDescriptor(error_pipe[WRITE_END]);
    if (status != OP_OK) {
        closeDescriptor(output_pipe[READ_END]);
        closeDescriptor(error_pipe[READ_END]);
        return status;
    }
    // Also set by the child: whichever runs first, the group exists before either continues. Fails harmlessly
    // (EACCES) when the child has already become the interpreter.
    (void)::setpgid(pid, pid);
    this->m_handle.m_pid = static_cast<int>(pid);
    this->m_handle.m_descriptors[STDOUT] = output_pipe[READ_END];
    this->m_handle.m_descriptors[STDERR] = error_pipe[READ_END];
    this->m_handle.m_ended[STDOUT] = false;
    this->m_handle.m_ended[STDERR] = false;
    return OP_OK;
}

PosixShell::Status PosixShell::read(Stream stream, U8* buffer, FwSizeType& size, WaitType wait) {
    const FwSizeType capacity = size;
    size = 0;
    if (this->m_handle.m_pid == PosixShellHandle::INVALID) {
        return NOT_OPENED;
    } else if (capacity == 0) {
        return INVALID_ARGUMENT;
    } else if (this->m_handle.m_ended[stream]) {
        return OP_OK;
    }
    const int descriptor = this->m_handle.m_descriptors[stream];
    const size_t request = (capacity <= static_cast<FwSizeType>(std::numeric_limits<ssize_t>::max()))
                               ? static_cast<size_t>(capacity)
                               : static_cast<size_t>(std::numeric_limits<ssize_t>::max());
    bool exited = false;
    // WAIT blocks for as long as the command runs without output: bounding it is the caller's choice of NO_WAIT
    while (true) {
        const ssize_t count = ::read(descriptor, buffer, request);
        if (count > 0) {
            size = static_cast<FwSizeType>(count);
            return OP_OK;
        } else if (count == 0) {
            this->m_handle.m_ended[stream] = true;
            return OP_OK;
        } else if (errno == EINTR) {
            continue;
        } else if ((errno != EAGAIN) && (errno != EWOULDBLOCK)) {
            return OTHER_ERROR;
        }
        // No output available. The pipe was empty after the interpreter was seen exited: the stream has ended,
        // even when a surviving descendant still holds it open.
        if (exited) {
            this->m_handle.m_ended[stream] = true;
            return OP_OK;
        }
        exited = interpreterExited(this->m_handle.m_pid);
        if (exited) {
            continue;  // Read once more for output written before the exit
        } else if (wait == NO_WAIT) {
            return WOULD_BLOCK;
        }
        struct pollfd poll_descriptor;
        poll_descriptor.fd = descriptor;
        poll_descriptor.events = POLLIN;
        poll_descriptor.revents = 0;
        (void)::poll(&poll_descriptor, 1, POLL_PERIOD_MS);
    }
}

PosixShell::Status PosixShell::close(I32& exit_status) {
    if (this->m_handle.m_pid == PosixShellHandle::INVALID) {
        return NOT_OPENED;
    }
    // The interpreter is not reaped yet (exited or not), so its process group id cannot have been reused: the
    // signal reaches only the interpreter and the members of its group. An empty group (ESRCH) is not an error.
    (void)::kill(-static_cast<pid_t>(this->m_handle.m_pid), SIGKILL);
    I32 reaped_status = 0;
    bool reaped = reapInterpreter(this->m_handle.m_pid, reaped_status);
    for (U32 waited_ms = 0; (not reaped) && (waited_ms < CLOSE_TIMEOUT_MS); waited_ms += POLL_PERIOD_MS) {
        pollDelay();
        reaped = reapInterpreter(this->m_handle.m_pid, reaped_status);
    }
    if (not reaped) {
        return OTHER_ERROR;
    }
    this->releaseDescriptors();
    this->m_handle.m_pid = PosixShellHandle::INVALID;
    exit_status = reaped_status;
    return OP_OK;
}

ShellHandle* PosixShell::getHandle() {
    return &this->m_handle;
}

}  // namespace Shell
}  // namespace Posix
}  // namespace Os

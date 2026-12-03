// ======================================================================
// \title Os/Stub/Shell.cpp
// \brief stub implementation for Os::Shell
// ======================================================================
#include <Os/Stub/Shell.hpp>

namespace Os {
namespace Stub {
namespace Shell {

StubShell::Status StubShell::start(const CHAR* command) {
    return Status::NOT_SUPPORTED;
}

StubShell::Status StubShell::read(Stream stream, U8* buffer, FwSizeType& size, WaitType wait) {
    return Status::NOT_OPENED;
}

StubShell::Status StubShell::close(I32& exit_status) {
    return Status::NOT_OPENED;
}

ShellHandle* StubShell::getHandle() {
    return &this->m_handle;
}

}  // namespace Shell
}  // namespace Stub
}  // namespace Os

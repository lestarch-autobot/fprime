// ======================================================================
// \title Os/test/ut/implementations/UtShell.cpp
// \brief TEST ONLY: UtShell and ShellTestInterceptor default implementations
// ======================================================================
#include <Os/test/ut/implementations/UtShell.hpp>
#include <Os/test/ut/interceptors/ShellTestInterceptor.hpp>

namespace Os {
namespace Test {

void ShellTestInterceptor::constructed(ShellInterface& /*real*/) {}

void ShellTestInterceptor::destructed(ShellInterface& /*real*/) {}

ShellTestInterceptor::Status ShellTestInterceptor::start(ShellInterface& real, const CHAR* command) {
    return real.start(command);
}

ShellTestInterceptor::Status ShellTestInterceptor::read(ShellInterface& real,
                                                        Stream stream,
                                                        U8* buffer,
                                                        FwSizeType& size,
                                                        WaitType wait) {
    return real.read(stream, buffer, size, wait);
}

ShellTestInterceptor::Status ShellTestInterceptor::close(ShellInterface& real, I32& exit_status) {
    return real.close(exit_status);
}

ShellHandle* ShellTestInterceptor::getHandle(ShellInterface& real) {
    return real.getHandle();
}

}  // namespace Test

namespace Ut {
namespace Shell {

using Os::Test::ShellTestInterceptor;

UtShell::UtShell() {
    ShellTestInterceptor* interceptor = ShellTestInterceptor::getInstalled();
    if (interceptor != nullptr) {
        interceptor->constructed(this->m_real);
    }
}

UtShell::~UtShell() {
    ShellTestInterceptor* interceptor = ShellTestInterceptor::getInstalled();
    if (interceptor != nullptr) {
        interceptor->destructed(this->m_real);
    }
}

UtShell::Status UtShell::start(const CHAR* command) {
    ShellTestInterceptor* interceptor = ShellTestInterceptor::getInstalled();
    return (interceptor != nullptr) ? interceptor->start(this->m_real, command) : this->m_real.start(command);
}

UtShell::Status UtShell::read(Stream stream, U8* buffer, FwSizeType& size, WaitType wait) {
    ShellTestInterceptor* interceptor = ShellTestInterceptor::getInstalled();
    return (interceptor != nullptr) ? interceptor->read(this->m_real, stream, buffer, size, wait)
                                    : this->m_real.read(stream, buffer, size, wait);
}

UtShell::Status UtShell::close(I32& exit_status) {
    ShellTestInterceptor* interceptor = ShellTestInterceptor::getInstalled();
    return (interceptor != nullptr) ? interceptor->close(this->m_real, exit_status) : this->m_real.close(exit_status);
}

ShellHandle* UtShell::getHandle() {
    ShellTestInterceptor* interceptor = ShellTestInterceptor::getInstalled();
    return (interceptor != nullptr) ? interceptor->getHandle(this->m_real) : this->m_real.getHandle();
}

}  // namespace Shell
}  // namespace Ut
}  // namespace Os

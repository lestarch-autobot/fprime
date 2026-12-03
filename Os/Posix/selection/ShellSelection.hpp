// ======================================================================
// \title config/ShellSelection.hpp
// \brief selection of Posix::Shell::PosixShell as the Os::Shell implementation
//
// Supplied as one of the CONFIGURATION_HEADERS of the implementation module: the build system places this file at
// config/ShellSelection.hpp when that implementation is chosen (CHOOSES_IMPLEMENTATIONS in register_fprime_config).
// Os/Shell.hpp then defines Os::Shell as Os::ShellCommon<Os::Selected::Shell>.
// ======================================================================
#ifndef CONFIG_SHELLSELECTION_HPP
#define CONFIG_SHELLSELECTION_HPP

#include <Os/Posix/Shell.hpp>

namespace Os {
namespace Selected {
using Shell = Posix::Shell::PosixShell;
}  // namespace Selected
}  // namespace Os

#endif  // CONFIG_SHELLSELECTION_HPP

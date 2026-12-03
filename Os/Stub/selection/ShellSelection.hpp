// ======================================================================
// \title config/ShellSelection.hpp
// \brief selection of Stub::Shell::StubShell as the Os::Shell implementation
//
// Supplied as one of the CONFIGURATION_HEADERS of the implementation module: the build system places this file at
// config/ShellSelection.hpp when that implementation is chosen (CHOOSES_IMPLEMENTATIONS in register_fprime_config).
// Os/Shell.hpp then defines Os::Shell as Os::ShellCommon<Os::Selected::Shell>.
// ======================================================================
#ifndef CONFIG_SHELLSELECTION_HPP
#define CONFIG_SHELLSELECTION_HPP

#include <Os/Stub/Shell.hpp>

namespace Os {
namespace Selected {
using Shell = Stub::Shell::StubShell;
}  // namespace Selected
}  // namespace Os

#endif  // CONFIG_SHELLSELECTION_HPP

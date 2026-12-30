#!/usr/bin/env python3
"""rustc_wrapper.py:

Cargo runs this in place of rustc (RUSTC_WRAPPER) for every package of a Rust archive, see rust_archive.py. It passes the
compiler and its arguments on, and adds the arguments in FPRIME_RUSTC_ARGUMENTS, a JSON list. A wrapper that the user set in
the environment, FPRIME_RUSTC_WRAPPER, runs the resulting command.

It also leaves out the static library of spacewasm_c_api, and of no other package. That package declares a `staticlib` beside
its `rlib`. Cargo builds both, nothing uses the first, and it cannot be built without a panic handler of its own. An empty
library stands in for it, because cargo builds a package again when a file it expects is missing.
Delete NO_STATIC_LIBRARY and all that uses it once a spacewasm release has a C API package that is only an `rlib`:
https://github.com/nasa/spacewasm/issues/264
"""

import json
import os
import subprocess
import sys
from pathlib import Path

NO_STATIC_LIBRARY = "spacewasm_c_api"
EMPTY_LIBRARY = b"!<arch>\n"


def without_static_library(arguments):
    """The arguments without the crate type `staticlib`"""
    index = arguments.index("staticlib")
    return arguments[: index - 1] + arguments[index + 1 :]


def write_stand_in(arguments):
    """Write an empty library where rustc would write the static library"""
    # Open files are passed on because rustc looks for those of cargo's job server
    names = subprocess.run(
        [*arguments, "--print=file-names"],
        stdout=subprocess.PIPE,
        text=True,
        check=True,
        close_fds=False,
    ).stdout.split()
    directory = Path(arguments[arguments.index("--out-dir") + 1])
    for name in names:
        if not name.endswith(".rlib"):
            (directory / name).write_bytes(EMPTY_LIBRARY)


def main():
    command = sys.argv[1:]
    package = os.environ.get("CARGO_PKG_NAME")
    if package == NO_STATIC_LIBRARY and "staticlib" in command:
        write_stand_in(command)
        command = without_static_library(command)
    if package:  # Otherwise cargo asks for properties of the compiler
        command += json.loads(os.environ.get("FPRIME_RUSTC_ARGUMENTS", "[]"))
    user_wrapper = os.environ.get("FPRIME_RUSTC_WRAPPER")
    if user_wrapper:
        command.insert(0, user_wrapper)
    os.execvp(command[0], command)


if __name__ == "__main__":
    main()

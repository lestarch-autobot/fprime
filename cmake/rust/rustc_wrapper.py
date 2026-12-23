#!/usr/bin/env python3
"""rustc_wrapper.py:

Cargo runs this in place of rustc (RUSTC_WRAPPER) when it builds a Rust archive, see rust_archive.py. The compiler and its
arguments are passed on, except that:

- A dependency that declares a static library beside its `rlib` is only built as `rlib`. Cargo builds every crate type a
  dependency declares, but nothing uses this static library, and that of a `no_std` crate needs a panic handler of its own.
  An empty library takes its place, because cargo builds a package again when a file it expects is missing.
- The arguments in FPRIME_RUSTC_ARGUMENTS, a JSON list, are added.

A wrapper that the user set for cargo, FPRIME_RUSTC_WRAPPER, runs the resulting command.
"""

import json
import os
import subprocess
import sys
from pathlib import Path

STATIC_LIBRARY = "--crate-type=staticlib"
EMPTY_LIBRARY = b"!<arch>\n"


def join_crate_types(arguments):
    """The arguments with each crate type in one argument with its option"""
    options = []
    for option in arguments:
        if options and options[-1] == "--crate-type":
            option = f"--crate-type={option}"
            options.pop()
        options.append(option)
    return options


def rustc_command(arguments, environment):
    """The command to run for the command line and environment that cargo supplies"""
    if "CARGO_PKG_NAME" not in environment:  # Cargo asks for properties of the compiler
        return arguments
    options = join_crate_types(arguments)
    if "CARGO_PRIMARY_PACKAGE" not in environment and "--crate-type=rlib" in options:
        options = [item for item in options if item != STATIC_LIBRARY]
    return options + json.loads(environment.get("FPRIME_RUSTC_ARGUMENTS", "[]"))


def write_unused_library(command):
    """Write an empty library where the command would write its static library"""
    names = [item for item in command if not item.startswith("--crate-type=")]
    names += [STATIC_LIBRARY, "--print=file-names"]
    name = subprocess.run(names, stdout=subprocess.PIPE, text=True, check=True).stdout
    directory = command[command.index("--out-dir") + 1]
    (Path(directory) / name.strip()).write_bytes(EMPTY_LIBRARY)


def main():
    command = rustc_command(sys.argv[1:], os.environ)
    before, after = (join_crate_types(item) for item in (sys.argv[1:], command))
    if STATIC_LIBRARY in before and STATIC_LIBRARY not in after:
        write_unused_library(command)
    inner = os.environ.get("FPRIME_RUSTC_WRAPPER")
    command = [inner, *command] if inner else command
    os.execvp(command[0], command)


if __name__ == "__main__":
    main()

#!/usr/bin/env python3
"""rustc_wrapper.py:

Cargo runs this in place of rustc (RUSTC_WRAPPER) when it builds a Rust archive, see rust_archive.py. The compiler and its
arguments are passed on, except that:

- A dependency that declares a static library beside its `rlib` is only built as `rlib`. Cargo builds every crate type a
  dependency declares, but nothing uses this static library, and that of a `no_std` crate needs a panic handler of its own.
- The arguments in FPRIME_RUSTC_ARGUMENTS, a JSON list, are added.
"""

import json
import os
import sys


def rustc_command(arguments, environment):
    """The command to run for the command line and environment that cargo supplies"""
    if "CARGO_PKG_NAME" not in environment:  # Cargo asks for properties of the compiler
        return arguments
    options = []
    for option in arguments:
        if options and options[-1] == "--crate-type":
            option = f"--crate-type={option}"
            options.pop()
        options.append(option)
    if "CARGO_PRIMARY_PACKAGE" not in environment and "--crate-type=rlib" in options:
        options = [item for item in options if item != "--crate-type=staticlib"]
    return options + json.loads(environment.get("FPRIME_RUSTC_ARGUMENTS", "[]"))


if __name__ == "__main__":
    inner = os.environ.get("FPRIME_RUSTC_WRAPPER")
    command = ([inner] if inner else []) + rustc_command(sys.argv[1:], os.environ)
    os.execvp(command[0], command)

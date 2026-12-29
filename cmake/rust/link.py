#!/usr/bin/env python3
"""link.py:

Runs the link of a binary that has a Rust archive, and fails, without leaving the binary, when the link takes Rust code from
elsewhere, for example from a Rust static library built outside of F Prime. Two such libraries link without an error unless
they happen to define the same symbol. CMake puts this script in front of the link command, see cmake/rust.cmake.

The link command makes the linker list the files it uses (`-t`), so the result does not depend on what the binary or a
library still says about its origin. An object file is from Rust if rustc named it, or if it holds the compiler version that rustc writes
into every ELF object file. The link also fails if the linker does not list the Rust archive: then the list cannot be trusted.

Usage: link.py <Rust archive> <binary> <link command>...
"""

import mmap
import re
import subprocess
import sys
from pathlib import Path

# GNU ld: (libx.a)member.o, others: libx.a(member.o), Apple's: libx.a[3](member.o)
MEMBER = re.compile(
    r"\((?P<gnu>.+?)\)(?P<gnu_member>.+)|(?P<file>.+?)(\[[^]]*\])*\((?P<member>[^()]+)\)"
)
# GNU ld before 2.31, for a library given by name: -lx (/lib/libx.so)
NAMED_LIBRARY = re.compile(r"-l.* \((.+)\)")
SHARED_LIBRARY = re.compile(r"\.(so|dylib|tbd)(\.|$)")
RUST_OBJECT = ".rcgu.o"
RUST_VERSION = b"rustc version "


def linked_files(trace):
    """The files a linker used, each with the names of the members it took from it, and the lines that are something else"""
    archives, objects, other = {}, {}, []
    for line in trace.splitlines():
        line = NAMED_LIBRARY.sub(r"\1", line)
        match = MEMBER.fullmatch(line)
        if match:
            archive = match["gnu"] or match["file"]
            archives.setdefault(archive, []).append(
                match["gnu_member"] or match["member"]
            )
        elif Path(line).is_file():
            objects[line] = [Path(line).name]
        else:
            other.append(line)
    # A linker that does not list members leaves only names of archives. All of them count as used then
    if archives:
        objects = {
            name: members for name, members in objects.items() if not is_archive(name)
        }
    return {**objects, **archives}, other


def is_archive(path):
    with open(path, "rb") as file:
        return file.read(8) in (b"!<arch>\n", b"!<thin>\n")


def is_rust(path, members):
    """Whether rustc made an object file, or one in an archive"""
    if any(member.endswith(RUST_OBJECT) for member in members):
        return True
    with open(path, "rb") as file, mmap.mmap(
        file.fileno(), 0, access=mmap.ACCESS_READ
    ) as content:
        return content.find(RUST_VERSION) != -1


def check(archive, trace):
    """Check what a linker used. Returns why it is not acceptable, None if it is, and the lines that are not from the trace"""
    files, other = linked_files(trace)
    archive = Path(archive).resolve()
    foreign = [name for name in files if Path(name).resolve() != archive]
    if len(foreign) == len(files):
        return (
            f"the linker does not list {archive} among the files it used, so its Rust code cannot be checked",
            other,
        )
    rust = [
        name
        for name in foreign
        if not SHARED_LIBRARY.search(name) and is_rust(name, files[name])
    ]
    if rust:
        return (
            f"it links Rust code that is not from its Rust archive: {', '.join(rust)}. Register the Rust code with "
            "register_fprime_rust_crate instead of linking a Rust static library"
        ), other
    return None, other


def main():
    archive, binary, *command = sys.argv[1:]
    link = subprocess.run(
        command,
        stdout=subprocess.PIPE,
        text=True,
        errors="replace",
        check=False,
    )
    if link.returncode != 0:
        print(*linked_files(link.stdout)[1], sep="\n")
        return link.returncode
    try:
        reason, other = check(archive, link.stdout)
    except (OSError, ValueError) as error:  # ValueError: an empty file
        reason, other = f"the files it links cannot be checked: {error}", []
    for line in other:
        print(line)
    if reason:
        Path(binary).unlink()
        print(f"[ERROR] {binary}: {reason}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())

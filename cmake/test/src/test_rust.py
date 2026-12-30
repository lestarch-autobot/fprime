"""
test_rust.py:

Tests of Rust archives: the one Rust static library F Prime builds for each binary that depends on Rust crates.
"""

import importlib.util
import os
import platform
import re
import stat
import subprocess
import sys
from pathlib import Path

import pytest

from . import cmake
from . import settings

SOURCE = settings.DATA_DIR / "TestRust"
SPACEWASM_LOCK = (
    settings.FRAMEWORK_PATH / "Svc/WasmSequencer/fprime_spacewasm/Cargo.lock"
)
CRATES_IO = "registry+https://github.com/rust-lang/crates.io-index"


def load_script(name):
    """Import a script of the build system"""
    path = settings.FRAMEWORK_PATH / "cmake/rust" / f"{name}.py"
    spec = importlib.util.spec_from_file_location(name, path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


rust_archive = load_script("rust_archive")
WRAPPER = settings.FRAMEWORK_PATH / "cmake/rust/rustc_wrapper.py"
link = load_script("link")


def rust_build(name, targets, **options):
    """Build targets of the TestRust project with the given options"""
    arguments = {
        "FPRIME_FRAMEWORK_PATH": settings.FRAMEWORK_PATH,
        "FPRIME_PROJECT_ROOT": settings.DATA_DIR,
        "FPRIME_PLATFORM": platform.system(),
    }
    arguments.update(options)
    return cmake.get_build(name, SOURCE, arguments, make_targets=targets)


def fake_cargo(version):
    """A cargo that only reports its version"""
    path = cmake.stable_directory(f"cargo-{version}") / "cargo"
    path.write_text(
        f"#!/bin/sh\necho 'cargo {version} (0 2025-01-01)'\necho 'host: x86_64-unknown-linux-gnu'\n"
    )
    path.chmod(path.stat().st_mode | stat.S_IXUSR)
    return path


EXECUTABLES = ["TestRustUnified", "TestRustNoStd", "TestRustNone", "TestRustPlain"]
BUILD = rust_build("RUST", EXECUTABLES)
DEBUG_BUILD = rust_build("RUST_DEBUG", ["TestRustNoStd"], CMAKE_BUILD_TYPE="Debug")
NO_STD_CLAIM_BUILD = rust_build(
    "RUST_NO_STD_CLAIM", ["TestRustPlain"], TEST_NO_STD_CLAIM="ON"
)
SECOND = "-C codegen-units=1"
SECOND_LIBRARY_BUILDS = [
    rust_build(name, ["TestRustNoStd"], TEST_SECOND_LIBRARY=arguments, **options)
    for name, arguments, options in [
        ("RUST_SECOND_PANICS", "--cfg can_panic", {}),
        ("RUST_SECOND", SECOND, {}),
        ("RUST_SECOND_STRIPPED", SECOND, {"TEST_SECOND_STRIP": "-S;-x"}),
        ("RUST_SECOND_BINARY_STRIPPED", SECOND, {"CMAKE_EXE_LINKER_FLAGS": "-s"}),
    ]
]
SECOND_PANICS, SECOND_PLAIN, SECOND_STRIPPED, SECOND_BINARY = SECOND_LIBRARY_BUILDS
STRIPPED_BUILD = rust_build(
    "RUST_STRIPPED", ["TestRustNoStd"], CMAKE_EXE_LINKER_FLAGS="-s"
)
NINJA_BUILD = rust_build("RUST_NINJA", [], **{"CMAKE_GENERATOR:INTERNAL": "Ninja"})
TARGET_NAME_BUILD = rust_build("RUST_TARGET_NAME", [], TEST_CRATE_TARGET="test_no_std")
ENVIRONMENT_CONFLICT_BUILD = rust_build(
    "RUST_ENVIRONMENT_CONFLICT", [], TEST_ENVIRONMENT_CONFLICT="ON"
)
NO_CARGO_BUILD = rust_build("RUST_NO_CARGO", [], CARGO="CARGO-NOTFOUND")
OLD_CARGO_BUILD = rust_build("RUST_OLD_CARGO", [], CARGO=fake_cargo("1.80.0"))
GENERATOR_BUILD = rust_build("RUST_GENERATOR", [], TEST_GENERATOR="Xcode")
TRIPLE_BUILD = rust_build("RUST_TRIPLE", [], RUST_TARGET_TRIPLE="no-such-target")
if platform.system() != "Darwin":  # Shared modules are not supported on macOS
    SHARED_BUILD = rust_build(
        "RUST_SHARED",
        ["TestRustUnified", "TestRustLoadedMODULE", "TestRustLoadedSHARED"],
        BUILD_SHARED_LIBS="ON",
    )


def executable(build, name):
    return build["build"] / "bin" / platform.system() / name


def run(*command):
    return subprocess.run(command, capture_output=True, text=True, check=True).stdout


def rust_libraries(path):
    """How many copies of the Rust core library, and how many symbols of the standard library, a binary holds"""
    symbols = subprocess.run(
        ["nm", path], capture_output=True, text=True, check=True
    ).stdout
    core = re.findall(r" [Tt] \S*4core9panicking9panic_fmt\S*$", symbols, re.M)
    std = re.findall(r"_RNv\w*Cs\w+_3std|_ZN3std", symbols)
    return len(core), len(std)


def errors(build):
    """Standard error of a configuration, on one line"""
    return " ".join("".join(build["cmake"][2]).split())


def test_one_archive_for_all_crates(RUST):
    """Crates of several modules, with and without the standard library, share one core library"""
    cmake.assert_process_success(RUST)
    path = executable(RUST, "TestRustUnified")
    assert run(path) == "std 25\nno_std 7\n"
    core, std = rust_libraries(path)
    assert core == 1
    assert std > 0


def test_no_job_server_warning(RUST):
    """Neither cargo nor rustc warns that it cannot use the job server of make or cargo"""
    _, output, messages = RUST["targets"]["TestRustUnified"]
    assert "Compiling spacewasm_c_api" in "".join(messages)
    assert "jobserver" not in "".join(output + messages)


def test_spacewasm_keeps_its_pins(RUST):
    """Cargo builds the packages of Svc_WasmSequencer from the source, and checks the checksum, that F Prime pins"""
    fields = ("name", "version", "source", "checksum")
    lock = RUST["build"] / "rust" / "TestRustUnified" / "Cargo.lock"
    pinned, used = (
        [[item.get(field) for field in fields] for item in rust_archive.read_lock(path)]
        for path in (SPACEWASM_LOCK, lock)
    )
    assert sum(item[3] is not None for item in pinned) == 3
    assert [item for item in pinned if item not in used] == []


def test_source_paths(RUST):
    """The archive names sources from the root of their project or package, and is rebuilt when they change"""
    archive = RUST["build"] / "rust" / "TestRustUnified"
    text = executable(RUST, "TestRustUnified").read_bytes()
    assert b"TestRust/test_no_std/src/lib.rs" in text
    assert str(SOURCE).encode() not in text
    assert b"/registry/src/" not in text
    inputs = (archive / "archive.d").read_text().split(": ")[1].split()
    assert {
        str(SOURCE / name)
        for name in ("test_std/src/value.rs", "test_no_std/src/lib.rs")
    } <= set(inputs)


def test_archive_without_standard_library(RUST):
    """Crates that do not use the standard library do not bring it in"""
    path = executable(RUST, "TestRustNoStd")
    assert run(path) == "no_std 7\n"
    assert rust_libraries(path) == (1, 0)


def test_no_archive_without_crates(RUST):
    """An executable that depends on no crate has no archive"""
    assert executable(RUST, "TestRustNone").exists()
    assert not (RUST["build"] / "rust" / "TestRustNone").exists()


def test_plain_cmake_executable(RUST):
    """An executable not registered with F Prime gets its archive, also for a conditional dependency declared after it.
    The archive holds the crate of a dependency whose condition is false too: conditions are not known in time"""
    path = executable(RUST, "TestRustPlain")
    assert run(path) == "std 25\n"
    assert rust_libraries(path)[0] == 1
    lock = RUST["build"] / "rust" / "TestRustPlain" / "Cargo.lock"
    assert "test_no_std" in {item["name"] for item in rust_archive.read_lock(lock)}


def test_unused_crate_is_not_linked(RUST):
    """The linker leaves out a crate that nothing calls, as it does for a C++ library. The crate may call functions that the
    binary does not have: a topology defines the port calls only of the components it uses"""
    symbols = run("nm", executable(RUST, "TestRustPlain"))
    assert "test_std_value" in symbols
    assert "test_no_std_value" not in symbols


def test_debug_uses_dev_profile(RUST_DEBUG):
    """A Debug build uses cargo's dev profile"""
    cmake.assert_process_success(RUST_DEBUG)
    archives = (RUST_DEBUG["build"] / "rust").rglob("target/*/*/libfprime_rust_*.a")
    assert [path.parent.name for path in archives] == ["debug"]


def test_shared_libraries_use_the_archive_of_the_executable(request):
    """With shared modules, the process still holds one core library: that of the executable"""
    if platform.system() == "Darwin":
        pytest.skip("Shared modules are not supported on macOS")
    build = request.getfixturevalue("RUST_SHARED")
    cmake.assert_process_success(build)
    path = executable(build, "TestRustUnified")
    assert run(path) == "std 25\nno_std 7\n"
    assert rust_libraries(path)[0] == 1
    libraries = [
        library
        for library in (build["build"] / "lib" / platform.system()).glob("*.so")
        if "Loaded" not in library.name
    ]
    assert len(libraries) > 3
    assert {rust_libraries(library) for library in libraries} == {(0, 0)}


@pytest.mark.parametrize("library_type", ["MODULE", "SHARED"])
def test_library_without_executable_has_an_archive(request, library_type):
    """A library that no executable links holds its Rust code, so that any program can load it"""
    if platform.system() == "Darwin":
        pytest.skip("Shared modules are not supported on macOS")
    build = request.getfixturevalue("RUST_SHARED")
    name = f"libTestRustLoaded{library_type}.so"
    library = build["build"] / "lib" / platform.system() / name
    assert rust_libraries(library)[0] == 1
    program = f"import ctypes; print(ctypes.CDLL('{library}').loadedValue())"
    assert run(sys.executable, "-c", program) == "25\n"


def test_false_no_std_claim_fails(RUST_NO_STD_CLAIM):
    """A crate registered as NO_STD that uses the standard library fails the build"""
    return_code, stdout, stderr = RUST_NO_STD_CLAIM["targets"]["TestRustPlain"]
    assert return_code != 0
    assert "`panic_impl`" in "".join(stdout + stderr)


@pytest.mark.parametrize(
    "fixture",
    [
        "RUST_SECOND_PANICS",
        "RUST_SECOND",
        "RUST_SECOND_STRIPPED",
        "RUST_SECOND_BINARY_STRIPPED",
    ],
)
def test_second_static_library_fails(request, fixture):
    """An executable that links Rust code outside of its archive fails the build and is deleted, also if the code brings no
    second core library, or if the library or the executable is stripped"""
    build = request.getfixturevalue(fixture)
    return_code, stdout, stderr = build["targets"]["TestRustNoStd"]
    output = "".join(stdout + stderr)
    assert return_code != 0
    assert re.search("not from its Rust archive: .*libsecond.a", output)
    assert not executable(build, "TestRustNoStd").exists()


def test_stripped_executable(RUST_STRIPPED):
    """An executable that the linker strips passes the check of the link"""
    cmake.assert_process_success(RUST_STRIPPED, warnings_ok=True)
    assert run(executable(RUST_STRIPPED, "TestRustNoStd")) == "no_std 7\n"


@pytest.mark.parametrize(
    "trace",
    [
        "/lib/crt1.o\nliba.a\n(liba.a)x.o\nlibb.a\n",  # GNU ld
        "/lib/crt1.o\n(liba.a)x.o\n-lc (libc.so)\n",  # GNU ld 2.30
        "/lib/crt1.o\nliba.a(x.o)\n",  # gold, lld
        "/lib/crt1.o\nliba.a[3](x.o)\n",  # ld64
        "/lib/crt1.o\nliba.a\n",  # A linker that does not list members
    ],
)
def test_link_trace(tmp_path, monkeypatch, trace):
    """The files a link used are found in the output of each linker, apart from messages"""
    monkeypatch.chdir(tmp_path)
    for name in ("crt1.o", "liba.a", "libb.a", "libc.so"):
        (tmp_path / name).write_bytes(b"!<arch>\n" if name.endswith("a") else b"object")
    files, other = link.linked_files(trace.replace("/lib/", "") + "a message\n")
    assert set(files) - {"libc.so"} == {"crt1.o", "liba.a"}
    assert other == ["a message"]


def test_generator_without_link_check_warns(RUST_GENERATOR):
    """A generator that does not run the check of the link is reported when the project is configured"""
    assert "Xcode does not run the check" in errors(RUST_GENERATOR)


def test_link_without_archive_in_trace(tmp_path):
    """A linker that does not list the archive fails the link: nothing is known about the other files either"""
    reason, _ = link.check(tmp_path / "liba.a", "")
    assert "cannot be checked" in reason


def test_target_named_like_a_directory_fails(RUST_TARGET_NAME):
    """DEPENDS takes the name of a directory for a path, so a crate target cannot have it"""
    assert RUST_TARGET_NAME["cmake"][0] != 0
    assert "test_no_std is the name of a file or directory" in errors(RUST_TARGET_NAME)


@pytest.mark.parametrize(
    "package,expected",
    [
        ("spacewasm_c_api", "--crate-type rlib --added"),
        ("another", "--crate-type staticlib --crate-type rlib --added"),
        (None, "--crate-type staticlib --crate-type rlib"),
    ],
)
def test_wrapper_changes_crate_type_of_one_package(tmp_path, package, expected):
    """Only spacewasm_c_api loses its static library. Questions to the compiler, without a package, are not changed"""
    rustc = tmp_path / "rustc"
    rustc.write_text(
        '#!/bin/sh\nfor last; do :; done\n[ "$last" = --print=file-names ] && echo a.a a.rlib || echo "$@"\n'
    )
    rustc.chmod(0o755)
    environment = {**os.environ, "FPRIME_RUSTC_ARGUMENTS": '["--added"]'}
    if package:
        environment["CARGO_PKG_NAME"] = package
    command = [sys.executable, WRAPPER, rustc, "--out-dir", tmp_path]
    command += "--crate-type staticlib --crate-type rlib".split()
    output = subprocess.check_output(command, env=environment, text=True)
    assert output == f"--out-dir {tmp_path} {expected}\n"
    assert (tmp_path / "a.a").exists() == (package == "spacewasm_c_api")


def build_with_ninja(build, target):
    """Build a target and return the output"""
    return run("cmake", "--build", str(build["build"]), "--target", target)


def test_rebuild_only_what_changed(RUST_NINJA):
    """A second build does nothing, and a change to one crate does not compile the crates it does not affect"""
    cmake.assert_process_success(RUST_NINJA)
    name = "TestRustUnified"
    assert "Compiling spacewasm_c_api" in build_with_ninja(RUST_NINJA, name)
    assert "no work to do" in build_with_ninja(RUST_NINJA, name)
    os.utime(SOURCE / "test_std" / "src" / "lib.rs")
    compiled = re.findall(r"Compiling (\S+)", build_with_ninja(RUST_NINJA, name))
    assert compiled == ["test-std", f"fprime_rust_{name}"]


@pytest.mark.parametrize(
    "variable", ["RUSTC_WRAPPER", "CARGO_BUILD_RUSTC_WRAPPER", None]
)
def test_wrapper_of_the_user(RUST_NINJA, tmp_path, monkeypatch, variable):
    """A program set in the environment runs the compiler. One set in cargo's configuration files does not"""

    def wrapper(name):
        program = tmp_path / name
        program.write_text(f'#!/bin/sh\necho "$@" >> "{program}.log"\nexec "$@"\n')
        program.chmod(0o755)
        return program

    def compiled(name):
        log = tmp_path / f"{name}.log"
        return log.exists() and "--crate-name test_no_std" in log.read_text()

    configuration = RUST_NINJA["build"] / ".cargo" / "config.toml"
    configuration.parent.mkdir(exist_ok=True)
    configuration.write_text(f'[build]\nrustc-wrapper = "{wrapper("configured")}"\n')
    monkeypatch.delenv("RUSTC_WRAPPER", raising=False)
    monkeypatch.delenv("CARGO_BUILD_RUSTC_WRAPPER", raising=False)
    if variable:
        monkeypatch.setenv(variable, str(wrapper("environment")))
    os.utime(SOURCE / "test_no_std" / "src" / "lib.rs")
    output = build_with_ninja(RUST_NINJA, "TestRustNoStd")
    configuration.unlink()
    assert "Compiling test_no_std" in output
    assert compiled("environment") == bool(variable)
    assert not compiled("configured")


def test_environment_conflict_fails(RUST_ENVIRONMENT_CONFLICT):
    """Two crates of one archive cannot need different values of an environment variable"""
    assert RUST_ENVIRONMENT_CONFLICT["cmake"][0] != 0
    assert "TEST_RUST_VALUE=5, TEST_RUST_VALUE=6" in errors(RUST_ENVIRONMENT_CONFLICT)


@pytest.mark.parametrize(
    "fixture,reason",
    [
        ("RUST_NO_CARGO", "cargo not found"),
        ("RUST_OLD_CARGO", "cargo 1.80.0 at .* is older than the 1.81"),
    ],
)
def test_unusable_cargo(request, fixture, reason):
    """Without a usable cargo, Svc_WasmSequencer is left out, and an executable that needs a crate is an error"""
    build = request.getfixturevalue(fixture)
    return_code, stdout, _ = build["cmake"]
    assert "Svc_WasmSequencer disabled: cargo" in "".join(stdout)
    assert return_code != 0
    assert re.search(
        f"depends on the Rust crate TestRust_.*Crate: {reason}", errors(build)
    )


def test_target_triple(RUST_TRIPLE):
    """RUST_TARGET_TRIPLE selects the target, and one that rustc cannot build for is an error"""
    assert RUST_TRIPLE["cmake"][0] != 0
    assert "rustc cannot build for no-such-target" in errors(RUST_TRIPLE)


def write_lock(directory, name, *packages):
    """Write the lock file of a crate that depends on third-party packages, given as name and version"""
    path = directory / f"{name}.lock"
    third_party = [
        {
            "name": package,
            "version": version,
            "source": CRATES_IO,
            "checksum": f"sum-{version}",
            "dependencies": [],
        }
        for package, version in packages
    ]
    own = {
        "name": name,
        "version": "0.1.0",
        "dependencies": [package for package, _ in packages],
    }
    rust_archive.write_lock(path, [own, *third_party])
    return path


def test_merge_keeps_pins(tmp_path):
    """Merged lock files keep each crate's versions, and dependencies on packages of one name stay apart"""
    merged = rust_archive.merge_locks(
        [
            write_lock(tmp_path, "a", ("syn", "1.0.5"), ("libm", "0.2.16")),
            write_lock(tmp_path, "b", ("syn", "2.0.1"), ("libm", "0.2.16")),
        ]
    )
    versions = sorted((item["name"], item["version"]) for item in merged)
    assert versions == [
        ("a", "0.1.0"),
        ("b", "0.1.0"),
        ("libm", "0.2.16"),
        ("syn", "1.0.5"),
        ("syn", "2.0.1"),
    ]
    dependencies = {item["name"]: item["dependencies"] for item in merged}
    assert dependencies["a"] == ["syn 1.0.5", "libm 0.2.16"]
    assert dependencies["b"] == ["syn 2.0.1", "libm 0.2.16"]


@pytest.mark.parametrize(
    "first,second", [("1.2.3", "1.3.0"), ("0.2.15", "0.2.16"), ("0.8.0-rc.5", "0.8.0")]
)
def test_merge_rejects_different_pins(tmp_path, first, second):
    """Crates that pin different versions where cargo can use one are an error that names both"""
    locks = [
        write_lock(tmp_path, "a", ("dep", first)),
        write_lock(tmp_path, "b", ("dep", second)),
    ]
    with pytest.raises(rust_archive.ArchiveError) as error:
        rust_archive.merge_locks(locks)
    assert f"dep is locked at {first} by {locks[0]}" in str(error.value)
    assert f"at {second} by {locks[1]}" in str(error.value)

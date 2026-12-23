"""
test_rust.py:

Tests of Rust archives: the one Rust static library F Prime builds for each binary that depends on Rust crates.
"""

import importlib.util
import platform
import re
import stat
import subprocess
import sys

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
rustc_wrapper = load_script("rustc_wrapper")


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
INCREMENTAL = cmake.stable_directory("rust-incremental")
SECOND_PANICS_BUILD, SECOND_BUILD, SECOND_INCREMENTAL_BUILD = (
    rust_build(name, ["TestRustNoStd"], TEST_SECOND_LIBRARY=arguments)
    for name, arguments in [
        ("RUST_SECOND_PANICS", "--cfg can_panic"),
        ("RUST_SECOND", "-C codegen-units=1"),
        ("RUST_SECOND_INCREMENTAL", f"-C incremental={INCREMENTAL}"),
    ]
)
TARGET_NAME_BUILD = rust_build("RUST_TARGET_NAME", [], TEST_CRATE_TARGET="test_no_std")
ENVIRONMENT_CONFLICT_BUILD = rust_build(
    "RUST_ENVIRONMENT_CONFLICT", [], TEST_ENVIRONMENT_CONFLICT="ON"
)
NO_CARGO_BUILD = rust_build("RUST_NO_CARGO", [], CARGO="CARGO-NOTFOUND")
OLD_CARGO_BUILD = rust_build("RUST_OLD_CARGO", [], CARGO=fake_cargo("1.80.0"))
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
    """An executable not registered with F Prime gets its archive, also for a conditional dependency declared after it"""
    path = executable(RUST, "TestRustPlain")
    assert run(path) == "std 25\n"
    assert rust_libraries(path)[0] == 1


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
    "fixture,core_copies",
    [("RUST_SECOND_PANICS", 2), ("RUST_SECOND", 1), ("RUST_SECOND_INCREMENTAL", 1)],
)
def test_second_static_library_fails(request, fixture, core_copies):
    """An executable that links Rust code outside of its archive fails the build and is deleted, even if the code brings no
    second core library"""
    if platform.system() == "Darwin" and core_copies == 1:
        pytest.skip("Mach-O executables do not name the object files they are made of")
    build = request.getfixturevalue(fixture)
    return_code, stdout, stderr = build["targets"]["TestRustNoStd"]
    output = " ".join(" ".join(stdout + stderr).split())
    assert return_code != 0
    assert "Rust code that is not from its Rust archive" in output
    assert f"copies of the Rust core library: {core_copies};" in output
    assert not executable(build, "TestRustNoStd").exists()


def test_target_named_like_a_directory_fails(RUST_TARGET_NAME):
    """DEPENDS takes the name of a directory for a path, so a crate target cannot have it"""
    assert RUST_TARGET_NAME["cmake"][0] != 0
    assert "test_no_std is the name of a file or directory" in errors(RUST_TARGET_NAME)


@pytest.mark.parametrize(
    "environment,expected",
    [
        ({}, "--crate-type rlib --crate-type staticlib"),
        ({"CARGO_PKG_NAME": "a"}, "--crate-type=rlib"),
        (
            {"CARGO_PKG_NAME": "a", "CARGO_PRIMARY_PACKAGE": "1"},
            "--crate-type=rlib --crate-type=staticlib",
        ),
    ],
)
def test_wrapper_builds_dependencies_as_rlib(environment, expected):
    """Only the archive is built as a static library, and questions to the compiler are not changed"""
    arguments = "rustc --crate-type rlib --crate-type staticlib".split()
    command = rustc_wrapper.rustc_command(arguments, environment)
    assert command == ["rustc", *expected.split()]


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

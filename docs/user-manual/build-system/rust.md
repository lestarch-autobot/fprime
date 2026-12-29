# Rust Code in F´ Executables

F´ modules can use Rust code through a C interface. The Rust code lives in ordinary cargo library packages, called *crates*. `Svc::WasmSequencer` uses the `spacewasm` interpreter this way.

## Registering a Crate

A module registers the crate with [`register_fprime_rust_crate`](../../reference/api/cmake/API.md) and lists its target under `DEPENDS`, like any other dependency. The target needs a name that no file or directory next to the `CMakeLists.txt` has:

```cmake
register_fprime_rust_crate(MyFilter_rust
    CRATE "${CMAKE_CURRENT_LIST_DIR}/my_filter"
    NO_STD
)
register_fprime_module(
    AUTOCODER_INPUTS
        "${CMAKE_CURRENT_LIST_DIR}/MyFilter.fpp"
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/MyFilter.cpp"
    DEPENDS
        MyFilter_rust
)
```

```rust
#![no_std]

#[no_mangle]
pub extern "C" fn my_filter_step(input: f32) -> f32 { /* ... */ }
```

The crate:

- is a package of its own, with a `Cargo.toml`, tests that run with `cargo test`, and a `Cargo.lock` that is committed
- builds an `rlib`, which is cargo's default for a library. It must not set `crate-type` to `staticlib` only
- does not define a panic handler, and no global allocator if the executable uses the Rust standard library
- declares its functions `extern "C"` with unmangled names. No two crates of an executable may define the same name

| Argument | Use it when |
|---|---|
| `NO_STD` | neither the crate nor its dependencies use the Rust standard library |
| `DEPENDS` | the crate calls C functions that an F´ module defines |
| `ENVIRONMENT` | the crate's build script reads settings from the environment |

## One Rust Archive per Executable

A Rust static library contains a copy of the Rust standard library, or of its `core`, and a panic handler. Two of them in one executable either fail to link or leave two Rust runtimes in one process. F´ therefore builds one static library, the *Rust archive*, for each executable whose dependencies include a crate:

```mermaid
flowchart LR
  A[crate of module A] --> S[Rust archive of the executable]
  B[crate of module B] --> S
  P[fprime_panic] --> S
  S --> E[executable]
  M[modules A and B] --> E
```

This needs no setting. Once the project is configured, the build system follows the dependencies of each executable, unit tests included, and generates a cargo package in `<build cache>/rust/<executable>` that depends on the crates it found. An executable without crates is left alone, and cargo does not run for it. CMake evaluates generator expressions only after that, so every target that one names counts as a dependency, whether or not the expression selects it. In `$<IF:$<CONFIG:Debug>,A,B>` the crates of both `A` and `B` are built into the archive.

- **Versions:** the archive uses the third-party versions that the crates' `Cargo.lock` files pin, and cargo runs with `--locked`. If two crates pin different versions of a package where cargo can only use one, the build fails and names both lock files. The rule covers a crate's test dependencies too.
- **Standard library:** if every crate is registered with `NO_STD`, the archive has no standard library and works on targets without an operating system. If one crate is not, the archive holds the standard library once and all crates still work. An incorrect `NO_STD` fails the build with ``found duplicate lang item `panic_impl` ``.
- **Profile:** cargo's `dev` profile when `CMAKE_BUILD_TYPE` is `Debug`, which unit-test builds use, and `release` otherwise. An integer overflow panics in `dev` and wraps in `release`. Profile settings in the `Cargo.toml` of a crate are not used.
- **Target:** `RUST_TARGET_TRIPLE`, which a cross-compiling toolchain file sets, or else the host.
- **Source paths:** in `release`, the archive names source files from the root of their project, library or package, as F´ does for C++. The location of a panic does not depend on where the project was built.
- **Check:** the link fails, and leaves no executable, when it takes Rust code from outside the archive, for example from a static library that F´ did not build. The check reads the linker's own list of the files it used, so it also works for stripped libraries and executables. It fails if the linker does not list the archive. It guards against mistakes, not against intent: Rust code whose origin was removed on purpose, by renaming its object files and deleting their compiler version, is not found. It needs CMake's Makefile or Ninja generators; with others, CMake warns that the check does not run.
- **Rebuilds:** cargo runs only when a source file, manifest, lock file or build script input of a crate changed, and compiles only the crates that this affects.
- **Compiler wrappers:** a program such as `sccache` runs if you set it in the environment of the build with `RUSTC_WRAPPER` or `CARGO_BUILD_RUSTC_WRAPPER`. One set as `rustc-wrapper` in a cargo configuration file, or with the `ENVIRONMENT` of a crate, is not used for the Rust archive: cargo runs only one wrapper, and F´ needs its own. For a compiler cache, this makes the build slower and does not change its result.

A shared library that an executable links takes the Rust code from the executable. A library that no executable links, such as one loaded at run time (CMake's `MODULE`), has an archive of its own. A process that loads such a library next to an executable with Rust code holds two Rust runtimes.

Third-party packages are built from the sources that cargo downloaded and checked against the checksum in `Cargo.lock`. The one exception to building them as published is `spacewasm_c_api`: the static library that it declares beside its `rlib` is left out. Another `no_std` package that declares one and has no panic handler fails to build with `` `#[panic_handler]` function required``.

## Panics

A Rust panic is raised as an F´ assertion at its Rust source location and is handled as a failed `FW_ASSERT` is: with `Svc::AssertFatalAdapter` in the deployment it is a FATAL event. The panicking thread does not continue and keeps the locks it holds. See the [Fw/Rust design](../../../Fw/Rust/docs/sdd.md).

## Requirements

`cargo` and `rustc` must be on the `PATH`, not older than the `rust-version` of each crate and at least 1.81. Executables that use the standard library additionally need it installed for the target (`rustup target add`).

An executable that depends on a crate that cannot be built fails the configuration with the reason. A module that is optional checks first with [`fprime_check_rust`](../../reference/api/cmake/API.md), as `Svc::WasmSequencer` does.

The first build downloads the crates' third-party packages into cargo's cache. Without network access, fill the cache beforehand with `cargo fetch --locked --manifest-path <crate>/Cargo.toml` for each crate that has third-party dependencies.

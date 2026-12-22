# Build Several Deployments in One Project

This How-To describes how to keep several [deployments](../../user-manual/overview/proj-dep.md) in one project
repository: deployments that share everything, deployments for different platforms, and deployments that need
different configuration or libraries. It is intended for engineers who can already create a project, a component and
a deployment and now need a second deployment next to the first.

## Applicability

The answer depends on what differs between the deployments. The rule behind every case is the same: **one build
cache holds one platform, one set of libraries and one configuration.** Deployments that agree on all three can be
built together; deployments that differ need one build cache each.

| The deployments differ in | What to do | Section |
| --- | --- | --- |
| Topology only | Add both to the project; one build cache builds both | [Deployments That Share a Configuration](#deployments-that-share-a-configuration) |
| Platform or toolchain | Guard each deployment with `restrict_platforms()`; one build cache per toolchain | [Deployments for Different Platforms](#deployments-for-different-platforms) |
| Configuration, on the same toolchain | Select the deployment with a CMake cache variable; one build cache per deployment | [Deployments With Different Configuration on One Platform](#deployments-with-different-configuration-on-one-platform) |
| `settings.ini` values, such as `library_locations` | Give the deployment its own project root | [Deployments With Different Settings](#deployments-with-different-settings) |

## Current Limits

These are limits of F´ today, not of the layouts below.

- **Configuration is per build, not per deployment.** Configuration files are matched by file name across the whole
  build and the last registered override wins (see
  [How Configuration Is Assembled](../../user-manual/build-system/configuration.md#how-configuration-is-assembled)).
  If two deployments in the same build each override `CdhCoreConfig.fpp`, both deployments are built with the copy
  registered last. The build does not warn about this.
- **`settings.ini` is per project root, not per deployment.** `fprime-util` and CMake read the `settings.ini` beside
  the `CMakeLists.txt` that calls `project()`. Every deployment built from that root gets the same
  `library_locations`, default toolchain and CMake options. Passing `-DFPRIME_LIBRARY_LOCATIONS=...` to
  `fprime-util generate` does not change the libraries of one build cache; the `settings.ini` value is used.
- **`build-artifacts/hashes.txt` is per project root, not per build cache.** Every build cache of a project root
  writes it, so it holds only the entries of the build cache built last. Projects that decode file-ID assertions must
  keep a copy per deployment.
- **There is no command that builds every deployment across several build caches.** Each build cache is generated and
  built by its own `fprime-util` commands.
- **The GDS finds a deployment automatically only when it was built for the host platform**, see
  [Run the GDS](#run-the-gds).

## Project Layout

The examples use a project created with `fprime-bootstrap project` named `my-project`, with two deployments,
`FlightDeployment` and `SimDeployment`, created by running `fprime-util new --deployment` twice in the project root,
and one component, `Blinker`, created with `fprime-util new --component` in `MyProject/Components`.

```
my-project/
├── CMakeLists.txt          # calls project(); adds MyProject and the deployments
├── settings.ini            # one per project root
├── lib/fprime/
├── MyProject/
│   └── Components/
│       └── Blinker/        # shared by both deployments
├── FlightDeployment/
│   ├── CMakeLists.txt      # register_fprime_deployment()
│   ├── Main.cpp
│   └── Top/
└── SimDeployment/
    ├── CMakeLists.txt
    ├── Main.cpp
    └── Top/
```

Code used by more than one deployment belongs in the project-wide directory (`MyProject/` above), which the project
`CMakeLists.txt` adds before any deployment. Each topology then instantiates the shared component:

```
# FlightDeployment/Top/instances.fpp and SimDeployment/Top/instances.fpp
instance blinker: MyProject.Blinker base id 0x10005000 \
  queue size Default.QUEUE_SIZE \
  stack size Default.STACK_SIZE \
  priority 39
```

```
# FlightDeployment/Top/topology.fpp and SimDeployment/Top/topology.fpp
instance blinker
```

A group of connected components shared by several deployments is a subtopology; see
[Develop Subtopologies](develop-subtopologies.md). Code shared between projects is a library; see
[Develop an F´ Library](develop-fprime-libraries.md).

## Deployments That Share a Configuration

When the deployments use the same platform, libraries and configuration, add each one to the project
`CMakeLists.txt`. `fprime-util new --deployment` offers to do this.

```cmake
# my-project/CMakeLists.txt
add_fprime_subdirectory("${CMAKE_CURRENT_LIST_DIR}/MyProject")
add_fprime_subdirectory("${CMAKE_CURRENT_LIST_DIR}/FlightDeployment/")
add_fprime_subdirectory("${CMAKE_CURRENT_LIST_DIR}/SimDeployment/")
```

Generate once in the project root. Building in the project root builds every deployment; building in a deployment
directory builds that deployment only.

```bash
fprime-util generate
fprime-util build                           # FlightDeployment and SimDeployment

cd FlightDeployment
fprime-util build                           # FlightDeployment only
```

Each deployment is installed to its own directory, with its own dictionary:

```
build-artifacts/Linux/FlightDeployment/{bin,dict,lib}
build-artifacts/Linux/SimDeployment/{bin,dict,lib}
```

Configuration changes go in one project-wide override module, as described in
[Overriding Configuration in a Project](../../user-manual/build-system/configuration.md#overriding-configuration-in-a-project),
and apply to every deployment.

## Deployments for Different Platforms

Each toolchain has its own build cache (`build-fprime-automatic-<toolchain>`), so deployments for different platforms
can live in one project when each deployment is skipped in the build caches it does not belong to. Call
`restrict_platforms()` as the first statement of the deployment's `CMakeLists.txt`. It takes toolchain names, platform
names or `Posix`, and returns from the file when none match, so nothing below it is added to the build.

Because a restricted deployment is absent from the other build cache, it may carry its own configuration. A generated
deployment has no directory for this: create `config/` inside the deployment, copy each configuration file to
override into it (here `lib/fprime/Svc/Subtopologies/CdhCore/CdhCoreConfig/CdhCoreConfig.fpp`), edit the copy, and
add the directory below `restrict_platforms()`.

```cmake
# FlightDeployment/CMakeLists.txt
restrict_platforms(aarch64-linux)

add_fprime_subdirectory("${CMAKE_CURRENT_LIST_DIR}/config/")
add_fprime_subdirectory("${CMAKE_CURRENT_LIST_DIR}/Top/")

register_fprime_deployment(
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/Main.cpp"
    DEPENDS
        ${FPRIME_CURRENT_MODULE}_Top
)
```

```cmake
# SimDeployment/CMakeLists.txt
restrict_platforms(native)
# ... the same structure as above
```

`native` is the toolchain name of a build that does not cross-compile. Both deployments here run on the `Linux`
platform, so they are told apart by toolchain name, not by platform name.

`config/` registers the copied files as overrides:

```cmake
# FlightDeployment/config/CMakeLists.txt
register_fprime_config(
        FlightDeploymentConfig
    CONFIGURATION_OVERRIDES
        "${CMAKE_CURRENT_LIST_DIR}/CdhCoreConfig.fpp"
    INTERFACE
)
```

Generate and build one cache per toolchain from the project root. The toolchain is repeated on every command that is
not for the default toolchain. Toolchain setup is covered in the
[cross-compilation tutorial](../../tutorials/cross-compilation.md).

```bash
fprime-util generate
fprime-util build                           # SimDeployment only

fprime-util generate aarch64-linux
fprime-util build aarch64-linux             # FlightDeployment only
```

`fprime-util generate` reports each skipped deployment:

```
-- Neither toolchain native nor platform Linux supported for module FlightDeployment
```

The results are installed by toolchain:

```
build-artifacts/Linux/SimDeployment/{bin,dict,lib}
build-artifacts/aarch64-linux/FlightDeployment/{bin,dict,lib}
```

> [!NOTE]
> Running `fprime-util build` in the directory of a deployment that is restricted out of the selected build cache
> prints `ninja: no work to do.` and succeeds without building anything. Pass the toolchain:
> `fprime-util build aarch64-linux`.

## Deployments With Different Configuration on One Platform

Two deployments that use the same toolchain share a build cache by default, and `restrict_platforms()` cannot tell
them apart. To give each its own configuration, give each its own build cache and add only one deployment to each.

Select the deployment with a CMake cache variable in the project `CMakeLists.txt`. The variable name is the
project's choice.

```cmake
# my-project/CMakeLists.txt
add_fprime_subdirectory("${CMAKE_CURRENT_LIST_DIR}/MyProject")

set(MY_PROJECT_DEPLOYMENT "FlightDeployment" CACHE STRING "Deployment built by this build cache")
add_fprime_subdirectory("${CMAKE_CURRENT_LIST_DIR}/${MY_PROJECT_DEPLOYMENT}/")
```

Each deployment adds its own configuration overrides from its own `CMakeLists.txt`:

```cmake
# SimDeployment/CMakeLists.txt
add_fprime_subdirectory("${CMAKE_CURRENT_LIST_DIR}/config/")
add_fprime_subdirectory("${CMAKE_CURRENT_LIST_DIR}/Top/")
# ... register_fprime_deployment() as generated
```

```cmake
# SimDeployment/config/CMakeLists.txt
register_fprime_config(
        SimDeploymentConfig
    CONFIGURATION_OVERRIDES
        "${CMAKE_CURRENT_LIST_DIR}/CdhCoreConfig.fpp"
    INTERFACE
)
```

The default build cache builds the default deployment. Every other deployment is generated into a named build cache
with `--build-cache`, and every later command for it repeats `--build-cache`. Every `fprime-util generate` for that
build cache, including `generate -f`, must also repeat `-DMY_PROJECT_DEPLOYMENT=SimDeployment`; without it the build
cache is regenerated for the default deployment and no error is printed.

```bash
fprime-util generate
fprime-util build                                           # FlightDeployment

fprime-util generate --build-cache "$PWD/build-fprime-sim" -DMY_PROJECT_DEPLOYMENT=SimDeployment
fprime-util build --build-cache "$PWD/build-fprime-sim"            # SimDeployment
```

Both deployments are installed under `build-artifacts/Linux/`, as in the shared case.

> [!WARNING]
> Without `--build-cache`, `fprime-util` uses the default build cache. In `SimDeployment/` a plain `fprime-util build`
> fails with `ninja: error: unknown target 'SimDeployment'`; use `fprime-util build --build-cache ../build-fprime-sim`.

Each build cache compiles the framework, the libraries and the shared project code again. Two deployments built this
way take about twice the time and disk space of two deployments in one build cache.

## Deployments With Different Settings

`library_locations` and the other [`settings.ini`](../../user-manual/build-system/settings.md) values belong to a
project root. A deployment that needs different values needs its own project root: a directory with its own
`CMakeLists.txt` that calls `project()` and its own `settings.ini`. The deployment and the shared code stay where
they are.

```
my-project/
├── CMakeLists.txt
├── settings.ini
├── builds/
│   └── sim/
│       ├── CMakeLists.txt      # second project root
│       └── settings.ini
├── MyProject/
├── FlightDeployment/
└── SimDeployment/
```

```cmake
# builds/sim/CMakeLists.txt
cmake_minimum_required(VERSION 3.24.2)
project(MyProjectSim C CXX)

include("${CMAKE_CURRENT_LIST_DIR}/../../lib/fprime/cmake/FPrime.cmake")
fprime_setup_included_code()

add_fprime_subdirectory("${CMAKE_CURRENT_LIST_DIR}/../../MyProject")
add_fprime_subdirectory("${CMAKE_CURRENT_LIST_DIR}/../../SimDeployment/")
```

```ini
; builds/sim/settings.ini
[fprime]
project_root: ../..
framework_path: ../../lib/fprime
library_locations: ../../lib/lib-b

default_cmake_options:  FPRIME_ENABLE_FRAMEWORK_UTS=OFF
                        FPRIME_ENABLE_AUTOCODER_UTS=OFF
```

`project_root` still names the repository root, so module names and include paths are the same in both project roots.

Run `fprime-util` in `builds/sim`, or name the root with `-r` from elsewhere. Outside `builds/sim`, every
`fprime-util` command without `-r` uses the repository root project and its build cache, not `builds/sim`:

```bash
cd builds/sim
fprime-util generate
fprime-util build --all                     # everything in this project root

cd ../../SimDeployment
fprime-util build -r ../builds/sim          # SimDeployment, using the builds/sim project root
```

In `builds/sim`, use `fprime-util build --all`; a plain `fprime-util build` there fails with
`ninja: error: unknown target 'builds_sim'` because the directory is not a module. The build cache and the installed
files are kept inside the project root: `builds/sim/build-fprime-automatic-native` and
`builds/sim/build-artifacts/Linux/SimDeployment`.

## Deployments That Use Different Libraries

A second project root is only needed when a library cannot be part of a deployment's build at all. In the common
case, list every library in the one `settings.ini` and let each deployment depend on the modules it uses:

```ini
; my-project/settings.ini
library_locations: ./lib/lib-a:./lib/lib-b
```

```cmake
# FlightDeployment/CMakeLists.txt
register_fprime_deployment(
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/Main.cpp"
    DEPENDS
        ${FPRIME_CURRENT_MODULE}_Top
        LibA_Util
)
```

Every library in `library_locations` is configured in every build cache, but a library module is compiled only when
something being built depends on it. A module of `lib-b` that does not compile for the flight platform therefore does
not break `FlightDeployment` as long as `FlightDeployment` does not depend on it. `fprime-util build --all` and
`fprime-util check --all` build every module and do fail on it.

What cannot be avoided this way is a library that fails while the build cache is being generated, for example one
that requires a package missing from the cross-compilation toolchain. Either the library guards the affected modules
with `restrict_platforms()`, or the deployment that cannot use it is built from a
[project root](#deployments-with-different-settings) whose `settings.ini` leaves the library out. Per-deployment
`library_locations` within one project root is not supported; this is tracked in
[nasa/fprime#3869](https://github.com/nasa/fprime/issues/3869).

## Run the GDS

`fprime-gds` looks for `build-artifacts/<host platform>/<name of the current directory>`, and otherwise uses the only
deployment installed for the host platform.

```bash
cd FlightDeployment
fprime-gds                                              # finds build-artifacts/Linux/FlightDeployment

cd ..
fprime-gds -d build-artifacts/Linux/SimDeployment       # names the deployment explicitly
```

In the project root with more than one deployment installed, `fprime-gds` stops with
`Multiple deployments found in .../build-artifacts/Linux. Choose using: --deployment`.

> [!WARNING]
> A cross-compiled deployment is not installed under the host platform directory and is never found automatically.
> Run in its directory, `fprime-gds -n` falls back to the only host deployment when there is exactly one, and loads
> that deployment's dictionary without an error. Always name a cross-compiled deployment:
> `fprime-gds -n -d build-artifacts/aarch64-linux/FlightDeployment`.

For a deployment built from its own project root, run `fprime-gds` in that root (`builds/sim` above), or name the
deployment from elsewhere: `fprime-gds -d <path to builds/sim>/build-artifacts/Linux/SimDeployment`. `fprime-gds` has
no `-r` option; run elsewhere without `-d`, it looks in the repository root's `build-artifacts`.

## Run Unit Tests

Unit tests are built in their own build cache, generated with `--ut`, and that build cache follows the same rules as
the others: one per toolchain and project root, holding one configuration. Run in the project root,
`fprime-util check` runs the unit tests of the project's own modules; run in a module directory, it runs that
module's tests.

```bash
fprime-util generate --ut
fprime-util check
```

The tests are built with the configuration of the deployments added to that build cache. To test shared code
against the configuration of a deployment that is selected by a
[cache variable](#deployments-with-different-configuration-on-one-platform), generate a second unit-test build cache:

```bash
fprime-util generate --ut --build-cache "$PWD/build-fprime-sim-ut" -DMY_PROJECT_DEPLOYMENT=SimDeployment
fprime-util check --build-cache "$PWD/build-fprime-sim-ut"
```

In a [second project root](#deployments-with-different-settings), use `fprime-util check --all`, or run
`fprime-util check -r <path to builds/sim>` in a module directory. A plain `fprime-util check` in `builds/sim` fails
like a plain `fprime-util build` there.

## Not Supported

- Two deployments in one build cache with different contents for the same configuration file.
- A `settings.ini` per deployment within one project root, including per-deployment `library_locations`.
- One `fprime-util` command that generates or builds several build caches.
- The `config_directory` setting, which older answers recommend for per-deployment configuration, is
  [obsolete](../../user-manual/build-system/settings.md).

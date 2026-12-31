# Native-Windows packages via Docker (MXE + MinGW-w64)

Cross-compile the whole Cyberiada toolchain to **native Windows** `.exe`/`.dll` on
any Linux host (or Windows with Docker) — no Windows license and no proprietary
tooling. The result is the same set of Windows `.zip` packages the MSVC/vcpkg
path produces, built with MinGW-w64 instead.

## Pieces

| file | role |
|------|------|
| `Dockerfile` | a **universal** MinGW-w64 + Qt5 cross-toolchain image (MXE). Project-agnostic: no project, no build script baked in. Reusable for any MinGW/Qt project. |
| `cross-build.sh` | the **project** build recipe, mounted into the container at run time and executed there. Cross-builds and packages the Cyberiada repos. |
| `../build-windows-image.sh` | the **image** step (rare): builds the MXE toolchain image. |
| `../build-windows-docker.sh` | the **packages** step (frequent): pulls the release branch and runs the container against the existing image. |

Separating image and packages means the image is built once (the long MXE compile)
and stays cached, while the packages are rebuilt regularly against it.

## Prerequisites

- Docker on the host. Nothing else — the toolchain, Qt5, libxml2 and PCRE2 all
  come from the image.
- The sibling repos cloned next to the editor (see `../README.md`).

## Use

Build the image once, then build packages as often as needed:

    ./packaging/build-windows-image.sh                  # once (long): the toolchain image
    ./packaging/build-windows-image.sh --rebuild        # force a fresh image

    ./packaging/build-windows-docker.sh                 # build main into dist/
    ./packaging/build-windows-docker.sh --no-pull       # the current checkout
    ./packaging/build-windows-docker.sh --branch devel

The OpenSSL of the image (3.5, `OPENSSL_VERSION`) is a layer of its own after MXE: a new version, or an
image made before it, takes minutes (`--rebuild`, the other layers come from the cache). The package step prints the version it bundled.

On Windows, the same package step is reachable through the native entry point
(needs Git Bash or WSL; build the image first):

    packaging\build-toolchain.bat --docker

### Or step by step

Build the universal image once (long — MXE compiles the cross toolchain, ~1-2 h,
then cached; reusable for any MinGW/Qt project):

    docker buildx build --load -t mxe-mingw-qt5 packaging/windows-docker

(The driver uses buildx automatically. Plain `docker build` also works; on newer
Docker it just prints a legacy-builder deprecation warning — harmless, or prefix
`DOCKER_BUILDKIT=1`.)

Run the project cross-build in it (sources mounted read-write at `/src`, packages
written to the mounted `/out`):

    docker run --rm -v <sources>:/src -v <out>:/out mxe-mingw-qt5 \
        /src/CyberiadaHSM-Editor/packaging/windows-docker/cross-build.sh

`<sources>` is the directory that holds the sibling repos.

## Output (into `dist/`)

- one `.zip` per library (`.dll` + import lib + headers)
- `cyberiada-pro-<version>-win64-mingw.zip`, the version of the editor's
  `CMakeLists.txt` — self-contained: the editor exe and `cybparser.exe` of
  libcyberiadaml (the textconv driver of git) with every runtime DLL beside them
  (Qt5 + `platforms/qwindows.dll` and `platforms/qoffscreen.dll` for the batch mode,
  the toolchain libraries, libxml2/pcre2 and their deps, and the MinGW runtime), and
  the plugins of hsm-to-python, hsm-to-c, hsm-maker and fa-dispatcher in
  `share/cyberiada-pro/plugins` (the repos beside the editor, pulled too);
  `PLATFORM-TOOLS.txt` is `docs/INSTALL.md` of hsm-to-c. The Windows installer is built from it:
  `../build-windows-installer.sh`.

## Tests

The library suites run under **Wine** inside the container by default (`--no-test`
skips them). `add_test` executables launch through `CMAKE_CROSSCOMPILING_EMULATOR`;
for suites whose harness spawns the exe itself, the container also registers a
Wine binfmt when `/proc/sys/fs/binfmt_misc` is writable (a host that provides it,
or `docker run --privileged`). The tests run with `LC_ALL=C.UTF-8`: Wine maps
the file names through the locale charset, ASCII in the bare container, and the
suites create files with non-ASCII names. The editor GUI tests stay on the native-Linux path
(`../build-toolchain.sh`) — their offscreen/fontconfig setup does not translate to
Wine.

## Python binding

The MXE cross-build does **not** produce the python binding: MXE has no Windows
CPython, and a MinGW extension linked against official (MSVC-built) CPython is ABI
fragile. Build the Windows python package with the native MSVC/vcpkg path
(`../build-toolchain.bat`, which pulls `pybind11` via vcpkg) instead; on Linux it is
built natively by `../build-toolchain.sh`.

## MinGW vs MSVC

This backend and the MSVC/vcpkg backend (`../build-toolchain.bat`, no `--docker`)
both produce valid native Windows binaries; they use different C++ runtimes and
coexist. Use whichever fits the target environment.

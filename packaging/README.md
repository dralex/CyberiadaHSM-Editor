# Toolchain build & packaging

`build-toolchain.sh` (Linux) and `build-toolchain.bat` (Windows) build, test and
package the whole Cyberiada toolchain in dependency order and collect every
package into one output directory.

The scripts expect the other repositories to be cloned next to this one — i.e. in
the directory above the editor repo:

    <sources>/
      libhtreegeom/
      libcyberiadaml/
      libcyberiadamlpp/
      QtPropertyBrowser/
      CyberiadaHSM-Editor/   <- this repo (scripts live in packaging/)

Build order: `libhtreegeom → libcyberiadaml → libcyberiadamlpp → hsm-dispatcher-c →
libcyberiadamlpp-py → QtPropertyBrowser → CyberiadaHSM-Editor`. Each library is
installed into a shared prefix so the next one finds it; each is pulled on its
release branch (`main`, `master` for QtPropertyBrowser), built, tested, and
packaged.

The **python binding** (`libcyberiadamlpp-py`) is built and packaged as its **own**
package — `python3-libcyberiadamlpp` (`.deb`) or a `.zip` — and is **never** bundled
into the editor distribution. It needs the python 3 dev headers and `pybind11`.
Right after it, the **python packages** (`hsm-dispatcher-py`, `fa-dispatcher-py`,
`hsm-to-python`, `hsm-to-c`, `cybersphere-hsm-maker`, `cybersphere-agents`, the plugin
`lapki-compiler-plugin`) are built and tested against it, each skipped when the
python 3 is older than its `requires-python`; the `hsm-to-c` tests take the C
dispatcher sources of `hsm-dispatcher-c` (its package is built with the libraries)
and build the box of `hsm-box`, both cloned beside it. `--wheel-dir DIR`
adds their `.zip` and pip wheels. Skip the binding and the packages with
`--no-python`. Their tests see the binding as installed (a throwaway user site in
its build dir): the editor-plugin tests of the maker and the agents run the
`CyberiadaHSM-Editor/build/CyberiadaPro` beside them when it starts.

The paths are resolved from the **script's own location**, so it can be run from
anywhere — the working directory does not matter:

    ./packaging/build-toolchain.sh            # from the editor source root
    /path/to/CyberiadaHSM-Editor/packaging/build-toolchain.sh

## Linux — `build-toolchain.sh`

Produces one `.deb` per project into the output dir. The editor `.deb` depends on
the three library packages and bundles `libQtPropertyBrowser.so` privately (loaded
through an rpath), so it needs no separate QtPropertyBrowser package.

    ./packaging/build-toolchain.sh [options]
      --prefix DIR   shared install prefix (default: <sources>/_prefix)
      --out DIR      collect all packages here (default: <sources>/dist)
      --branch NAME  branch to build (default: main)
      --no-pull      build the current checkout, do not switch/pull
      --no-test      skip ctest
      --no-ru-test   run the editor tests once, without the ru_RU.UTF-8 repeat
      --no-python    skip the python binding and the python packages
      --wheel-dir D  also the .zip and the pip wheels of the python packages
      --jobs N       parallel build jobs

The editor tests run under both the `C` and `ru_RU.UTF-8` locales (the Docker build
below repeats them under `ru_RU.UTF-8` in its first release only). Building `main`
produces the release packages; use `--no-pull` (or `--branch devel`) to package the
current development state.

### Multiple Ubuntu releases via Docker — `build-linux-docker.sh`

A `.deb` links against the Qt5/libxml2 of the release it was built on. To ship
packages for several releases (20.04, 22.04, 24.04, 26.04), build each in a clean
container of that release; the outputs land in `dist/ubuntu-<ver>/`.

Two steps — the per-release images are stable, the packages are rebuilt regularly:

    ./packaging/build-linux-images.sh            # once: the per-release images
    ./packaging/build-linux-docker.sh            # each build: -> dist/ubuntu-*/
    ./packaging/test-linux-docker.sh             # install-test them in stock images

See [`linux-docker/README.md`](linux-docker/README.md) for details.

## Windows — `build-toolchain.bat` (MSVC + vcpkg)

Produces one `.zip` per library and one **self-contained** editor `.zip` that
bundles Qt (via `windeployqt`) and every toolchain DLL next to the executable,
`cybparser.exe` of libcyberiadaml (the textconv driver of git) beside it, the element
library and the licences.
Requires Visual Studio, CMake, Git, vcpkg (`VCPKG_ROOT`), and a Qt 5 install.

    set VCPKG_ROOT=C:\vcpkg
    packaging\build-toolchain.bat --qtdir C:\Qt\5.15.2\msvc2019_64 [options]
      --prefix DIR   shared install prefix (default: C:\cyberiada)
      --out DIR      collect all packages here (default: <sources>\dist)
      --qtdir DIR    the Qt install (default: QTDIR, else the Qt of vcpkg;
                     --qtdir vcpkg: the Qt of vcpkg even when QTDIR is set)
      --python EXE   the 64-bit python.exe the binding is built against
                     (default: the one CMake finds)
      --no-editor    the libraries and the python set only (no Qt needed)
      --editor-only  the editor only, on the libraries and QtPropertyBrowser a
                     former run installed into the prefix (its zips stay in --out)
      --branch NAME / --no-pull / --no-test / --no-python / --vcpkg DIR

`libxml2` is provided by vcpkg (`vcpkg install libxml2`); the python binding pulls
`pybind11` the same way. Qt can come from vcpkg too (`vcpkg install qt5-base:x64-windows
qt5-svg:x64-windows qt5-tools:x64-windows qt5-translations:x64-windows`, the last for the
Russian dialogs of Qt itself): without QTDIR or `--qtdir` (or with
`--qtdir vcpkg`) the script finds it by its CMake packages in
`installed\x64-windows\share\cmake`. vcpkg itself copies the Qt DLLs and plugins next to
the built editor, so the zip is made from those (plus `qoffscreen.dll`); `windeployqt`
is used only when `qt5-tools` has built it. The Qt DLLs of vcpkg never go into the zip
of a Qt install, nor into the binding zip. `homog2d.hpp` is copied from `homog2d/` if the
checkout has it as a symlink (Windows cannot use it).

The python binding is a separate `.zip`, not part of the editor zip:
`cyberiada-mlpp-binding-<tag>-win64.zip`, the tag of the Python it is built against
(`cp38`, `cp312`, ...). It holds `CyberiadaML.pyd`, its DLLs (the libraries, libxml2
with iconv and zlib), the MSVC C++ runtime
(`msvcp140.dll` and the rest, which a clean Windows lacks) and `build-info.txt` (the
Python and the git revisions). The Windows installer does not use it: its plugins run on
the pure-Python `cyberiadaml-py`. A binding for another Python, without the editor:

    packaging\build-toolchain.bat --python C:\Python38\python.exe --no-editor

### The python tools on Windows

The python packages of the Windows release (`hsm-dispatcher-py`, `hsm-to-python`,
`hsm-to-c` with the C sources of `hsm-dispatcher-c`, `cybersphere-hsm-maker`, `fa-dispatcher-py`;
`cybersphere-agents` and `lapki-compiler-plugin`, whose Lapki writer is the binding's, are
not in it) read the diagrams with
`cyberiadaml-py`, the pure-Python
CyberiadaML interface, when the binding is not installed, so on Windows they need no
binary module of ours and no Python of a particular version, only Python 3.8.1+. On
Python 3.10+ pip takes the current pydantic, which needs Windows 10; on an older Windows
Python pip leaves `cyberiadaml-py` out (the installer brings a pydantic for Windows 7,
below). Their wheels are built by this script or, the same files, on
Linux in `dist/pyapps/`; pip takes `cyberiadaml-py` and the dispatcher from that
folder, `pydantic` and `pyserial` (the monitor of hsm-to-c) from PyPI:

    py -3 -m pip install --find-links dist\pyapps hsm-to-python hsm-to-c cybersphere-hsm-maker fa-dispatcher-py pyserial
    hsm-run --install-editor-plugin
    hsm-maker --install-editor-plugin
    fa-run --install-editor-plugin
    py -3 -m hsmc plugin

The plugins then appear in CyberiadaPro (either Windows build). The binding `.zip` is
optional: it is faster and reads the legacy yEd diagrams too, for the Python it was
built against. The Windows installer (below) does all of this for the users.

The C programs of hsm-to-c need the compilers of their platforms (Arduino Uno, the
micro:bit, the console), which no package here brings: its
[`docs/INSTALL.md`](https://github.com/dralex/hsm-to-c/blob/main/docs/INSTALL.md) tells what to
install on Ubuntu, Windows and macOS. The zips and the installer carry it as
`PLATFORM-TOOLS.txt`, the `.dmg` in `plugins/`.

## Windows without Windows — `build-windows-docker.sh` (Docker + MinGW)

Cross-compile the Windows `.zip` packages on any Linux host (or Windows with
Docker), no Windows license or MSVC/vcpkg required. A universal MinGW-w64 + Qt5
image (MXE) is built once, then the toolchain is cross-built inside it.

Two steps — the image is stable, the packages are rebuilt regularly:

    ./packaging/build-windows-image.sh             # once: the MXE toolchain image
    ./packaging/build-windows-docker.sh            # each build: packages -> dist/

On Windows the same package step is reachable as `build-toolchain.bat --docker`
(build the image first). See [`windows-docker/README.md`](windows-docker/README.md)
for details.

## The Windows installer — `build-windows-installer.sh` (NSIS)

One `CyberiadaPro-<version>-win64-setup.exe` for the users: it needs nothing else and
downloads nothing at install time.

    ./packaging/build-windows-docker.sh            # the editor zip
    ./packaging/build-windows-installer.sh         # -> dist/CyberiadaPro-<version>-win64-setup.exe

The installer:

1. installs the editor and `cybparser.exe` into `Program Files\CyberiadaPro` (for all
   users, with the Start-menu entries and an uninstaller); `.graphml` files can be
   associated with it (an optional component); it needs Windows 7 SP1 or newer;
2. picks the path of the python plugins by the Windows version:

   | Windows | Python | pydantic |
   |---|---|---|
   | 10, 11 | a 64-bit 3.10-3.14 found, else the bundled 3.13 | 2.13 (`requirements-windows.txt`) |
   | 7 SP1, 8, 8.1 | a 64-bit 3.8 found, else the bundled 3.8.10 | 2.7.1 with pydantic-core 2.18.2 (`requirements-windows-py38.txt`) |

   pydantic-core is a Rust module: built with Rust 1.78 or newer (pydantic-core 2.18.4
   on) it imports functions Windows 7 lacks, so the older Windows take the last core
   built before; the build checks its import table. Python 3.8 is the last one for
   Windows 7. The Pythons are found in the PEP 514 registry; the bundled ones are the
   python.org installers of `windows-installer/python.txt`, installed for all users;
3. installs the python plugins hsm-to-python, hsm-to-c, hsm-maker and fa-dispatcher (not
   cybersphere-agents, nor lapki-compiler; git is the editor's own)
   into that Python from the bundled wheels, offline: the plugin packages, the
   pure-Python `cyberiadaml-py`, the pinned pydantic wheels of that Windows and pyserial. Then
   it binds the plugins of the editor folder to that Python for every user
   (`--install-editor-plugin`, `hsmc plugin`) and puts what to install for the C platforms,
   `PLATFORM-TOOLS.txt`, into the Start menu;
4. checks that the editor runs them and that `cybparser.exe` lists a diagram of a
   non-ASCII name (`windows-installer/check-plugins.py`), and shows the result: every
   failure with what to check. The check runs again from the
   Start menu (CyberiadaPro, Check plugins). git itself is not bundled: the git of
   the editor (`docs/GIT.md`) works once Git for Windows is on `PATH` (the check
   notes it, not a failure; with git it stages a sample in a new repository). The
   git plugin of the earlier releases is removed from the plugin folder.

Its pictures, `windows-installer/welcome.bmp` (the Welcome and Finish pages, 164x314) and
`windows-installer/header.bmp` (the header of the other pages, 150x57), are drawn from the
editor logo by `windows-installer/make-images.py` (Pillow, run by hand when the logo
changes); a 24-bit BMP of the same size replaces either. The icon of the installer, the
shortcuts and the `.graphml` files is `images/cyberiada.ico`, the one of the editor
executable: every size from 16 to 256 px, rendered from `images/cyberiada.svg` with the
thin lines widened by `images/make-icons.py` (librsvg and cairo, run by hand), which also
writes the `cyberiada-<n>.png` sizes of the window icon.

The build takes the editor zip made before (`--editor-zip` picks another one); no
Windows machine takes part. It runs in the Linux builder image of the newest release
(`--release`) and needs network access for the pinned wheels and the Python
installers (cached in `dist/cache`), all checked against their SHA-256. The
uninstaller removes the editor and its python packages; Python, pydantic and pyserial stay.

## macOS — `build-macos.sh` (on the Mac)

Building for macOS on Linux is not practical (the macOS SDK may be used only on Apple
hardware, Qt 5 would have to be cross-built, and nothing could be tested), so the
`.dmg` is built on a Mac, in its Terminal. Prepare it once as
[`macos/prepare-macos.txt`](macos/prepare-macos.txt) says: the Command Line Tools,
CMake and the official Qt 5.15.2 both by pip, the sibling repos; no Homebrew.

    ./packaging/build-macos.sh       # -> dist/macos/CyberiadaPro-<version>-macos-<arch>.dmg
      --qtdir DIR      the Qt 5 (default: ~/Qt/5.15.2/clang_64, else Homebrew qt@5)
      --min-macos VER  the oldest macOS to run on (default: 10.14)
      --no-plugins / --no-test / --prefix DIR / --out DIR / --jobs N

It builds the libraries (with their tests), the editor as a `.app` that `macdeployqt`
makes self-contained, and the pip wheels of the python plugins (hsm-to-python,
hsm-to-c, hsm-maker, fa-dispatcher, with `cyberiadaml-py` and the dispatchers, as on Windows).
It checks that the `.app` loads nothing from outside itself, starts, and finds the
plugins the wheels install, and that hsm-to-c builds a console program, then puts the app, a link to `Applications`,
`Install Plugins.command` ([`install-plugins.command`](macos/install-plugins.command)) and
`plugins/` (the wheels, [`INSTALL-PLUGINS.txt`](macos/INSTALL-PLUGINS.txt), `PLATFORM-TOOLS.txt`) into the `.dmg`.
A double click on the script installs the plugins for the user, with a python environment of
their own in the data folder of the editor; the build checks the wheels with the same script. The build is for
the Mac's own architecture (an x86_64 app also runs on Apple Silicon under Rosetta 2)
and unsigned: other Macs allow its first start in System Settings, Privacy & Security (before macOS 15: right-click, Open).

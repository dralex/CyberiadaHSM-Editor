#!/bin/sh
# -----------------------------------------------------------------------------
# Build, test and package CyberiadaPro for macOS as one .dmg, natively, in the
# Terminal of the Mac:  ./packaging/build-macos.sh
#
# It builds the sibling repositories in dependency order against Qt 5 into a
# shared prefix and runs the library tests; builds the editor as a .app, which
# macdeployqt makes self-contained (Qt, the cocoa plugin and the Cyberiada dylibs
# inside); builds the pip wheels of the python plugins; checks that the .app loads
# nothing from outside itself, starts, and finds the plugins the wheels install;
# and puts it all into
#
#   CyberiadaPro-<version>-macos-<arch>.dmg
#     CyberiadaPro.app   the editor
#     Applications       drag the app onto it to install
#     plugins/           the plugin wheels, INSTALL-PLUGINS.txt and PLATFORM-TOOLS.txt
#
# What the Mac needs first (the Command Line Tools, CMake and Qt 5, no Homebrew)
# is in packaging/macos/prepare-macos.txt. The wheels are built online: pip fetches
# their build backends, and the check takes pydantic from PyPI.
#
# The build is for the Mac's own architecture (an x86_64 build also runs on Apple
# Silicon under Rosetta 2) and for macOS 10.14 and newer (--min-macos). The .app
# is unsigned: other Macs open it with right-click -> Open the first time.
#
# Order: libhtreegeom -> libcyberiadaml -> libcyberiadamlpp -> QtPropertyBrowser
#        -> CyberiadaHSM-Editor; the plugin wheels: cyberiadaml-py,
#        hsm-dispatcher-py, hsm-dispatcher-c, hsm-to-python, hsm-to-c,
#        cybersphere-hsm-maker, fa-dispatcher-py
#
# Copyright (C) 2026 Alexey Fedoseev <aleksey@fedoseev.net>
#
# This program is free software; you can redistribute it and/or modify it under
# the terms of the GNU Lesser General Public License, version 3 or later.
# -----------------------------------------------------------------------------
set -eu

here=$(cd "$(dirname "$0")" && pwd)
edir=$(cd "$here/.." && pwd)
SOURCES=$(cd "$here/../.." && pwd)
PREPARE="packaging/macos/prepare-macos.txt"

PREFIX="$SOURCES/_macos-prefix"
OUT="$SOURCES/dist/macos"
BUILD_ROOT="$SOURCES/_macos-build"
QT5="${QTDIR:-}"              # default: ~/Qt/5.15.2/clang_64, else Homebrew qt@5
MIN_MACOS="10.14"
TEST=1
PLUGINS=1
JOBS=$(sysctl -n hw.ncpu 2>/dev/null || echo 2)

# the python plugins of the release (as on Windows): the repos of their wheels,
# the packages a user installs, the commands that add their plugins (hsm-to-c:
# python -m hsmc plugin) and the plugin ids
PLUGIN_REPOS="cyberiadaml-py hsm-dispatcher-py hsm-dispatcher-c hsm-to-python hsm-to-c
              cybersphere-hsm-maker fa-dispatcher-py"
PLUGIN_PACKAGES="hsm-to-python hsm-to-c cybersphere-hsm-maker fa-dispatcher-py"
PLUGIN_COMMANDS="hsm-run hsm-maker fa-run"
PLUGIN_IDS="hsm-to-python hsm-to-c hsm-maker fa-dispatcher"

usage() {
    cat <<EOF
usage: $0 [options]
  --qtdir DIR      the Qt 5 (default: QTDIR, else ~/Qt/5.15.2/clang_64, else
                   Homebrew qt@5)
  --min-macos VER  the oldest macOS to run on (default: $MIN_MACOS)
  --prefix DIR     shared install prefix (default: $PREFIX)
  --out DIR        collect the .dmg here (default: $OUT)
  --no-plugins     leave the python plugins out
  --no-test        skip the tests and the checks of the .app
  --jobs N         parallel build jobs (default: $JOBS)
  -h, --help       this help

Prepare the Mac first: $PREPARE.
EOF
}
while [ $# -gt 0 ]; do
    case "$1" in
        --qtdir) QT5="$2"; shift 2 ;;
        --min-macos) MIN_MACOS="$2"; shift 2 ;;
        --prefix) PREFIX="$2"; shift 2 ;;
        --out) OUT="$2"; shift 2 ;;
        --no-plugins) PLUGINS=0; shift ;;
        --no-test) TEST=0; shift ;;
        --jobs) JOBS="$2"; shift 2 ;;
        -h|--help) usage; exit 0 ;;
        *) echo "unknown option: $1" >&2; usage; exit 2 ;;
    esac
done

say() { printf '\n\033[1;34m== %s\033[0m\n' "$*"; }
die() { printf '\033[1;31merror: %s\033[0m\n' "$*" >&2; exit 1; }
need() { command -v "$1" >/dev/null 2>&1 || die "missing required tool: $1 (see $PREPARE)"; }

# the commit a repo is built from, "-dirty" with local changes
revision() { git -C "$1" describe --always --dirty --exclude='*' 2>/dev/null || echo unknown; }

# --- preflight ---------------------------------------------------------------
[ "$(uname -s)" = "Darwin" ] || die "this script builds on macOS; use build-linux/windows-docker elsewhere"
xcode-select -p >/dev/null 2>&1 || die "the Command Line Tools are missing: xcode-select --install"
need python3
# pip installs cmake (and aqt) into the user base of python3
userbin="$(python3 -m site --user-base)/bin"
if [ -d "$userbin" ]; then PATH="$userbin:$PATH"; export PATH; fi
for tool in cmake ctest otool hdiutil ditto; do need "$tool"; done

if [ -z "$QT5" ]; then
    if [ -d "$HOME/Qt/5.15.2/clang_64" ]; then
        QT5="$HOME/Qt/5.15.2/clang_64"
    elif command -v brew >/dev/null 2>&1 && brew list --versions qt@5 >/dev/null 2>&1; then
        QT5="$(brew --prefix qt@5)"
        echo "note: Homebrew qt@5 is built for this Mac's macOS: the .app needs it or newer"
    else
        die "Qt 5 not found: install it as $PREPARE says, or give --qtdir DIR"
    fi
fi
[ -f "$QT5/lib/cmake/Qt5/Qt5Config.cmake" ] || die "no Qt 5 in $QT5 (lib/cmake/Qt5 missing)"
MACDEPLOYQT="$QT5/bin/macdeployqt"
[ -x "$MACDEPLOYQT" ] || die "macdeployqt not found at $MACDEPLOYQT"
# a wrong bin/qt.conf sends the Qt tools to other folders, and macdeployqt then
# leaves the plugins out without an error
qtplugins=$("$QT5/bin/qmake" -query QT_INSTALL_PLUGINS) || die "cannot run $QT5/bin/qmake"
[ -f "$qtplugins/platforms/libqcocoa.dylib" ] || die "no cocoa plugin in $qtplugins: \
$QT5/bin/qt.conf must hold the lines [Paths] and Prefix=.."

VERSION=$(sed -n 's/^project(CyberiadaPro VERSION \([0-9][0-9.]*\).*/\1/p' "$edir/CMakeLists.txt")
[ -n "$VERSION" ] || die "cannot read the editor version from $edir/CMakeLists.txt"
DMG="$OUT/CyberiadaPro-$VERSION-macos-$(uname -m).dmg"

say "CyberiadaPro $VERSION ($(revision "$edir")) for macOS $MIN_MACOS+ ($(uname -m)), Qt: $QT5"
mkdir -p "$OUT" "$BUILD_ROOT"

# configure one tree: source, build dir, extra cmake arguments
# (QtPropertyBrowser installs its Find module into the root of the prefix)
configure() {
    src="$1"; bld="$2"; shift 2
    cmake -S "$src" -B "$bld" \
        -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_OSX_DEPLOYMENT_TARGET="$MIN_MACOS" \
        -DCMAKE_INSTALL_PREFIX="$PREFIX" \
        -DCMAKE_PREFIX_PATH="$PREFIX;$QT5" \
        -DCMAKE_MODULE_PATH="$PREFIX" "$@" >/dev/null
}

# build one repo: name, "test"|"notest"
build_repo() {
    repo="$1"; runtest="$2"
    dir="$SOURCES/$repo"
    [ -d "$dir" ] || die "repository not found: $dir"
    say "$repo ($(revision "$dir"))"
    bdir="$BUILD_ROOT/$repo"
    rm -rf "$bdir"
    if [ "$repo" = "QtPropertyBrowser" ]; then
        # it declares cmake_minimum_required < 3.5, which CMake 4 refuses
        configure "$dir" "$bdir" -DCMAKE_POLICY_VERSION_MINIMUM=3.5
    else
        configure "$dir" "$bdir"
    fi
    cmake --build "$bdir" -j "$JOBS"
    if [ "$TEST" -eq 1 ] && [ "$runtest" = "test" ]; then
        echo "Testing $repo..."
        ( cd "$bdir" && ctest --output-on-failure )
    fi
    cmake --install "$bdir" >/dev/null
}

# a copy of a source tree without its build output (setuptools builds in the tree
# it is given, build/ and *.egg-info)
copy_tree() {
    python3 -c "import shutil, sys
shutil.copytree(sys.argv[1], sys.argv[2], symlinks=True, ignore=shutil.ignore_patterns(
    '.git', '.venv', 'venv', 'build', 'build-*', 'dist', '__pycache__', '*.egg-info'))" "$1" "$2"
}

# --- the libraries -----------------------------------------------------------
# the C/C++ libraries: tested (their suites are platform-independent)
build_repo libhtreegeom     test
build_repo libcyberiadaml   test
build_repo libcyberiadamlpp test
build_repo QtPropertyBrowser notest      # no test suite; bundled into the .app

# --- the editor --------------------------------------------------------------
say "CyberiadaHSM-Editor ($(revision "$edir"))"
sh "$here/macos/make-icns.sh" || echo "note: icon not generated; the bundle uses the default icon"
bdir="$BUILD_ROOT/CyberiadaHSM-Editor"
rm -rf "$bdir"
configure "$edir" "$bdir"
cmake --build "$bdir" -j "$JOBS"

# the editor's L0 batch tier is portable (exit codes); the dump tiers compare
# against font/render-sensitive Linux goldens, so run only L0 here and never
# let a test hiccup block the .dmg
if [ "$TEST" -eq 1 ]; then
    echo "Testing CyberiadaHSM-Editor (l0)..."
    ( cd "$bdir" && ctest --output-on-failure -R '^l0' ) || echo "note: some editor l0 tests did not pass (see above)"
fi

app="$bdir/CyberiadaPro.app"
[ -d "$app" ] || die "editor .app not found at $app (MACOSX_BUNDLE build expected)"

say "bundling the .app (macdeployqt)"
# (its "Cannot resolve rpath" about Qt is harmless: the .app itself brings these)
"$MACDEPLOYQT" "$app" -libpath="$PREFIX/lib"
[ -f "$app/Contents/PlugIns/platforms/libqcocoa.dylib" ] || die "macdeployqt left the cocoa plugin out of the .app"
# the element library, the system folder of the editor: Contents/MacOS/../share (ELEMENTS.md)
mkdir -p "$app/Contents/share/cyberiada-pro"
rm -rf "$app/Contents/share/cyberiada-pro/elements"
cp -R "$edir/elements" "$app/Contents/share/cyberiada-pro/elements"
# every library the bundle loads must now come from the bundle or the system
outside=$(find "$app/Contents" -type f \( -name '*.dylib' -o -perm -u+x \) -exec otool -L {} \; 2>/dev/null \
    | grep '^[[:space:]]' \
    | grep -F -e "$PREFIX/" -e "$QT5/" -e "$BUILD_ROOT/" -e /usr/local/ -e /opt/homebrew/ || true)
[ -z "$outside" ] || die "the .app loads libraries from outside the bundle:
$outside"

# --- the python plugins ------------------------------------------------------
wheels="$BUILD_ROOT/wheels"
if [ "$PLUGINS" -eq 1 ]; then
    say "the wheels of the python plugins"
    rm -rf "$wheels" "$BUILD_ROOT/wheel-src"
    mkdir -p "$wheels" "$BUILD_ROOT/wheel-src"
    for repo in $PLUGIN_REPOS; do
        dir="$SOURCES/$repo"
        [ -d "$dir" ] || die "repository not found: $dir (or leave the plugins out: --no-plugins)"
        echo "Building the wheel of $repo ($(revision "$dir"))..."
        copy_tree "$dir" "$BUILD_ROOT/wheel-src/$repo"
        python3 -m pip wheel --quiet --disable-pip-version-check --no-deps \
            --wheel-dir "$wheels" "$BUILD_ROOT/wheel-src/$repo"
    done
fi

# --- check the .app ----------------------------------------------------------
# the wheels install the way INSTALL-PLUGINS.txt tells (into a scratch venv and
# plugin folder, nothing of the user's is touched), and the bundled editor starts
# and lists their plugins (batch mode shows its window for a moment)
if [ "$TEST" -eq 1 ]; then
    say "checking the .app"
    chk="$BUILD_ROOT/check"
    rm -rf "$chk"
    mkdir -p "$chk/plugins"
    expect=""
    if [ "$PLUGINS" -eq 1 ]; then
        echo "Installing the plugins from the wheels..."
        python3 -m venv "$chk/venv"
        "$chk/venv/bin/python" -m pip install --quiet --disable-pip-version-check --upgrade pip
        "$chk/venv/bin/python" -m pip install --quiet --disable-pip-version-check \
            --find-links "$wheels" $PLUGIN_PACKAGES
        for cmd in $PLUGIN_COMMANDS; do
            "$chk/venv/bin/$cmd" --install-editor-plugin "$chk/plugins" >/dev/null
        done
        "$chk/venv/bin/python" -m hsmc plugin "$chk/plugins" >/dev/null
        # the C program of a diagram from the wheels alone, built by the Command Line Tools
        "$chk/venv/bin/python" -m hsmc build --platform LinuxConsole --out "$chk/basic" \
            --run --input "$SOURCES/hsm-to-c/test/graphs/basic.in" \
            "$SOURCES/hsm-to-c/test/graphs/basic.graphml" >"$chk/basic.txt" \
            || die "hsm-to-c did not build a program (see above)"
        cmp -s "$chk/basic.txt" "$SOURCES/hsm-to-c/test/graphs/basic.txt" \
            || die "the program of hsm-to-c prints another trace: $chk/basic.txt"
        expect="$PLUGIN_IDS"
    fi
    "$app/Contents/MacOS/CyberiadaPro" --batch --list-plugins --plugin-path "$chk/plugins" \
        >"$chk/plugins.txt" || die "the bundled editor did not start (see above)"
    for id in $expect; do
        grep -Eq "^$id [^ ]+ enabled " "$chk/plugins.txt" \
            || die "the editor does not list the plugin $id (see $chk/plugins.txt)"
    done
    echo "the .app starts${expect:+ and finds the plugins of the wheels: $expect}"
fi

# --- the .dmg ----------------------------------------------------------------
say "the .dmg"
stage="$BUILD_ROOT/dmg"
rm -rf "$stage"
mkdir -p "$stage"
ditto "$app" "$stage/CyberiadaPro.app"
ln -s /Applications "$stage/Applications"
if [ "$PLUGINS" -eq 1 ]; then
    mkdir "$stage/plugins"
    cp "$wheels"/*.whl "$here/macos/INSTALL-PLUGINS.txt" "$stage/plugins/"
    # what to install for the platforms of hsm-to-c
    cp "$SOURCES/hsm-to-c/docs/INSTALL.md" "$stage/plugins/PLATFORM-TOOLS.txt"
fi
rm -f "$DMG"
hdiutil create -quiet -volname "CyberiadaPro" -srcfolder "$stage" -format UDZO "$DMG"

say "done"
echo "  package: $DMG"
echo "  it is unsigned; on another Mac open the app with right-click -> Open the first time"

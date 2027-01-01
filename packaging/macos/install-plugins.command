#!/bin/sh
# -----------------------------------------------------------------------------
# Install or update the python plugins of CyberiadaPro for the current user. In the
# .dmg it is "Install Plugins.command", next to plugins/ with the wheels: a double
# click runs it in Terminal.
#
#   ~/Library/Application Support/Cyberiada/CyberiadaPro/
#     python/     the python environment of the plugins, nothing else is changed
#     plugins/    the plugins, set to run with it
#
# build-macos.sh runs it too, to check the wheels.
#
# Copyright (C) 2026 Alexey Fedoseev <aleksey@fedoseev.net>
#
# This program is free software; you can redistribute it and/or modify it under
# the terms of the GNU Lesser General Public License, version 3 or later.
# -----------------------------------------------------------------------------
set -eu

here=$(cd "$(dirname "$0")" && pwd)
WHEELS="$here/plugins"
DATA="$HOME/Library/Application Support/Cyberiada/CyberiadaPro"
PYTHON=""

usage() {
    cat <<EOF
usage: $0 [options]
  --python EXE   the python3 to use (default: the first one of 3.8.1 or newer)
  --data DIR     the data folder of CyberiadaPro (default: $DATA)
  --wheels DIR   the folder of the wheels (default: $WHEELS)
  -h, --help     this help
EOF
}
while [ $# -gt 0 ]; do
    case "$1" in
        --python) PYTHON="$2"; shift 2 ;;
        --data) DATA="$2"; shift 2 ;;
        --wheels) WHEELS="$2"; shift 2 ;;
        -h|--help) usage; exit 0 ;;
        *) echo "unknown option: $1" >&2; usage; exit 2 ;;
    esac
done

die() { printf '\nerror: %s\n' "$*" >&2; exit 1; }

# without the Command Line Tools /usr/bin/python3 only opens their installer
usable() {
    [ -x "$1" ] || return 1
    if [ "$1" = /usr/bin/python3 ] && ! xcode-select -p >/dev/null 2>&1; then return 1; fi
    "$1" -c 'import sys, venv, ensurepip; sys.exit(sys.version_info < (3, 8, 1))' >/dev/null 2>&1
}

echo "Installing the plugins of CyberiadaPro"
set -- "$WHEELS"/*.whl
[ -f "$1" ] || die "no wheels in $WHEELS: run the script from the CyberiadaPro disk image"

if [ -n "$PYTHON" ]; then
    usable "$PYTHON" || die "$PYTHON is not a python3 of 3.8.1 or newer"
else
    for exe in "$(command -v python3 || true)" \
               /Library/Frameworks/Python.framework/Versions/Current/bin/python3 \
               /opt/homebrew/bin/python3 /usr/local/bin/python3 /usr/bin/python3; do
        if usable "$exe"; then PYTHON="$exe"; break; fi
    done
    [ -n "$PYTHON" ] || die "the plugins need Python 3.8.1 or newer. Install it from
https://www.python.org/downloads/macos/ or with the command
    xcode-select --install
and run this script again."
fi

env="$DATA/python"
py="$env/bin/python3"
mkdir -p "$DATA/plugins"
if ! "$py" -m pip --version >/dev/null 2>&1; then
    echo "Making the python environment with $PYTHON..."
    "$PYTHON" -m venv --clear "$env" || die "cannot make $env"
fi

echo "Installing the packages (from the disk image and PyPI)..."
offline="pip failed (see above): check the network connection and run the script again"
pip() { "$py" -m pip --disable-pip-version-check install --quiet "$@" || die "$offline"; }
pip --upgrade pip
pip --upgrade "$@" pyserial
# a rebuilt wheel of the same version replaces the installed one
pip --force-reinstall --no-deps "$@"

echo "Adding the plugins to CyberiadaPro..."
# the drawing by a model is the editor's own: the plugin of an older release goes
rm -rf "$DATA/plugins/hsm-maker"
for cmd in hsm-run fa-run; do
    "$env/bin/$cmd" --install-editor-plugin "$DATA/plugins" >/dev/null || die "$cmd did not add its plugin"
done
"$py" -m hsmc plugin "$DATA/plugins" >/dev/null || die "hsm-to-c did not add its plugin"

cat <<EOF

Done. Restart CyberiadaPro: the plugins are in the Plugins menu.
The C programs of hsm-to-c also need the compilers of their platform:
see plugins/PLATFORM-TOOLS.txt, then run this script again.
You can close this window.
EOF

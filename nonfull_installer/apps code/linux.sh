#!/bin/sh
set -eu
base="${XDG_CACHE_HOME:-$HOME/.cache}/dsflux"
mkdir -p "$base"
work=$(mktemp -d "$base/app.XXXXXXXX")
trap 'rm -rf "$work"' EXIT
start=$(awk '/^__ARCHIVE__$/ { print NR+1; exit }' "$0")
tail -n +"$start" "$0" | tar -xzf - -C "$work"
unset PYTHONHOME PYTHONPATH
"$work/python/bin/python3" -s -B "$work/installer/window.py"
exit 0
__ARCHIVE__

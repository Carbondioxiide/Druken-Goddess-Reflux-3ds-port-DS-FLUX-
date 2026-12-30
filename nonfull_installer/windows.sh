set -eu
root=$(dirname "$0")
cache="$HOME/.cache/dsflux"
mkdir -p "$cache"
runtime="$cache/cpython-3.12.16"
if [ ! -x "$runtime/bin/python3" ]; then
    echo "> Installing the bundled Linux Python runtime"
    tmp=$(mktemp -d "$cache/runtime.XXXXXXXX")
    trap 'rm -rf "$tmp"' EXIT
    tar -xzf "$root/linux.tar.gz" -C "$tmp"
    mv "$tmp/python" "$runtime"
fi
"$runtime/bin/python3" -u "$root/prepare.py" "$1" -o "$2"

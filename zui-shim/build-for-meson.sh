#!/bin/sh
# Build the Ailunia zui shim for meson and place the static library where the
# custom_target declared it. Zig keeps its own cache so incremental builds are
# cheap; the copy is the only thing meson sees.
set -eu

root=$1
out=$2
case "$out" in
  /*) ;;
  *) out="$(pwd)/$out" ;;
esac
build_dir=$(dirname "$out")
prefix="$build_dir/zui-out"
cache="$build_dir/zui-cache"

cd "$root/zui-shim"
zig build --release=fast --cache-dir "$cache" --prefix "$prefix"

lib="$prefix/lib/libailunia_zui.a"
if [ ! -f "$lib" ]; then
  echo "zui-shim: missing $lib" >&2
  exit 1
fi

cp "$lib" "$out"

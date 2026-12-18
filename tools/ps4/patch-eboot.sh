#!/usr/bin/env bash
# mk9-lauta (2026-12-18): update the game's eboot from a small binary patch instead of building it (docs/ps4/building.md).
#
#   tools/ps4/patch-eboot.sh <mk9-eboot_FROM_TO.xd3> [version XX.YY]
#
# The eboot is kept in out/ps4-eboot/eboot.bin (PS4_EBOOT_DIR changes that): the first one comes whole (unpacked
# there), every later one as an xdelta3 patch against the one before. FROM and TO in the patch's name are the first 12
# hex digits of the SHA-256 of the eboot it applies to and of the one it makes; both are checked. The eboot replaced
# is kept as eboot.bin.previous. With a version, the .pkg is built right after (tools/ps4/make-pkg.sh, with the
# PS4_* variables it reads).
#
# The eboot holds code translated from YOUR copy of the game: it and its patches are for your own console only.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../.." && pwd)"
DIR="${PS4_EBOOT_DIR:-$REPO/out/ps4-eboot}"
CUR="$DIR/eboot.bin"
PATCH="$(readlink -f "${1:?usage: patch-eboot.sh <mk9-eboot_FROM_TO.xd3> [version XX.YY]}")"
VERSION="${2:-}"
command -v xdelta3 >/dev/null || { echo "xdelta3 is missing: sudo apt install -y xdelta3" >&2; exit 1; }
[ -f "$PATCH" ] || { echo "no patch at $PATCH" >&2; exit 1; }
[ -f "$CUR" ] || { echo "no eboot at $CUR: unpack the first (whole) eboot there" >&2; exit 1; }

name="$(basename "$PATCH" .xd3)"
IFS=_ read -r _ from to <<<"$name"
[ -n "${from:-}" ] && [ -n "${to:-}" ] || { echo "$PATCH: the name should be mk9-eboot_FROM_TO.xd3" >&2; exit 1; }
have="$(sha256sum "$CUR" | cut -c1-12)"
if [ "$have" = "$to" ]; then
  echo "eboot already at $to"
else
  [ "$have" = "$from" ] || { echo "this patch is for eboot $from; yours is $have (apply the patches in order)" >&2; exit 1; }
  xdelta3 -d -f -s "$CUR" "$PATCH" "$DIR/eboot.bin.new"
  got="$(sha256sum "$DIR/eboot.bin.new" | cut -c1-12)"
  [ "$got" = "$to" ] || { rm -f "$DIR/eboot.bin.new"; echo "patched eboot is $got, expected $to" >&2; exit 1; }
  mv -f "$CUR" "$DIR/eboot.bin.previous"
  mv -f "$DIR/eboot.bin.new" "$CUR"
  echo "eboot $from -> $to"
fi
if [ -n "$VERSION" ]; then
  PS4_VERSION="$VERSION" exec bash "$HERE/make-pkg.sh" "$CUR"
fi

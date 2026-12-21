#!/usr/bin/env bash
# mk9-lauta (2026-12-21): sets up the PS4 toolchain in one go (docs/ps4/README.md, "Toolchain").
#
#   tools/ps4/setup-toolchain.sh [root, default ~/ps4tc]
#
# Downloads and builds, each step skipped when it is already there:
#   <root>/pb            PacBrew's OpenOrbis packages (headers, libc, create-fself, create-gp4, PkgTool)
#   <root>/SMW           a checkout of github.com/iHaiDeeZ/SMW at the tested commit (toolchain, runtime, make-pkg.sh)
#   <root>/smw-ps4-sdk   SMW's PS4 SDK (sdk-1: the libc++ 21 sysroot and Crema's RADV), checked by SHA-256
#   <root>/LLVM-21.1.8-Linux-X64   LLVM 21.1.8, with <root>/bin holding the clang-21, ld.lld-21... names
#   <root>/glslang-host  glslangValidator for this machine, from the SDK's copy
#   <root>/env.sh        the variables the build reads: ". <root>/env.sh" before building
# and fetches the SDK's third-party sources (tools/fetch_thirdparty.py).
#
# Needs: git, curl, xz, cmake, ninja, python3 (with Pillow for the package's pictures), xdelta3 for eboot patches.
# About 6 GB of disk. No game files are involved.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../.." && pwd)"
ROOT="$(readlink -m "${1:-$HOME/ps4tc}")"
SMW_COMMIT=2e8c2adfac0675a960192336ca26249019eca489
SDK_URL=https://github.com/iHaiDeeZ/SMW/releases/download/sdk-1/SMW-PS4-SDK-1.tar.xz
SDK_SHA256=15e7927cb01fa877c04ef59beca33907cb7fe3d39b035e3e296661c3a0f2e026
LLVM_NAME=LLVM-21.1.8-Linux-X64
LLVM_URL=https://github.com/llvm/llvm-project/releases/download/llvmorg-21.1.8/$LLVM_NAME.tar.xz

step() { printf '\n== %s\n' "$*"; }
missing=""
for c in git curl xz cmake ninja python3 xdelta3; do command -v "$c" >/dev/null || missing="$missing $c"; done
python3 -c 'import PIL' 2>/dev/null || missing="$missing python3-pil"
if [ -n "$missing" ]; then
  echo "missing:$missing" >&2
  echo "on Ubuntu/Debian: sudo apt install -y git curl xz-utils cmake ninja-build python3 python3-pil xdelta3" >&2
  exit 1
fi
mkdir -p "$ROOT"

step "SMW at ${SMW_COMMIT:0:8}"
if [ "$(git -C "$ROOT/SMW" rev-parse HEAD 2>/dev/null)" != "$SMW_COMMIT" ]; then
  [ -d "$ROOT/SMW/.git" ] || git clone -q https://github.com/iHaiDeeZ/SMW "$ROOT/SMW"
  git -C "$ROOT/SMW" fetch -q origin "$SMW_COMMIT"
  git -C "$ROOT/SMW" checkout -q "$SMW_COMMIT"
fi

step "PacBrew's OpenOrbis packages"
if [ -x "$ROOT/pb/opt/pacbrew/ps4/openorbis/bin/linux/create-fself" ]; then echo "already there"
else mkdir -p "$ROOT/pb" && bash "$ROOT/SMW/scripts/fetch-pacbrew.sh" "$ROOT/pb"; fi

step "SMW's PS4 SDK (sdk-1)"
if [ -d "$ROOT/smw-ps4-sdk/sysroot" ]; then echo "already there"
else
  if [ ! -f "$ROOT/sdk.tar.xz" ]; then
    curl -fL --retry 3 -o "$ROOT/sdk.tar.xz.part" "$SDK_URL"
    mv "$ROOT/sdk.tar.xz.part" "$ROOT/sdk.tar.xz"
  fi
  echo "$SDK_SHA256  $ROOT/sdk.tar.xz" | sha256sum -c --quiet - || { echo "sdk.tar.xz does not match its SHA-256" >&2; exit 1; }
  mkdir -p "$ROOT/smw-ps4-sdk" && tar -xJf "$ROOT/sdk.tar.xz" -C "$ROOT/smw-ps4-sdk" --strip-components=1
fi

step "LLVM 21.1.8"
if [ -x "$ROOT/$LLVM_NAME/bin/clang" ]; then echo "already there"
else curl -fL --retry 3 "$LLVM_URL" | tar -xJ -C "$ROOT"; fi
mkdir -p "$ROOT/bin"
for t in clang clang++ ld.lld llvm-ar llvm-ranlib llvm-strip llvm-objcopy; do
  ln -sf "$ROOT/$LLVM_NAME/bin/$t" "$ROOT/bin/$t-21"
done

step "env.sh"
cat > "$ROOT/env.sh" <<EOF
# Written by tools/ps4/setup-toolchain.sh: ". $ROOT/env.sh" before building for the PS4.
export OPENORBIS=$ROOT/pb/opt/pacbrew/ps4/openorbis
export PS4_SDK=$ROOT/smw-ps4-sdk
export PS4_SYSROOT=\$PS4_SDK/sysroot
export PS4_SMW=$ROOT/SMW
export PS4_LLVM=$ROOT/$LLVM_NAME
export PS4_GLSLANG=$ROOT/glslang-host/StandAlone/glslangValidator
export PATH=$ROOT/bin:\$PS4_LLVM/bin:\$PATH
EOF
cat "$ROOT/env.sh"

step "the SDK's third-party sources"
( cd "$REPO" && python3 tools/fetch_thirdparty.py )

step "glslangValidator for this machine"
if [ -x "$ROOT/glslang-host/StandAlone/glslangValidator" ]; then echo "already there"
else
  cmake -S "$REPO/sdk/thirdparty/glslang" -B "$ROOT/glslang-host" -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_C_COMPILER="$ROOT/bin/clang-21" -DCMAKE_CXX_COMPILER="$ROOT/bin/clang++-21" \
    -DENABLE_OPT=OFF -DGLSLANG_TESTS=OFF -DENABLE_HLSL=OFF >/dev/null
  ninja -C "$ROOT/glslang-host" glslangValidator
fi

printf '\nThe toolchain is ready. Next: . %s/env.sh, then docs/ps4/README.md from "Your game files".\n' "$ROOT"

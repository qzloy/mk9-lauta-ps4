#!/usr/bin/env bash
# mk9-lauta (2026-12-17): PS4 fake-PKG from an eboot.bin (docs/ps4/README.md).
#
#   tools/ps4/make-pkg.sh <eboot.bin> [out-dir]
#
#   PS4_TITLE_ID  default MKLT00001 (smoke test: use another, e.g. RXSM00001, so both can be installed)
#   PS4_TITLE     default "Mortal Kombat Komplete Edition (mk9-lauta)"
#   PS4_VERSION   default 01.00 (XX.YY)
#   PS4_LABEL     default MK9LAUTAPS4 (content label, 16 characters at most, A-Z and 0-9)
#   PS4_PKG_NAME  default MK9-Lauta-PS4: the package is written as <PS4_PKG_NAME>_v<PS4_VERSION>.pkg
#   PS4_ICON      your own picture for the icon (PNG, JPEG...; any size and shape: the middle square is cropped
#                 and scaled to 512x512). Without one (here or in PS4_PICTURES) the package gets a plain text icon.
#   PS4_SPLASH    optional: the picture shown full screen while the game starts (cropped to 16:9 and scaled to
#                 1920x1080): the app draws it on its first frame (splash.rgba in the package); also sce_sys/pic0.png.
#   PS4_BACKGROUND  default PS4_ICON: the picture shown behind the icon while the app is selected (cropped to 16:9 and
#                 scaled to 1920x1080; a square picture is shown whole, centred on a dark ground made from it)
#   PS4_PLAIN_TITLE, PS4_PLAIN_SUBTITLE  the plain text icon's two lines (default "MK9", "LAUTA · PS4")
#   PS4_PICTURES  default ~/mk9-pictures: your own pictures, used when the variables above are not set: icon.* for
#                 PS4_ICON, splash.* for PS4_SPLASH and PS4_BACKGROUND (any of .png .jpg .jpeg .avif)
#
# Packs the eboot with your own pictures (or plain text ones drawn here: no artwork is shipped) through SMW's make-pkg.sh
# (PkgTool, create-gp4), with the plain homebrew identity SMW's Vulkan eboot runs under (4.5 GiB of direct memory).
# The game's files are NOT in the package: they go to the console's /data/mk9-lauta over FTP (docs/ps4/README.md).
#
# The eboot of the game holds code recompiled from YOUR copy of the game: the package is for your own console. Never
# share it.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../.." && pwd)"
: "${OPENORBIS:?. ~/ps4tc/env.sh first}"
: "${PS4_SMW:?. ~/ps4tc/env.sh first (PS4_SMW: a checkout of github.com/iHaiDeeZ/SMW)}"

EBOOT="$(readlink -f "${1:?usage: make-pkg.sh <eboot.bin> [out-dir]}")"
OUT="$(readlink -m "${2:-$REPO/out/ps4-pkg}")"
TITLE_ID="${PS4_TITLE_ID:-MKLT00001}"
TITLE="${PS4_TITLE:-Mortal Kombat Komplete Edition (mk9-lauta)}"
VERSION="${PS4_VERSION:-01.00}"
LABEL="${PS4_LABEL:-MK9LAUTAPS4}"
PKG_NAME="${PS4_PKG_NAME:-MK9-Lauta-PS4}"
# Your own pictures (PS4_PICTURES) stand in for the variables you did not set.
PICTURES="${PS4_PICTURES:-$HOME/mk9-pictures}"
picture() {
  local ext
  for ext in png jpg jpeg avif PNG JPG JPEG AVIF; do
    [ -f "$PICTURES/$1.$ext" ] && { echo "$PICTURES/$1.$ext"; return 0; }
  done
  return 0
}
MY_ICON="$(picture icon)"
MY_SPLASH="$(picture splash)"
: "${PS4_ICON:=${MY_ICON:-}}"
[ -n "${PS4_SPLASH:-}" ] || [ -z "$MY_SPLASH" ] || PS4_SPLASH="$MY_SPLASH"
[ -n "${PS4_BACKGROUND:-}" ] || [ -z "$MY_SPLASH" ] || PS4_BACKGROUND="$MY_SPLASH"
ICON="${PS4_ICON:+$(readlink -m "$PS4_ICON")}"
BACKGROUND="${PS4_BACKGROUND:+$(readlink -m "$PS4_BACKGROUND")}"
BACKGROUND="${BACKGROUND:-$ICON}"
echo "pictures: icon ${ICON:-plain text}, background ${BACKGROUND:-plain text}, splash ${PS4_SPLASH:-none}"
if [ -z "$ICON" ]; then
  echo "note: no icon of your own, so the package gets a plain text one. Put your pictures in $PICTURES" >&2
  echo "      (icon.png or .jpg for the icon, splash.png or .jpg for the start screen and background): see" >&2
  echo "      docs/ps4/README.md, \"Your own pictures\"." >&2
fi
[ -f "$EBOOT" ] || { echo "missing $EBOOT" >&2; exit 1; }
[ -z "$ICON" ] || [ -f "$ICON" ] || { echo "missing icon picture $ICON" >&2; exit 1; }
SPLASH="${PS4_SPLASH:+$(readlink -m "$PS4_SPLASH")}"
[ -z "$SPLASH" ] || [ -f "$SPLASH" ] || { echo "missing splash picture $SPLASH" >&2; exit 1; }
[ -z "$BACKGROUND" ] || [ -f "$BACKGROUND" ] || { echo "missing background picture $BACKGROUND" >&2; exit 1; }

mkdir -p "$OUT"
STAGE="$(mktemp -d)"
trap 'rm -rf "$STAGE"' EXIT
mkdir -p "$STAGE/sce_sys"
cp "$EBOOT" "$STAGE/eboot.bin"
# icon0.png 512x512 and pic1.png 1920x1080 (the background while the app is selected).
python3 - "$ICON" "$BACKGROUND" "$STAGE/sce_sys" "$SPLASH" <<'PY'
import sys
from PIL import Image, ImageFilter, ImageOps
icon_src, bg_src, out, splash_src = sys.argv[1:5]

def crop_to(im, ratio):  # the middle of the picture at width/height = ratio
    w, h = im.size
    if w / h > ratio:
        nw = round(h * ratio)
        return im.crop(((w - nw) // 2, 0, (w - nw) // 2 + nw, h))
    nh = round(w / ratio)
    return im.crop((0, (h - nh) // 2, w, (h - nh) // 2 + nh))

def load(path):
    return ImageOps.exif_transpose(Image.open(path)).convert("RGB")

def font(size):
    from PIL import ImageFont
    for name in ("DejaVuSans-Bold.ttf", "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
                 "LiberationSans-Bold.ttf", "/usr/share/fonts/truetype/liberation/LiberationSans-Bold.ttf"):
        try:
            return ImageFont.truetype(name, size)
        except OSError:
            pass
    try:
        return ImageFont.load_default(size=size)  # Pillow 10.1+
    except TypeError:
        return ImageFont.load_default()

def plain(w, h):  # no picture of the player's own: plain text on a dark ground, no artwork
    from PIL import ImageDraw
    im = Image.new("RGB", (w, h), (18, 18, 22))
    d = ImageDraw.Draw(im)
    big, small = font(h * 30 // 100), font(h * 8 // 100)
    import os
    title = os.environ.get("PS4_PLAIN_TITLE", "MK9")
    sub = os.environ.get("PS4_PLAIN_SUBTITLE", "LAUTA  \u00b7  PS4")
    big = font(h * 30 // 100 if len(title) <= 4 else h * 60 // 100 // max(len(title), 1))
    d.text((w // 2, h * 46 // 100), title, font=big, fill=(236, 236, 240), anchor="mm")
    d.text((w // 2, h * 72 // 100), sub, font=small, fill=(150, 150, 160), anchor="mm")
    return im

icon = crop_to(load(icon_src), 1.0).resize((512, 512), Image.LANCZOS) if icon_src else plain(512, 512)
icon.save(f"{out}/icon0.png")

bg = load(bg_src) if bg_src else None
if bg is None:
    pic = plain(1920, 1080)
elif bg.width / bg.height >= 1.5:  # wide enough: fill the screen
    pic = crop_to(bg, 16 / 9).resize((1920, 1080), Image.LANCZOS)
else:  # square or tall: shown whole, on a blurred, darkened fill of itself
    pic = crop_to(bg, 16 / 9).resize((1920, 1080), Image.LANCZOS).filter(ImageFilter.GaussianBlur(40))
    pic = Image.eval(pic, lambda v: v * 35 // 100)
    whole = bg.copy()
    whole.thumbnail((1000, 1000), Image.LANCZOS)
    pic.paste(whole, ((1920 - whole.width) // 2, (1080 - whole.height) // 2))
pic.save(f"{out}/pic1.png")
print(f"icon {icon_src or 'plain text'} -> icon0.png 512x512, background {bg_src or 'plain text'} -> pic1.png 1920x1080")
if splash_src:
    splash = crop_to(load(splash_src), 16 / 9).resize((1920, 1080), Image.LANCZOS)
    splash.save(f"{out}/pic0.png")
    # What the app itself shows from its first moment (ps4_vk_wsi.cpp): raw RGBA in the package's root (/app0).
    with open(f"{out}/../splash.rgba", "wb") as raw:
        raw.write(splash.convert("RGBA").tobytes())
    print(f"splash {splash_src} -> pic0.png and splash.rgba 1920x1080")
PY

# PkgTool's pkg_build crashes ("Sequence contains no elements") on empty folders.
find "$STAGE" -type d -empty -delete
SFO_STYLE=plain NO_RIGHT_SPRX=1 DOLPHIN_PS4_MODULES_DIR=/nonexistent PS4_BUILD_ROOT="${PS4_BUILD_ROOT:-/nonexistent}" \
    bash "$PS4_SMW/scripts/make-pkg.sh" "$STAGE" "$TITLE_ID" "$TITLE" "$VERSION" "$LABEL" "$OUT" > "$STAGE.out"
BUILT="$(tail -1 "$STAGE.out")"; rm -f "$STAGE.out"
# A readable file name with the version; the content ID stays inside the package.
FRIENDLY="$OUT/${PKG_NAME}_v${VERSION}.pkg"
mv -f "$BUILT" "$FRIENDLY"
echo "$FRIENDLY"

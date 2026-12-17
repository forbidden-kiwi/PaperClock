"""Append Latin glyphs to the existing WideFont headers.

ASCII 0x20-0x7A stays the original Google Sans Flex bitmap. Codes above
that are rendered from Segoe UI at a matching cap height, because the
source variable font is not in the tree. drawWideText indexes one byte,
so Polish letters that do not fit in Latin-1 are parked at 0x80-0x8F.
"""
import os
import re
from PIL import Image, ImageDraw, ImageFont

FONT_DIR = r"c:\Users\domin\Desktop\paperwake\include\Fonts"
REGULAR = r"C:\Windows\Fonts\segoeui.ttf"
SEMIBOLD = r"C:\Windows\Fonts\segoeuib.ttf"

FILES = [
    "GoogleSansFlexRegularSettingsRow.h",
    "GoogleSansFlexRegularSmall.h",
    "GoogleSansFlexRegularAlarmTime.h",
    "GoogleSansFlexRegularSettingsTab.h",
    "GoogleSansFlexSemiBoldSettingsTab.h",
    "GoogleSansFlexSemiBoldSettingsTitle.h",
]

# Display-byte -> Unicode. Latin-1 letters pass through as themselves.
POLISH = {
    0x80: 0x0105, 0x81: 0x0107, 0x82: 0x0119, 0x83: 0x0142,
    0x84: 0x0144, 0x85: 0x015B, 0x86: 0x017A, 0x87: 0x017C,
    0x88: 0x0104, 0x89: 0x0106, 0x8A: 0x0118, 0x8B: 0x0141,
    0x8C: 0x0143, 0x8D: 0x015A, 0x8E: 0x0179, 0x8F: 0x017B,
}


def codepoint_for(byte):
    if byte in POLISH:
        return POLISH[byte]
    if byte == 0xB0 or 0xC0 <= byte <= 0xFF:
        return byte
    return None


def parse_header(text):
    bm = re.search(r"Bitmaps\[\] PROGMEM = \{(.+?)\};", text, re.S)
    glyphs = re.findall(
        r"\{\s*(-?\d+)\s*,\s*(-?\d+)\s*,\s*(-?\d+)\s*,\s*(-?\d+)\s*,\s*(-?\d+)\s*,\s*(-?\d+)\s*\}",
        text,
    )
    metas = re.findall(r"0x([0-9A-Fa-f]{2}),\s*0x([0-9A-Fa-f]{2}),\s*(\d+)\s*\};", text)
    if not bm or not glyphs or not metas:
        raise SystemExit("unrecognized header")
    bitmap = [int(h, 16) for h in re.findall(r"0x([0-9A-Fa-f]{2})", bm.group(1))]
    parsed = [(int(a), int(b), int(c), int(d), int(e), int(f)) for a, b, c, d, e, f in glyphs]
    first = int(metas[-1][0], 16)
    last = int(metas[-1][1], 16)
    y_advance = int(metas[-1][2])
    if len(parsed) != last - first + 1:
        raise SystemExit("glyph count %d, range %02X-%02X" % (len(parsed), first, last))
    return bitmap, parsed, first, last, y_advance


def pack_glyph(mask, advance, x_off, y_off):
    w, h = mask.size
    bits = []
    px = mask.load()
    for y in range(h):
        for x in range(w):
            bits.append(1 if px[x, y] else 0)
    data = []
    acc = 0
    n = 0
    for bit in bits:
        acc = (acc << 1) | bit
        n += 1
        if n == 8:
            data.append(acc)
            acc = 0
            n = 0
    if n:
        data.append(acc << (8 - n))
    return data, (w, h, advance, x_off, y_off)


def render_glyph(font, ch, cap_top, cap_h):
    ascent, descent = font.getmetrics()
    canvas_h = ascent + descent + 4
    probe = Image.new("L", (8, 8), 255)
    draw = ImageDraw.Draw(probe)
    bbox = draw.textbbox((0, 0), ch, font=font)
    width = max(8, bbox[2] - bbox[0] + 8)
    img = Image.new("L", (width, canvas_h), 255)
    draw = ImageDraw.Draw(img)
    draw.text((2 - bbox[0], 2), ch, font=font, fill=0)
    ink = []
    px = img.load()
    for y in range(img.size[1]):
        for x in range(img.size[0]):
            if px[x, y] < 160:
                ink.append((x, y))
    if not ink:
        space = font.getlength(" ")
        return [], (0, 0, max(1, int(round(space))), 0, 0)
    minx = min(p[0] for p in ink)
    maxx = max(p[0] for p in ink)
    miny = min(p[1] for p in ink)
    maxy = max(p[1] for p in ink)
    crop = img.crop((minx, miny, maxx + 1, maxy + 1))
    mask = crop.point(lambda p: 255 if p < 160 else 0)
    # Baseline sits at y = 2 + ascent in the canvas (Pillow draws from the top).
    baseline = 2 + ascent
    y_off = miny - baseline
    # Capitals share H's baseline. An accent above the letter is extra
    # height, so the bitmap shifts up and the letter stays bottom-flush.
    # A mark below (cedilla, ogonek) stays top-aligned and hangs down.
    if ch.isupper() or ch in "ÄÖÜÅÆØ":
        if ch in "ÇĄĘ":
            y_off = cap_top
        else:
            y_off = cap_top - (mask.size[1] - cap_h)
    x_off = 1
    advance = max(mask.size[0] + 2, int(round(font.getlength(ch))))
    data, metrics = pack_glyph(mask, advance, x_off, y_off)
    return data, metrics


def choose_size(path, target_h):
    lo, hi = 8, 80
    best = 16
    while lo <= hi:
        mid = (lo + hi) // 2
        font = ImageFont.truetype(path, mid)
        img = Image.new("L", (80, 80), 255)
        draw = ImageDraw.Draw(img)
        box = draw.textbbox((0, 0), "H", font=font)
        h = box[3] - box[1]
        best = mid
        if h < target_h:
            lo = mid + 1
        elif h > target_h:
            hi = mid - 1
        else:
            break
    return ImageFont.truetype(path, best)


def rewrite(path):
    text = open(path, encoding="utf-8").read()
    bitmap, glyphs, first, last, y_advance = parse_header(text)
    if last >= 0xFF:
        print("skip", os.path.basename(path))
        return
    ref = None
    for ch in ("H", "0", "8"):
        idx = ord(ch) - first
        if 0 <= idx < len(glyphs) and glyphs[idx][2] > 0:
            ref = glyphs[idx]
            break
    if ref is None:
        ref = next(g for g in glyphs if g[2] > 0)
    cap_h = ref[2]
    cap_top = ref[5]
    face_path = SEMIBOLD if "SemiBold" in path else REGULAR
    font = choose_size(face_path, cap_h)
    extra = []
    for byte in range(0x7B, 0x100):
        cp = codepoint_for(byte)
        if cp is None:
            extra.append(([], (0, 0, 0, 0, 0)))
            continue
        data, metrics = render_glyph(font, chr(cp), cap_top, cap_h)
        extra.append((data, metrics))
    offset = len(bitmap)
    new_glyphs = list(glyphs)
    # extra was built for bytes 0x7B..0xFF. Fonts that already stop earlier
    # need empty slots for the gap, then those same rendered glyphs.
    rendered = {0x7B + i: extra[i] for i in range(len(extra))}
    extra = []
    for byte in range(last + 1, 0x100):
        extra.append(rendered.get(byte, ([], (0, 0, 0, 0, 0))))
    for data, (w, h, adv, xo, yo) in extra:
        new_glyphs.append((offset, w, h, adv, xo, yo))
        bitmap.extend(data)
        offset += len(data)
    # Rebuild the two arrays and the trailing font object. Keep the include.
    name = re.search(r"const uint8_t (\w+)Bitmaps", text).group(1)
    out = ["#pragma once", '#include "../WideFont.h"', ""]
    out.append("const uint8_t %sBitmaps[] PROGMEM = {" % name)
    for i in range(0, len(bitmap), 12):
        chunk = ", ".join("0x%02X" % b for b in bitmap[i:i + 12])
        out.append("  " + chunk + ",")
    out.append("};")
    out.append("")
    out.append("const WideGlyph %sGlyphs[] PROGMEM = {" % name)
    for index, (bo, w, h, adv, xo, yo) in enumerate(new_glyphs):
        code = first + index
        out.append("  { %5d, %3d, %3d, %3d, %4d, %4d }, // 0x%02X" % (bo, w, h, adv, xo, yo, code))
    out.append("};")
    out.append("")
    out.append("const WideFont %s PROGMEM = {" % name)
    out.append("  (uint8_t  *)%sBitmaps," % name)
    out.append("  (WideGlyph *)%sGlyphs," % name)
    out.append("  0x%02X, 0xFF, %d };" % (first, y_advance))
    out.append("")
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(out))
    print("extended", os.path.basename(path), "glyphs", len(new_glyphs), "bytes", len(bitmap))


if __name__ == "__main__":
    for name in FILES:
        rewrite(os.path.join(FONT_DIR, name))

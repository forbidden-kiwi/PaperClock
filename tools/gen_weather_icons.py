"""Build 1-bit weather icons from the confirmed sheet, centered on the ink."""
import os
from PIL import Image

SRC = r"C:\Users\domin\.cursor\projects\c-Users-domin-Desktop-paperwake\assets\vecteezy_weather-icons-with-white-background_89585-63b6a404-faa2-4976-8db0-aa1128a134c8.jpg"
OUT = r"c:\Users\domin\Desktop\paperwake\include\WeatherIcons.h"
SIZE = 44
CELL = 256

# Sheet order, then the derived lone cloud.
NAMES = [
    "Sun", "SunCloud", "Moon", "MoonCloud",
    "Rain", "HeavyRain", "Snow", "HeavySnow",
    "Sleet", "Hail", "Bolt", "Storm",
    "Tornado", "Wind", "Fog", "Thermo",
    "Cloud",
]


def ink_bbox(im):
    gray = im.convert("L")
    mask = gray.point(lambda p: 255 if p < 200 else 0)
    return mask.getbbox()


def to_bitmap(im):
    gray = im.convert("L").resize((SIZE, SIZE), Image.Resampling.LANCZOS)
    row_bytes = (SIZE + 7) // 8
    data = []
    px = gray.load()
    for y in range(SIZE):
        for byte_i in range(row_bytes):
            value = 0
            for bit in range(8):
                x = byte_i * 8 + bit
                if x < SIZE and px[x, y] < 160:
                    value |= 0x80 >> bit
            data.append(value)
    return data


def centered(crop):
    side = max(crop.size) + 8
    tile = Image.new("L", (side, side), 255)
    tile.paste(crop.convert("L"), ((side - crop.size[0]) // 2, (side - crop.size[1]) // 2))
    return tile


def main():
    src = Image.open(SRC).convert("RGB")
    tiles = []
    for index in range(16):
        col, row = index % 4, index // 4
        cell = src.crop((col * CELL, row * CELL, (col + 1) * CELL, (row + 1) * CELL))
        box = ink_bbox(cell)
        tiles.append(centered(cell.crop(box)))
    # Snow is row 1, col 2. Flakes start after a gap under the cloud.
    snow = src.crop((2 * CELL, 1 * CELL, 3 * CELL, 2 * CELL))
    cloud = snow.crop((0, 0, CELL, 163))
    tiles.append(centered(cloud.crop(ink_bbox(cloud))))

    lines = [
        "#pragma once",
        "#include <stdint.h>",
        "",
        "// 44x44 1-bit icons, row-major, MSB first, byte-aligned rows.",
        "// Cropped to the ink and centered. Cloud is the snow glyph without flakes.",
        "constexpr int16_t kWeatherIconSize = 44;",
        "constexpr int kWeatherIconCount = 17;",
        "",
    ]
    for name, tile in zip(NAMES, tiles):
        data = to_bitmap(tile)
        lines.append("const uint8_t kWeather%s[] PROGMEM = {" % name)
        for i in range(0, len(data), 12):
            chunk = ", ".join("0x%02X" % b for b in data[i:i + 12])
            lines.append("  " + chunk + ",")
        lines.append("};")
        lines.append("")
    lines.append("inline const uint8_t *weatherIconBitmap(int id) {")
    lines.append("  switch (id) {")
    for i, name in enumerate(NAMES):
        lines.append("    case %d: return kWeather%s;" % (i, name))
    lines.append("    default: return kWeatherCloud;")
    lines.append("  }")
    lines.append("}")
    lines.append("")
    with open(OUT, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(lines))
    print("wrote", OUT, "icons", len(tiles))


if __name__ == "__main__":
    main()

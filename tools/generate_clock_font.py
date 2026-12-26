#!/usr/bin/env python3
"""Generate deterministic, embedded glyphs for the offline Catalan clock.

Run with the system Python/Pillow. Font source: DejaVu Sans, Bitstream Vera
license; see docs/clock-font-license.txt. No fonts are fetched at runtime.
"""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
import math

ROOT = Path(__file__).resolve().parents[1]
CHARACTERS = ''.join(chr(n) for n in range(32, 127)) + "ÀÈÉÍÏÒÓÚÜàèéíïòóúüÇç’"
output = ['#pragma once', '#include <cstddef>', '#include <cstdint>',
          'namespace local_clock {',
          'struct Glyph { uint32_t code; uint16_t advance, width; uint32_t offset; };',
          'struct Font { int height; const Glyph *glyphs; size_t count; const uint8_t *data; };']
for name, size, filename in [('large', 32, 'DejaVuSans-Bold.ttf'), ('small', 14, 'DejaVuSans.ttf')]:
    font = ImageFont.truetype('/usr/share/fonts/truetype/dejavu/' + filename, size)
    height = sum(font.getmetrics())
    glyphs, data = [], bytearray()
    for character in CHARACTERS:
        advance = math.ceil(font.getlength(character))
        width = max(1, advance + 2)
        image = Image.new('L', (width, height))
        ImageDraw.Draw(image).text((0, 0), character, font=font, fill=255, anchor='la')
        glyphs.append((ord(character), advance, width, len(data)))
        for y in range(height):
            for x in range(0, width, 8):
                data.append(sum(1 << (7 - bit) for bit in range(8)
                                if x + bit < width and image.getpixel((x + bit, y)) >= 128))
    output.append(f'static const uint8_t {name}_bits[] = {{')
    output.extend(','.join(str(n) for n in data[i:i+32]) + ',' for i in range(0, len(data), 32))
    output.append('};')
    output.append(f'static const Glyph {name}_glyphs[] = {{')
    output.extend('{' + ','.join(map(str, glyph)) + '},' for glyph in glyphs)
    output.extend(['};', f'static const Font {name}_font = {{{height}, {name}_glyphs, '
                   f'sizeof({name}_glyphs)/sizeof(Glyph), {name}_bits}};'])
output.append('} // namespace local_clock')
(ROOT / 'include/local_clock_font.h').write_text('\n'.join(output) + '\n')
print('Generated embedded fonts:', len('\n'.join(output)), 'source bytes')

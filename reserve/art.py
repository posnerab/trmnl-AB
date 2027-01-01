"""Generate private 1-bit glyphs and six-hour lunar samples for the OG build."""
import datetime as dt
import re
import sys
from pathlib import Path

import astronomy
from PIL import Image, ImageDraw, ImageFont

almanac, regular, bold, hebrew, target = sys.argv[1:]
source = Path(almanac).read_text(encoding="utf8")
start = int(re.search(r"schedule\[\] = \{\s*\{(\d+)", source)[1])
end = int(re.search(r"expires = (\d+)", source)[1])
alphabet = list(map(chr, range(32, 127))) + sorted({ch for ch in source if ord(ch) >= 127})
assert all(0x590 <= ord(ch) < 0x600 for ch in alphabet[95:])
with Path(target).open("w", encoding="ascii", newline="\n") as out:
    def emit(line):
        print(line, file=out)

    emit("#pragma once\n#include <stdint.h>")
    emit("struct Glyph { uint32_t pos; uint8_t w,h,advance; int8_t x,y; };")
    emit("static const uint16_t rtlCodes[] = {"+",".join(str(ord(ch)) for ch in alphabet[95:])+"};")
    bits = bytearray()
    emit("static const Glyph atlas[][%d] = {" % len(alphabet))
    for size, face in [(15, regular), (18, regular), (19, bold), (28, bold), (36, bold), (54, bold), (96, bold), (124, bold)]:
        latin = ImageFont.truetype(face, size)
        rtl = ImageFont.truetype(hebrew, size)
        emit("{")
        for ch in alphabet:
            font = rtl if ord(ch) >= 127 else latin
            if size >= 96 and ch not in '0123456789:':
                emit("{},")
                continue
            x,y,right,bottom = font.getbbox(ch, anchor="ls")
            w,h = right-x, bottom-y
            emit("{%d,%d,%d,%d,%d,%d}," % (len(bits),w,h,round(font.getlength(ch)),x,y))
            if w and h:
                im = Image.new("L",(w,h))
                ImageDraw.Draw(im).text((-x,-y),ch,font=font,anchor="ls",fill=255)
                bits.extend(im.point(lambda v: 255 if v>=105 else 0,mode="1").tobytes())
        emit("},")
    emit("};\nstatic const uint8_t pixels1bit[] = {")
    for i in range(0,len(bits),32):
        emit(",".join(map(str,bits[i:i+32]))+",")
    emit("};\nstatic const uint16_t phases[] = {")
    for t in range(start,end+21600,21600):
        utc = dt.datetime.fromtimestamp(t,dt.timezone.utc)
        phase = astronomy.MoonPhase(astronomy.Time.Make(utc.year,utc.month,utc.day,utc.hour,0,0))
        emit(str(round(phase*100)%36000)+",")
    emit("};")

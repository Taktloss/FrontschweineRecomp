#!/usr/bin/env python3
"""Schriften des Menüs als C-Felder: menu_fonts.py <Ordner mit den TTF von Google Fonts (ofl/)>"""
import sys
from io import BytesIO
from pathlib import Path

from fontTools import subset

OUT = Path(__file__).resolve().parent.parent / "menu" / "fonts"
LETTERS = [*range(0x20, 0x180), 0x2013, 0x2014, 0x2018, 0x2019, 0x201A, 0x201C, 0x201E, 0x2022, 0x2026,
           0x20AC, 0x2190, 0x2191, 0x2192, 0x2193]
FONTS = {"title": ("BlackOpsOne-Regular.ttf", "Black Ops One"), "text": ("BarlowCondensed-SemiBold.ttf", "Barlow Condensed SemiBold")}

for name, (file, family) in FONTS.items():
    options = subset.Options()
    options.layout_features = []
    options.name_IDs = []
    font = subset.load_font(str(Path(sys.argv[1]) / file), options)
    sub = subset.Subsetter(options)
    sub.populate(unicodes=LETTERS)
    sub.subset(font)
    data = BytesIO()
    font.save(data)
    raw = data.getvalue()
    lines = [",".join(map(str, raw[i:i + 32])) + "," for i in range(0, len(raw), 32)]
    (OUT / f"{name}.inc").write_text(f"/* {family}, SIL Open Font License 1.1 (OFL-*.txt); made by tools/menu_fonts.py */\n"
                                     + "\n".join(lines) + "\n")
    print(name, len(raw))

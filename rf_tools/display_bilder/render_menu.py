#!/usr/bin/env python3
"""Nachbildung des RF2000-Displays (20x4) im Stil der rf_docs/hotend-Bilder.

Zeilen-Typen (wie Marlin HD44780, Spalte 0 der Auswahlmarke weggelassen wie in den hotend-Bildern):
  ("B", text)          Zurück-Eintrag:  ↑text
  ("S", text)          Untermenü:       text ... >
  ("A", text)          Aktion/G-Code:   text
  ("E", text, wert)    Wert ändern:     text:   wert
  ("T", text)          fester Text ab Spalte 0
"""
import sys
from PIL import Image, ImageDraw, ImageFont

W = 20
FONT = ImageFont.truetype("/System/Library/Fonts/Menlo.ttc", 26, index=1)  # Menlo Bold

def line(item):
    k = item[0]
    if k == "B":
        s = "↑" + item[1]
    elif k == "S":
        lab = item[1][: W - 2]
        s = lab.ljust(W - 2) + ">"
    elif k == "A":
        s = item[1][: W - 1]
    elif k == "E":
        lab, val = item[1], item[2]
        lab = lab[: W - 2 - len(val)]
        n = W - 2 - len(val) - len(lab)
        s = lab + ":" + " " * n + val
    elif k == "T":
        s = item[1]
    else:
        raise ValueError(k)
    return s[:W].ljust(W)

PW, PH = 393, 207          # Rahmen
GAP, M = 16, 10
LX, LY, LW, LH = 28, 26, 337, 156   # LCD-Fläche im Rahmen
ROW0, PITCH = 64, 34       # Zeilenmitte der ersten Zeile (Bild-y) und Abstand
CW = 15.6
BLUE = (29, 63, 214)

def lcd_bg():
    img = Image.new("RGB", (LW, LH), BLUE)
    px = img.load()
    for y in range(LH):
        for x in range(LW):
            d = min(x, y, LW - 1 - x, LH - 1 - y)
            if d < 14:
                f = 0.66 + 0.34 * (d / 14)
                px[x, y] = tuple(int(c * f) for c in BLUE)
    return img

BG = None
# eigene Zeichen (5x8) wie in der Firmware: Startbild-Würfel, Balken, Thermometer
GLYPH = {
    "\u2460": (0x00, 0x01, 0x06, 0x18, 0x1E, 0x1F, 0x1F, 0x1F),   # Würfel oben links
    "\u2461": (0x00, 0x10, 0x0C, 0x03, 0x0F, 0x15, 0x0B, 0x15),   # Würfel oben rechts
    "\u2462": (0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x07, 0x01, 0x00),   # Würfel unten links
    "\u2463": (0x0B, 0x15, 0x0B, 0x15, 0x0B, 0x1C, 0x10, 0x00),   # Würfel unten rechts
    "\u2464": (0x1F, 0x00, 0x0A, 0x00, 0x00, 0x00, 0x00, 0x00),   # Unterstrich
    "\u2465": (0x15, 0x0A, 0x15, 0x0A, 0x15, 0x0A, 0x15, 0x0A),   # Balken halb
    "\u2466": (0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F),   # Balken voll
    "\u2467": (0x04, 0x0A, 0x0A, 0x0A, 0x11, 0x1F, 0x1F, 0x0E),   # Thermometer
}

def panel(rows, sel=None):
    global BG
    if BG is None:
        BG = lcd_bg()
    p = Image.new("RGB", (PW, PH), (255, 255, 255))
    d = ImageDraw.Draw(p)
    d.rounded_rectangle([0, 0, PW - 1, PH - 1], radius=10, fill=(28, 42, 26), outline=(70, 70, 70), width=2)
    p.paste(BG, (LX, LY))
    for i, it in enumerate(rows[:4]):
        s = line(it) if isinstance(it, tuple) else it.ljust(W)[:W]
        cy = ROW0 + i * PITCH - M
        x0 = LX + 11
        if sel == i:
            d.rectangle([x0, cy - 17, x0 + int(CW * W), cy + 16], fill=(232, 238, 252))
            col = BLUE
        else:
            col = (238, 242, 255)
        for j, ch in enumerate(s):
            if ch in GLYPH:
                cx0 = x0 + j * CW + 1.5
                pw, ph = (CW - 3) / 5, 26 / 8
                for r, bits in enumerate(GLYPH[ch]):
                    for c in range(5):
                        if bits & (0x10 >> c):
                            d.rectangle([cx0 + c * pw, cy - 13 + r * ph, cx0 + (c + 1) * pw - 0.6, cy - 13 + (r + 1) * ph - 0.6], fill=col)
            elif ch != " ":
                d.text((x0 + j * CW + CW / 2, cy), ch, font=FONT, fill=col, anchor="mm")
    return p

def image(panels, path):
    n = len(panels)
    img = Image.new("RGB", (2 * M + n * PW + (n - 1) * GAP, PH + 2 * M + 1), (255, 255, 255))
    for i, (rows, sel) in enumerate(panels):
        img.paste(panel(rows, sel), (M + i * (PW + GAP), M))
    img.save(path)

# SPDX-License-Identifier: GPL-3.0-or-later
"""Beschriftet den Debug-Header auf Foto 06 (Vorderseite) und erzeugt eine
ST-Link-Anschlussgrafik. Pinpositionen von Hand aus dem Foto bestimmt;
Pinreihenfolge aus dem Rückseiten-Siebdruck (Foto 08) gespiegelt abgeleitet,
NICHT gemessen. Aufruf: python3 -I hardware/werkzeuge/annotate_debug_header.py
[--englisch ZIELORDNER]
"""
import sys
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

# Mit --englisch ZIELORDNER: englische Fassung (z. B. fürs GitHub-Wiki) in
# ZIELORDNER statt der deutschen im Repo.
EN_ZIEL = Path(sys.argv[sys.argv.index("--englisch") + 1]) if "--englisch" in sys.argv else None


def tr(de, en):
    return en if EN_ZIEL else de


def ziel(pfad):
    return EN_ZIEL / pfad.name if EN_ZIEL else pfad

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / "fotos" / "06_hauptplatine_vorne_unten.png"
DST = ziel(ROOT / "st-link_anschluss.png")
FONT_B = "/usr/share/fonts/noto/NotoSans-Bold.ttf"

# Pinspitzen im Originalfoto (x, y), links -> rechts
PINS_X = [217.6, 235.6, 254.0, 272.0, 290.0, 310.4, 328.0, 347.0, 365.6]
PIN_Y = 284.0
# Reihenfolge Rückseite oben->unten = Vorderseite links->rechts
NAMES = ["RST", "GND", "TX", "RX", "BOOT0", "TCK", "GND", "DIO", "3V3"]
STLINK = {"RST": "RST", "GND": "GND", "TCK": "SWCLK", "DIO": "SWDIO"}
COL_USE = (0, 200, 0)
COL_NO = (220, 120, 0)
COL_OPT = (150, 150, 150)

X0, Y0, X1, Y1 = 150, 200, 470, 380
S = 4
im = Image.open(SRC).convert("RGB").crop((X0, Y0, X1, Y1))
im = im.resize(((X1 - X0) * S, (Y1 - Y0) * S), Image.LANCZOS)
W, H = im.size
TOP, BOT = 330, 480
canvas = Image.new("RGB", (W, H + TOP + BOT), (255, 255, 255))
canvas.paste(im, (0, TOP))
d = ImageDraw.Draw(canvas)
f_big = ImageFont.truetype(FONT_B, 30)
f_mid = ImageFont.truetype(FONT_B, 24)
f_small = ImageFont.truetype(FONT_B, 21)

d.text((20, 12), tr("Debug-Header Vorderseite (unter dem MCU-Kühlkörper)", "Debug header, front side (below the MCU heatsink)"), fill=(0, 0, 0), font=f_big)
d.text((20, 52), tr("Pinbelegung aus Rückseiten-Siebdruck abgeleitet – nicht gemessen", "Pinout derived from the back-side silkscreen"), fill=(120, 0, 0), font=f_small)

for i, (px, name) in enumerate(zip(PINS_X, NAMES)):
    x = (px - X0) * S
    y = (PIN_Y - Y0) * S + TOP
    if name in STLINK:
        col = COL_USE
    elif name == "3V3":
        col = COL_NO
    else:
        col = COL_OPT
    d.ellipse([x - 14, y - 14, x + 14, y + 14], outline=col, width=5)
    ly = 110 + (i % 2) * 95
    d.line([(x, ly + 70), (x, y - 16)], fill=col, width=4)
    tw = d.textlength(name, font=f_mid)
    d.rectangle([x - tw / 2 - 8, ly, x + tw / 2 + 8, ly + 36], fill=col)
    d.text((x - tw / 2, ly + 3), name, fill=(255, 255, 255), font=f_mid)
    sub = STLINK.get(name, tr("nur Variante A", "option A only") if name == "3V3" else tr("frei", "free"))
    sw = d.textlength(sub, font=f_small)
    d.text((x - sw / 2, ly + 40), sub, fill=col, font=f_small)
    d.text((x - 6, (300 - Y0) * S + TOP + 60), str(i + 1), fill=(255, 255, 0), font=f_mid)

lines = [
    (tr("ST-Link V2 an Platine (4 Leitungen):", "ST-Link V2 to the board (4 wires):"), (0, 0, 0)),
    (tr("  SWCLK an TCK (Pin 6)     SWDIO an DIO (Pin 8)", "  SWCLK to TCK (pin 6)     SWDIO to DIO (pin 8)"), COL_USE),
    (tr("  GND an GND (Pin 2 oder 7)     RST an RST (Pin 1)", "  GND to GND (pin 2 or 7)     RST to RST (pin 1)"), COL_USE),
    (tr("  Variante A (empfohlen): 3.3V vom ST-Link an 3V3 (Pin 9), KEIN 12 V, KEIN Netz", "  Option A (recommended): 3.3V from the ST-Link to 3V3 (pin 9), NO 12 V, NO mains"), COL_NO),
    (tr("  Variante B: 12 V an grüne Klemme, dann 3V3 (Pin 9) frei lassen – nie beides!", "  Option B: 12 V on the green terminal, then leave 3V3 (pin 9) free – never both!"), COL_NO),
    (tr("  TX / RX / BOOT0: frei lassen (später UART bzw. Notfall-Bootmodus)", "  TX / RX / BOOT0: leave free (UART and recovery boot mode)"), COL_OPT),
    (tr("Links (Pin 1) = Seite zum Display-Flachstecker, rechts (Pin 9) = Seite zur grünen 12-V-Klemme", "Left (pin 1) = display ribbon side, right (pin 9) = green 12 V terminal side"), (0, 0, 0)),
]
y = H + TOP + 20
for text, col in lines:
    d.text((20, y), text, fill=col, font=f_mid if text.startswith("ST") else f_small)
    y += 62 if text.startswith("ST") else 58
canvas.save(DST)
print(DST)

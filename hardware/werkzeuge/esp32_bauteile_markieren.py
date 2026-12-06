# SPDX-License-Identifier: GPL-3.0-or-later
"""Markiert die benötigten Anschlüsse auf den Fotos der Bauteile des WLAN-Moduls.

  fotos/10_esp32_s3_zero.png -> esp32_modul_markiert.png
  fotos/11_step_down.png     -> step_down_markiert.png

Lochpositionen von Hand aus den Fotos bestimmt. ESP-Zuordnung laut Aufdruck
(5V, GND, 3V3, 1–6 links; TX, RX, 13–7 rechts) und esp32/README.md.
Step-down: Oberseite trägt nur +/− und EN; IN/OUT laut Rückseite
(fotos/12_step_down_rueckseite.png: IN+/IN− oben, OUT+/OUT− unten, Pfeil
IN → OUT; Rückseite seitenverkehrt).
Aufruf: python3 -I hardware/werkzeuge/esp32_bauteile_markieren.py [--englisch ZIELORDNER]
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
FONT_B = "/usr/share/fonts/TTF/DejaVuSans-Bold.ttf"
FONT_R = "/usr/share/fonts/TTF/DejaVuSans.ttf"
f_big = ImageFont.truetype(FONT_B, 30)
f_mid = ImageFont.truetype(FONT_B, 22)
f_small = ImageFont.truetype(FONT_B, 19)
f_reg = ImageFont.truetype(FONT_R, 20)

C_RST = (150, 60, 200)
C_GND = (20, 20, 20)
C_TX = (0, 150, 60)
C_RX = (20, 90, 220)
C_BOOT = (230, 120, 0)
C_5V = (220, 0, 0)
C_OFF = (130, 130, 130)
C_WARN = (190, 0, 0)
C_EN = (200, 130, 0)


def ausschnitt(src, box, s):
    x0, y0, x1, y1 = box
    im = Image.open(src).convert("RGB").crop(box)
    return im.resize(((x1 - x0) * s, (y1 - y0) * s), Image.LANCZOS)


def etikett(d, x, y, zeilen, col, rechts):
    """Beschriftung neben einem Punkt; rechts=True: Text rechtsbündig bis x."""
    for k, (t, f) in enumerate(zeilen):
        tw = d.textlength(t, font=f)
        tx = x - tw if rechts else x
        d.text((tx, y - 14 + k * 26), t, fill=col, font=f)


def esp():
    X0, Y0, X1, Y1, S = 200, 365, 340, 540, 6
    photo = ausschnitt(ROOT / "fotos" / "10_esp32_s3_zero.png", (X0, Y0, X1, Y1), S)
    ML, MR, TOP = 470, 470, 110
    W = ML + photo.width + MR
    c = Image.new("RGB", (W, TOP + photo.height + 330), (255, 255, 255))
    c.paste(photo, (ML, TOP))
    d = ImageDraw.Draw(c)
    d.text((20, 14), tr("ESP32-S3-Zero: diese Lötpunkte werden gebraucht", "ESP32-S3-Zero: these solder pads are used"), fill=(0, 0, 0), font=f_big)
    d.text((20, 56), tr("Oberseite, USB-C oben (so wie auf dem Foto). Linke Reihe 5V … 6, rechte Reihe TX … 7.", "Top side, USB-C up (as in the photo). Left row 5V … 6, right row TX … 7."),
           fill=(90, 90, 90), font=f_reg)

    L, R, y0, p = 234.7, 324.2, 402.5, 14.65

    def loch(x, k, dy=0.0):
        return ML + (x - X0) * S, TOP + (y0 + dy + k * p - Y0) * S

    links = {
        0: (C_5V, [(tr("5V  ← Step-down OUT+", "5V  ← step-down OUT+"), f_mid), (tr("nur Teil B (Einbau)", "part B (installation) only"), f_small)]),
        1: (C_GND, [(tr("GND ← Header Pin 2", "GND ← header pin 2"), f_mid), (tr("Teil B: + Step-down OUT−", "part B: + step-down OUT−"), f_small)]),
        2: (C_OFF, [(tr("3V3: frei lassen", "3V3: leave free"), f_mid)]),
        6: (C_RX, [(tr("GP4 ← Header Pin 4 (RX)", "GP4 ← header pin 4 (RX)"), f_mid)]),
        7: (C_TX, [(tr("GP5 ← Header Pin 3 (TX)", "GP5 ← header pin 3 (TX)"), f_mid)]),
        8: (C_BOOT, [(tr("GP6 ← Header Pin 5 (BOOT0)", "GP6 ← header pin 5 (BOOT0)"), f_mid)]),
    }
    rechts = {
        0: (C_WARN, [(tr("TX: NICHT benutzen", "TX: do NOT use"), f_mid)]),
        1: (C_WARN, [(tr("RX: NICHT benutzen", "RX: do NOT use"), f_mid)]),
        8: (C_RST, [(tr("GP7 ← Header Pin 1 (RST)", "GP7 ← header pin 1 (RST)"), f_mid)]),
    }
    for k, (col, zeilen) in links.items():
        x, y = loch(L, k)
        d.ellipse([x - 26, y - 26, x + 26, y + 26], outline=col, width=7)
        d.line([(ML - 20, y), (x - 28, y)], fill=col, width=4)
        etikett(d, ML - 30, y, zeilen, col, True)
    for k, (col, zeilen) in rechts.items():
        x, y = loch(R, k, 1.5)
        d.ellipse([x - 26, y - 26, x + 26, y + 26], outline=col, width=7)
        if col == C_WARN:
            d.line([(x - 22, y - 22), (x + 22, y + 22)], fill=col, width=6)
            d.line([(x - 22, y + 22), (x + 22, y - 22)], fill=col, width=6)
        d.line([(x + 28, y), (ML + photo.width + 20, y)], fill=col, width=4)
        etikett(d, ML + photo.width + 30, y, zeilen, col, False)

    y = TOP + photo.height + 24
    for t, col in [
        (tr("6 Leitungen insgesamt (Teil A: 5, ohne 5V). Die Löcher sind noch leer: Stiftleisten einlöten", "6 wires in total (part A: 5, without 5V). The holes are empty: solder in pin headers"), (0, 0, 0)),
        (tr("oder die Leitungen direkt anlöten. Kein Kabel an „TX“/„RX“ – die UART läuft über GP4/GP5.", 'or solder the wires directly. No wire on "TX"/"RX" – the UART runs on GP4/GP5.'), (0, 0, 0)),
        (tr("5V und USB-C nie gleichzeitig (5V-Pin hängt ohne Diode an USB).", "Never 5V and USB-C at the same time (the 5V pin is tied to USB without a diode)."), C_WARN),
        (tr("Gesamtplan: esp32_anschluss_teil_a.png (Test) und esp32_anschluss_teil_b.png (Einbau).", "Full wiring: esp32_anschluss_teil_a.png (test) and esp32_anschluss_teil_b.png (installation)."), (90, 90, 90)),
    ]:
        d.text((20, y), t, fill=col, font=f_reg)
        y += 32
    c = c.crop((0, 0, W, y + 20))
    dst = ROOT / "esp32_modul_markiert.png"
    dst = ziel(dst)
    c.save(dst)
    print(dst)


def step_down():
    X0, Y0, X1, Y1, S = 185, 330, 330, 555, 5
    photo = ausschnitt(ROOT / "fotos" / "11_step_down.png", (X0, Y0, X1, Y1), S)
    ML, MR, TOP = 470, 470, 150
    W = ML + photo.width + MR
    c = Image.new("RGB", (W, TOP + photo.height + 300), (255, 255, 255))
    c.paste(photo, (ML, TOP))
    d = ImageDraw.Draw(c)
    d.text((20, 14), tr("Step-down Mini560: Anschlüsse", "Step-down Mini560: connections"), fill=(0, 0, 0), font=f_big)
    d.text((20, 56), tr("Oberseite (Bauteilseite). IN/OUT laut Aufdruck auf der Rückseite (IN+/IN− oben, OUT+/OUT− unten).", "Top (component side). IN/OUT as printed on the back (IN+/IN− top, OUT+/OUT− bottom)."), fill=(0, 120, 0), font=f_reg)
    d.text((20, 84), tr("Verkehrt herum bekäme der ESP 12 V. Orientierung: Das EN-Loch liegt an der Eingangsseite, neben IN−.", "The wrong way round, the ESP gets 12 V. Orientation: the EN hole is on the input side, next to IN−."), fill=C_WARN, font=f_reg)

    def pt(zx, zy):  # Koordinaten aus der 5-fach-Vergrößerung des Ausschnitts
        return ML + zx, TOP + zy

    def paar(a, b, col):
        for zx, zy in (a, b):
            x, y = pt(zx, zy)
            d.ellipse([x - 30, y - 30, x + 30, y + 30], outline=col, width=7)

    # Pads (Lochpaare) in Ausschnitt-Koordinaten
    paar((120, 115), (215, 115), C_GND)    # oben "−"
    paar((515, 120), (600, 120), C_5V)     # oben "+"
    paar((115, 1000), (200, 1000), C_GND)  # unten "−"
    paar((500, 1000), (590, 1000), C_5V)   # unten "+"
    ex, ey = pt(95, 345)
    d.ellipse([ex - 24, ey - 24, ex + 24, ey + 24], outline=C_EN, width=7)

    def zeile(xy_pad, links_seite, zeilen, col):
        x, y = pt(*xy_pad)
        if links_seite:
            d.line([(ML - 20, y), (x - 32, y)], fill=col, width=4)
            etikett(d, ML - 30, y, zeilen, col, True)
        else:
            d.line([(x + 32, y), (ML + photo.width + 20, y)], fill=col, width=4)
            etikett(d, ML + photo.width + 30, y, zeilen, col, False)

    zeile((120, 115), True, [("IN−", f_mid), (tr("← GND grüne Klemme", "← GND green terminal"), f_small), (tr("(schwarzes Kabel)", "(black wire)"), f_small)], C_GND)
    zeile((600, 120), False, [("IN+", f_mid), (tr("← +12 V grüne Klemme", "← +12 V green terminal"), f_small), (tr("(rotes Kabel)", "(red wire)"), f_small)], C_5V)
    zeile((115, 1000), True, [("OUT−", f_mid), (tr("→ GND am ESP", "→ ESP GND"), f_small)], C_GND)
    zeile((590, 1000), False, [("OUT+", f_mid), (tr("→ 5V am ESP", "→ ESP 5V"), f_small)], C_5V)
    zeile((95, 345), True, [(tr("EN-Loch = Orientierung", "EN hole = orientation"), f_mid), (tr("immer auf der IN-Seite,", "always on the IN side,"), f_small),
                            (tr("neben IN− (vorne links,", "next to IN− (front left,"), f_small), (tr("hinten rechts). Frei lassen.", "back right). Leave free."), f_small)], C_EN)

    y = TOP + photo.height + 24
    for t, col in [
        (tr("Je Anschluss zwei Löcher, die zusammengehören – eines reicht.", "Each connection has two holes that belong together – one is enough."), (0, 0, 0)),
        (tr("5-V-Ausführung: am Ausgang 5 V gemessen (2026-12-06). Die Spannung steht nicht", "5 V version: 5 V measured at the output. The voltage is not printed"), (0, 120, 0)),
        (tr("auf der Platine (Mini560 gibt es mit 3,3/5/9/12 V) – Ersatzteile vorher messen.", "on the board (Mini560 exists with 3.3/5/9/12 V) – measure before installing."), (90, 90, 90)),
    ]:
        d.text((20, y), t, fill=col, font=f_reg)
        y += 32
    c = c.crop((0, 0, W, y + 20))
    dst = ROOT / "step_down_markiert.png"
    dst = ziel(dst)
    c.save(dst)
    print(dst)


esp()
step_down()

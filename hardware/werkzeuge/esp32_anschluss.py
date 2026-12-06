# SPDX-License-Identifier: GPL-3.0-or-later
"""Anschlussbilder für das WLAN-Modul (Waveshare ESP32-S3-Zero) am Debug-Header.

Erzeugt zwei Grafiken zum Einbau (Wiki-Seite „WiFi module“):
  hardware/esp32_anschluss_teil_a.png  Teil A: ohne Netz, ESP per USB-C,
                                       STM32 per ST-Link (3,3 V)
  hardware/esp32_anschluss_teil_b.png  Teil B: Einbau, ESP über 5-V-Step-down
                                       an der grünen 12-V-Klemme

Header-Pinbelegung wie annotate_debug_header.py (aus dem Rückseiten-Siebdruck
abgeleitet, Lese-/Startpfad per ST-Link bestätigt). ESP-Pinfolge laut Pinout
des ESP32-S3-Zero (USB-C oben, Bauteilseite zum Betrachter): links 5V, GND,
3V3, GP1–GP6; rechts TX(43), RX(44), GP13–GP7. GPIOs aus esp32/README.md.
Aufruf: python3 -I hardware/werkzeuge/esp32_anschluss.py [--englisch ZIELORDNER]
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
FONT_B = "/usr/share/fonts/TTF/DejaVuSans-Bold.ttf"  # Noto hat kein → und ≥
FONT_R = "/usr/share/fonts/TTF/DejaVuSans.ttf"

# Pinspitzen im Originalfoto (wie annotate_debug_header.py)
PINS_X = [217.6, 235.6, 254.0, 272.0, 290.0, 310.4, 328.0, 347.0, 365.6]
PIN_Y = 284.0
NAMES = ["RST", "GND", "TX", "RX", "BOOT0", "TCK", "GND", "DIO", "3V3"]
# Schrauben der grünen 12-V-Klemme im Originalfoto
KLEMME = [(462.0, 254.0), (462.0, 295.0)]

X0, Y0, X1, Y1 = 150, 228, 520, 330
S = 4
W = (X1 - X0) * S
TOP = 210  # Oberkante Foto im Bild

ESP_L = ["5V", "GND", "3V3", "GP1", "GP2", "GP3", "GP4", "GP5", "GP6"]
ESP_R = ["TX 43", "RX 44", "GP13", "GP12", "GP11", "GP10", "GP9", "GP8", "GP7"]

C_RST = (150, 60, 200)
C_GND = (20, 20, 20)
C_TX = (0, 150, 60)
C_RX = (20, 90, 220)
C_BOOT = (230, 120, 0)
C_5V = (220, 0, 0)
C_STL = (120, 120, 120)
C_WARN = (190, 0, 0)

f_big = ImageFont.truetype(FONT_B, 32)
f_mid = ImageFont.truetype(FONT_B, 24)
f_small = ImageFont.truetype(FONT_B, 20)
f_reg = ImageFont.truetype(FONT_R, 21)
f_tiny = ImageFont.truetype(FONT_B, 17)


def hp(i):
    """Header-Pin i (0-basiert) im Bild."""
    return (PINS_X[i] - X0) * S, (PIN_Y - Y0) * S + TOP


def bild(teil_b: bool, dst: Path):
    photo = Image.open(SRC).convert("RGB").crop((X0, Y0, X1, Y1))
    photo = photo.resize((W, (Y1 - Y0) * S), Image.LANCZOS)
    H = 2020
    c = Image.new("RGB", (W, H), (255, 255, 255))
    c.paste(photo, (0, TOP))
    d = ImageDraw.Draw(c)

    if teil_b:
        d.text((20, 12), tr("WLAN-Modul – Teil B: Einbau mit 5-V-Step-down", "WiFi module – part B: installation with 5 V step-down"), fill=(0, 0, 0), font=f_big)
        d.text((20, 56), tr("Netzstecker gezogen verdrahten. ST-Link ab, USB-C am ESP ab.", "Wire with the mains plug pulled. ST-Link off, USB-C on the ESP unplugged."),
               fill=C_WARN, font=f_small)
    else:
        d.text((20, 12), tr("WLAN-Modul – Teil A: Test ohne Netz (ST-Link + USB-C)", "WiFi module – part A: test without mains (ST-Link + USB-C)"), fill=(0, 0, 0), font=f_big)
        d.text((20, 56), tr("Kein Netzstecker, kein 12 V. STM32 über ST-Link (3,3 V), ESP über USB-C am PC.", "No mains plug, no 12 V. STM32 powered by ST-Link (3.3 V), ESP by USB-C from the PC."),
               fill=C_WARN, font=f_small)

    # Header-Beschriftung oben
    esp_use = {0: ("GP7", C_RST), 1: ("GND", C_GND), 2: ("GP5", C_TX), 3: ("GP4", C_RX), 4: ("GP6", C_BOOT)}
    for i, name in enumerate(NAMES):
        x, y = hp(i)
        if i in esp_use:
            col = esp_use[i][1]
        elif teil_b:
            col = (170, 170, 170)
        else:
            col = C_STL
        ly = 92 + (i % 2) * 58
        tw = d.textlength(name, font=f_mid)
        d.rectangle([x - tw / 2 - 7, ly, x + tw / 2 + 7, ly + 32], fill=col)
        d.text((x - tw / 2, ly + 1), name, fill=(255, 255, 255), font=f_mid)
        d.line([(x, ly + 34), (x, y - 14)], fill=col, width=3)
        d.ellipse([x - 13, y - 13, x + 13, y + 13], outline=col, width=5)

    # Grüne Klemme markieren
    kx = (KLEMME[0][0] - X0) * S
    ky0 = (KLEMME[0][1] - Y0) * S + TOP
    ky1 = (KLEMME[1][1] - Y0) * S + TOP
    d.rectangle([kx - 60, ky0 - 60, kx + 60, ky1 + 60], outline=(0, 160, 0) if teil_b else (170, 170, 170), width=5)
    lab = tr("grüne 12-V-Klemme", "green 12 V terminal")
    d.text((kx - d.textlength(lab, font=f_small) / 2, TOP - 30), lab,
           fill=(0, 130, 0) if teil_b else (150, 150, 150), font=f_small)

    # ESP32-S3-Zero (Draufsicht, USB-C oben)
    PL, PR = 760, 1060          # Padspalten
    BT, PITCH = 740, 62         # Oberkante Modul, Pinraster
    R0 = BT + 150               # erste Pinreihe
    BB = R0 + 8 * PITCH + 50
    d.rounded_rectangle([PL, BT, PR, BB], radius=18, fill=(30, 30, 30))
    d.rounded_rectangle([PL + 105, BT - 34, PR - 105, BT + 30], radius=10, fill=(190, 190, 190), outline=(90, 90, 90), width=3)
    d.text((PL + 118, BT - 30), "USB-C", fill=(40, 40, 40), font=f_small)
    mx = (PL + PR) / 2
    d.text((mx, BT + 58), "ESP32-S3-Zero", fill=(255, 255, 255), font=f_mid, anchor="mm")
    d.text((mx, BT + 92), tr("Draufsicht, USB-C oben", "top view, USB-C up"), fill=(190, 190, 190), font=f_tiny, anchor="mm")
    d.rectangle([mx - 55, R0 + 140, mx + 55, R0 + 290], fill=(70, 70, 70))
    d.text((mx, R0 + 215), "ESP32-S3", fill=(220, 220, 220), font=f_tiny, anchor="mm")

    def pad(side, row):
        return (PL if side == "L" else PR), R0 + row * PITCH

    used_l = {0: C_5V if teil_b else None, 1: C_GND, 6: C_RX, 7: C_TX, 8: C_BOOT}
    used_r = {8: C_RST}
    for row, name in enumerate(ESP_L):
        x, y = pad("L", row)
        col = used_l.get(row)
        d.ellipse([x - 13, y - 13, x + 13, y + 13], fill=(215, 175, 60), outline=col or (120, 120, 120), width=5 if col else 2)
        d.text((x + 22, y - 14), name, fill=col and (255, 255, 255) or (150, 150, 150), font=f_small)
    for row, name in enumerate(ESP_R):
        x, y = pad("R", row)
        col = used_r.get(row)
        d.ellipse([x - 13, y - 13, x + 13, y + 13], fill=(215, 175, 60), outline=col or (120, 120, 120), width=5 if col else 2)
        tw = d.textlength(name, font=f_small)
        d.text((x - 22 - tw, y - 14), name, fill=col and (255, 255, 255) or (150, 150, 150), font=f_small)

    def wire(pts, col, label=None, lpos=None):
        d.line(pts, fill=(255, 255, 255), width=13, joint="curve")
        d.line(pts, fill=col, width=7, joint="curve")
        if label:
            lx, ly = lpos
            tw = d.textlength(label, font=f_small)
            d.rectangle([lx - 4, ly - 2, lx + tw + 4, ly + 26], fill=(255, 255, 255))
            d.text((lx, ly), label, fill=col, font=f_small)

    # Header → ESP
    gnd_y = pad("L", 1)[1]
    x, y = hp(1); wire([(x, y + 14), (x, gnd_y), (PL - 13, gnd_y)], C_GND)
    x, y = hp(3); ty = pad("L", 6)[1]; wire([(x, y + 14), (x, ty), (PL - 13, ty)], C_RX)
    x, y = hp(2); ty = pad("L", 7)[1]; wire([(x, y + 14), (x, ty), (PL - 13, ty)], C_TX)
    x, y = hp(4); ty = pad("L", 8)[1]; wire([(x, y + 14), (x, ty), (PL - 13, ty)], C_BOOT)
    x, y = hp(0); rx, ry = pad("R", 8)
    wire([(x, y + 14), (x, BB + 60), (PR + 70, BB + 60), (PR + 70, ry), (PR + 13, ry)], C_RST)

    if teil_b:
        # Step-down rechts
        SX0, SX1, SY0, SY1 = 1170, 1450, 900, 1150
        d.rounded_rectangle([SX0, SY0, SX1, SY1], radius=10, fill=(20, 70, 160))
        d.text((SX0 + 24, SY0 + 92), "Step-down", fill=(255, 255, 255), font=f_mid)
        d.text((SX0 + 24, SY0 + 124), tr("12 V → 5 V fest", "12 V → 5 V fixed"), fill=(255, 255, 255), font=f_small)
        d.text((SX0 + 24, SY0 + 150), "≥ 1 A", fill=(255, 255, 255), font=f_small)
        pins = {"IN+": (SX0 + 70, SY0), "IN−": (SX0 + 210, SY0),
                "OUT+": (SX0 + 70, SY1), "OUT−": (SX0 + 210, SY1)}
        for n, (px, py) in pins.items():
            d.ellipse([px - 12, py - 12, px + 12, py + 12], fill=(215, 175, 60), outline=(255, 255, 255), width=2)
            tw = d.textlength(n, font=f_small)
            d.text((px - tw / 2, py + (16 if n.startswith("IN") else -42)), n, fill=(255, 255, 255), font=f_small)
        # Eingang an die Klemme (Polarität am vorhandenen Kabel ablesen)
        px, py = pins["IN+"]
        wire([(px, py - 12), (px, ky1 + 160), (kx - 30, ky1 + 160), (kx - 30, ky1 + 62)], C_5V)
        px, py = pins["IN−"]
        wire([(px, py - 12), (px, ky1 + 110), (kx + 30, ky1 + 110), (kx + 30, ky1 + 62)], C_GND)
        for k, (t, col) in enumerate([(tr("IN+ → wo das rote Kabel steckt (+12 V)", "IN+ → where the red wire is (+12 V)"), C_5V),
                                      (tr("IN− → wo das schwarze steckt (GND)", "IN− → where the black wire is (GND)"), C_GND)]):
            d.text((kx - 52 - d.textlength(t, font=f_small), TOP + (Y1 - Y0) * S + 14 + k * 30), t, fill=col, font=f_small)
        # Ausgang → ESP
        ox, oy = pins["OUT+"]
        v5x, v5y = pad("L", 0)
        wire([(ox, oy + 12), (ox, BB + 130), (PL - 110, BB + 130), (PL - 110, v5y), (PL - 13, v5y)], C_5V)
        ox2, oy2 = pins["OUT−"]
        wire([(ox2, oy2 + 12), (ox2, BB + 100), (PL - 60, BB + 100), (PL - 60, gnd_y), (PL - 13, gnd_y)], C_GND)
        d.ellipse([PL - 70, gnd_y - 10, PL - 50, gnd_y + 10], fill=C_GND)

    # Pin-Nummern zuletzt, neben die Leitungen
    for i in range(len(NAMES)):
        x, y = hp(i)
        d.text((x + 10, y + 30), str(i + 1), fill=(255, 255, 0), font=f_mid,
               stroke_width=3, stroke_fill=(0, 0, 0))

    # Textblock unten
    y = BB + 170
    if teil_b:
        lines = [
            (tr("ESP32-S3-Zero an Header (5 Leitungen) + Versorgung (2 Leitungen):", "ESP32-S3-Zero to header (5 wires) + power (2 wires):"), (0, 0, 0), f_mid),
            ("  Pin 1 RST → GP7    Pin 2 GND → GND    Pin 3 TX → GP5    Pin 4 RX → GP4    Pin 5 BOOT0 → GP6", (0, 0, 0), f_reg),
            (tr("  Step-down IN+/IN− zusätzlich in die grüne Klemme: IN+ dorthin, wo das rote Kabel steckt, IN− zum schwarzen.", "  Step-down IN+/IN− into the green terminal as well: IN+ where the red wire is, IN− with the black one."), (0, 0, 0), f_reg),
            (tr("  Polarität vorher am Kabel ablesen (Netzteil +V/−V) – verpolt zerstört den Step-down. Aderendhülsen benutzen.", "  Check the polarity on the cable first (PSU +V/−V) – reversed polarity destroys the step-down. Use ferrules."), C_WARN, f_reg),
            (tr("  OUT+ → 5V des ESP.  OUT− und Header-GND gemeinsam auf GND des ESP (Y-Kabel oder verlötet).", "  OUT+ → ESP 5V.  OUT− and header GND together to ESP GND (Y cable or soldered)."), (0, 0, 0), f_reg),
            (tr("  USB-C am ESP NICHT gleichzeitig: 5V-Pin hängt direkt an VBUS (keine Diode).", "  Do NOT use the ESP's USB-C at the same time: the 5V pin is tied to VBUS (no diode)."), C_WARN, f_reg),
            (tr("  Header-Pins 6–9 frei lassen, besonders 3V3 (Pin 9). 3V3 des ESP bleibt frei.", "  Leave header pins 6–9 unconnected, especially 3V3 (pin 9). The ESP's 3V3 stays free."), C_WARN, f_reg),
            (tr("  ESP-Pins „TX 43“/„RX 44“ NICHT benutzen – die UART läuft über GP4/GP5.", '  Do NOT use the ESP pins "TX 43"/"RX 44" – the UART runs on GP4/GP5.'), C_WARN, f_reg),
        ]
    else:
        lines = [
            (tr("ESP32-S3-Zero an Header (5 Leitungen), ST-Link wie beim Backup:", "ESP32-S3-Zero to header (5 wires), ST-Link as for the backup:"), (0, 0, 0), f_mid),
            ("  Pin 1 RST → GP7    Pin 2 GND → GND    Pin 3 TX → GP5    Pin 4 RX → GP4    Pin 5 BOOT0 → GP6", (0, 0, 0), f_reg),
            (tr("  ST-Link: TCK (Pin 6), GND (Pin 7), DIO (Pin 8), 3,3 V (Pin 9) – sein RST-Kabel NICHT (Pin 1 gehört dem ESP).", "  ST-Link: TCK (pin 6), GND (pin 7), DIO (pin 8), 3.3 V (pin 9) – NOT its RST wire (pin 1 belongs to the ESP)."), C_STL, f_reg),
            (tr("  ESP nur per USB-C am PC versorgen; 5V und 3V3 des ESP bleiben frei.", "  Power the ESP only via USB-C from the PC; the ESP's 5V and 3V3 stay free."), (0, 0, 0), f_reg),
            (tr("  Reihenfolge: erst ST-Link einstecken, dann USB-C am ESP (Checkliste A3).", "  Order: plug in the ST-Link first, then USB-C on the ESP."), (0, 0, 0), f_reg),
            (tr("  ESP-Pins „TX 43“/„RX 44“ NICHT benutzen – die UART läuft über GP4/GP5.", '  Do NOT use the ESP pins "TX 43"/"RX 44" – the UART runs on GP4/GP5.'), C_WARN, f_reg),
            (tr("  Notweg mit BOOT0-Brücke: vorher das BOOT0-Kabel des ESP (Pin 5) abziehen.", "  Recovery with the BOOT0 jumper: unplug the ESP's BOOT0 wire (pin 5) first."), C_WARN, f_reg),
        ]
    for text, col, font in lines:
        d.text((20, y), text, fill=col, font=font)
        y += 44 if font is f_mid else 36
    for t in (tr("Header-Pin 1 = Seite Display-Flachstecker. Header-Belegung abgeleitet (Siebdruck), ESP-Pinfolge", "Header pin 1 = side of the display ribbon connector. Header pinout derived from the silkscreen, ESP pin order"),
              tr("laut Pinout des ESP32-S3-Zero – vor dem Anstecken mit dem Aufdruck am Modul vergleichen.", "from the ESP32-S3-Zero pinout – compare with the labels on your module before connecting.")):
        d.text((20, y + 10), t, fill=(90, 90, 90), font=f_reg)
        y += 32
    c = c.crop((0, 0, W, y + 40))
    dst = ziel(dst)
    c.save(dst)
    print(dst)


bild(False, ROOT / "esp32_anschluss_teil_a.png")
bild(True, ROOT / "esp32_anschluss_teil_b.png")

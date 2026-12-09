#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Erzeugt LVGL-Schriften (lv_font_fmt_txt, ohne Kerning) mit Pillow/FreeType.

Ersatz für lv_font_conv, ohne Download. Quellen aus dem LVGL-Submodul:
Montserrat Medium und FontAwesome 5 Free (beide SIL OFL 1.1), DejaVu Sans
(Griechisch), Source Han Sans SC (Chinesisch, Japanisch, Koreanisch; SIL OFL
1.1). CJK-Zeichen landen in eigenen Schriften e1_schrift_cjk_14/20, die nur
mit E1_CJK gebaut und als Fallback an e1_schrift_14/20 gehängt werden.
Aufruf: python3 -I firmware/ui/schriften/erzeuge_schriften.py
"""
from pathlib import Path
import ast
import re

from PIL import Image, ImageDraw, ImageFont

HIER = Path(__file__).resolve().parent
QUELLE = HIER.parent.parent / "third_party/lvgl/scripts/generators/built_in_font"


def ist_cjk(cp):
    """CJK-Blöcke inkl. Kana, Hangul, CJK-Satzzeichen und Vollbreitenformen
    (ohne den privaten Bereich der Symbole)."""
    return 0x2E80 <= cp < 0xE000 or 0xFF00 <= cp <= 0xFFEF


CJK_NAMEN = "简体中文日本語한국어"
TEXT = list(range(0x20, 0x7F)) + [0xB0, 0xB7, 0xC4, 0xC9, 0xD6, 0xDC, 0xDF, 0xE4, 0xF6, 0xFC, 0xE0, 0xE2, 0xE7, 0xE8, 0xE9, 0xEA, 0xEB, 0xEE, 0xEF, 0xF4, 0xF9, 0xFB, 0x0153, 0x2013]
# Alle Zeichen der Übersetzungen und der Sprachnamen mit aufnehmen.
texte = (HIER.parent / "e1_texte.c").read_text(encoding="utf-8")
for literal in re.findall(r'"(?:[^"\\]|\\.)*"', texte):
    TEXT.extend(ord(c) for c in ast.literal_eval(literal) if ord(c) >= 128)
TEXT.extend(ord(c) for c in "FrançaisEspañolPortuguêsTürkçeČeštinaУкраїнськаΕλληνικά" if ord(c) >= 128)
CJK = sorted({cp for cp in TEXT if ist_cjk(cp)} | {ord(c) for c in CJK_NAMEN})
TEXT = [cp for cp in TEXT if not ist_cjk(cp)]
# LV_SYMBOL_*: home list ok close settings play pause stop warning left right
# up down edit refresh bell eye_open power charge wifi image save plus minus;
# zusätzlich (E1_SYMBOL_* in ui/e1_symbole.h): tint thermometer-half clock
# history globe info-circle box check-circle sliders fire
SYMBOLE = [0xF015, 0xF00B, 0xF00C, 0xF00D, 0xF013, 0xF04B, 0xF04C, 0xF04D, 0xF071,
           0xF053, 0xF054, 0xF077, 0xF078, 0xF304, 0xF021, 0xF0F3, 0xF06E, 0xF011,
           0xF0E7, 0xF1EB, 0xF03E, 0xF0C7, 0xF067, 0xF068,
           0xF043, 0xF2C9, 0xF017, 0xF1DA, 0xF0AC, 0xF05A, 0xF466, 0xF058, 0xF1DE, 0xF06D]
ZIFFERN = [0x20, 0x25] + list(range(0x2B, 0x3B)) + [0x43, 0x46, 0xB0]
# 28 px nur für Werte und Symbole (siehe e1_ui.c): Ziffern, Einheiten und
# home sliders list tint settings thermometer edit play pause stop plus minus
# ok warning info check-circle refresh backspace
SYMBOLE_28 = [0xF015, 0xF1DE, 0xF00B, 0xF043, 0xF013, 0xF2C9, 0xF304, 0xF04B, 0xF04C,
              0xF04D, 0xF067, 0xF068, 0xF00C, 0xF071, 0xF05A, 0xF058, 0xF021, 0xF55A]

SCHRIFTEN = [  # Name, Größe, Textzeichen, Symbole, CJK-Fallback
    ("e1_schrift_14", 14, TEXT, SYMBOLE, "e1_schrift_cjk_14"),
    ("e1_schrift_20", 20, TEXT, SYMBOLE, "e1_schrift_cjk_20"),
    ("e1_schrift_28", 28, ZIFFERN, SYMBOLE_28, None),
    ("e1_schrift_48", 48, ZIFFERN, [], None),
]
CJK_SCHRIFTEN = [("e1_schrift_cjk_14", 14), ("e1_schrift_cjk_20", 20)]


def glyphe(font, cp):
    ch = chr(cp)
    adv = font.getlength(ch)
    x0, y0, x1, y1 = font.getbbox(ch, anchor="ls")
    w, h = max(x1 - x0, 0), max(y1 - y0, 0)
    pixel = []
    if w and h:
        bild = Image.new("L", (w, h), 0)
        ImageDraw.Draw(bild).text((-x0, -y0), ch, font=font, fill=255, anchor="ls")
        pixel = [p >> 4 for p in bild.tobytes()]
    return {"adv": round(adv * 16), "w": w, "h": h, "ofs_x": x0, "ofs_y": -y1, "pixel": pixel}


def packe(pixel, bpp):
    daten = bytearray()
    pro_byte = 8 // bpp
    for i in range(0, len(pixel), pro_byte):
        byte = 0
        for j in range(pro_byte):
            p = pixel[i + j] if i + j < len(pixel) else 0
            wert = (p * ((1 << bpp) - 1) + 7) // 15
            byte |= wert << (8 - bpp * (j + 1))
        daten.append(byte)
    return daten


def erzeuge(name, groesse, text, symbole, fallback=None, cjk=False):
    bpp = 2 if groesse <= 20 else 4
    schrift = ImageFont.truetype(str(QUELLE / ("SourceHanSansSC-Normal.otf" if cjk
                                               else "Montserrat-Medium.ttf")), groesse)
    griechisch = ImageFont.truetype(str(QUELLE / "DejaVuSans.ttf"), groesse)
    sym = None
    if symbole:
        sym = ImageFont.truetype(str(QUELLE / "FontAwesome5-Solid+Brands+Regular.woff"), groesse)
    ascent, descent = schrift.getmetrics()
    codes = sorted(set(text) | set(symbole))
    glyphen = [glyphe(sym if cp in symbole else griechisch if 0x370 <= cp <= 0x3FF
                      else schrift, cp) for cp in codes]
    unten = max([descent] + [-g["ofs_y"] for g in glyphen if g["h"]])
    oben = max([ascent] + [g["ofs_y"] + g["h"] for g in glyphen if g["h"]])
    cap = schrift.getbbox("H", anchor="ls")
    xh = schrift.getbbox("x", anchor="ls")

    bitmap, indizes = bytearray(), []
    for g in glyphen:
        indizes.append(len(bitmap))
        bitmap += packe(g["pixel"], bpp)

    gross = name.upper()
    hat_griechisch = any(0x370 <= cp <= 0x3FF for cp in codes)
    lizenz = "OFL-1.1 AND Bitstream-Vera" if hat_griechisch else "OFL-1.1"
    herkunft = (["/* Source Han Sans SC (Adobe), SIL Open Font License 1.1 (lizenzen/); */",
                 "/* Teilmenge der in e1_texte.c verwendeten CJK-Zeichen */"] if cjk else
                ["/* Montserrat Medium und FontAwesome 5 Free, SIL Open Font License 1.1 (lizenzen/) */",
                 *(["/* Griechisch: DejaVu Sans, Bitstream Vera License (lizenzen/) */"]
                   if hat_griechisch else [])])
    bedingung = ([f"#if defined(E1_CJK) && {gross}"] if cjk else [f"#if {gross}"])
    fb = []
    if fallback:
        fb = ["/* CJK-Zeichen aus der Ergänzungsschrift (nur volle Variante, E1_CJK) */",
              "#if defined(E1_CJK)", f"extern const lv_font_t {fallback};",
              f"#define E1_FALLBACK (&{fallback})", "#else", "#define E1_FALLBACK NULL",
              "#endif", ""]
    z = [f"/* SPDX-License-Identifier: {lizenz} */",
         f"/* {name}: erzeugt mit firmware/ui/schriften/erzeuge_schriften.py */",
         *herkunft,
         '#include "lvgl.h"', "",
         f"#ifndef {gross}", f"#define {gross} 1", "#endif", *bedingung, "", *fb,
         "static LV_ATTRIBUTE_LARGE_CONST const uint8_t glyph_bitmap[] = {"]
    for i in range(0, len(bitmap), 16):
        z.append("    " + " ".join(f"0x{b:02x}," for b in bitmap[i:i + 16]))
    z += ["};", "", "static const lv_font_fmt_txt_glyph_dsc_t glyph_dsc[] = {",
          "    {.bitmap_index = 0, .adv_w = 0, .box_w = 0, .box_h = 0, .ofs_x = 0, .ofs_y = 0},"]
    for idx, g, cp in zip(indizes, glyphen, codes):
        z.append(f"    {{.bitmap_index = {idx}, .adv_w = {g['adv']}, .box_w = {g['w']}, "
                 f".box_h = {g['h']}, .ofs_x = {g['ofs_x']}, .ofs_y = {g['ofs_y']}}}, /* U+{cp:04X} */")
    start = codes[0]
    z += ["};", "", "static const uint16_t unicode_list[] = {"]
    for i in range(0, len(codes), 12):
        z.append("    " + " ".join(f"0x{c - start:x}," for c in codes[i:i + 12]))
    z += ["};", "",
          "static const lv_font_fmt_txt_cmap_t cmaps[] = {",
          f"    {{.range_start = {start}, .range_length = {codes[-1] - start + 1}, .glyph_id_start = 1,",
          f"     .unicode_list = unicode_list, .glyph_id_ofs_list = NULL, .list_length = {len(codes)},",
          "     .type = LV_FONT_FMT_TXT_CMAP_SPARSE_TINY}",
          "};", "",
          "static const lv_font_fmt_txt_dsc_t font_dsc = {",
          "    .glyph_bitmap = glyph_bitmap, .glyph_dsc = glyph_dsc, .cmaps = cmaps,",
          f"    .kern_dsc = NULL, .kern_scale = 0, .cmap_num = 1, .bpp = {bpp}, .kern_classes = 0,",
          "    .bitmap_format = 0,",
          "};", "",
          f"const lv_font_t {name} = {{",
          "    .get_glyph_dsc = lv_font_get_glyph_dsc_fmt_txt,",
          "    .get_glyph_bitmap = lv_font_get_bitmap_fmt_txt,",
          f"    .line_height = {oben + unten},",
          f"    .base_line = {unten},",
          f"    .cap_height = {cap[3] - cap[1]},",
          f"    .x_height = {xh[3] - xh[1]},",
          "    .subpx = LV_FONT_SUBPX_NONE,",
          "    .underline_position = -1,",
          "    .underline_thickness = 1,",
          "    .static_bitmap = 1,",
          "    .dsc = &font_dsc,",
          f"    .fallback = {'E1_FALLBACK' if fallback else 'NULL'},",
          "    .user_data = NULL,",
          "};", "", f"#endif /* {gross} */"]
    (HIER / f"{name}.c").write_text("\n".join(z) + "\n")
    print(f"{name}: {len(codes)} Zeichen, {len(bitmap)} Byte Bitmap, Zeilenhöhe {oben + unten}")


def main():
    for args in SCHRIFTEN:
        erzeuge(*args)
    for name, groesse in CJK_SCHRIFTEN:
        erzeuge(name, groesse, CJK, [], cjk=True)
    kopf = ["/* SPDX-License-Identifier: GPL-3.0-or-later */", "#ifndef E1_SCHRIFTEN_H",
            "#define E1_SCHRIFTEN_H", "", '#include "lvgl.h"', ""]
    kopf += [f"LV_FONT_DECLARE({n})" for n, *_ in SCHRIFTEN]
    kopf += ["", "#endif"]
    (HIER / "e1_schriften.h").write_text("\n".join(kopf) + "\n")


if __name__ == "__main__":
    main()

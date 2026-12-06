/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * LVGL-Konfiguration für den E1 (480×320, RGB565). Bewusst nah an den
 * Grenzen des Geräts (STM32F401: 64–96 KiB RAM), damit der Simulator
 * Speicherprobleme früh zeigt. Nicht gesetzte Optionen: LVGL-Standard.
 */
#ifndef LV_CONF_H
#define LV_CONF_H

#define LV_COLOR_FORMAT_DEFAULT LV_COLOR_FORMAT_RGB565

/* Eigener LVGL-Heap (Objekte, Stile). */
#define LV_USE_STDLIB_MALLOC LV_STDLIB_BUILTIN
/* Gemessene Spitze (Simulator/Tests) ≈ 30 KiB, seit dem Einstellen-Overlay
 * (Startseite und Overlay gleichzeitig); Reserve für Dialoge darüber */
#ifndef LV_MEM_SIZE
#define LV_MEM_SIZE (48U * 1024U)
#endif

#define LV_USE_OS LV_OS_NONE
#define LV_DEF_REFR_PERIOD 33
#define LV_USE_FLOAT 0

/* Protokoll nur auf dem Host (printf wäre auf dem Gerät zu groß). */
#if defined(__arm__)
#define LV_USE_LOG 0
#else
#define LV_USE_LOG 1
#define LV_LOG_LEVEL LV_LOG_LEVEL_WARN
#define LV_LOG_PRINTF 1
#endif

/* Schriften: eigene (mit Umlauten), keine eingebauten. */
#define LV_FONT_MONTSERRAT_14 0
#define LV_FONT_CUSTOM_DECLARE \
  LV_FONT_DECLARE(e1_schrift_14) LV_FONT_DECLARE(e1_schrift_20) \
  LV_FONT_DECLARE(e1_schrift_28) LV_FONT_DECLARE(e1_schrift_48)
#define LV_FONT_DEFAULT &e1_schrift_20

#define LV_USE_THEME_DEFAULT 1
#define LV_THEME_DEFAULT_DARK 1

/* Für Bildschirmfotos im Host-Werkzeug. */
#define LV_USE_SNAPSHOT 1

/* Nur benötigte Farbformate (Display RGB565, Schriften A8) */
#define LV_DRAW_SW_SUPPORT_RGB565_SWAPPED 0
#define LV_DRAW_SW_SUPPORT_RGB565A8 0
#define LV_DRAW_SW_SUPPORT_RGB888 0
#define LV_DRAW_SW_SUPPORT_XRGB8888 0
#define LV_DRAW_SW_SUPPORT_ARGB8888_PREMULTIPLIED 0
#define LV_DRAW_SW_SUPPORT_L8 0
#define LV_DRAW_SW_SUPPORT_AL88 0
#define LV_DRAW_SW_SUPPORT_I1 0
/* Keine ARGB8888-Bilder oder -Ebenen nötig (2026-11-20: alle
 * Bildschirmfotos pixelgleich, spart ~6,7 KB Flash) */
#define LV_DRAW_SW_SUPPORT_ARGB8888 0

/* Nur benötigte Widgets: Objekt, Label, Button, Checkbox */
#define LV_USE_ROLLER 0
#define LV_USE_ANIMIMG 0
#define LV_USE_ARC 0
#define LV_USE_ARCLABEL 0
#define LV_USE_BAR 0
#define LV_USE_BUTTONMATRIX 0
#define LV_USE_CALENDAR 0
#define LV_USE_CANVAS 0
#define LV_USE_CHART 0
#define LV_USE_DROPDOWN 0
#define LV_USE_IMAGEBUTTON 0
#define LV_USE_KEYBOARD 0
#define LV_USE_LED 0
#define LV_USE_LINE 0
#define LV_USE_LIST 0
#define LV_USE_MENU 0
#define LV_USE_MSGBOX 0
#define LV_USE_SCALE 0
#define LV_USE_SLIDER 0
#define LV_USE_SPAN 0
#define LV_USE_SPINBOX 0
#define LV_USE_SPINNER 0
#define LV_USE_SWITCH 0
#define LV_USE_TEXTAREA 0
#define LV_USE_TABLE 0
#define LV_USE_TABVIEW 0
#define LV_USE_TILEVIEW 0
#define LV_USE_WIN 0
#define LV_USE_THEME_SIMPLE 0
#define LV_USE_THEME_MONO 0
#define LV_USE_GRID 0
#define LV_USE_OBSERVER 0
#define LV_USE_OBJ_PROPERTY_NAME 0
#define LV_USE_LZ4_INTERNAL 0

/* Nicht benötigt */
#define LV_USE_THORVG 0
#define LV_USE_VECTOR_GRAPHIC 0
#define LV_BUILD_EXAMPLES 0
#define LV_BUILD_DEMOS 0

/* Simulator: SDL-Fenster und Maus */
#ifdef E1_SIMULATOR
#define LV_USE_SDL 1
#define LV_SDL_INCLUDE_PATH "SDL2/SDL.h"
#define LV_SDL_RENDER_MODE LV_DISPLAY_RENDER_MODE_DIRECT
#define LV_SDL_BUF_COUNT 1
#define LV_SDL_DIRECT_EXIT 1
#endif

#endif

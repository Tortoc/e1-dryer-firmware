/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "e1_stm32.h"

#include <stdio.h>
#include <string.h>

#include "driver/gpio.h"
#include "driver/uart.h"
#include "e1_an3155.h"
#include "e1_link.h"
#include "esp_log.h"
#include "esp_partition.h"
#include "esp_rom_crc.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "nvs.h"
#include "sdkconfig.h"

#define UART_NR ((uart_port_t)E1_LINK_UART)
#define FLASH_BASIS 0x08000000u
#define APP_BASIS 0x08008000u /* hinter dem Chitu-Bootloader */
#define FLASH_GROESSE 0x80000u
#define FW_OFFSET 0x00000u     /* in Partition „bilder“ */
#define BL_OFFSET 0x78000u     /* hinter der Firmware (höchstens 480 KiB) */
#define BL_MAX 0x8000u         /* Sektor 0–1 */
#define BACKUP_OFFSET 0x80000u
#define PID_F401XE 0x0433u
#define RUECKKEHR_MS 60000
#define BAUD_SICHER 115200u /* bewährt; Rückfall und Backup */

static const char *TAG = "e1_stm32";

typedef enum { INSTALLIEREN, BACKUP, WIEDERHERSTELLEN, BOOTLOADER } aktion_t;

static const esp_partition_t *teil;
static SemaphoreHandle_t sperre;
static volatile bool aktiv;
static volatile bool fehler;
static volatile int prozent;
static aktion_t aktion;
static char schritt[96];
static char e1_version[32];
static uint32_t fw_len, bk_len, bl_len; /* 0 = nicht vorhanden */

/* ---- gespeicherte Größen (NVS) ---------------------------------------------------- */

static void laengen_laden(void) {
  nvs_handle_t h;
  if (nvs_open("e1_stm32", NVS_READONLY, &h) != ESP_OK) return;
  nvs_get_u32(h, "fw_len", &fw_len);
  nvs_get_u32(h, "bk_len", &bk_len);
  nvs_get_u32(h, "bl_len", &bl_len);
  nvs_close(h);
}

static void laenge_sichern(const char *k, uint32_t v) {
  nvs_handle_t h;
  if (nvs_open("e1_stm32", NVS_READWRITE, &h) != ESP_OK) return;
  nvs_set_u32(h, k, v);
  nvs_commit(h);
  nvs_close(h);
}

static void schritt_setzen(const char *t) {
  strncpy(schritt, t, sizeof schritt - 1);
  schritt[sizeof schritt - 1] = 0;
  ESP_LOGI(TAG, "%s", t);
}

/* ---- UART als AN3155-Port ------------------------------------------------------------ */

static bool u_senden(void *ctx, const uint8_t *d, size_t n) {
  (void)ctx;
  return uart_write_bytes(UART_NR, d, n) == (int)n &&
         uart_wait_tx_done(UART_NR, pdMS_TO_TICKS(1000)) == ESP_OK;
}

static size_t u_empfangen(void *ctx, uint8_t *d, size_t n, uint32_t ms) {
  (void)ctx;
  size_t gelesen = 0;
  const TickType_t bis = xTaskGetTickCount() + pdMS_TO_TICKS(ms);
  while (gelesen < n) {
    const TickType_t jetzt = xTaskGetTickCount();
    if ((int32_t)(bis - jetzt) <= 0) break;
    const int l = uart_read_bytes(UART_NR, d + gelesen, n - gelesen, bis - jetzt);
    if (l <= 0) break;
    gelesen += (size_t)l;
  }
  return gelesen;
}

static const e1_an_port_t port = {u_senden, u_empfangen, NULL};

/* ---- Bootloader betreten/verlassen ----------------------------------------------------- */

static void reset_puls(void) {
  gpio_set_level(CONFIG_E1_NRST_GPIO, 0); /* Open-Drain: nur nach GND ziehen */
  vTaskDelay(pdMS_TO_TICKS(20));
  gpio_set_level(CONFIG_E1_NRST_GPIO, 1);
}

/* Reset in den ROM-Bootloader; er misst die Baudrate am ersten 0x7F. Ein
 * neuer Versuch mit anderer Baudrate braucht deshalb einen neuen Reset. */
static e1_an_t bootloader_betreten(uint32_t baud, bool *erweitert) {
  uart_set_baudrate(UART_NR, baud);
  uart_set_parity(UART_NR, UART_PARITY_EVEN);
  gpio_set_level(CONFIG_E1_BOOT0_GPIO, 1);
  reset_puls();
  vTaskDelay(pdMS_TO_TICKS(100));
  uart_flush_input(UART_NR);
  e1_an_t e = E1_AN_KEINE_ANTWORT;
  for (int i = 0; i < 3 && e != E1_AN_OK; ++i) e = e1_an_sync(&port);
  uint8_t version = 0;
  uint16_t pid = 0;
  if (!e) e = e1_an_get(&port, &version, erweitert);
  if (!e) e = e1_an_id(&port, &pid);
  if (!e && pid != PID_F401XE) {
    ESP_LOGE(TAG, "unerwartete Chip-ID 0x%03x", pid);
    e = E1_AN_PROTOKOLL;
  }
  if (!e) {
    ESP_LOGI(TAG, "ROM-Bootloader v%x.%x, ID 0x%03x, %lu Baud", version >> 4, version & 15, pid,
             (unsigned long)baud);
  }
  return e;
}

static void bootloader_verlassen(void) {
  gpio_set_level(CONFIG_E1_BOOT0_GPIO, 0);
  reset_puls();
  uart_wait_tx_done(UART_NR, pdMS_TO_TICKS(100));
  uart_set_parity(UART_NR, UART_PARITY_DISABLE);
  uart_set_baudrate(UART_NR, CONFIG_E1_UART_BAUD);
  e1_link_uart_geben();
}

/* ---- Schreiben, Lesen, Vergleichen ------------------------------------------------------- */

/* Löscht die betroffenen Sektoren und schreibt laenge Byte aus der Partition
 * (ab off) nach adr; mit vergleichen danach vollständiger Vergleich (sonst
 * prüft die Firmware nach dem Start selbst, siehe bild_pruefen_lassen). */
static e1_an_t flash_schreiben(uint32_t adr, uint32_t off, uint32_t laenge, bool erweitert,
                               bool vergleichen) {
  const unsigned anteil = vergleichen ? 50u : 100u; /* Prozent fürs Schreiben */
  uint16_t sek[8];
  const size_t n = e1_an_f401_sektoren(adr, laenge, sek, 8);
  if (!n) return E1_AN_PROTOKOLL;
  schritt_setzen("Lösche Flash …");
  e1_an_t e = e1_an_loeschen(&port, sek, n, erweitert);
  static uint8_t blk[256], vgl[256];
  for (uint32_t i = 0; !e && i < laenge; i += sizeof blk) {
    size_t l = laenge - i < sizeof blk ? laenge - i : sizeof blk;
    if (esp_partition_read(teil, off + i, blk, l) != ESP_OK) return E1_AN_PROTOKOLL;
    while (l % 4u) blk[l++] = 0xFF;
    e = e1_an_schreiben(&port, adr + i, blk, l);
    prozent = (int)((uint64_t)i * anteil / laenge);
    if (i % 0x4000u == 0) schritt_setzen("Schreibe …");
  }
  for (uint32_t i = 0; vergleichen && !e && i < laenge; i += sizeof blk) {
    const size_t l = laenge - i < sizeof blk ? laenge - i : sizeof blk;
    if (esp_partition_read(teil, off + i, blk, l) != ESP_OK) return E1_AN_PROTOKOLL;
    e = e1_an_lesen(&port, adr + i, vgl, l);
    if (!e && memcmp(blk, vgl, l)) {
      ESP_LOGE(TAG, "Vergleich weicht ab bei 0x%08lx", (unsigned long)(adr + i));
      e = E1_AN_PROTOKOLL;
    }
    prozent = 50 + (int)((uint64_t)i * 50u / laenge);
    if (i % 0x4000u == 0) schritt_setzen("Vergleiche …");
  }
  return e;
}

static e1_an_t flash_lesen(void) {
  static uint8_t blk[256];
  if (esp_partition_erase_range(teil, BACKUP_OFFSET, FLASH_GROESSE) != ESP_OK) return E1_AN_PROTOKOLL;
  e1_an_t e = E1_AN_OK;
  for (uint32_t i = 0; !e && i < FLASH_GROESSE; i += sizeof blk) {
    e = e1_an_lesen(&port, FLASH_BASIS + i, blk, sizeof blk);
    if (!e && esp_partition_write(teil, BACKUP_OFFSET + i, blk, sizeof blk) != ESP_OK) {
      e = E1_AN_PROTOKOLL;
    }
    prozent = (int)((uint64_t)i * 100u / FLASH_GROESSE);
    if (i % 0x8000u == 0) schritt_setzen("Lese Flash …");
  }
  return e;
}

/* Ein Durchgang im ROM-Bootloader bei baud; der Aufrufer hält den UART. */
static e1_an_t durchgang(uint32_t baud, bool vergleichen) {
  bool erweitert = false;
  char t[64];
  snprintf(t, sizeof t, "Starte ROM-Bootloader (%lu Baud) …", (unsigned long)baud);
  schritt_setzen(t);
  prozent = 0;
  e1_an_t e = bootloader_betreten(baud, &erweitert);
  if (e) return e;
  switch (aktion) {
    case INSTALLIEREN: return flash_schreiben(APP_BASIS, FW_OFFSET, fw_len, erweitert, vergleichen);
    case WIEDERHERSTELLEN: return flash_schreiben(FLASH_BASIS, BACKUP_OFFSET, bk_len, erweitert, true);
    case BOOTLOADER: return flash_schreiben(FLASH_BASIS, BL_OFFSET, bl_len, erweitert, true);
    default:
      e = flash_lesen();
      if (!e) {
        bk_len = FLASH_GROESSE;
        laenge_sichern("bk_len", bk_len);
      }
      return e;
  }
}

/* Schneller Durchgang, bei Fehler einmal mit 115200 Baud und Vergleich.
 * *verglichen: das geschriebene Abbild wurde zurückgelesen und verglichen. */
static e1_an_t schreiben_mit_rueckfall(uint32_t baud, bool vergleichen, bool *verglichen) {
  e1_link_uart_nehmen();
  e1_an_t e = durchgang(baud, vergleichen);
  *verglichen = vergleichen;
  if (e && baud != BAUD_SICHER) {
    ESP_LOGW(TAG, "%s bei %lu Baud – wiederhole mit %u Baud", e1_an_text(e), (unsigned long)baud,
             BAUD_SICHER);
    e = durchgang(BAUD_SICHER, true);
    *verglichen = true;
  }
  bootloader_verlassen();
  return e;
}

/* Chitu-Bootloader ~1,2 s, dann Anwendung: auf "version" warten. */
static bool rueckkehr_abwarten(void) {
  schritt_setzen("Warte auf den Trockner …");
  char a[64];
  bool zurueck = false;
  for (int t = 0; t < RUECKKEHR_MS && !zurueck; t += 1000) {
    vTaskDelay(pdMS_TO_TICKS(1000));
    zurueck = e1_link_anfrage("version", "E1-Firmware ", a, sizeof a);
  }
  e1_version[0] = 0;
  if (zurueck) strncpy(e1_version, a + 12, sizeof e1_version - 1);
  return zurueck;
}

/* Laufende Firmware prüft ihr Abbild selbst ("bild"); die Antwort muss zu
 * Länge und CRC im Kennblock der hochgeladenen Datei passen. */
static bool bild_pruefen_lassen(const uint8_t kopf[E1_AN_KENNBLOCK_GROESSE]) {
  schritt_setzen("Firmware prüft sich …");
  char a[96];
  for (int i = 0; i < 3; ++i) {
    if (e1_link_anfrage("bild", "Bild: ", a, sizeof a)) {
      const bool ok = e1_an_bild_antwort_passt(a, kopf);
      if (!ok) ESP_LOGE(TAG, "Selbstprüfung: %s", a);
      return ok;
    }
  }
  ESP_LOGW(TAG, "keine Antwort auf \"bild\" (ältere Firmware?)");
  return false;
}

static void auftrag_task(void *arg) {
  (void)arg;
  /* Eigene Firmware mit Kennblock prüft sich nach dem Start selbst; das
   * spart den Vergleich über den Bootloader. Sonst (fremde Datei) wie
   * bisher vollständig vergleichen. */
  uint8_t kopf[E1_AN_KENNBLOCK_GROESSE];
  const bool selbst = aktion == INSTALLIEREN &&
                      esp_partition_read(teil, FW_OFFSET + E1_AN_KENNBLOCK_OFFSET, kopf,
                                         sizeof kopf) == ESP_OK &&
                      !e1_an_kennblock_pruefen(kopf, 1u, APP_BASIS, fw_len);
  const uint32_t baud = aktion == BACKUP ? BAUD_SICHER : (uint32_t)CONFIG_E1_FLASH_BAUD;
  bool verglichen = false, zurueck = false;
  e1_an_t e = schreiben_mit_rueckfall(baud, !selbst, &verglichen);
  if (!e) {
    prozent = 100;
    zurueck = rueckkehr_abwarten();
    if (!verglichen && !(zurueck && bild_pruefen_lassen(kopf))) {
      /* Abbild falsch oder Firmware antwortet nicht: sicherer Weg */
      ESP_LOGW(TAG, "Selbstprüfung fehlgeschlagen – schreibe erneut mit Vergleich");
      e = schreiben_mit_rueckfall(BAUD_SICHER, true, &verglichen);
      if (!e) zurueck = rueckkehr_abwarten();
    }
  }
  if (e) {
    char t[96];
    snprintf(t, sizeof t, "Fehler: %s – Vorgang wiederholen", e1_an_text(e));
    schritt_setzen(t);
    fehler = true;
  } else {
    prozent = 100;
    schritt_setzen(zurueck ? "Fertig" : "Fertig (Konsole antwortet nicht – z. B. Originalfirmware)");
  }
  aktiv = false;
  vTaskDelete(NULL);
}

/* Vektortabelle in der Partition vor dem Schreiben erneut prüfen (Inhalt
 * könnte seit dem Hochladen beschädigt sein). */
static const char *bild_pruefen(uint32_t off, uint32_t adr, uint32_t laenge) {
  uint8_t v[8];
  if (esp_partition_read(teil, off, v, sizeof v) != ESP_OK) return "Speicher des Moduls nicht lesbar";
  return e1_an_bild_pruefen(v, adr, laenge);
}

static const char *starten(aktion_t a) {
  if (!teil) return "Partition fehlt";
  if (aktiv) return "läuft bereits";
  if (a == INSTALLIEREN && !fw_len) return "keine Firmware hochgeladen";
  if (a == WIEDERHERSTELLEN && bk_len != FLASH_GROESSE) return "kein Backup vorhanden";
  if (a == BOOTLOADER && !bl_len) return "kein Bootloader hochgeladen";
  const char *f = a == INSTALLIEREN       ? bild_pruefen(FW_OFFSET, APP_BASIS, fw_len)
                  : a == WIEDERHERSTELLEN ? bild_pruefen(BACKUP_OFFSET, FLASH_BASIS, bk_len)
                  : a == BOOTLOADER       ? bild_pruefen(BL_OFFSET, FLASH_BASIS, bl_len)
                                          : NULL;
  if (f) return f;
  /* Mit Konsolenverbindung: keine laufende Trocknung unterbrechen. Ohne
   * (kaputte oder fremde Firmware) bleibt der Weg als Notweg offen. */
  e1_link_status_t s;
  e1_link_status(&s);
  for (unsigned k = 0; s.verbunden && k < E1_BOXEN; ++k) {
    if (!strcmp(s.box[k].zustand, "trocknen") || !strcmp(s.box[k].zustand, "pause")) {
      return "erst alle Trocknungen beenden";
    }
  }
  if (a == BACKUP) {
    /* Altes Backup wird gelöscht: bis zum erfolgreichen Ende ungültig, damit
     * ein Abbruch kein halbes Backup als gültig hinterlässt. */
    bk_len = 0;
    laenge_sichern("bk_len", 0);
  }
  aktion = a;
  aktiv = true;
  fehler = false;
  if (xTaskCreate(auftrag_task, "e1_stm32", 6144, NULL, 5, NULL) != pdPASS) {
    aktiv = false;
    return "kein Speicher";
  }
  return NULL;
}

bool e1_stm32_aktiv(void) { return aktiv; }

const char *e1_stm32_installieren(void) { return starten(INSTALLIEREN); }
const char *e1_stm32_backup_erstellen(void) { return starten(BACKUP); }
const char *e1_stm32_wiederherstellen(void) { return starten(WIEDERHERSTELLEN); }
const char *e1_stm32_bootloader_installieren(void) { return starten(BOOTLOADER); }

/* ---- Hochladen --------------------------------------------------------------------------- */

static struct {
  e1_datei_t art;
  uint32_t off, soll, pos;
  uint8_t vektoren[8];
  uint8_t kennblock[E1_AN_KENNBLOCK_GROESSE];
  bool ok;
} hoch;

const char *e1_stm32_datei_beginnen(e1_datei_t art, size_t groesse) {
  if (!teil) return "Partition fehlt";
  if (art == E1_DATEI_FIRMWARE && (groesse < 8u || groesse > BL_OFFSET - FW_OFFSET)) {
    return "Größe passt nicht (Firmware für 0x08008000, höchstens 480 KiB)";
  }
  if (art == E1_DATEI_BACKUP && groesse != FLASH_GROESSE) return "Backup muss genau 512 KiB groß sein";
  if (art == E1_DATEI_BOOTLOADER && (groesse < E1_AN_KENNBLOCK_OFFSET + E1_AN_KENNBLOCK_GROESSE ||
                                     groesse > BL_MAX)) {
    return "Größe passt nicht (Bootloader höchstens 32 KiB)";
  }
  if (xSemaphoreTake(sperre, 0) != pdTRUE) return "Hochladen läuft bereits";
  if (aktiv) {
    xSemaphoreGive(sperre);
    return "Update läuft";
  }
  hoch.art = art;
  hoch.off = art == E1_DATEI_FIRMWARE ? FW_OFFSET : art == E1_DATEI_BOOTLOADER ? BL_OFFSET : BACKUP_OFFSET;
  memset(hoch.kennblock, 0, sizeof hoch.kennblock);
  hoch.soll = (uint32_t)groesse;
  hoch.pos = 0;
  /* Vor dem Löschen und bis zum Ende ungültig, damit ein Abbruch (auch
   * Stromausfall) nichts Halbes als gültig hinterlässt */
  if (art == E1_DATEI_FIRMWARE) {
    fw_len = 0;
    laenge_sichern("fw_len", 0);
  } else if (art == E1_DATEI_BOOTLOADER) {
    bl_len = 0;
    laenge_sichern("bl_len", 0);
  } else {
    bk_len = 0;
    laenge_sichern("bk_len", 0);
  }
  /* Firmware-Bereich endet vor dem Bootloader-Bereich */
  const uint32_t bereich = art == E1_DATEI_FIRMWARE   ? BL_OFFSET - FW_OFFSET
                           : art == E1_DATEI_BOOTLOADER ? BL_MAX
                                                        : FLASH_GROESSE;
  hoch.ok = esp_partition_erase_range(teil, hoch.off, bereich) == ESP_OK;
  if (!hoch.ok) {
    xSemaphoreGive(sperre);
    return "Speicher des Moduls nicht beschreibbar";
  }
  return NULL;
}

bool e1_stm32_datei_daten(const uint8_t *d, size_t n) {
  if (!hoch.ok || hoch.pos + n > hoch.soll) {
    hoch.ok = false;
    return false;
  }
  for (size_t i = 0; i < n && hoch.pos + i < 8u; ++i) hoch.vektoren[hoch.pos + i] = d[i];
  for (size_t i = 0; i < n; ++i) {
    const uint32_t p = hoch.pos + (uint32_t)i;
    if (p >= E1_AN_KENNBLOCK_OFFSET && p < E1_AN_KENNBLOCK_OFFSET + E1_AN_KENNBLOCK_GROESSE) {
      hoch.kennblock[p - E1_AN_KENNBLOCK_OFFSET] = d[i];
    }
  }
  hoch.ok = esp_partition_write(teil, hoch.off + hoch.pos, d, n) == ESP_OK;
  hoch.pos += (uint32_t)n;
  return hoch.ok;
}

const char *e1_stm32_datei_ende(void) {
  const char *f = NULL;
  if (!hoch.ok || hoch.pos != hoch.soll) {
    f = "Übertragung unvollständig";
  } else {
    f = e1_an_bild_pruefen(hoch.vektoren,
                           hoch.art == E1_DATEI_FIRMWARE ? APP_BASIS : FLASH_BASIS, hoch.soll);
    if (!f && hoch.art == E1_DATEI_BOOTLOADER) {
      f = e1_an_kennblock_pruefen(hoch.kennblock, 2u, FLASH_BASIS, hoch.soll);
    }
  }
  if (!f) {
    if (hoch.art == E1_DATEI_FIRMWARE) {
      fw_len = hoch.soll;
      laenge_sichern("fw_len", fw_len);
    } else if (hoch.art == E1_DATEI_BOOTLOADER) {
      bl_len = hoch.soll;
      laenge_sichern("bl_len", bl_len);
    } else {
      bk_len = hoch.soll;
      laenge_sichern("bk_len", bk_len);
    }
  }
  xSemaphoreGive(sperre);
  return f;
}

size_t e1_stm32_backup_groesse(void) { return bk_len == FLASH_GROESSE ? bk_len : 0u; }

bool e1_stm32_backup_lesen(size_t pos, uint8_t *d, size_t n) {
  return teil && bk_len == FLASH_GROESSE && pos + n <= bk_len &&
         esp_partition_read(teil, BACKUP_OFFSET + pos, d, n) == ESP_OK;
}

/* ---- Start und Status ------------------------------------------------------------------- */

void e1_stm32_start(void) {
  sperre = xSemaphoreCreateMutex();
  /* BOOT0 Ruhe 0 (Push-Pull), NRST Open-Drain losgelassen */
  const gpio_config_t boot0 = {.pin_bit_mask = 1ULL << CONFIG_E1_BOOT0_GPIO, .mode = GPIO_MODE_OUTPUT};
  gpio_set_level(CONFIG_E1_BOOT0_GPIO, 0);
  gpio_config(&boot0);
  const gpio_config_t nrst = {.pin_bit_mask = 1ULL << CONFIG_E1_NRST_GPIO,
                              .mode = GPIO_MODE_OUTPUT_OD};
  gpio_set_level(CONFIG_E1_NRST_GPIO, 1);
  gpio_config(&nrst);
  teil = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, (esp_partition_subtype_t)0x40, "bilder");
  if (!teil) ESP_LOGE(TAG, "Partition bilder fehlt");
  laengen_laden();
  schritt_setzen("bereit");
}

void e1_stm32_status_json(cJSON *z) {
  static const char *const namen[] = {"installieren", "backup", "wiederherstellen", "bootloader"};
  cJSON_AddBoolToObject(z, "aktiv", aktiv);
  cJSON_AddStringToObject(z, "aktion", namen[aktion]);
  cJSON_AddStringToObject(z, "schritt", schritt);
  cJSON_AddNumberToObject(z, "prozent", prozent);
  cJSON_AddBoolToObject(z, "fehler", fehler);
  cJSON_AddNumberToObject(z, "firmware", fw_len);
  cJSON_AddNumberToObject(z, "bootloader", bl_len);
  cJSON_AddNumberToObject(z, "backup", e1_stm32_backup_groesse());
  cJSON_AddStringToObject(z, "e1_version", e1_version);
}

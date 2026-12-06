/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef E1_PRUEFUNG_H
#define E1_PRUEFUNG_H

/* Minimaler Test-Helfer ohne externe Abhängigkeiten. */
#include <stdio.h>

static int pruefung_fehler = 0;

#define PRUEFE(bed)                                                        \
  do {                                                                     \
    if (!(bed)) {                                                          \
      fprintf(stderr, "%s:%d: fehlgeschlagen: %s\n", __FILE__, __LINE__,  \
              #bed);                                                       \
      ++pruefung_fehler;                                                   \
    }                                                                      \
  } while (0)

#define PRUEFE_GLEICH(a, b)                                                \
  do {                                                                     \
    const long long pa_ = (long long)(a);                                  \
    const long long pb_ = (long long)(b);                                  \
    if (pa_ != pb_) {                                                      \
      fprintf(stderr, "%s:%d: %s == %s fehlgeschlagen (%lld != %lld)\n",  \
              __FILE__, __LINE__, #a, #b, pa_, pb_);                       \
      ++pruefung_fehler;                                                   \
    }                                                                      \
  } while (0)

static int pruefung_ende(const char *name) {
  if (pruefung_fehler) {
    fprintf(stderr, "%s: %d Prüfung(en) fehlgeschlagen\n", name, pruefung_fehler);
    return 1;
  }
  printf("%s: ok\n", name);
  return 0;
}

#endif

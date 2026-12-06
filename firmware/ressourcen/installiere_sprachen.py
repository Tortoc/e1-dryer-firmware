#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Sprachpaket über den Debug-UART der E1-Firmware installieren.

Ein vollständiger freier 24-KiB-Platz ist erforderlich. Ohne --freigeben
wird nichts gelöscht; eine abgebrochene Übertragung belegt den begonnenen Platz.
Währenddessen keine andere Anwendung mit dem UART verbinden.
"""
import argparse
import importlib.util
import os
import select
import sys
import termios
import time
from pathlib import Path

_spec = importlib.util.spec_from_file_location('sprachpaket', Path(__file__).with_name('sprachpaket.py'))
_paket = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(_paket)


def empfangen(fd, timeout):
    frist = time.monotonic() + timeout
    daten = bytearray()
    while time.monotonic() < frist:
        ready, _, _ = select.select([fd], [], [], max(0.0, frist - time.monotonic()))
        if not ready:
            break
        teil = os.read(fd, 1024)
        if not teil:
            raise OSError('UART geschlossen')
        daten.extend(teil)
        if len(daten) > 4096:
            raise OSError('Unerwartet lange Antwort')
        text = daten.decode('utf-8', errors='replace').replace('\r', '')
        for zeile in text.split('\n')[:-1]:
            if zeile == 'ok':
                return
            if zeile.startswith('Fehler:'):
                raise ValueError(zeile)
    raise TimeoutError('Keine vollständige Antwort vom Gerät; Paket ist nicht aktiviert')


def senden(fd, zeile, timeout=5):
    daten = (zeile + '\n').encode('ascii')
    frist = time.monotonic() + timeout
    while daten:
        _, bereit, _ = select.select([], [fd], [], max(0.0, frist - time.monotonic()))
        if not bereit:
            raise TimeoutError('UART-Schreiben fehlgeschlagen')
        n = os.write(fd, daten)
        if n <= 0:
            raise OSError('UART-Schreiben fehlgeschlagen')
        daten = daten[n:]
    empfangen(fd, timeout)


def installieren(fd, daten, fortschritt=None):
    _paket.pruefen(daten)
    senden(fd, f'sprach beginn {len(daten)}', 20)
    try:
        for i in range(0, len(daten), 16):
            senden(fd, 'sprach daten ' + daten[i:i + 16].hex())
            if fortschritt:
                fortschritt(min(i + 16, len(daten)), len(daten))
        senden(fd, 'sprach ende', 20)
    except (OSError, ValueError, TimeoutError):
        try:
            senden(fd, 'sprach abbruch', 2)
        except (OSError, ValueError, TimeoutError):
            pass
        raise


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('port', help='Serielles Gerät am STM32-Debug-Header, z. B. /dev/ttyUSB0')
    parser.add_argument('paket', type=Path, help='Erzeugtes sprachpaket.bin')
    parser.add_argument('--freigeben', choices=('0', '1'),
                        help='Diesen erkannten, inaktiven E1-Sprachplatz vorab löschen')
    args = parser.parse_args()
    daten = args.paket.read_bytes()
    _paket.pruefen(daten)  # vor Öffnen des Geräts
    fd = os.open(args.port, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
    alt = None
    try:
        alt = termios.tcgetattr(fd)
        neu = termios.tcgetattr(fd)
        neu[0] = 0
        neu[1] = 0
        neu[2] = termios.CS8 | termios.CREAD | termios.CLOCAL
        neu[3] = 0
        neu[4] = neu[5] = termios.B115200
        neu[6][termios.VMIN] = 0
        neu[6][termios.VTIME] = 0
        termios.tcsetattr(fd, termios.TCSANOW, neu)
        termios.tcflush(fd, termios.TCIFLUSH)
        if args.freigeben is not None:
            senden(fd, 'sprach freigabe ' + args.freigeben)
            try:
                for _ in range(6):
                    senden(fd, 'sprach sektor', 10)
            except (OSError, ValueError, TimeoutError):
                try:
                    senden(fd, 'sprach abbruch', 2)
                except (OSError, ValueError, TimeoutError):
                    pass
                raise
        letzten_prozent = -1
        def fortschritt(pos, gesamt):
            nonlocal letzten_prozent
            prozent = 100 * pos // gesamt
            if prozent != letzten_prozent and prozent % 10 == 0:
                print(f'Übertragen: {prozent} %', flush=True)
                letzten_prozent = prozent
        installieren(fd, daten, fortschritt)
        print('Sprachpaket geprüft und aktiviert.')
    finally:
        if alt is not None:
            termios.tcsetattr(fd, termios.TCSANOW, alt)
        os.close(fd)


if __name__ == '__main__':
    try:
        main()
    except (OSError, ValueError, TimeoutError) as e:
        print(f'Installation fehlgeschlagen: {e}', file=sys.stderr)
        sys.exit(1)

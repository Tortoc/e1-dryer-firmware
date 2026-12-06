#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Prüft die quittierte Übertragung ohne echte Hardware."""
import importlib.util
import os
import tty
import threading
from pathlib import Path

root = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location('upload', root / 'ressourcen/installiere_sprachen.py')
upload = importlib.util.module_from_spec(spec)
spec.loader.exec_module(upload)
_, _, texte = upload._paket.quelltexte()
paket = upload._paket.packen(texte)
server, client = os.openpty()
tty.setraw(client)
ergebnis = []


def geraet():
    puffer = b''
    empfangen = bytearray()
    while True:
        try:
            teil = os.read(server, 256)
        except OSError:
            break  # Slave geschlossen
        if not teil:
            break
        puffer += teil
        while b'\n' in puffer:
            zeile, puffer = puffer.split(b'\n', 1)
            if zeile.startswith(b'sprach beginn '):
                assert int(zeile.split()[-1]) == len(paket)
            elif zeile.startswith(b'sprach daten '):
                empfangen.extend(bytes.fromhex(zeile.split()[-1].decode('ascii')))
            elif zeile == b'sprach ende':
                assert bytes(empfangen) == paket
                ergebnis.append(True)
            else:
                raise AssertionError(zeile)
            os.write(server, b'\r\n' + zeile + b'\r\nok\r\n> ')
    os.close(server)


thread = threading.Thread(target=geraet)
thread.start()
try:
    upload.installieren(client, paket)
finally:
    os.close(client)
    thread.join(timeout=5)
assert not thread.is_alive() and ergebnis == [True]
print('test_sprach_upload: quittierte Übertragung vollständig')

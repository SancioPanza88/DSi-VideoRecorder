#!/usr/bin/env python3
"""Verifica strutturale del file .nds prodotto dalla build.

Controlla l'header NDS (tabella a offset dei campi ARM9/ARM7/FNT/FAT/banner
secondo GBATEK): segmenti ROM entro la dimensione del file, indirizzi di
entry point plausibili, offset banner valido e titolo/autore nel banner
(UTF-16LE) uguali a quelli impostati in Makefile (ndstool -b).
Uso: python3 check_nds.py <file.nds> [titolo atteso] [autore atteso]
Esce 0 se tutte le verifiche passano. Solo stdlib.
"""
import struct
import sys


def u32(data, off):
    return struct.unpack_from("<I", data, off)[0]


def main():
    if len(sys.argv) < 2:
        print("uso: check_nds.py <file.nds> [titolo] [autore]")
        return 1
    path = sys.argv[1]
    exp_title = sys.argv[2] if len(sys.argv) > 2 else "DSi VideoRecorder"
    exp_author = sys.argv[3] if len(sys.argv) > 3 else "SancioPanza88"

    data = open(path, "rb").read()
    size = len(data)
    errors = []

    def check(cond, msg):
        print(("OK   " if cond else "FAIL ") + msg)
        if not cond:
            errors.append(msg)

    check(size > 0x1000, "file non vuoto (%d byte)" % size)
    title = data[0x00:0x0C].split(b"\x00")[0].decode("ascii", "replace")
    print("INFO header title=%r" % title)

    arm9_off, arm9_entry, arm9_ram, arm9_size = (u32(data, o) for o in (0x18, 0x1C, 0x20, 0x24))
    arm7_off, arm7_entry, arm7_ram, arm7_size = (u32(data, o) for o in (0x28, 0x2C, 0x30, 0x34))
    fnt_off, fnt_size = u32(data, 0x38), u32(data, 0x3C)
    fat_off, fat_size = u32(data, 0x40), u32(data, 0x44)
    banner_off = u32(data, 0x68)

    print("INFO arm9: rom=0x%X entry=0x%08X ram=0x%08X size=0x%X" % (arm9_off, arm9_entry, arm9_ram, arm9_size))
    print("INFO arm7: rom=0x%X entry=0x%08X ram=0x%08X size=0x%X" % (arm7_off, arm7_entry, arm7_ram, arm7_size))
    print("INFO banner=0x%X fnt=0x%X+%X fat=0x%X+%X" % (banner_off, fnt_off, fnt_size, fat_off, fat_size))

    check(arm9_size > 0 and arm9_off + arm9_size <= size, "segmento ARM9 entro il file")
    check(arm7_size > 0 and arm7_off + arm7_size <= size, "segmento ARM7 entro il file")
    check(0x02000000 <= arm9_entry < 0x02400000, "entry ARM9 in RAM principale (0x02000000..)")
    check(0x027E0000 <= arm7_entry < 0x03810000 or 0x03000000 <= arm7_entry < 0x03810000,
          "entry ARM7 in RAM ARM7/WRAM (0x%08X)" % arm7_entry)
    if fnt_size:
        check(fnt_off + fnt_size <= size, "tabella FNT entro il file")
    if fat_size:
        check(fat_off + fat_size <= size, "tabella FAT entro il file")
    check(0 < banner_off < size, "offset banner valido")

    # Banner: versione u32, poi icona 512B + palette 32B, poi 128 caratteri
    # UTF-16LE per lingua (0=generale). Titolo atteso nel primo blocco.
    if 0 < banner_off < size:
        banner_ver = u32(data, banner_off)
        check(banner_ver in (1, 2, 3), "versione banner supportata (%d)" % banner_ver)
        # Layout banner: versione(4) + icona 4bpp(512) + palette(32) + titoli UTF-16LE.
        str_off = banner_off + 4 + 512 + 32
        if str_off + 4 <= size:
            raw = data[str_off:str_off + 512]
            text = raw.decode("utf-16-le", "replace").split("\x00")[0]
            check(exp_title in text, "banner contiene titolo %r (letto %r)" % (exp_title, text[:40]))
            check(exp_author in text, "banner contiene autore %r" % exp_author)
        else:
            check(False, "banner troppo corto per le stringhe")

    if errors:
        print("RISULTATO: FAIL (%d errori)" % len(errors))
        return 1
    print("RISULTATO: PASS - .nds strutturalmente valido (%d byte)" % size)
    return 0


if __name__ == "__main__":
    sys.exit(main())

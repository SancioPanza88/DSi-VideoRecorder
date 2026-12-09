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

    # Offset reali dei campi (layout header NDS/TWL scritto da ndstool,
    # verificati empiricamente sul file generato e coerenti con GBATEK):
    # ARM9 da 0x20, ARM7 da 0x30, FNT da 0x40, FAT da 0x48, banner a 0x68.
    # Ogni blocco: offset ROM, entry point, indirizzo RAM, dimensione.
    arm9_off, arm9_entry, arm9_ram, arm9_size = (u32(data, o) for o in (0x20, 0x24, 0x28, 0x2C))
    arm7_off, arm7_entry, arm7_ram, arm7_size = (u32(data, o) for o in (0x30, 0x34, 0x38, 0x3C))
    fnt_off, fnt_size = u32(data, 0x40), u32(data, 0x44)
    fat_off, fat_size = u32(data, 0x48), u32(data, 0x4C)
    banner_off = u32(data, 0x68)

    print("INFO arm9: rom=0x%X entry=0x%08X ram=0x%08X size=0x%X" % (arm9_off, arm9_entry, arm9_ram, arm9_size))
    print("INFO arm7: rom=0x%X entry=0x%08X ram=0x%08X size=0x%X" % (arm7_off, arm7_entry, arm7_ram, arm7_size))
    print("INFO banner=0x%X fnt=0x%X+%X fat=0x%X+%X" % (banner_off, fnt_off, fnt_size, fat_off, fat_size))

    check(arm9_size > 0 and arm9_off + arm9_size <= size, "segmento ARM9 entro il file")
    check(arm7_size > 0 and arm7_off + arm7_size <= size, "segmento ARM7 entro il file")
    check(arm9_ram <= arm9_entry < arm9_ram + arm9_size, "entry ARM9 dentro la sua RAM (entry=0x%08X)" % arm9_entry)
    check(arm7_ram <= arm7_entry < arm7_ram + arm7_size, "entry ARM7 dentro la sua RAM (entry=0x%08X)" % arm7_entry)
    if fnt_size:
        check(fnt_off + fnt_size <= size, "tabella FNT entro il file")
    if fat_size:
        check(fat_off + fat_size <= size, "tabella FAT entro il file")
    check(0 < banner_off < size, "offset banner valido")

    # Banner (variante DS/TWL di ndstool): contiene icona e stringhe UTF-16LE.
    # Verifichiamo che titolo e autore compaiano nella regione del banner
    # senza dipendere dall'esatto layout interno della variante.
    if 0 < banner_off < size:
        region = data[banner_off:banner_off + 0x3000]
        check(exp_title.encode("utf-16-le") in region, "banner contiene titolo %r" % exp_title)
        check(exp_author.encode("utf-16-le") in region, "banner contiene autore %r" % exp_author)
        check(any(region[:1024]), "banner contiene dati icona non vuoti")

    if errors:
        print("RISULTATO: FAIL (%d errori)" % len(errors))
        return 1
    print("RISULTATO: PASS - .nds strutturalmente valido (%d byte)" % size)
    return 0


if __name__ == "__main__":
    sys.exit(main())

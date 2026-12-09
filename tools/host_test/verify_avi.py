#!/usr/bin/env python3
"""Verifica strutturale di un AVI MJPEG prodotto da avi_writer.c.

Controlla: intestazione RIFF/AVI, header 'avih' (numero frame), chunk
'00dc' nella LIST 'movi' (ogni frame inizia con SOI JPEG FFD8, termina
con EOI FFD9 e contiene SOF0 256x192), coerenza con l'indice 'idx1'.
Uso: python3 verify_avi.py <file.avi>
Esce 0 se tutte le verifiche passano, 1 altrimenti. Solo stdlib.
"""
import struct
import sys


def u32le(data, off):
    return struct.unpack_from("<I", data, off)[0]


def main():
    if len(sys.argv) != 2:
        print("uso: verify_avi.py <file.avi>")
        return 1
    data = open(sys.argv[1], "rb").read()
    errors = []

    def check(cond, msg):
        print(("OK   " if cond else "FAIL ") + msg)
        if not cond:
            errors.append(msg)

    check(len(data) > 12, "file non vuoto (%d byte)" % len(data))
    check(data[0:4] == b"RIFF", "chunk RIFF presente")
    check(data[8:12] == b"AVI ", "form type AVI")
    riff_size = u32le(data, 4)
    check(riff_size == len(data) - 8, "dimensione RIFF coerente (size=%d, file=%d)" % (riff_size, len(data)))

    # avih
    pos = data.find(b"avih")
    check(pos > 0, "chunk avih presente")
    total_frames = None
    if pos > 0:
        avih_size = u32le(data, pos + 4)
        check(avih_size == 56, "avih size == 56 (trovato %d)" % avih_size)
        total_frames = u32le(data, pos + 8 + 16)
        width = u32le(data, pos + 8 + 32)
        height = u32le(data, pos + 8 + 36)
        check(width == 256 and height == 192, "avih dimensioni 256x192 (trovate %dx%d)" % (width, height))

    # strh: fps atteso 1500/1000 per il file di test (3 frame / 2 s)
    pos = data.find(b"strh")
    if pos > 0:
        scale = u32le(data, pos + 8 + 20)
        rate = u32le(data, pos + 8 + 24)
        length = u32le(data, pos + 8 + 32)
        check(total_frames is not None and length == total_frames, "strh length == avih total frames (%d)" % length)
        print("INFO strh scale=%d rate=%d (fps=%.3f)" % (scale, rate, (rate / scale) if scale else -1))

    # LIST movi: raccogli chunk 00dc
    movi_pos = data.find(b"movi")
    check(movi_pos > 0, "LIST movi presente")
    frames = []
    idx_count = None
    if movi_pos > 0:
        off = movi_pos + 4
        while off + 8 <= len(data):
            fourcc = data[off:off + 4]
            size = u32le(data, off + 4)
            if fourcc == b"idx1":
                idx_count = size // 16
                break
            if fourcc == b"00dc":
                frames.append(data[off + 8:off + 8 + size])
            off += 8 + size + (size & 1)
    check(len(frames) > 0, "trovati %d frame 00dc" % len(frames))
    check(total_frames == len(frames), "avih total (%s) == frame 00dc (%d)" % (total_frames, len(frames)))
    check(idx_count == len(frames), "idx1 voci (%s) == frame (%d)" % (idx_count, len(frames)))

    for i, jpg in enumerate(frames):
        check(len(jpg) >= 4 and jpg[0:2] == b"\xff\xd8", "frame %d: SOI JPEG" % i)
        check(len(jpg) >= 2 and jpg[-2:] == b"\xff\xd9", "frame %d: EOI JPEG (len=%d)" % (i, len(jpg)))
        sof = jpg.find(b"\xff\xc0")
        dims_ok = False
        if sof > 0 and sof + 9 <= len(jpg):
            h = struct.unpack_from(">H", jpg, sof + 5)[0]
            w = struct.unpack_from(">H", jpg, sof + 7)[0]
            dims_ok = (w == 256 and h == 192)
            check(dims_ok, "frame %d: SOF0 %dx%d" % (i, w, h))
        if not dims_ok:
            check(False, "frame %d: SOF0 non trovato" % i)

    # Frame diversi tra loro (il rettangolo si muove): hash distinti
    hashes = set(hash(f) for f in frames)
    check(len(hashes) == len(frames), "frame tutti diversi (%d distinti su %d)" % (len(hashes), len(frames)))

    if errors:
        print("RISULTATO: FAIL (%d errori)" % len(errors))
        return 1
    print("RISULTATO: PASS - AVI MJPEG valido, %d frame" % len(frames))
    return 0


if __name__ == "__main__":
    sys.exit(main())

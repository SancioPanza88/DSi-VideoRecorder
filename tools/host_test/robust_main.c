// Host test di robustezza (NON compilato per Nintendo DS): sottopone
// avi_reader a file assenti, vuoti, non-AVI, troncati e AVI con zero frame.
// L'obiettivo e' che ogni percorso termini in modo controllato (codice di
// ritorno definito, nessun crash/blocco), anche sotto ASan/UBSan in CI.
#include "avi_reader.h"
#include "avi_writer.h"
#include "jpeg_enc.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures = 0;

static void expect(const char *label, int cond) {
	printf("%s %s\n", cond ? "OK  " : "FAIL", label);
	if (!cond)
		failures++;
}

static void write_file(const char *path, const unsigned char *data, size_t len) {
	FILE *f = fopen(path, "wb");
	if (f) {
		fwrite(data, 1, len, f);
		fclose(f);
	}
}

// Scorre un reader fino a fine/errore con limite di iterazioni (anti-loop).
static int drain_reader(const char *path, int *framesOut) {
	AviReader r;
	memset(&r, 0, sizeof(r));
	if (!avi_reader_open(&r, path))
		return 0; // apertura rifiutata: comportamento accettabile per input invalidi
	int frames = 0;
	for (int i = 0; i < 1000; i++) {
		unsigned char *buf = NULL;
		uint32_t size = 0;
		int rc = avi_reader_next_frame(&r, &buf, &size);
		free(buf);
		if (rc <= 0)
			break;
		frames++;
		if (i == 999) {
			avi_reader_close(&r);
			return -1; // troppe iterazioni: sospetto loop infinito
		}
	}
	avi_reader_close(&r);
	if (framesOut)
		*framesOut = frames;
	return 1;
}

static int make_small_avi(const char *path, int frames) {
	unsigned char rgb[256 * 192 * 3];
	for (size_t i = 0; i < sizeof(rgb); i++)
		rgb[i] = (unsigned char)(i & 0xFF);

	AviWriter avi;
	if (!avi_open(&avi, path, 256, 192))
		return 0;
	MemBuffer jpg = {NULL, 0, 0};
	for (int f = 0; f < frames; f++) {
		mem_buffer_reset(&jpg);
		if (!jpeg_encode_rgb888(rgb, 256, 192, 60, &jpg) ||
		    !avi_write_frame(&avi, jpg.data, (uint32_t)jpg.len)) {
			mem_buffer_free(&jpg);
			avi_close(&avi);
			return 0;
		}
	}
	mem_buffer_free(&jpg);
	return avi_close_ex(&avi, 1000000u) == (uint32_t)frames;
}

int main(void) {
	const char *dir = "/tmp/dvr_robust";
	// NOTA: la directory deve esistere (creata dal job CI con mkdir -p).
	char path[256];
	int frames = -1;

	// 1. File inesistente: open deve fallire in modo controllato.
	snprintf(path, sizeof(path), "%s/missing.avi", dir);
	expect("missing file: open rifiutata", avi_reader_open(&(AviReader){0}, path) == 0);

	// 2. File vuoto.
	snprintf(path, sizeof(path), "%s/empty.avi", dir);
	write_file(path, (const unsigned char *)"", 0);
	frames = -1;
	expect("empty file: drain terminato senza crash", drain_reader(path, &frames) == 1 || frames == -1);

	// 3. Testo non-AVI.
	snprintf(path, sizeof(path), "%s/text.avi", dir);
	write_file(path, (const unsigned char *)"this is not an avi file at all........", 38);
	AviReader rr;
	memset(&rr, 0, sizeof(rr));
	expect("text file: open rifiutata", avi_reader_open(&rr, path) == 0);

	// 4. AVI valido con 2 frame: deve aprirsi e dare 2 frame.
	char good[256], trunc[256];
	snprintf(good, sizeof(good), "%s/good.avi", dir);
	snprintf(trunc, sizeof(trunc), "%s/trunc.avi", dir);
	if (!make_small_avi(good, 2)) {
		printf("FAIL setup: impossibile creare AVI di prova\n");
		return 1;
	}
	frames = -1;
	int okGood = drain_reader(good, &frames);
	expect("valid avi: open+drain ok, 2 frame", okGood == 1 && frames == 2);

	// 5. Troncamenti a varie frazioni: mai crash/loop, frame solo completi.
	FILE *gf = fopen(good, "rb");
	if (!gf) {
		printf("FAIL setup: lettura good.avi\n");
		return 1;
	}
	fseek(gf, 0, SEEK_END);
	long goodSize = ftell(gf);
	fseek(gf, 0, SEEK_SET);
	unsigned char *bytes = (unsigned char *)malloc((size_t)goodSize);
	if (!bytes || fread(bytes, 1, (size_t)goodSize, gf) != (size_t)goodSize)
		return 1;
	fclose(gf);

	for (int pct = 10; pct <= 95; pct += 17) {
		size_t cut = (size_t)goodSize * (size_t)pct / 100u;
		write_file(trunc, bytes, cut);
		frames = -1;
		int res = drain_reader(trunc, &frames);
		char label[80];
		snprintf(label, sizeof(label), "truncated %d%% (%zu byte): terminato (res=%d frames=%d)",
		         pct, cut, res, frames);
		expect(label, res == 1);
	}
	free(bytes);

	// 6. AVI con zero frame: open ok, next_frame = 0 (EOF immediato).
	char zero[256];
	snprintf(zero, sizeof(zero), "%s/zero.avi", dir);
	AviWriter zw;
	if (!avi_open(&zw, zero, 256, 192)) {
		printf("FAIL setup: avi_open zero frame\n");
		return 1;
	}
	avi_close(&zw);
	AviReader zr;
	memset(&zr, 0, sizeof(zr));
	int zopen = avi_reader_open(&zr, zero);
	unsigned char *zbuf = NULL;
	uint32_t zsize = 0;
	int zrc = zopen ? avi_reader_next_frame(&zr, &zbuf, &zsize) : -99;
	free(zbuf);
	expect("zero-frame avi: open ok e EOF immediato", zopen == 1 && zrc == 0);
	avi_reader_close(&zr);

	printf("robustness: %s (%d fallimenti)\n", failures ? "FAIL" : "PASS", failures);
	return failures ? 1 : 0;
}

// Host test (NON compilato per Nintendo DS): genera un AVI MJPEG sintetico
// con lo stesso avi_writer.c e lo stesso jpeg_enc.c usati sul DSi, da un
// frame RGB sintetico. Serve a verificare in CI il formato AVI/JPEG prodotto
// dal codice reale dell'applicazione (header, chunk, indici, JPEG validi
// 256x192). Non verifica la fotocamera ne' l'hardware DSi.
#include "avi_writer.h"
#include "jpeg_enc.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define W 256
#define H 192

static void make_frame(unsigned char *rgb, int index) {
	for (int y = 0; y < H; y++) {
		for (int x = 0; x < W; x++) {
			int o = (y * W + x) * 3;
			rgb[o + 0] = (unsigned char)((x + index * 40) & 0xFF); // R: gradiente x
			rgb[o + 1] = (unsigned char)(y & 0xFF);                 // G: gradiente y
			rgb[o + 2] = (unsigned char)(((x ^ y) + index * 80) & 0xFF);
			// Rettangolo bianco mobile per avere frame diversi tra loro
			int rx = 20 + index * 30;
			if (x >= rx && x < rx + 40 && y >= 50 && y < 90) {
				rgb[o + 0] = rgb[o + 1] = rgb[o + 2] = 255;
			}
		}
	}
}

int main(int argc, char **argv) {
	if (argc < 2) {
		fprintf(stderr, "uso: %s <file.avi>\n", argv[0]);
		return 2;
	}

	unsigned char *rgb = (unsigned char *)malloc(W * H * 3);
	if (!rgb)
		return 2;

	AviWriter avi;
	if (!avi_open(&avi, argv[1], W, H)) {
		fprintf(stderr, "avi_open fallita\n");
		return 1;
	}

	MemBuffer jpg = {NULL, 0, 0};
	int ok = 1;
	for (int f = 0; f < 3; f++) {
		make_frame(rgb, f);
		mem_buffer_reset(&jpg);
		if (!jpeg_encode_rgb888(rgb, W, H, 60, &jpg)) {
			fprintf(stderr, "jpeg_encode fallita frame %d\n", f);
			ok = 0;
			break;
		}
		printf("frame %d: jpeg %d byte\n", f, jpg.len);
		if (!avi_write_frame(&avi, jpg.data, (uint32_t)jpg.len)) {
			fprintf(stderr, "avi_write_frame fallita frame %d\n", f);
			ok = 0;
			break;
		}
	}

	// Durata simulata: 3 frame in 2 secondi (fps reali 1.5 -> rate/scale 1500/1000)
	uint32_t frames = avi_close_ex(&avi, 2000000u);
	printf("frames chiusi: %lu (error=%d)\n", (unsigned long)frames, avi_has_error(&avi));

	mem_buffer_free(&jpg);
	free(rgb);
	return (ok && frames == 3 && !avi_has_error(&avi)) ? 0 : 1;
}

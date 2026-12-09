// Host test playback (NON compilato per Nintendo DS): apre l'AVI generato
// da tools/host_test/main.c con lo stesso avi_reader.c dell'applicazione,
// decodifica ogni frame MJPEG con lo stesso jpeg_dec.c/TJpgDec usati sul
// DSi e verifica dimensioni 256x192 e contenuto atteso (rettangolo bianco
// mobile e gradiente del frame sintetico). Non verifica l'hardware DSi.
#include "avi_reader.h"
#include "jpeg_dec.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define W 256
#define H 192

typedef struct {
	uint16_t *pixels; // frame RGB565 completo width*height
	int width;
	int height;
	int covered; // pixel coperti dalle callback MCU (deve essere W*H a fine frame)
	int error;
} CollectCtx;

static int collect_cb(void *vctx, const uint16_t *rgb565rect, int x0, int y0, int w, int h) {
	CollectCtx *ctx = (CollectCtx *)vctx;
	if (x0 < 0 || y0 < 0 || x0 + w > ctx->width || y0 + h > ctx->height) {
		ctx->error = 1;
		return 0;
	}
	for (int row = 0; row < h; row++) {
		memcpy(ctx->pixels + (y0 + row) * ctx->width + x0, rgb565rect + row * w,
		       (size_t)w * sizeof(uint16_t));
		ctx->covered += w;
	}
	return 1;
}

static void rgb565_to_888(uint16_t c, int *r, int *g, int *b) {
	*r = (int)(((c >> 11) & 31u) << 3);
	*g = (int)(((c >> 5) & 63u) << 2);
	*b = (int)((c & 31u) << 3);
}

int main(int argc, char **argv) {
	if (argc < 2) {
		fprintf(stderr, "uso: %s <file.avi>\n", argv[0]);
		return 2;
	}

	AviReader reader;
	if (!avi_reader_open(&reader, argv[1])) {
		fprintf(stderr, "avi_reader_open fallita\n");
		return 1;
	}
	printf("header: %dx%d scale=%u rate=%u delay=%u vblank\n", reader.width, reader.height,
	       reader.scale, reader.rate, avi_reader_frame_delay_vblanks(&reader));

	CollectCtx ctx;
	memset(&ctx, 0, sizeof(ctx));
	ctx.width = W;
	ctx.height = H;
	ctx.pixels = (uint16_t *)malloc(W * H * sizeof(uint16_t));
	if (!ctx.pixels)
		return 2;

	int ok = 1;
	int frameIndex = 0;
	for (;;) {
		unsigned char *jpeg = NULL;
		uint32_t jpegSize = 0;
		int rc = avi_reader_next_frame(&reader, &jpeg, &jpegSize);
		if (rc == 0)
			break;
		if (rc < 0) {
			fprintf(stderr, "errore lettura frame %d\n", frameIndex);
			ok = 0;
			break;
		}

		memset(ctx.pixels, 0, W * H * sizeof(uint16_t));
		ctx.covered = 0;
		ctx.error = 0;
		int dw = 0, dh = 0;
		int decOk = jpeg_decode_rgb565(jpeg, jpegSize, collect_cb, &ctx, &dw, &dh);
		free(jpeg);

		printf("frame %d: jpeg=%u byte decode=%s dims=%dx%d covered=%d/%d\n", frameIndex,
		       jpegSize, decOk ? "OK" : "FAIL", dw, dh, ctx.covered, W * H);
		if (!decOk || ctx.error || dw != W || dh != H || ctx.covered != W * H) {
			ok = 0;
			break;
		}

		// Verifica contenuto: rettangolo bianco atteso x in [20+f*30, +40), y in [50,90)
		int rx = 20 + frameIndex * 30;
		int cx = rx + 20, cy = 70;
		int r, g, b;
		rgb565_to_888(ctx.pixels[cy * W + cx], &r, &g, &b);
		if (!(r > 200 && g > 200 && b > 200)) {
			fprintf(stderr, "frame %d: pixel rettangolo atteso bianco, trovato %d,%d,%d\n",
			        frameIndex, r, g, b);
			ok = 0;
			break;
		}
		// Esterno al rettangolo: gradiente (R cresce con x): a x=fully left R basso
		rgb565_to_888(ctx.pixels[10 * W + 5], &r, &g, &b);
		if (r > 100) {
			fprintf(stderr, "frame %d: pixel gradiente inatteso %d,%d,%d\n", frameIndex, r, g, b);
			ok = 0;
			break;
		}

		// Griglia di punti lontani dai bordi del rettangolo: il valore
		// decodificato deve restare entro ±30 dal pattern sintetico atteso
		// (stessa formula di make_frame in tools/host_test/main.c).
		static const int samples[][2] = {{5, 10}, {200, 10}, {5, 170}, {200, 170}, {128, 150}, {250, 100}};
		for (size_t si = 0; si < sizeof(samples) / sizeof(samples[0]); si++) {
			int sx = samples[si][0], sy = samples[si][1];
			int er = (sx + frameIndex * 40) & 0xFF;
			int eg = sy & 0xFF;
			int eb = (((sx ^ sy) + frameIndex * 80) & 0xFF);
			int dr, dg, db;
			rgb565_to_888(ctx.pixels[sy * W + sx], &dr, &dg, &db);
			if (abs(dr - er) > 30 || abs(dg - eg) > 30 || abs(db - eb) > 30) {
				fprintf(stderr,
				        "frame %d: campione (%d,%d) atteso ~( %d,%d,%d ) letto ( %d,%d,%d )\n",
				        frameIndex, sx, sy, er, eg, eb, dr, dg, db);
				ok = 0;
				break;
			}
		}
		if (!ok)
			break;

		frameIndex++;
	}

	avi_reader_close(&reader);
	free(ctx.pixels);
	printf("frame decodificati: %d -> %s\n", frameIndex, (ok && frameIndex == 3) ? "PASS" : "FAIL");
	return (ok && frameIndex == 3) ? 0 : 1;
}

// Writer AVI/MJPEG portabile (nessuna dipendenza da libnds): scrive in
// little-endian esplicito, quindi produce lo stesso file su ARM9 e su host.
// Compilato anche da tools/host_test per la verifica del formato in CI.
#include "avi_writer.h"

#include <stdlib.h>
#include <string.h>

static int wr_bytes(AviWriter *w, const void *data, size_t len) {
	if (w->file == NULL || len == 0)
		return len == 0;
	if (fwrite(data, 1, len, w->file) != len) {
		w->error = 1;
		return 0;
	}
	return 1;
}

static int wr_u32(AviWriter *w, uint32_t v) {
	unsigned char b[4];
	b[0] = (unsigned char)(v & 0xFF);
	b[1] = (unsigned char)((v >> 8) & 0xFF);
	b[2] = (unsigned char)((v >> 16) & 0xFF);
	b[3] = (unsigned char)((v >> 24) & 0xFF);
	return wr_bytes(w, b, 4);
}

static int wr_u16(AviWriter *w, uint16_t v) {
	unsigned char b[2];
	b[0] = (unsigned char)(v & 0xFF);
	b[1] = (unsigned char)((v >> 8) & 0xFF);
	return wr_bytes(w, b, 2);
}

static int wr_fourcc(AviWriter *w, const char fourcc[4]) { return wr_bytes(w, fourcc, 4); }

static int patch_u32(AviWriter *w, long pos, uint32_t v) {
	if (pos < 0 || w->file == NULL)
		return 0;
	if (fseek(w->file, pos, SEEK_SET) != 0) {
		w->error = 1;
		return 0;
	}
	return wr_u32(w, v);
}

int avi_open(AviWriter *w, const char *path, int width, int height) {
	memset(w, 0, sizeof(*w));
	w->riffSizePos = w->avihTotalFramesPos = w->avihMicroSecPos = -1;
	w->strhLengthPos = w->strhScalePos = w->strhRatePos = -1;
	w->moviSizePos = w->moviFourCcPos = -1;

	w->file = fopen(path, "wb");
	if (w->file == NULL)
		return 0;
	w->width = width;
	w->height = height;

	// ---- RIFF ----
	wr_fourcc(w, "RIFF");
	w->riffSizePos = ftell(w->file);
	wr_u32(w, 0); // dimensione totale: patch a chiusura
	wr_fourcc(w, "AVI ");

	// ---- LIST hdrl (dimensione nota: 4 + avih(64) + strl(124) = 192) ----
	wr_fourcc(w, "LIST");
	wr_u32(w, 192);
	wr_fourcc(w, "hdrl");

	// avih (56 byte di dati)
	wr_fourcc(w, "avih");
	wr_u32(w, 56);
	long avihData = ftell(w->file);
	w->avihMicroSecPos = avihData + 0;
	w->avihTotalFramesPos = avihData + 16;
	wr_u32(w, 33333);          // dwMicroSecPerFrame (patchato)
	wr_u32(w, 0);              // dwMaxBytesPerSec
	wr_u32(w, 0);              // dwPaddingGranularity
	wr_u32(w, 0x10);           // dwFlags = AVIF_HASINDEX
	wr_u32(w, 0);              // dwTotalFrames (patchato)
	wr_u32(w, 0);              // dwInitialFrames
	wr_u32(w, 1);              // dwStreams
	wr_u32(w, 0);              // dwSuggestedBufferSize
	wr_u32(w, (uint32_t)width);
	wr_u32(w, (uint32_t)height);
	wr_u32(w, 0); wr_u32(w, 0); wr_u32(w, 0); wr_u32(w, 0); // reserved

	// LIST strl (dimensione: 4 + strh(64) + strf(48) = 116)
	wr_fourcc(w, "LIST");
	wr_u32(w, 116);
	wr_fourcc(w, "strl");

	// strh (56 byte di dati)
	wr_fourcc(w, "strh");
	wr_u32(w, 56);
	long strhData = ftell(w->file);
	w->strhScalePos = strhData + 20;
	w->strhRatePos = strhData + 24;
	w->strhLengthPos = strhData + 32;
	wr_fourcc(w, "vids");
	wr_fourcc(w, "MJPG");
	wr_u32(w, 0);              // dwFlags
	wr_u16(w, 0);              // wPriority
	wr_u16(w, 0);              // wLanguage
	wr_u32(w, 0);              // dwInitialFrames
	wr_u32(w, 1);              // dwScale (patchato)
	wr_u32(w, 30);             // dwRate (patchato)
	wr_u32(w, 0);              // dwStart
	wr_u32(w, 0);              // dwLength (patchato)
	wr_u32(w, 0);              // dwSuggestedBufferSize
	wr_u32(w, 0xFFFFFFFFu);    // dwQuality = -1 (default)
	wr_u32(w, 0);              // dwSampleSize
	wr_u16(w, 0);              // rcFrame.left
	wr_u16(w, 0);              // rcFrame.top
	wr_u16(w, (uint16_t)width);
	wr_u16(w, (uint16_t)height);

	// strf: BITMAPINFOHEADER (40 byte)
	wr_fourcc(w, "strf");
	wr_u32(w, 40);
	wr_u32(w, 40);             // biSize
	wr_u32(w, (uint32_t)width);
	wr_u32(w, (uint32_t)height);
	wr_u16(w, 1);              // biPlanes
	wr_u16(w, 24);             // biBitCount
	wr_fourcc(w, "MJPG");     // biCompression (dentro MJPEG)
	wr_u32(w, 0);              // biSizeImage
	wr_u32(w, 0);              // biXPelsPerMeter
	wr_u32(w, 0);              // biYPelsPerMeter
	wr_u32(w, 0);              // biClrUsed
	wr_u32(w, 0);              // biClrImportant

	// ---- LIST movi (dimensione patchata a chiusura) ----
	wr_fourcc(w, "LIST");
	w->moviSizePos = ftell(w->file);
	wr_u32(w, 0);
	w->moviFourCcPos = ftell(w->file);
	wr_fourcc(w, "movi");

	if (w->error) {
		fclose(w->file);
		w->file = NULL;
		return 0;
	}
	return 1;
}

int avi_write_frame(AviWriter *w, const void *jpegData, uint32_t jpegSize) {
	if (w == NULL || w->file == NULL || w->error || jpegData == NULL || jpegSize == 0)
		return 0;

	if (w->frames >= w->indexCap) {
		uint32_t newCap = w->indexCap ? w->indexCap * 2 : 256;
		AviIndexEntry *tmp = (AviIndexEntry *)realloc(w->index, newCap * sizeof(AviIndexEntry));
		if (tmp == NULL) {
			w->error = 1;
			return 0;
		}
		w->index = tmp;
		w->indexCap = newCap;
	}

	long chunkPos = ftell(w->file);
	if (chunkPos < 0) {
		w->error = 1;
		return 0;
	}
	w->index[w->frames].chunkOffset = (uint32_t)(chunkPos - w->moviFourCcPos);
	w->index[w->frames].chunkSize = jpegSize;

	wr_fourcc(w, "00dc");
	wr_u32(w, jpegSize);
	wr_bytes(w, jpegData, jpegSize);
	if (jpegSize & 1) {
		unsigned char pad = 0;
		wr_bytes(w, &pad, 1); // pad a dimensione pari (escluso dalla size)
	}
	if (w->error)
		return 0;

	w->frames++;
	return 1;
}

uint32_t avi_close_ex(AviWriter *w, uint32_t elapsedUs) {
	if (w == NULL || w->file == NULL)
		return 0;

	uint32_t frames = w->frames;

	// fps dai dati reali della registrazione
	uint32_t scale = 1, rate = 30, micros = 33333;
	if (elapsedUs > 0 && frames > 0) {
		unsigned long long fpsX1000 =
		    (unsigned long long)frames * 1000000000ULL / (unsigned long long)elapsedUs;
		if (fpsX1000 == 0)
			fpsX1000 = 1;
		scale = 1000;
		rate = (uint32_t)fpsX1000;
		micros = elapsedUs / frames;
		if (micros == 0)
			micros = 1;
	}

	// Dimensione LIST movi = dal FourCC 'movi' a fine dati video.
	long endPos = ftell(w->file);
	if (endPos > w->moviFourCcPos)
		patch_u32(w, w->moviSizePos, (uint32_t)(endPos - w->moviFourCcPos));

	// idx1
	if (fseek(w->file, endPos, SEEK_SET) == 0) {
		wr_fourcc(w, "idx1");
		wr_u32(w, frames * 16u);
		for (uint32_t i = 0; i < frames; i++) {
			wr_fourcc(w, "00dc");
			wr_u32(w, 0x10); // AVIIF_KEYFRAME
			wr_u32(w, w->index ? w->index[i].chunkOffset : 0);
			wr_u32(w, w->index ? w->index[i].chunkSize : 0);
		}
	}

	// Patch header (il seek sposta la posizione: irrilevante a chiusura)
	patch_u32(w, w->avihMicroSecPos, micros);
	patch_u32(w, w->avihTotalFramesPos, frames);
	patch_u32(w, w->strhScalePos, scale);
	patch_u32(w, w->strhRatePos, rate);
	patch_u32(w, w->strhLengthPos, frames);

	long finalSize = 0;
	if (fseek(w->file, 0, SEEK_END) == 0) {
		finalSize = ftell(w->file);
		if (finalSize > 8)
			patch_u32(w, w->riffSizePos, (uint32_t)(finalSize - 8));
	}

	fclose(w->file);
	w->file = NULL;
	free(w->index);
	w->index = NULL;
	w->indexCap = 0;
	return frames;
}

uint32_t avi_close(AviWriter *w) { return avi_close_ex(w, 0); }

uint32_t avi_frame_count(const AviWriter *w) { return w ? w->frames : 0; }

int avi_has_error(const AviWriter *w) { return w ? w->error : 1; }

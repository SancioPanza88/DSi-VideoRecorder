// Lettore AVI sequenziale portabile (vedi include/avi_reader.h).
// Legge header e chunk in little-endian esplicito, come avi_writer.c.
#include "avi_reader.h"

#include <stdlib.h>
#include <string.h>

static uint32_t le32(const unsigned char *p) {
	return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static int read_exact(AviReader *r, void *buf, size_t len) {
	return len == 0 || fread(buf, 1, len, r->file) == len;
}

// Legge un header chunk (FourCC + dimensione). 1 = ok, 0 = EOF/errore.
static int read_chunk_header(AviReader *r, char fourcc[5], uint32_t *size) {
	unsigned char hdr[8];
	if (fread(hdr, 1, 8, r->file) != 8)
		return 0;
	memcpy(fourcc, hdr, 4);
	fourcc[4] = '\0';
	*size = le32(hdr + 4);
	return 1;
}

static int skip_bytes(AviReader *r, long count) {
	if (count < 0)
		return 0;
	return fseek(r->file, count, SEEK_CUR) == 0;
}

// Salta il payload (gia' non letto) di un chunk da 'size' byte, incluso eventuale pad.
static int skip_chunk(AviReader *r, uint32_t size) {
	return skip_bytes(r, (long)size + (long)(size & 1u));
}

int avi_reader_open(AviReader *r, const char *path) {
	memset(r, 0, sizeof(*r));
	r->file = fopen(path, "rb");
	if (r->file == NULL)
		return 0;

	char fourcc[5];
	uint32_t size = 0;

	if (!read_chunk_header(r, fourcc, &size) || memcmp(fourcc, "RIFF", 4) != 0) {
		avi_reader_close(r);
		return 0;
	}
	char formType[5];
	if (!read_exact(r, formType, 4) || memcmp(formType, "AVI ", 4) != 0) {
		avi_reader_close(r);
		return 0;
	}

	// Scansione sequenziale (layout AVI standard): scendiamo nelle LIST
	// 'hdrl'/'strl' raccogliendo strh/strf; ci fermiamo alla LIST 'movi'.
	for (int i = 0; i < 128; i++) {
		if (!read_chunk_header(r, fourcc, &size)) {
			avi_reader_close(r);
			return 0;
		}

		if (memcmp(fourcc, "LIST", 4) == 0) {
			char subtype[5];
			if (!read_exact(r, subtype, 4)) {
				avi_reader_close(r);
				return 0;
			}
			if (memcmp(subtype, "movi", 4) == 0)
				return 1; // posizionati sul primo chunk dati
			// 'hdrl'/'strl'/altro: continua a leggere i chunk contenuti
			continue;
		} else if (memcmp(fourcc, "strh", 4) == 0) {
			unsigned char data[56];
			uint32_t toRead = size < 56 ? size : 56;
			if (!read_exact(r, data, toRead)) {
				avi_reader_close(r);
				return 0;
			}
			if (size >= 32) {
				r->scale = le32(data + 20);
				r->rate = le32(data + 24);
			}
			if (!skip_bytes(r, (long)(size - toRead) + (long)(size & 1u))) {
				avi_reader_close(r);
				return 0;
			}
		} else if (memcmp(fourcc, "strf", 4) == 0) {
			unsigned char data[40];
			uint32_t toRead = size < 40 ? size : 40;
			if (!read_exact(r, data, toRead)) {
				avi_reader_close(r);
				return 0;
			}
			if (size >= 12) {
				r->width = (int)le32(data + 4);
				int h = (int)le32(data + 8);
				r->height = h < 0 ? -h : h;
			}
			if (!skip_bytes(r, (long)(size - toRead) + (long)(size & 1u))) {
				avi_reader_close(r);
				return 0;
			}
		} else {
			if (!skip_chunk(r, size)) {
				avi_reader_close(r);
				return 0;
			}
		}
	}

	avi_reader_close(r);
	return 0;
}

int avi_reader_next_frame(AviReader *r, unsigned char **outData, uint32_t *outSize) {
	if (r == NULL || r->file == NULL || outData == NULL || outSize == NULL)
		return -1;
	*outData = NULL;
	*outSize = 0;
	if (r->ended)
		return 0;

	for (int guard = 0; guard < 100000; guard++) {
		char fourcc[5];
		uint32_t size = 0;
		if (!read_chunk_header(r, fourcc, &size)) {
			r->ended = 1;
			return 0; // EOF pulito tra un chunk e l'altro
		}

		if (memcmp(fourcc, "00dc", 4) == 0) {
			if (size == 0 || size > 64u * 1024u * 1024u) {
				r->ended = 1;
				return -1;
			}
			unsigned char *buf = (unsigned char *)malloc(size);
			if (buf == NULL) {
				r->ended = 1;
				return -1;
			}
			if (!read_exact(r, buf, size)) {
				free(buf);
				r->ended = 1;
				return -1;
			}
			if (size & 1u) {
				unsigned char pad;
				if (!read_exact(r, &pad, 1)) {
					free(buf);
					r->ended = 1;
					return -1;
				}
			}
			*outData = buf;
			*outSize = size;
			return 1;
		}

		if (memcmp(fourcc, "idx1", 4) == 0) {
			r->ended = 1;
			return 0;
		}

		// Qualsiasi altro chunk (incluse LIST annidate): salta il payload.
		if (!skip_chunk(r, size)) {
			r->ended = 1;
			return -1;
		}
	}

	r->ended = 1;
	return -1;
}

uint32_t avi_reader_frame_delay_vblanks(const AviReader *r) {
	if (r == NULL || r->scale == 0 || r->rate == 0)
		return 2;
	// fps = rate/scale; delay = 60 / fps = 60*scale/rate
	uint32_t delay = (60u * r->scale) / r->rate;
	if (delay < 2)
		delay = 2;
	if (delay > 60)
		delay = 60;
	return delay;
}

void avi_reader_close(AviReader *r) {
	if (r == NULL)
		return;
	if (r->file != NULL) {
		fclose(r->file);
		r->file = NULL;
	}
}

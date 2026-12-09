// Encoder JPEG baseline da RGB888 a memoria, usando stb_image_write
// (Sean Barrett, pubblico dominio / licenza MIT duale: vedi l'header di
// include/stb_image_write.h). L'output viene raccolto in un MemBuffer,
// cosi' il chiamante puo' inserirlo in un chunk AVI '00dc' (MJPEG).
#include "jpeg_enc.h"

#include <stdlib.h>
#include <string.h>

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

static void mem_append(void *context, void *data, int size) {
	MemBuffer *buf = (MemBuffer *)context;
	if (data == NULL || size <= 0)
		return;
	if (buf->len + size > buf->cap) {
		int newCap = buf->cap ? buf->cap : 16384;
		while (newCap < buf->len + size)
			newCap *= 2;
		unsigned char *tmp = (unsigned char *)realloc(buf->data, (size_t)newCap);
		if (tmp == NULL)
			return; // errore di allocazione: output troncato, verificato dal chiamante
		buf->data = tmp;
		buf->cap = newCap;
	}
	memcpy(buf->data + buf->len, data, (size_t)size);
	buf->len += size;
}

int jpeg_encode_rgb888(const unsigned char *rgb, int width, int height, int quality, MemBuffer *out) {
	if (rgb == NULL || out == NULL || width <= 0 || height <= 0)
		return 0;
	if (quality < 1)
		quality = 1;
	if (quality > 100)
		quality = 100;
	int before = out->len;
	// Firma stb v1.19: stbi_write_jpg_to_func(func, context, x, y, comp, data, quality)
	int ok = stbi_write_jpg_to_func(mem_append, out, width, height, 3, rgb, quality);
	return (ok != 0 && out->len > before) ? 1 : 0;
}

void mem_buffer_reset(MemBuffer *buf) {
	if (buf)
		buf->len = 0;
}

void mem_buffer_free(MemBuffer *buf) {
	if (buf == NULL)
		return;
	free(buf->data);
	buf->data = NULL;
	buf->len = buf->cap = 0;
}

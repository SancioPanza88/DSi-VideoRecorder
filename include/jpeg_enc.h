#ifndef DVR_JPEG_ENC_H
#define DVR_JPEG_ENC_H

#ifdef __cplusplus
extern "C" {
#endif

// Buffer dinamico in memoria che riceve l'output dell'encoder JPEG.
typedef struct {
	unsigned char *data;
	int len;
	int cap;
} MemBuffer;

// Codifica un'immagine RGB888 (3 byte/pixel, righe packed senza padding)
// in JPEG baseline tramite stb_image_write (pubblico dominio, Sean Barrett),
// raccogliendo l'output in memoria (append al buffer 'out', che va azzerato
// con mem_buffer_reset/free dall'utilizzatore).
// quality: 1..100 (stb). Ritorna 1 se la codifica riesce, 0 altrimenti.
int jpeg_encode_rgb888(const unsigned char *rgb, int width, int height, int quality, MemBuffer *out);

void mem_buffer_reset(MemBuffer *buf);
void mem_buffer_free(MemBuffer *buf);

#ifdef __cplusplus
}
#endif

#endif // DVR_JPEG_ENC_H

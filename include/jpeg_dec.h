#ifndef DVR_JPEG_DEC_H
#define DVR_JPEG_DEC_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Decoder JPEG baseline verso RGB565 basato su TJpgDec R0.03 (ChaN,
// uso libero senza restrizioni — vedi THIRD_PARTY_NOTICES.md).
// Portabile (plain C99): compilato sia per Nintendo DSi sia per l'host-test.

// Callback invocata per ogni rettangolo di pixel decodificato.
// rgb565rect contiene (h righe) x (w pixel RGB565) in ordine riga.
// Ritorna 1 per continuare, 0 per interrompere la decodifica.
typedef int (*JpegDecCallback)(void *ctx, const uint16_t *rgb565rect, int x0, int y0, int w, int h);

// Decodifica un JPEG completo in memoria. Le dimensioni immagine vengono
// scritte in *outWidth/*outHeight (se non NULL).
// Ritorna 1 se la decodifica e' completata, 0 in caso di errore/formato.
int jpeg_decode_rgb565(const unsigned char *jpeg, uint32_t jpegSize, JpegDecCallback cb, void *ctx,
                       int *outWidth, int *outHeight);

#ifdef __cplusplus
}
#endif

#endif // DVR_JPEG_DEC_H

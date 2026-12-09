#ifndef DVR_AVI_READER_H
#define DVR_AVI_READER_H

#include <stdint.h>
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

// Lettore AVI sequenziale minimale e portabile (stesso stile di avi_writer):
// scorre i chunk del file alla ricerca della LIST 'movi' e restituisce i
// frame '00dc' (JPEG MJPEG completi in memoria, uno alla volta).
// Non dipende da libnds: riusato anche dall'host-test in CI.

typedef struct {
	FILE *file;
	int width;
	int height;
	uint32_t scale; // dwScale di strh (0 = sconosciuto)
	uint32_t rate;  // dwRate di strh
	int ended;
} AviReader;

// Apre il file e arriva all'inizio dei dati della LIST 'movi'.
// Ritorna 1 se il file e' un AVI con flusso video, 0 altrimenti.
int avi_reader_open(AviReader *r, const char *path);

// Legge il prossimo frame '00dc'. In caso di successo alloca *outData
// (da liberare con free()) e imposta *outSize; ritorna 1.
// Ritorna 0 a fine file (EOF/idx1), -1 in caso di errore di lettura/formato.
int avi_reader_next_frame(AviReader *r, unsigned char **outData, uint32_t *outSize);

// Intervallo consigliato tra frame in VBlank (60 Hz): da scale/rate di strh,
// limitato tra 2 e 60. Se fps sconosciuti ritorna 2.
uint32_t avi_reader_frame_delay_vblanks(const AviReader *r);

void avi_reader_close(AviReader *r);

#ifdef __cplusplus
}
#endif

#endif // DVR_AVI_READER_H

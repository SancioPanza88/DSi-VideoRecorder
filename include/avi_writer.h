#ifndef DVR_AVI_WRITER_H
#define DVR_AVI_WRITER_H

#include <stdint.h>
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

// Writer AVI (RIFF) minimale e portabile: contenitore AVI con un flusso
// video MJPEG (ogni frame e' un'immagine JPEG JFIF autonoma, chunk '00dc').
// Non dipende da libnds: puo' essere compilato e testato anche su host
// (vedi tools/host_test), per verificare il formato in CI.
//
// Struttura del file prodotto:
//   RIFF 'AVI '
//     LIST 'hdrl'
//       'avih'  main header (56 byte)
//       LIST 'strl'
//         'strh' stream header (56 byte, rate/scale/length patchati a chiusura)
//         'strf' BITMAPINFOHEADER (40 byte, compressione 'MJPG')
//     LIST 'movi'
//       ('00dc' + JPEG + eventuale pad a byte pari) * N
//     'idx1'  indice dei chunk (offset relativi all'inizio della LIST 'movi')
//
// A chiusura vengono patchati dimensione RIFF, 'avih' (frame totali,
// microsecondi per frame) e 'strh' (fps = frames/elapsed, lunghezza).

typedef struct {
	uint32_t chunkOffset; // relativa alla LIST 'movi' (posizione del FourCC 'movi')
	uint32_t chunkSize;   // dimensione del chunk '00dc' (senza header/pad)
} AviIndexEntry;

typedef struct AviWriter {
	FILE *file;
	int width;
	int height;
	uint32_t frames;
	AviIndexEntry *index;
	uint32_t indexCap;
	int error;
	// Offset (da inizio file) dei campi da patchare a chiusura; -1 = assente.
	long riffSizePos;
	long avihTotalFramesPos;
	long avihMicroSecPos;
	long strhLengthPos;
	long strhScalePos;
	long strhRatePos;
	long moviSizePos;   // campo dimensione della LIST 'movi'
	long moviFourCcPos; // posizione del FourCC 'movi' nella LIST
} AviWriter;

// Apre path in scrittura binaria e scrive gli header AVI con segnaposto.
// Ritorna 1 in caso di successo, 0 in caso di errore.
int avi_open(AviWriter *w, const char *path, int width, int height);

// Scrive un frame MJPEG gia' codificato (JPEG JFIF completo, SOI..EOI).
// Ritorna 1 se scritto, 0 in caso di errore (il writer va chiuso comunque
// con avi_close_ex per finalizzare i frame gia' presenti, se error==0 prima).
int avi_write_frame(AviWriter *w, const void *jpegData, uint32_t jpegSize);

// Chiude il file: scrive idx1 e patcha gli header.
// elapsedUs = durata registrata in microsecondi (per fps header); se 0 o
// sconosciuta viene usato 30 fps. Ritorna il numero di frame scritti.
uint32_t avi_close_ex(AviWriter *w, uint32_t elapsedUs);

// Come avi_close_ex ma senza tempo disponibile (30 fps di default).
uint32_t avi_close(AviWriter *w);

uint32_t avi_frame_count(const AviWriter *w);
int avi_has_error(const AviWriter *w);

#ifdef __cplusplus
}
#endif

#endif // DVR_AVI_WRITER_H

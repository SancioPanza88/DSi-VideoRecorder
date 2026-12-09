#ifndef DVR_GALLERY_H
#define DVR_GALLERY_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define DVR_VIDEO_DIR "/DSiVR"
#define GALLERY_MAX_ENTRIES 64

typedef struct {
	char name[64];          // solo nome file, es. "VID_0001.AVI"
	char path[96];          // percorso completo, es. "/DSiVR/VID_0001.AVI"
	unsigned long long size; // byte
} GalleryEntry;

// Elenca i file *.AVI presenti in DVR_VIDEO_DIR, ordinati per nome
// (i nomi VID_%04d.AVI sono quindi anche cronologici).
// Ritorna il numero di voci scritte in 'out' (0 se la cartella non esiste
// o non ci sono video). out puo' contenere al massimo 'max' voci.
int gallery_scan(GalleryEntry *out, int max);

// Elimina il file indicato. Ritorna 1 se eliminato, 0 altrimenti.
int gallery_delete(const GalleryEntry *entry);

// Spazio libero/totale sulla SD montata (statvfs su libfat).
// Ritorna 1 se i valori sono disponibili nei due puntatori (in MB interi).
int sd_space_mb(unsigned long long *freeMb, unsigned long long *totalMb);

// Crea la cartella dei video se manca. Ritorna 1 se esiste/creata.
int video_dir_ensure(void);

// Prossimo nome libero VID_%04d.AVI nella cartella video.
// Scrive il percorso completo in outPath (dimensione outSize). Ritorna 1 se ok.
int video_next_path(char *outPath, size_t outSize);

#ifdef __cplusplus
}
#endif

#endif // DVR_GALLERY_H

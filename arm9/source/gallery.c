// Galleria video su SD e informazioni spazio disco.
// Usa solo API standard di libfat/newlib (opendir/readdir/stat/unlink/statvfs):
// nessun accesso diretto al driver blocchi.
#include "gallery.h"

#include <dirent.h>
#include <fat.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <unistd.h>

static int has_avi_extension(const char *name) {
	size_t len = strlen(name);
	if (len < 4)
		return 0;
	const char *e = name + len - 4; // ".AVI"
	return e[0] == '.' &&
	       (e[1] == 'a' || e[1] == 'A') &&
	       (e[2] == 'v' || e[2] == 'V') &&
	       (e[3] == 'i' || e[3] == 'I');
}

static int entry_cmp(const void *a, const void *b) {
	return strcmp(((const GalleryEntry *)a)->name, ((const GalleryEntry *)b)->name);
}

int gallery_scan(GalleryEntry *out, int max) {
	if (out == NULL || max <= 0)
		return 0;

	DIR *dir = opendir(DVR_VIDEO_DIR);
	if (dir == NULL)
		return 0;

	int count = 0;
	struct dirent *ent;
	while ((ent = readdir(dir)) != NULL) {
		if (!has_avi_extension(ent->d_name))
			continue;
		if (count >= max)
			break;

		GalleryEntry *e = &out[count];
		memset(e, 0, sizeof(*e));
		snprintf(e->name, sizeof(e->name), "%s", ent->d_name);
		snprintf(e->path, sizeof(e->path), "%s/%s", DVR_VIDEO_DIR, e->name);

		struct stat st;
		if (stat(e->path, &st) == 0 && !S_ISDIR(st.st_mode))
			e->size = (unsigned long long)st.st_size;
		count++;
	}
	closedir(dir);

	qsort(out, (size_t)count, sizeof(GalleryEntry), entry_cmp);
	return count;
}

int gallery_delete(const GalleryEntry *entry) {
	if (entry == NULL || entry->path[0] == '\0')
		return 0;
	return remove(entry->path) == 0;
}

int sd_space_mb(unsigned long long *freeMb, unsigned long long *totalMb) {
	struct statvfs vfs;
	memset(&vfs, 0, sizeof(vfs));

	// fatInitDefault monta la SD come root "/"; ripiego su "sd:/".
	if (statvfs("/", &vfs) != 0 && statvfs("sd:/", &vfs) != 0)
		return 0;

	unsigned long long frsize = (unsigned long long)vfs.f_frsize;
	if (frsize == 0)
		frsize = (unsigned long long)vfs.f_bsize;
	if (frsize == 0)
		return 0;

	if (freeMb)
		*freeMb = (unsigned long long)vfs.f_bavail * frsize / (1024ULL * 1024ULL);
	if (totalMb)
		*totalMb = (unsigned long long)vfs.f_blocks * frsize / (1024ULL * 1024ULL);
	return 1;
}

int video_dir_ensure(void) {
	struct stat st;
	if (stat(DVR_VIDEO_DIR, &st) == 0)
		return S_ISDIR(st.st_mode);
	return mkdir(DVR_VIDEO_DIR, 0777) == 0;
}

int video_next_path(char *outPath, size_t outSize) {
	if (outPath == NULL || outSize == 0)
		return 0;

	int highest = -1;
	DIR *dir = opendir(DVR_VIDEO_DIR);
	if (dir != NULL) {
		struct dirent *ent;
		while ((ent = readdir(dir)) != NULL) {
			if (strncmp(ent->d_name, "VID_", 4) == 0 && has_avi_extension(ent->d_name)) {
				int val = atoi(ent->d_name + 4);
				if (val > highest)
					highest = val;
			}
		}
		closedir(dir);
	}

	int n = highest + 1;
	if (n > 9999)
		n = 0; // ricomincia da capo (i file esistenti verrebbero sovrascritti solo se stesso nome)
	// Se il nome esiste gia' (dir non leggibile/vuota ma file presente), avanza.
	for (int guard = 0; guard < 10000; guard++) {
		snprintf(outPath, outSize, "%s/VID_%04d.AVI", DVR_VIDEO_DIR, n);
		struct stat st;
		if (stat(outPath, &st) != 0)
			return 1;
		n++;
		if (n > 9999)
			n = 0;
	}
	return 0;
}

// DSi VideoRecorder — applicazione homebrew per Nintendo DSi.
//
// Schermo superiore (main): anteprima fotocamera 256x192 (bitmap BG3,
// trasferimento NDMA camera-mode) con overlay testuale BG0 (REC, timer,
// contatore frame, fotocamera, qualita', spazio SD).
// Schermo inferiore (sub): console testuale libnds con stato/comandi e
// pulsanti touch a sprite (asset Kenney CC0, vedi ASSETS.md).
//
// Registrazione: i frame RGB555 della preview vengono copiati in RAM,
// convertiti in RGB888, codificati in JPEG (stb_image_write) e scritti
// come chunk MJPEG in un file AVI su SD (/DSiVR/VID_%04d.AVI).
// La cadenza reale dei frame registrati dipende dalla velocita' di
// codifica JPEG della CPU ARM9: viene sempre indicato il numero di
// frame e la durata effettiva, e l'header AVI riporta gli fps reali.
//
// Riferimenti hardware verificati:
// - GBATEK "DSi Cameras" (problemkaputt.de): registri 0x04004200..,
//   NDMA camera-mode, formati RGB555/YUV422, risoluzioni 256x192/640x480.
// - DSiBrew "Cameras": sensori Aptina MT9V113, 640x480, I2C su ARM7.
// - devkitPro/libnds: NESSUNA API fotocamera esposta (header assente).
// - Riferimento pubblico funzionante: Epicpkmn11/dsi-camera (Unlicense).
#include "avi_reader.h"
#include "avi_writer.h"
#include "camera.h"
#include "gallery.h"
#include "jpeg_dec.h"
#include "jpeg_enc.h"
#include "tjpgd.h"
#include "ui_buttons.h"
#include "version.h"

#include <calico/nds/pxi.h>
#include <fat.h>
#include <nds.h>
#include <nds/system.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef enum { APPMODE_CAMERA, APPMODE_GALLERY, APPMODE_PLAYBACK } AppMode;

// Qualita' JPEG (parametro stb_image_write 1..100) selezionabili dall'utente.
static const int kQualityValues[3] = {35, 60, 85};
static const char *kQualityNames[3] = {"BASSA", "MEDIA", "ALTA"};

static PrintConsole s_topConsoleObj;
static PrintConsole *s_topConsole;
static PrintConsole *s_bottomConsole;

static volatile u32 s_vblanks = 0;
static void vblankCounter(void) { s_vblanks++; }

static AppMode s_mode = APPMODE_CAMERA;
static int s_qualityIndex = 1;
static Camera s_camera = CAM_OUTER;
static int s_fatOk = 0;
static unsigned long long s_sdFreeMb = 0;
static unsigned long long s_sdTotalMb = 0;
static int s_sdKnown = 0;

static u16 *s_previewVram = NULL;
static u16 *s_frame555 = NULL;       // copia RAM del frame preview (256x192 RGB555)
static unsigned char *s_frameRgb = NULL; // 256x192 RGB888 per l'encoder JPEG
static MemBuffer s_jpegBuf = {NULL, 0, 0};

static AviWriter s_avi;
static int s_recording = 0;
static int s_transferForRecording = 0;
static u32 s_recStartVblank = 0;
static char s_recPath[96] = "";

static GalleryEntry s_gallery[GALLERY_MAX_ENTRIES];
static int s_galleryCount = 0;
static int s_gallerySelected = 0;
static int s_galleryScroll = 0;
static int s_confirmDelete = 0;

static char s_msg[64] = "";
static u32 s_msgUntilVblank = 0;

// Stato playback MJPEG dalla galleria (decoder TJpgDec via jpeg_dec.c).
static AviReader s_player;
static int s_playerActive = 0;
static int s_playerPaused = 0;
static u32 s_playerNextVblank = 0;
static u32 s_playerFrameDelay = 2;
static u32 s_playerFramesShown = 0;
static char s_playerName[64] = "";

static void start_playback(void);
static void stop_playback(void);

#define GALLERY_LIST_FIRST_ROW 5
#define GALLERY_VISIBLE_ROWS 12

static void set_message(const char *text) {
	strncpy(s_msg, text, sizeof(s_msg) - 1);
	s_msg[sizeof(s_msg) - 1] = '\0';
	s_msgUntilVblank = s_vblanks + 60 * 4;
}

static const char *message_active(void) {
	return (s_vblanks < s_msgUntilVblank && s_msg[0] != '\0') ? s_msg : NULL;
}

static void refresh_sd_space(void) {
	unsigned long long freeMb = 0, totalMb = 0;
	if (sd_space_mb(&freeMb, &totalMb)) {
		s_sdFreeMb = freeMb;
		s_sdTotalMb = totalMb;
		s_sdKnown = 1;
	} else {
		s_sdKnown = 0;
	}
}

static u32 elapsed_us(u32 startVblank) {
	u32 diff = s_vblanks - startVblank;
	return (u32)(((unsigned long long)diff * 1000000ULL) / 60ULL);
}

static void format_hms(char *out, size_t outSize, u32 vblankDiff) {
	u32 seconds = vblankDiff / 60;
	u32 h = seconds / 3600;
	u32 m = (seconds % 3600) / 60;
	u32 s = seconds % 60;
	snprintf(out, outSize, "%02lu:%02lu:%02lu", (unsigned long)h, (unsigned long)m,
	         (unsigned long)s);
}

// ---------- Overlay schermo superiore (una riga, sovrascrittura con \x1b[1;1H) ----------
static void update_top_overlay(void) {
	char line[40];
	char camName[8];
	snprintf(camName, sizeof(camName), "%s", s_camera == CAM_INNER ? "INT" : "OUT");

	if (s_recording) {
		char tc[16];
		format_hms(tc, sizeof(tc), s_vblanks - s_recStartVblank);
		int blinkOn = ((s_vblanks / 30) % 2) == 0;
		snprintf(line, sizeof(line), "%s %s F%lu %s Q%d", blinkOn ? "[REC]" : "     ", tc,
		         (unsigned long)avi_frame_count(&s_avi), camName, kQualityValues[s_qualityIndex]);
	} else if (s_mode == APPMODE_PLAYBACK) {
		snprintf(line, sizeof(line), "%s PLAY F%lu", s_playerPaused ? "||" : ">", 
		         (unsigned long)s_playerFramesShown);
	} else if (s_mode == APPMODE_GALLERY) {
		snprintf(line, sizeof(line), "GALLERIA %d FILE %s Q%d", s_galleryCount, camName,
		         kQualityValues[s_qualityIndex]);
	} else {
		snprintf(line, sizeof(line), "DSiVR %s Q%d %s", camName, kQualityValues[s_qualityIndex],
		         s_sdKnown ? "SD OK" : "SD --");
	}

	// Porta la riga a esattamente 32 caratteri (una riga console completa).
	size_t len = strlen(line);
	if (len > 32)
		line[32] = '\0';
	else
		memset(line + len, ' ', 32 - len);

	consoleSelect(s_topConsole);
	printf("\x1b[1;1H%s", line);
	consoleSelect(s_bottomConsole);
}

// ---------- Schermo inferiore:testo ----------
static void redraw_bottom(void) {
	if (s_mode == APPMODE_PLAYBACK) {
		consoleSelect(s_bottomConsole);
		consoleClear();
		printf("=== PLAYBACK MJPEG ===\n");
		printf("File: %s\n", s_playerName);
		printf("Frame mostrati: %lu\n", (unsigned long)s_playerFramesShown);
		printf("Stato: %s\n", s_playerPaused ? "in pausa" : "in riproduzione");
		printf("\nPLAY/PAUSA o A: pausa/riprendi\n");
		printf("BACK o B: torna alla galleria\n");
		const char *pmsg = message_active();
		if (pmsg)
			printf("\n%s\n", pmsg);
		return;
	}
	consoleSelect(s_bottomConsole);
	consoleClear();

	if (s_mode == APPMODE_CAMERA) {
		printf("DSi VideoRecorder %s\n", APP_VERSION);
		printf("Fotocamera: %s\n", s_camera == CAM_INNER ? "INTERNA" : "ESTERNA");
		printf("Qualita': %s (JPEG %d)\n", kQualityNames[s_qualityIndex],
		       kQualityValues[s_qualityIndex]);
		if (s_sdKnown)
			printf("SD libera: %llu MB su %llu MB\n", s_sdFreeMb, s_sdTotalMb);
		else
			printf("SD: non disponibile\n");

		if (s_recording) {
			char tc[16];
			format_hms(tc, sizeof(tc), s_vblanks - s_recStartVblank);
			printf("\nREGISTRAZIONE in corso\n");
			printf("Frame: %lu  Tempo: %s\n", (unsigned long)avi_frame_count(&s_avi), tc);
			printf("File: %s\n", s_recPath);
			printf("\nSTOP (tasto B) per terminare e salvare.\n");
		} else {
			printf("\nPronto. REC (tasto A) per registrare.\n");
			printf("Registra in AVI MJPEG 256x192 su SD.\n");
		}
		printf("\nY: cambia fotocamera  X: qualita'\n");
		printf("L / GALLERY: galleria   START: esci\n");
	} else {
		printf("=== GALLERIA VIDEO ===\n");
		printf("Cartella %s - file: %d\n", DVR_VIDEO_DIR, s_galleryCount);
		if (s_sdKnown)
			printf("SD libera: %llu MB\n", s_sdFreeMb);
		if (s_confirmDelete && s_galleryCount > 0)
			printf("Elimina '%s'? Premi ancora TRASH/X.\n", s_gallery[s_gallerySelected].name);
		else
			printf("Su/Giu: seleziona  X: elimina  B: indietro\n");
		printf("\n");

		if (s_galleryCount == 0) {
			printf("(nessun video registrato)\n");
			printf("Torna alla videocamera e premi REC.\n");
		} else {
			// Mantieni la selezione visibile.
			if (s_gallerySelected < s_galleryScroll)
				s_galleryScroll = s_gallerySelected;
			if (s_gallerySelected >= s_galleryScroll + GALLERY_VISIBLE_ROWS)
				s_galleryScroll = s_gallerySelected - GALLERY_VISIBLE_ROWS + 1;

			for (int i = 0; i < GALLERY_VISIBLE_ROWS; i++) {
				int idx = s_galleryScroll + i;
				if (idx >= s_galleryCount)
					break;
				const char *mark = (idx == s_gallerySelected) ? ">" : " ";
				unsigned long long kb = s_gallery[idx].size / 1024ULL;
				printf("%s %-16s %5llu KB\n", mark, s_gallery[idx].name, kb);
			}
			printf("\nA/PLAY: informazioni sul file selezionato.\n");
		}
	}

	const char *msg = message_active();
	if (msg)
		printf("\n%s\n", msg);
}

// ---------- Registrazione ----------
static void apply_button_visibility(void) {
	if (s_mode == APPMODE_CAMERA) {
		ui_buttons_set_visible(UI_BTN_REC, 1);
		ui_buttons_set_visible(UI_BTN_STOP, s_recording);
		ui_buttons_set_visible(UI_BTN_CAM, 1);
		ui_buttons_set_visible(UI_BTN_PLAY, 0);
		ui_buttons_set_visible(UI_BTN_GALLERY, 1);
		ui_buttons_set_visible(UI_BTN_GEAR, 1);
		ui_buttons_set_visible(UI_BTN_TRASH, 0);
		ui_buttons_set_visible(UI_BTN_BACK, 0);
	} else if (s_mode == APPMODE_PLAYBACK) {
		ui_buttons_set_visible(UI_BTN_REC, 0);
		ui_buttons_set_visible(UI_BTN_STOP, 0);
		ui_buttons_set_visible(UI_BTN_CAM, 0);
		ui_buttons_set_visible(UI_BTN_PLAY, 1);
		ui_buttons_set_visible(UI_BTN_GALLERY, 1);
		ui_buttons_set_visible(UI_BTN_GEAR, 0);
		ui_buttons_set_visible(UI_BTN_TRASH, 0);
		ui_buttons_set_visible(UI_BTN_BACK, 1);
	} else {
		ui_buttons_set_visible(UI_BTN_REC, 0);
		ui_buttons_set_visible(UI_BTN_STOP, 0);
		ui_buttons_set_visible(UI_BTN_CAM, 0);
		ui_buttons_set_visible(UI_BTN_PLAY, 1);
		ui_buttons_set_visible(UI_BTN_GALLERY, 1);
		ui_buttons_set_visible(UI_BTN_GEAR, 0);
		ui_buttons_set_visible(UI_BTN_TRASH, 1);
		ui_buttons_set_visible(UI_BTN_BACK, 1);
	}
}

static int start_recording(void) {
	if (!s_fatOk) {
		set_message("SD non inizializzata: impossibile registrare.");
		return 0;
	}
	refresh_sd_space();
	if (s_sdKnown && s_sdFreeMb < 16) {
		set_message("Spazio SD insufficiente per registrare.");
		return 0;
	}
	if (!video_dir_ensure() || !video_next_path(s_recPath, sizeof(s_recPath))) {
		set_message("Impossibile creare il file video.");
		return 0;
	}
	if (!avi_open(&s_avi, s_recPath, CAM_PREVIEW_WIDTH, CAM_PREVIEW_HEIGHT)) {
		set_message("Errore apertura file sulla SD.");
		return 0;
	}
	s_recStartVblank = s_vblanks;
	s_recording = 1;
	s_transferForRecording = 0;
	set_message("Registrazione avviata.");
	apply_button_visibility();
	return 1;
}

static void stop_recording(void) {
	if (!s_recording)
		return;
	uint32_t us = elapsed_us(s_recStartVblank);
	uint32_t frames = avi_close_ex(&s_avi, us);
	int wasError = avi_has_error(&s_avi);
	s_recording = 0;
	s_transferForRecording = 0;

	char buf[64];
	if (wasError)
		snprintf(buf, sizeof(buf), "Attenzione: errore di scrittura SD (F%lu).",
		         (unsigned long)frames);
	else
		snprintf(buf, sizeof(buf), "Salvato: %s (F%lu)", s_recPath, (unsigned long)frames);
	set_message(buf);

	refresh_sd_space();
	apply_button_visibility();
	redraw_bottom();
}

// Copia il frame appena trasferito in VRAM, lo converte e lo scrive nell'AVI.
static void encode_current_frame(void) {
	memcpy(s_frame555, s_previewVram, CAM_PREVIEW_WIDTH * CAM_PREVIEW_HEIGHT * sizeof(u16));

	for (int i = 0; i < CAM_PREVIEW_WIDTH * CAM_PREVIEW_HEIGHT; i++) {
		u16 c = s_frame555[i];
		u32 r5 = c & 31u;
		u32 g5 = (c >> 5) & 31u;
		u32 b5 = (c >> 10) & 31u;
		s_frameRgb[i * 3 + 0] = (unsigned char)((r5 << 3) | (r5 >> 2));
		s_frameRgb[i * 3 + 1] = (unsigned char)((g5 << 3) | (g5 >> 2));
		s_frameRgb[i * 3 + 2] = (unsigned char)((b5 << 3) | (b5 >> 2));
	}

	mem_buffer_reset(&s_jpegBuf);
	if (!jpeg_encode_rgb888(s_frameRgb, CAM_PREVIEW_WIDTH, CAM_PREVIEW_HEIGHT,
	                        kQualityValues[s_qualityIndex], &s_jpegBuf) ||
	    !avi_write_frame(&s_avi, s_jpegBuf.data, (uint32_t)s_jpegBuf.len)) {
		set_message("Errore di codifica/scrittura: stop.");
		stop_recording();
	}
}

// ---------- Azioni ----------
static void swap_camera(void) {
	if (s_recording)
		stop_recording();

	while (cameraTransferActive())
		swiWaitForVBlank();
	cameraTransferStop();

	Camera old = s_camera;
	cameraDeactivate(old);
	s_camera = (s_camera == CAM_INNER) ? CAM_OUTER : CAM_INNER;
	if (!cameraActivate(s_camera)) {
		set_message("Cambio fotocamera non riuscito.");
		cameraActivate(old);
		s_camera = old;
	} else {
		char buf[48];
		snprintf(buf, sizeof(buf), "Fotocamera %s attiva.", s_camera == CAM_INNER ? "interna" : "esterna");
		set_message(buf);
	}
}

static void cycle_quality(void) {
	s_qualityIndex = (s_qualityIndex + 1) % 3;
	char buf[48];
	snprintf(buf, sizeof(buf), "Qualita': %s (JPEG %d)", kQualityNames[s_qualityIndex],
	         kQualityValues[s_qualityIndex]);
	set_message(buf);
	redraw_bottom();
}

static void refresh_gallery(void) {
	s_galleryCount = gallery_scan(s_gallery, GALLERY_MAX_ENTRIES);
	if (s_gallerySelected >= s_galleryCount)
		s_gallerySelected = s_galleryCount > 0 ? s_galleryCount - 1 : 0;
	if (s_gallerySelected < 0)
		s_gallerySelected = 0;
	s_confirmDelete = 0;
}

static void enter_gallery(void) {
	if (s_recording)
		stop_recording();
	if (s_playerActive)
		stop_playback();
	s_mode = APPMODE_GALLERY;
	refresh_gallery();
	refresh_sd_space();
	apply_button_visibility();
	redraw_bottom();
}

static void exit_gallery(void) {
	s_mode = APPMODE_CAMERA;
	apply_button_visibility();
	redraw_bottom();
}

static void gallery_move_selection(int delta) {
	if (s_galleryCount == 0)
		return;
	int next = s_gallerySelected + delta;
	if (next < 0)
		next = 0;
	if (next >= s_galleryCount)
		next = s_galleryCount - 1;
	if (next != s_gallerySelected) {
		s_gallerySelected = next;
		s_confirmDelete = 0;
		redraw_bottom();
	}
}

static void gallery_delete_selected(void) {
	if (s_galleryCount == 0)
		return;
	if (!s_confirmDelete) {
		s_confirmDelete = 1;
		redraw_bottom();
		return;
	}
	GalleryEntry victim = s_gallery[s_gallerySelected]; // copia: scan sovrascrive l'array
	if (gallery_delete(&victim)) {
		char buf[64];
		snprintf(buf, sizeof(buf), "Eliminato: %s", victim.name);
		set_message(buf);
	} else {
		set_message("Errore durante l'eliminazione.");
	}
	refresh_gallery();
	redraw_bottom();
}

// ---------- Playback MJPEG su DSi (TJpgDec via jpeg_dec.c) ----------
// Converte ogni rettangolo RGB565 decodificato in RGB555 DS (bit15 = 1,
// opaco nel bitmap BG16) scrivendolo nella bitmap di preview in VRAM.
typedef struct {
	u16 *vram;
} PlaybackCtx;

static PlaybackCtx s_playCtx;

static int playback_row_cb(void *vctx, const uint16_t *rgb565rect, int x0, int y0, int w, int h) {
	PlaybackCtx *ctx = (PlaybackCtx *)vctx;
	if (x0 < 0 || y0 < 0 || x0 + w > CAM_PREVIEW_WIDTH || y0 + h > CAM_PREVIEW_HEIGHT)
		return 0;
	for (int row = 0; row < h; row++) {
		u16 *dst = ctx->vram + (y0 + row) * CAM_PREVIEW_WIDTH + x0;
		const uint16_t *src = rgb565rect + row * w;
		for (int i = 0; i < w; i++) {
			uint32_t v = src[i];
			uint32_t r5 = (v >> 11) & 31u;
			uint32_t g5 = ((v >> 5) & 63u) >> 1; // 565 -> 555
			uint32_t b5 = v & 31u;
			dst[i] = (u16)(0x8000u | r5 | (g5 << 5) | (b5 << 10));
		}
	}
	return 1;
}

static void start_playback(void) {
	if (s_galleryCount == 0) {
		set_message("Nessun video da riprodurre.");
		redraw_bottom();
		return;
	}
	GalleryEntry *e = &s_gallery[s_gallerySelected];

	cameraTransferStop(); // il NDMA camera non deve scrivere sulla bitmap
	if (!avi_reader_open(&s_player, e->path)) {
		set_message("Impossibile aprire il file AVI.");
		redraw_bottom();
		return;
	}

	s_playCtx.vram = s_previewVram;
	s_playerActive = 1;
	s_playerPaused = 0;
	s_playerFramesShown = 0;
	s_playerFrameDelay = avi_reader_frame_delay_vblanks(&s_player);
	s_playerNextVblank = s_vblanks;
	strncpy(s_playerName, e->name, sizeof(s_playerName) - 1);
	s_playerName[sizeof(s_playerName) - 1] = '\0';

	s_mode = APPMODE_PLAYBACK;
	ui_buttons_set_play_pause(1); // in riproduzione: mostra l'icona pausa
	apply_button_visibility();
	redraw_bottom();
	update_top_overlay();
}

static void stop_playback(void) {
	if (s_playerActive) {
		avi_reader_close(&s_player);
		s_playerActive = 0;
		s_playerPaused = 0;
	}
	s_mode = APPMODE_GALLERY;
	ui_buttons_set_play_pause(0); // in galleria: icona play
	apply_button_visibility();
	redraw_bottom();
}

static void toggle_play_pause(void) {
	s_playerPaused = !s_playerPaused;
	ui_buttons_set_play_pause(s_playerPaused ? 0 : 1);
	if (!s_playerPaused)
		s_playerNextVblank = s_vblanks;
	redraw_bottom();
	update_top_overlay();
}

// Avanza il playback se e' il momento di mostrare un nuovo frame.
static void playback_step(void) {
	if (!s_playerActive || s_playerPaused)
		return;
	if (s_vblanks < s_playerNextVblank)
		return;

	unsigned char *jpeg = NULL;
	uint32_t jpegSize = 0;
	int rc = avi_reader_next_frame(&s_player, &jpeg, &jpegSize);
	if (rc == 0) {
		set_message("Fine del video.");
		stop_playback();
		return;
	}
	if (rc < 0) {
		set_message("Errore di lettura del video.");
		stop_playback();
		return;
	}

	int dw = 0, dh = 0;
	int ok = jpeg_decode_rgb565(jpeg, jpegSize, playback_row_cb, &s_playCtx, &dw, &dh);
	free(jpeg);
	if (!ok) {
		set_message("Errore di decodifica del frame.");
		stop_playback();
		return;
	}

	s_playerFramesShown++;
	s_playerNextVblank = s_vblanks + s_playerFrameDelay;
}

static void handle_button(int slot) {
	if (s_mode == APPMODE_CAMERA) {
		switch (slot) {
			case UI_BTN_REC:
				if (!s_recording)
					start_recording();
				break;
			case UI_BTN_STOP:
				if (s_recording)
					stop_recording();
				break;
			case UI_BTN_CAM:
				swap_camera();
				break;
			case UI_BTN_GALLERY:
				enter_gallery();
				return; // enter_gallery ridisegna gia'
			case UI_BTN_GEAR:
				cycle_quality();
				return; // cycle_quality ridisegna gia'
			default:
				return;
		}
		redraw_bottom();
	} else if (s_mode == APPMODE_PLAYBACK) {
		switch (slot) {
			case UI_BTN_PLAY:
				toggle_play_pause();
				break;
			case UI_BTN_GALLERY:
			case UI_BTN_BACK:
				stop_playback();
				break;
			default:
				break;
		}
	} else {
		switch (slot) {
			case UI_BTN_PLAY:
				start_playback();
				break;
			case UI_BTN_GALLERY:
			case UI_BTN_BACK:
				exit_gallery();
				break;
			case UI_BTN_TRASH:
				gallery_delete_selected();
				break;
			default:
				break;
		}
	}
}

int main(void) {
	// Console inferiore (sub) come primo output disponibile.
	s_bottomConsole = consoleDemoInit();
	consoleSelect(s_bottomConsole);

	if (!isDSiMode()) {
		printf("Errore: questa applicazione richiede una\n");
		printf("Nintendo DSi (fotocamere interne assenti).\n");
		printf("Su Nintendo DS/DS Lite la fotocamera non esiste.\n");
		while (1)
			swiWaitForVBlank();
	}

	// Contatore VBlank per timer/durate (aggiornato in interrupt).
	irqSet(IRQ_VBLANK, vblankCounter);
	irqEnable(IRQ_VBLANK);

	// Grafica: principale MODE_5 (bitmap preview) + testo overlay BG0;
	// sub resta MODE_0 della console; sprite sub su VRAM_D.
	vramSetBankA(VRAM_A_MAIN_BG);
	vramSetBankB(VRAM_B_MAIN_BG);
	vramSetBankD(VRAM_D_SUB_SPRITE);
	videoSetMode(MODE_5_2D);

	int bg3Preview = bgInit(3, BgType_Bmp16, BgSize_B16_256x256, 1, 0);
	s_previewVram = bgGetGfxPtr(bg3Preview);

	s_topConsole = consoleInit(&s_topConsoleObj, 0, BgType_Text4bpp, BgSize_T_256x256, 30, 0, true,
	                           true);
	consoleSelect(s_bottomConsole);

	ui_buttons_init();
	apply_button_visibility();

	// Buffer di lavoro.
	s_frame555 = (u16 *)malloc(CAM_PREVIEW_WIDTH * CAM_PREVIEW_HEIGHT * sizeof(u16));
	s_frameRgb =
	    (unsigned char *)malloc(CAM_PREVIEW_WIDTH * CAM_PREVIEW_HEIGHT * 3);
	if (s_frame555 == NULL || s_frameRgb == NULL) {
		printf("Errore: memoria insufficiente (buffer frame).\n");
		while (1)
			swiWaitForVBlank();
	}

	// SD (scheda nel lettore DSi via libfat).
	s_fatOk = fatInitDefault() ? 1 : 0;
	if (s_fatOk) {
		video_dir_ensure();
		refresh_sd_space();
	}

	// Fotocamere: init lato ARM9 + sequenza I2C lato ARM7 via PXI.
	// NOTA: richiede .nds avviato in modalita' DSi (srl/header DSi generato
	// da ndstool con le impostazioni di default devkitPro); su DS Lite
	// isDSiMode() e' gia' falso e qui non si arriva.
	pxiWaitRemote(PxiChannel_User0);
	int camOk = cameraInit() ? 1 : 0;
	if (camOk)
		cameraActivate(s_camera);

	redraw_bottom();
	if (!s_fatOk)
		set_message("SD non rilevata: anteprima attiva, registrazione bloccata.");
	else if (!camOk)
		set_message("Init fotocamera non confermato: verifica su DSi reale.");
	redraw_bottom();

	u32 lastOverlayVblank = 0;
	u32 lastSecondRedraw = 0;
	u32 lastSdCheckVblank = 0;
	touchPosition touch;

	while (1) {
		scanKeys();
		u32 down = keysDown();

		// --- tasti fisici ---
		if (down & KEY_START) {
			if (s_recording)
				stop_recording();
			if (s_playerActive)
				stop_playback();
			cameraTransferStop();
			if (cameraActive() != CAM_NONE)
				cameraDeactivate(cameraActive());
			return 0;
		}

		if (s_mode == APPMODE_CAMERA) {
			if (down & KEY_A) {
				if (!s_recording)
					start_recording();
				redraw_bottom();
			} else if (down & KEY_B) {
				if (s_recording)
					stop_recording();
				redraw_bottom();
			} else if (down & KEY_Y) {
				swap_camera();
				redraw_bottom();
			} else if (down & KEY_X) {
				cycle_quality();
			} else if (down & KEY_L) {
				enter_gallery();
			}
		} else if (s_mode == APPMODE_PLAYBACK) {
			if (down & KEY_A || down & KEY_X)
				toggle_play_pause();
			else if (down & KEY_B)
				stop_playback();
		} else {
			if (down & KEY_UP)
				gallery_move_selection(-1);
			else if (down & KEY_DOWN)
				gallery_move_selection(1);
			else if (down & KEY_A)
				start_playback();
			else if (down & KEY_X)
				gallery_delete_selected();
			else if (down & KEY_B || down & KEY_L)
				exit_gallery();
		}

		// --- touchscreen ---
		if (down & KEY_TOUCH) {
			touchRead(&touch);
			int slot = ui_button_at(touch.px, touch.py);
			if (slot >= 0) {
				handle_button(slot);
			} else if (s_mode == APPMODE_GALLERY && touch.py < UI_BUTTON_Y) {
				int row = touch.py / 8;
				int idx = s_galleryScroll + (row - GALLERY_LIST_FIRST_ROW);
				if (idx >= 0 && idx < s_galleryCount && idx != s_gallerySelected) {
					s_gallerySelected = idx;
					s_confirmDelete = 0;
					redraw_bottom();
				}
			}
		}

		// --- trasferimento camera (anteprima continua) ---
		// In playback la bitmap superiore e' pilotata dal decoder: niente NDMA camera.
		if (s_mode == APPMODE_PLAYBACK) {
			playback_step();
		} else if (!cameraTransferActive()) {
			if (s_recording && s_transferForRecording) {
				// Il frame in VRAM e' completo: codificalo prima di
				// avviare il trasferimento successivo.
				encode_current_frame();
				s_transferForRecording = s_recording; // stop_recording azzera s_recording
				if (!s_recording) {
					// encoding ha fermato la registrazione: ridisegna dopo
				}
			}
			if (camOk || cameraActive() != CAM_NONE) {
				cameraTransferStart(s_previewVram, CAMRES_PREVIEW);
				if (s_recording)
					s_transferForRecording = 1;
			}
		}

		// --- aggiornamenti periodici interfaccia ---
		if (s_vblanks - lastOverlayVblank >= 15) {
			lastOverlayVblank = s_vblanks;
			update_top_overlay();
		}
		if (s_recording && s_vblanks - lastSecondRedraw >= 60) {
			lastSecondRedraw = s_vblanks;
			redraw_bottom();
			update_top_overlay();
		}
		if (s_recording && s_vblanks - lastSdCheckVblank >= 120) {
			lastSdCheckVblank = s_vblanks;
			refresh_sd_space();
			if (s_sdKnown && s_sdFreeMb < 8) {
				set_message("SD quasi piena: registrazione fermata.");
				stop_recording();
			}
		}

		ui_buttons_update();
		swiWaitForVBlank();
	}
}

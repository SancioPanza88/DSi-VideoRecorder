// Pulsanti touch a sprite (schermo inferiore).
// Gli sprite sono generati da grit in build dagli asset Kenney CC0 adattati
// in assets/icons/*.png (32x32, 4bpp) — vedi ASSETS.md. Sfondo bottone e
// icona sono due sprite sovrapposti (icona in priorita' OAM superiore).
#include "ui_buttons.h"

#include <nds.h>
#include <string.h>

// Header generati da grit (assets/icons/*.png + *.grit)
#include "btn_blue.h"
#include "btn_green.h"
#include "btn_grey.h"
#include "btn_red.h"
#include "btn_yellow.h"
#include "icon_back.h"
#include "icon_film.h"
#include "icon_gear.h"
#include "icon_pause.h"
#include "icon_play.h"
#include "icon_stop.h"
#include "icon_target.h"
#include "icon_trash.h"
#include "icon_video.h"

typedef struct {
	// grit dichiara le tile 4bpp come unsigned int[] (e palette u16[]):
	// teniamo void* qui e castiamo nei punti d'uso.
	const void *tiles;
	int tilesLen;
	const void *pal;
	int palLen;
} GfxDef;

typedef struct {
	u16 *gfx;
	int oamIndex;
	int paletteSlot;
} UiSprite;

typedef struct {
	const GfxDef *bg;      // NULL se lo slot ha solo l'icona
	const GfxDef *icon;    // icona principale
	const GfxDef *iconAlt; // icona alternativa (slot PLAY: pausa), NULL altrove
	UiSprite bgSprite;
	UiSprite iconSprite;
	UiSprite altSprite;
	int hasBg;
	int hasAlt;
	int useAlt;
	int visible;
} UiSlot;

static UiSlot s_slots[UI_BUTTON_COUNT];
static int s_nextOamIndex = 0;
static int s_nextPaletteSlot = 0;

static const GfxDef kBtnRed = {btn_redTiles, btn_redTilesLen, btn_redPal, btn_redPalLen};
static const GfxDef kBtnGrey = {btn_greyTiles, btn_greyTilesLen, btn_greyPal, btn_greyPalLen};
static const GfxDef kBtnBlue = {btn_blueTiles, btn_blueTilesLen, btn_bluePal, btn_bluePalLen};
static const GfxDef kBtnGreen = {btn_greenTiles, btn_greenTilesLen, btn_greenPal, btn_greenPalLen};
static const GfxDef kBtnYellow = {btn_yellowTiles, btn_yellowTilesLen, btn_yellowPal, btn_yellowPalLen};
static const GfxDef kIconStop = {icon_stopTiles, icon_stopTilesLen, icon_stopPal, icon_stopPalLen};
static const GfxDef kIconVideo = {icon_videoTiles, icon_videoTilesLen, icon_videoPal, icon_videoPalLen};
static const GfxDef kIconTarget = {icon_targetTiles, icon_targetTilesLen, icon_targetPal, icon_targetPalLen};
static const GfxDef kIconPlay = {icon_playTiles, icon_playTilesLen, icon_playPal, icon_playPalLen};
static const GfxDef kIconPause = {icon_pauseTiles, icon_pauseTilesLen, icon_pausePal, icon_pausePalLen};
static const GfxDef kIconFilm = {icon_filmTiles, icon_filmTilesLen, icon_filmPal, icon_filmPalLen};
static const GfxDef kIconGear = {icon_gearTiles, icon_gearTilesLen, icon_gearPal, icon_gearPalLen};
static const GfxDef kIconTrash = {icon_trashTiles, icon_trashTilesLen, icon_trashPal, icon_trashPalLen};
static const GfxDef kIconBack = {icon_backTiles, icon_backTilesLen, icon_backPal, icon_backPalLen};

static UiSprite load_sprite(const GfxDef *def) {
	UiSprite s;
	memset(&s, 0, sizeof(s));
	s.gfx = oamAllocateGfx(&oamSub, SpriteSize_32x32, SpriteColorFormat_16Color);
	s.oamIndex = s_nextOamIndex++;
	s.paletteSlot = s_nextPaletteSlot++;
	if (s.gfx && def->tiles && def->tilesLen > 0)
		dmaCopy(def->tiles, s.gfx, def->tilesLen);
	if (def->pal && def->palLen > 0 && s.paletteSlot < 16) {
		int bytes = def->palLen < 32 ? def->palLen : 32;
		memcpy((void *)&SPRITE_PALETTE_SUB[s.paletteSlot * 16], (const u16 *)def->pal,
		       (size_t)bytes);
	}
	return s;
}

static void load_slot(int slot, const GfxDef *bg, const GfxDef *icon, const GfxDef *alt) {
	UiSlot *s = &s_slots[slot];
	memset(s, 0, sizeof(*s));
	s->visible = 1;
	if (bg) {
		s->hasBg = 1;
		s->bgSprite = load_sprite(bg);
	}
	s->iconSprite = load_sprite(icon);
	if (alt) {
		s->hasAlt = 1;
		s->altSprite = load_sprite(alt);
	}
}

void ui_buttons_init(void) {
	oamInit(&oamSub, SpriteMapping_1D_128, false);
	s_nextOamIndex = 0;
	s_nextPaletteSlot = 0;

	load_slot(UI_BTN_REC, &kBtnRed, &kIconTarget, NULL);
	load_slot(UI_BTN_STOP, &kBtnGrey, &kIconStop, NULL);
	load_slot(UI_BTN_CAM, &kBtnBlue, &kIconVideo, NULL);
	load_slot(UI_BTN_PLAY, &kBtnGreen, &kIconPlay, &kIconPause);
	load_slot(UI_BTN_GALLERY, &kBtnBlue, &kIconFilm, NULL);
	load_slot(UI_BTN_GEAR, &kBtnYellow, &kIconGear, NULL);
	load_slot(UI_BTN_TRASH, NULL, &kIconTrash, NULL);
	load_slot(UI_BTN_BACK, NULL, &kIconBack, NULL);
}

void ui_buttons_set_visible(int slot, int visible) {
	if (slot < 0 || slot >= UI_BUTTON_COUNT)
		return;
	s_slots[slot].visible = visible ? 1 : 0;
}

void ui_buttons_set_play_pause(int usePause) { s_slots[UI_BTN_PLAY].useAlt = usePause ? 1 : 0; }

static void set_sprite(const UiSprite *s, int x, int priority, int hidden) {
	oamSet(&oamSub, s->oamIndex, x, UI_BUTTON_Y, priority, s->paletteSlot, SpriteSize_32x32,
	       SpriteColorFormat_16Color, s->gfx, -1, false, hidden ? true : false, false, false, false);
}

void ui_buttons_update(void) {
	for (int i = 0; i < UI_BUTTON_COUNT; i++) {
		UiSlot *s = &s_slots[i];
		int x = i * UI_BUTTON_SIZE;
		int hidden = !s->visible;
		if (s->hasBg)
			set_sprite(&s->bgSprite, x, 1, hidden);
		// icona principale visibile se non e' in uso l'alternativa
		set_sprite(&s->iconSprite, x, 0, hidden || s->useAlt);
		if (s->hasAlt)
			set_sprite(&s->altSprite, x, 0, hidden || !s->useAlt);
	}
	oamUpdate(&oamSub);
}

int ui_button_at(int px, int py) {
	if (py < UI_BUTTON_Y || py >= UI_BUTTON_Y + UI_BUTTON_SIZE)
		return -1;
	if (px < 0 || px >= 256)
		return -1;
	int slot = px / UI_BUTTON_SIZE;
	if (slot < 0 || slot >= UI_BUTTON_COUNT)
		return -1;
	if (!s_slots[slot].visible)
		return -1;
	return slot;
}

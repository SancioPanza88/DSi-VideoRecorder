#ifndef DVR_UI_BUTTONS_H
#define DVR_UI_BUTTONS_H

#ifdef __cplusplus
extern "C" {
#endif

// Pulsanti touch sul SUB schermo (schermo inferiore), realizzati come
// sprite OAM 32x32 caricati dagli asset Kenney CC0 in assets/icons/.
// Ogni slot e' una coppia: sfondo bottone rotondo (UI Pack) + icona bianca
// (Game Icons), alcuni slot hanno solo l'icona.
//
// Layout (8 slot da 32px = 256px, y = 160..191):
//   0 REC      (bottone rosso + target)     avvia registrazione
//   1 STOP     (bottone grigio + stop)      ferma registrazione
//   2 CAM      (bottone blu + video)        cambio fotocamera
//   3 PLAY     (bottone verde + play)       mostra play; in playback l'icona
//                                           dello stesso slot diventa pausa
//   4 GALLERY  (bottone blu + film)         apri/chiudi galleria
//   5 GEAR     (bottone giallo + gear)      ciclo qualita' registrazione
//   6 TRASH    (icona trashcan)             elimina in galleria (doppia conferma)
//   7 BACK     (icona previous)             torna alla videocamera
#define UI_BUTTON_COUNT 8
#define UI_BUTTON_SIZE 32
#define UI_BUTTON_Y 160

enum UiButtonSlot {
	UI_BTN_REC = 0,
	UI_BTN_STOP = 1,
	UI_BTN_CAM = 2,
	UI_BTN_PLAY = 3,
	UI_BTN_GALLERY = 4,
	UI_BTN_GEAR = 5,
	UI_BTN_TRASH = 6,
	UI_BTN_BACK = 7
};

// Inizializza OAM sub e carica gli sprite. Da chiamare DOPO
// consoleDemoInit() e vramSetBankD(VRAM_D_SUB_SPRITE).
void ui_buttons_init(void);

// Mostra/nasconde un intero slot (sfondo+icona).
void ui_buttons_set_visible(int slot, int visible);

// Icona dello slot 3: usePause!=0 -> icona pausa, altrimenti icona play.
void ui_buttons_set_play_pause(int usePause);

// Aggiorna gli attributi OAM (da chiamare ogni frame dopo swiWaitForVBlank).
void ui_buttons_update(void);

// Dato un tocco (px,py sullo schermo inferiore), ritorna lo slot colpito
// nella riga pulsanti, oppure -1 se il tocco non e' su un pulsante.
int ui_button_at(int px, int py);

#ifdef __cplusplus
}
#endif

#endif // DVR_UI_BUTTONS_H

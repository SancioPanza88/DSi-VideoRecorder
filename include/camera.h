#ifndef DVR_CAMERA_H
#define DVR_CAMERA_H

#include "pxi_vars.h"

#include <nds/ndstypes.h>

#ifdef __cplusplus
extern "C" {
#endif

// Registri hardware fotocamera DSi (ARM9), documentati in GBATEK
// "DSi Cameras" e in DSiBrew "Cameras":
//   0x04004200 REG_CAM_MCNT  controllo modulo (reset/alimentazione)
//   0x04004202 REG_CAM_CNT   controllo trasferimento (bit15 = enable)
//   0x04004204 REG_CAM_DATA  sorgente dati per NDMA in modalita' camera (mode 11)
#define REG_CAM_MCNT (*(vu16 *)0x04004200)
#define REG_CAM_CNT (*(vu16 *)0x04004202)
#define REG_CAM_DAT (*(vu32 *)0x04004204)

// Registri NDMA1 (canale dedicato alla fotocamera, startup mode camera).
#define REG_NDMA1SAD (*(vu32 *)0x04004120)
#define REG_NDMA1DAD (*(vu32 *)0x04004124)
#define REG_NDMA1TCNT (*(vu32 *)0x04004128)
#define REG_NDMA1WCNT (*(vu32 *)0x0400412C)
#define REG_NDMA1BCNT (*(vu32 *)0x04004130)
#define REG_NDMA1CNT (*(vu32 *)0x04004138)

#define CAM_PREVIEW_WIDTH 256
#define CAM_PREVIEW_HEIGHT 192
#define CAM_CAPTURE_WIDTH 640
#define CAM_CAPTURE_HEIGHT 480

typedef enum { CAM_NONE, CAM_INNER, CAM_OUTER } Camera;

// Inizializza il modulo fotocamera (orologi SCFG + init I2C dei due sensori
// sul lato ARM7). Ritorna true se il registro chip-id del sensore 0 risponde
// con il valore atteso (0x2280).
bool cameraInit(void);

// Attiva una fotocamera (l'altra viene disattivata). Ritorna true se l'ARM7 conferma.
bool cameraActivate(Camera cam);

// Disattiva una fotocamera.
bool cameraDeactivate(Camera cam);

// Fotocamera attualmente attiva (CAM_NONE se nessuna).
Camera cameraActive(void);

// Avvia un trasferimento NDMA camera-mode verso dst.
// - CAMRES_PREVIEW: 256x192 RGB555 (conversione YUV->RGB hardware), dst puo'
//   essere VRAM (bitmap BG) o RAM.
// - CAMRES_CAPTURE: 640x480 YUV422 grezzo, dst in RAM (buffer da 614400 byte).
void cameraTransferStart(void *dst, CaptureResolution mode);

// Ferma il trasferimento (REG_CAM_CNT bit15 = 0).
void cameraTransferStop(void);

// True se NDMA1 e' ancora attivo (trasferimento in corso).
bool cameraTransferActive(void);

#ifdef __cplusplus
}
#endif

#endif // DVR_CAMERA_H

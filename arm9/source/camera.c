// Accesso alle fotocamere DSi sul lato ARM9.
//
// libnds NON espone un'API fotocamera (verificato sul sorgente attuale:
// nessun header camera in devkitPro/libnds). L'accesso avviene quindi
// tramite i registri hardware documentati in GBATEK "DSi Cameras" e
// DSiBrew "Cameras", piu' la sequenza di inizializzazione I2C lato ARM7.
// Struttura adattata dal riferimento pubblico Epicpkmn11/dsi-camera
// (Unlicense), che usa la stessa tecnica su hardware DSi reale.
#include "camera.h"

#include <calico/nds/pxi.h>
#include <calico/nds/scfg.h>
#include <nds.h>
#include <nds/bios.h>

static Camera s_activeCamera = CAM_NONE;
static CaptureResolution s_activeMode = CAMRES_PREVIEW;

// Chip-id atteso leggendo il registro 0 del sensore 0 dopo l'init I2C.
#define CAM_CHIP_ID_OK 0x2280

bool cameraInit(void) {
	REG_SCFG_CLK |= BIT(2); // clock interfaccia fotocamera ON
	REG_CAM_MCNT = 0;
	swiDelay(0x1E);
	REG_SCFG_CLK |= BIT(8); // clock esterno fotocamera ON
	swiDelay(0x1E);
	REG_CAM_MCNT = BIT(1) | BIT(5);
	swiDelay(0x2008);
	REG_SCFG_CLK &= ~BIT(8); // clock esterno OFF (momentaneo)
	REG_CAM_CNT &= ~BIT(15); // consenti cambio parametri
	REG_CAM_CNT |= BIT(5);   // flush FIFO dati
	REG_CAM_CNT = (REG_CAM_CNT & ~(0x0300)) | 0x0200;
	REG_CAM_CNT |= BIT(10);
	REG_CAM_CNT |= BIT(11); // IRQ enable
	REG_SCFG_CLK |= BIT(8); // clock esterno ON
	swiDelay(0x14);

	// Init sequenza registri Aptina su entrambi i sensori (lato ARM7, I2C).
	u32 val = pxiSendAndReceive(PxiChannel_User0, CAMCMD_INIT);

	REG_SCFG_CLK &= ~BIT(8);
	REG_SCFG_CLK |= BIT(8);
	swiDelay(0x14);

	return val == CAM_CHIP_ID_OK;
}

bool cameraActivate(Camera cam) {
	if (s_activeCamera != CAM_NONE)
		cameraDeactivate(s_activeCamera);

	u32 command = (cam == CAM_INNER) ? CAMCMD0_ACTIVATE : CAMCMD1_ACTIVATE;
	if (pxiSendAndReceive(PxiChannel_User0, command) == command) {
		s_activeCamera = cam;
		return true;
	}
	return false;
}

bool cameraDeactivate(Camera cam) {
	u32 command = (cam == CAM_INNER) ? CAMCMD0_DEACTIVATE : CAMCMD1_DEACTIVATE;
	if (pxiSendAndReceive(PxiChannel_User0, command) == command) {
		s_activeCamera = CAM_NONE;
		return true;
	}
	return false;
}

Camera cameraActive(void) { return s_activeCamera; }

void cameraTransferStart(void *dst, CaptureResolution mode) {
	bool preview = (mode == CAMRES_PREVIEW);

	if (mode != s_activeMode) {
		pxiSendAndReceive(PxiChannel_User0,
		                  preview ? CAMCMD_SET_MODE_PREVIEW : CAMCMD_SET_MODE_CAPTURE);
		s_activeMode = mode;
	}

	if (REG_CAM_CNT & BIT(15))
		cameraTransferStop();

	if (preview)
		REG_CAM_CNT |= 0x2003; // YUV->RGB555 hardware, NLINES=3 (256x192)
	else
		REG_CAM_CNT &= ~0x2003; // YUV422 grezzo, NLINES=0 (640x480)

	REG_CAM_CNT |= BIT(5);  // flush FIFO
	REG_CAM_CNT |= BIT(15); // abilita trasferimento

	REG_NDMA1SAD = (u32)&REG_CAM_DAT;
	REG_NDMA1DAD = (u32)dst;
	// TCNT in word da 32 bit: preview 256*192 pixel x2 byte /4 = parole.
	// (Valori identici al riferimento: pixelTotali/2.)
	REG_NDMA1TCNT = (preview ? CAM_PREVIEW_WIDTH * CAM_PREVIEW_HEIGHT
	                          : CAM_CAPTURE_WIDTH * CAM_CAPTURE_HEIGHT) / 2;
	REG_NDMA1WCNT = preview ? 512 : 320; // lunghezza blocco (word)
	REG_NDMA1BCNT = 2;                   // intervallo di timing
	REG_NDMA1CNT = 0x8B044000;           // avvio NDMA camera-mode (mode 11)
}

void cameraTransferStop(void) { REG_CAM_CNT &= ~BIT(15); }

bool cameraTransferActive(void) { return REG_NDMA1CNT & BIT(31); }

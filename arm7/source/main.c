// Core ARM7 di DSi VideoRecorder.
// Avvia i server libnds standard (touch, PM, RTC, blocchi) e il thread PXI
// che esegue i comandi fotocamera I2C richiesti dall'ARM9.
// Struttura adattata dal template ARM7 libnds e dal riferimento pubblico
// Epicpkmn11/dsi-camera (Unlicense).
#include "camera_i2c_handler.h"

#include <nds.h>

int main(void) {
	envReadNvramSettings();
	keypadStartExtServer();

	lcdSetIrqMask(DISPSTAT_IE_ALL, DISPSTAT_IE_VBLANK);
	irqEnable(IRQ_VBLANK);

	rtcInit();
	rtcSyncTime();
	pmInit();
	blkInit();
	touchInit();
	touchStartServer(80, MAIN_THREAD_PRIO);

	threadPrepare(&s_cameraI2cThread, cameraI2cThreadMain, NULL,
	              &s_cameraI2cThreadStack[sizeof(s_cameraI2cThreadStack)], MAIN_THREAD_PRIO);
	threadStart(&s_cameraI2cThread);

	while (pmMainLoop()) {
		threadWaitForVBlank();
	}

	return 0;
}

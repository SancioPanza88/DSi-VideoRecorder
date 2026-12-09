#ifndef DVR_PXI_VARS_H
#define DVR_PXI_VARS_H

#ifdef __cplusplus
extern "C" {
#endif

// Comandi PXI scambiati tra ARM9 (richiedente) e ARM7 (server I2C fotocamere).
// Il canale PXI usato e' PxiChannel_User0 (calico/nds/pxi.h), come nel
// riferimento pubblico Epicpkmn11/dsi-camera (Unlicense).
typedef enum {
	CAMCMD_INIT = 0, // inizializza entrambi i sensori Aptina via I2C
	CAMCMD0_ACTIVATE,
	CAMCMD0_DEACTIVATE,
	CAMCMD1_ACTIVATE,
	CAMCMD1_DEACTIVATE,
	CAMCMD_SET_MODE_PREVIEW,
	CAMCMD_SET_MODE_CAPTURE
} CameraPxiCommand;

// Modalita' operative del sensore (registri MCU Aptina 0xA103).
// PREVIEW: output 256x192 convertito in hardware in RGB555.
// CAPTURE: output 640x480 YUV422 grezzo (usato solo da prove/foto, non dalla registrazione).
typedef enum {
	CAMRES_PREVIEW = 1, // 256x192
	CAMRES_CAPTURE = 2  // 640x480
} CaptureResolution;

#ifdef __cplusplus
}
#endif

#endif // DVR_PXI_VARS_H

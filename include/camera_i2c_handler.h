#ifndef DVR_CAMERA_I2C_HANDLER_H
#define DVR_CAMERA_I2C_HANDLER_H

#include <nds.h>
#include <nds/ndstypes.h>

#ifdef __cplusplus
extern "C" {
#endif

// Thread ARM7 che riceve i comandi fotocamera via PXI (canale User0) e li
// traduce in operazioni I2C sui sensori. Struttura adattata dal riferimento
// pubblico Epicpkmn11/dsi-camera (Unlicense).
extern Thread s_cameraI2cThread;
extern u8 s_cameraI2cThreadStack[1024];

int cameraI2cThreadMain(void *arg);

#ifdef __cplusplus
}
#endif

#endif // DVR_CAMERA_I2C_HANDLER_H

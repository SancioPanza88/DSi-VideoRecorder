#ifndef DVR_APTINA_H
#define DVR_APTINA_H

#include "pxi_vars.h"

#include <nds/ndstypes.h>

#ifdef __cplusplus
extern "C" {
#endif

// Controllo dei sensori Aptina MT9V113 lato ARM7 tramite bus I2C.
// La sequenza di inizializzazione segue la documentazione GBATEK
// "DSi Aptina Camera Initialization" (problemkaputt.de), come nel
// riferimento pubblico Epicpkmn11/dsi-camera (Unlicense).
// 'device' usa gli indirizzi I2C dei sensori: I2C_CAM0 / I2C_CAM1 (libnds).

void aptinaInitSensor(u8 device);
void aptinaActivate(u8 device);
void aptinaDeactivate(u8 device);
void aptinaSetResolution(CaptureResolution mode);

#ifdef __cplusplus
}
#endif

#endif // DVR_APTINA_H

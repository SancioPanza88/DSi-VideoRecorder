#ifndef DVR_APTINA_I2C_H
#define DVR_APTINA_I2C_H

#include <nds.h>
#include <nds/arm7/i2c.h>

#ifdef __cplusplus
extern "C" {
#endif

enum AptinaI2cFlags { APT_I2C_NONE = 0x00, APT_I2C_STOP = 0x01, APT_I2C_START = 0x02, APT_I2C_ACK = 0x10, APT_I2C_READ = 0x20 };

// I2C a 16 bit (indirizzo e dato) per i sensori Aptina MT9V113 delle DSi.
// Implementazione adattata dal riferimento pubblico Epicpkmn11/dsi-camera
// (Unlicense), a sua volta basato su libnds/calico i2c.twl.c.
u8 aptWriteRegister(u8 device, u16 reg, u16 data);
u16 aptReadRegister(u8 device, u16 reg);

#ifdef __cplusplus
}
#endif

#endif // DVR_APTINA_I2C_H

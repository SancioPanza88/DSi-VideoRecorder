// Driver I2C a 16 bit per i sensori Aptina MT9V113 delle due fotocamere DSi.
//
// Adattato dal riferimento pubblico Epicpkmn11/dsi-camera (Unlicense,
// https://github.com/Epicpkmn11/dsi-camera), a sua volta basato su
// libnds/calico (i2c.twl.c) di Dave Murphy (WinterMute), licenza zlib-style
// presente nel file originale. Qui rinominato e riorganizzato.
#include "aptina_i2c.h"

#include <nds/bios.h>

static bool aptinaI2cGetResult(void) {
	i2cWaitBusy();
	return (REG_I2C_CNT >> 4) & 0x01;
}

static u8 aptinaGetData(u8 flags) {
	REG_I2CCNT = 0xC0 | flags;
	i2cWaitBusy();
	return REG_I2CDATA;
}

static u8 aptinaSetData(u8 data, u8 flags) {
	REG_I2CDATA = data;
	REG_I2CCNT = 0xC0 | flags;
	return aptinaI2cGetResult();
}

static u8 aptinaSelect(u8 value, u8 flags) {
	i2cWaitBusy();
	REG_I2CDATA = value; // indirizzo device o parte di indirizzo registro
	REG_I2CCNT = 0xC0 | flags;
	return aptinaI2cGetResult();
}

u8 aptWriteRegister(u8 device, u16 reg, u16 data) {
	for (int i = 0; i < 8; i++) {
		if (aptinaSelect(device, APT_I2C_START) && aptinaSelect(reg >> 8, APT_I2C_NONE) &&
		    aptinaSelect(reg & 0xFF, APT_I2C_NONE)) {
			if (aptinaSetData(data >> 8, APT_I2C_NONE) && aptinaSetData(data & 0xFF, APT_I2C_STOP))
				return 1;
		}
		REG_I2CCNT = 0xC5; // reset del controller I2C e riprova
	}
	return 0;
}

u16 aptReadRegister(u8 device, u16 reg) {
	for (int i = 0; i < 8; i++) {
		if (aptinaSelect(device, APT_I2C_START) && aptinaSelect(reg >> 8, APT_I2C_NONE) &&
		    aptinaSelect(reg & 0xFF, APT_I2C_STOP)) {
			if (aptinaSelect(device | 1, APT_I2C_START)) {
				return (aptinaGetData(APT_I2C_READ | APT_I2C_ACK) << 8) |
				       aptinaGetData(APT_I2C_STOP | APT_I2C_READ);
			}
		}
		REG_I2CCNT = 0xC5;
	}
	return 0xFFFF;
}

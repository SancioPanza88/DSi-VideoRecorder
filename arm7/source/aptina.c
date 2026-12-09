// Controllo sensori Aptina MT9V113 (fotocamere interna/esterna DSi) via I2C.
//
// La sequenza di scritture segue la documentazione GBATEK "DSi Aptina Camera
// Initialization" (https://problemkaputt.de/gbatek.htm#dsiaptinacamerainitialization)
// ed e' stata adattata dal riferimento pubblico Epicpkmn11/dsi-camera
// (Unlicense). I valori sono registri hardware del sensore: non modificarli
// senza riferimento alla documentazione GBATEK.
#include "aptina.h"

#include "aptina_i2c.h"

#include <nds/arm7/i2c.h>
#include <nds/bios.h>

static u8 s_currentDevice = I2C_CAM0;

static void aptWaitClr(u8 device, u16 reg, u16 mask) {
	while (aptReadRegister(device, reg) & mask)
		swiWaitForVBlank();
}

static void aptWaitSet(u8 device, u16 reg, u16 mask) {
	while ((aptReadRegister(device, reg) & mask) != mask)
		swiWaitForVBlank();
}

static void aptClr(u8 device, u16 reg, u16 mask) {
	u16 temp = aptReadRegister(device, reg);
	aptWriteRegister(device, reg, temp & ~mask);
}

static void aptSet(u8 device, u16 reg, u16 mask) {
	u16 temp = aptReadRegister(device, reg);
	aptWriteRegister(device, reg, temp | mask);
}

// Accesso ai registri interni MCU del sensore (tramite 0x098C/0x0990).
static u16 aptReadMcu(u8 device, u16 reg) {
	aptWriteRegister(device, 0x098C, reg);
	return aptReadRegister(device, 0x0990);
}

static void aptWriteMcu(u8 device, u16 reg, u16 data) {
	aptWriteRegister(device, 0x098C, reg);
	aptWriteRegister(device, 0x0990, data);
}

static void aptWaitMcuClr(u8 device, u16 reg, u16 mask) {
	while (aptReadMcu(device, reg) & mask)
		swiWaitForVBlank();
}

static void aptSetMcu(u8 device, u16 reg, u16 mask) {
	u16 temp = aptReadMcu(device, reg);
	aptWriteMcu(device, reg, temp | mask);
}

void aptinaInitSensor(u8 device) {
	aptWriteRegister(device, 0x001A, 0x0003); // RESET_AND_MISC_CONTROL (reset)
	aptWriteRegister(device, 0x001A, 0x0000); // RESET_AND_MISC_CONTROL (release)
	aptWriteRegister(device, 0x0018, 0x4028); // STANDBY_CONTROL (wakeup)
	aptWriteRegister(device, 0x001E, 0x0201); // PAD_SLEW
	aptWriteRegister(device, 0x0016, 0x42DF); // CLOCKS_CONTROL
	aptWaitClr(device, 0x0018, 0x4000);       // attende WakeupDone
	aptWaitSet(device, 0x301A, 0x0004);       // attende WakeupDone (core)
	aptWriteMcu(device, 0x002F0, 0x0000);
	aptWriteMcu(device, 0x002F2, 0x0210);
	aptWriteMcu(device, 0x002F4, 0x001A);
	aptWriteMcu(device, 0x02145, 0x02F4);
	aptWriteMcu(device, 0x0A134, 0x0001);
	aptSetMcu(device, 0xA115, 0x0002);       // SEQ_CAP_MODE: bit1 = video
	aptWriteMcu(device, 0x2755, 0x0002);     // MODE_OUTPUT_FORMAT_A (YUV)
	aptWriteMcu(device, 0x2757, 0x0002);     // MODE_OUTPUT_FORMAT_B (YUV)
	aptWriteRegister(device, 0x0014, 0x2145); // PLL_CONTROL
	aptWriteRegister(device, 0x0010, 0x0111); // PLL_DIVIDERS
	aptWriteRegister(device, 0x0012, 0x0000); // PLL_P_DIVIDERS
	aptWriteRegister(device, 0x0014, 0x244B); // PLL_CONTROL (match timing DSi)
	aptWriteRegister(device, 0x0014, 0x304B); // PLL_CONTROL
	aptWaitSet(device, 0x0014, 0x8000);       // attende PLL lock
	aptClr(device, 0x0014, 0x0001);           // disabilita PLL bypass
	aptWriteMcu(device, 0x2703, 0x0100);      // MODE_OUTPUT_WIDTH_A  = 256
	aptWriteMcu(device, 0x2705, 0x00C0);      // MODE_OUTPUT_HEIGHT_A = 192
	aptWriteMcu(device, 0x2707, 0x0280);      // MODE_OUTPUT_WIDTH_B  = 640
	aptWriteMcu(device, 0x2709, 0x01E0);      // MODE_OUTPUT_HEIGHT_B = 480
	aptWriteMcu(device, 0x2715, 0x0001);      // MODE_SENSOR_ROW_SPEED_A
	aptWriteMcu(device, 0x2719, 0x001A);      // MODE_SENSOR_FINE_CORRECTION_A
	aptWriteMcu(device, 0x271B, 0x006B);      // MODE_SENSOR_FINE_IT_MIN_A
	aptWriteMcu(device, 0x271D, 0x006B);      // MODE_SENSOR_FINE_IT_MAX_MARGIN_A
	aptWriteMcu(device, 0x271F, 0x02C0);      // MODE_SENSOR_FRAME_LENGTH_A
	aptWriteMcu(device, 0x2721, 0x034B);      // MODE_SENSOR_LINE_LENGTH_PCK_A
	aptWriteMcu(device, 0xA20B, 0x0000);      // AE_MIN_INDEX
	aptWriteMcu(device, 0xA20C, 0x0006);      // AE_MAX_INDEX
	aptWriteMcu(device, 0x272B, 0x0001);      // MODE_SENSOR_ROW_SPEED_B
	aptWriteMcu(device, 0x272F, 0x001A);      // MODE_SENSOR_FINE_CORRECTION_B
	aptWriteMcu(device, 0x2731, 0x006B);      // MODE_SENSOR_FINE_IT_MIN_B
	aptWriteMcu(device, 0x2733, 0x006B);      // MODE_SENSOR_FINE_IT_MAX_MARGIN_B
	aptWriteMcu(device, 0x2735, 0x02C0);      // MODE_SENSOR_FRAME_LENGTH_B
	aptWriteMcu(device, 0x2737, 0x034B);      // MODE_SENSOR_LINE_LENGTH_PCK_B
	aptSet(device, 0x3210, 0x0008);           // COLOR_PIPELINE_CONTROL
	aptWriteMcu(device, 0xA208, 0x0000);
	aptWriteMcu(device, 0xA24C, 0x0020);      // AE_TARGETBUFFERSPEED
	aptWriteMcu(device, 0xA24F, 0x0070);      // AE_BASETARGET
	if (device == I2C_CAM0) {                 // camera interna: read mode con x-flip
		aptWriteMcu(device, 0x2717, 0x0024);  // MODE_SENSOR_READ_MODE_A
		aptWriteMcu(device, 0x272D, 0x0024);  // MODE_SENSOR_READ_MODE_B
	} else {
		aptWriteMcu(device, 0x2717, 0x0025);
		aptWriteMcu(device, 0x272D, 0x0025);
	}
	if (device == I2C_CAM0) {                 // finestra AE camera interna
		aptWriteMcu(device, 0xA202, 0x0022);  // AE_WINDOW_POS
		aptWriteMcu(device, 0xA203, 0x00BB);  // AE_WINDOW_SIZE
	} else {
		aptWriteMcu(device, 0xA202, 0x0000);
		aptWriteMcu(device, 0xA203, 0x00FF);
	}
	aptSet(device, 0x0016, 0x0020);           // CLOCKS_CONTROL bit5
	aptWriteMcu(device, 0xA115, 0x0072);      // SEQ_CAP_MODE
	aptWriteMcu(device, 0xA11F, 0x0001);      // SEQ_PREVIEW_1_AWB
	if (device == I2C_CAM0) {
		aptWriteRegister(device, 0x326C, 0x0900); // APERTURE_PARAMETERS
		aptWriteMcu(device, 0xAB22, 0x0001);      // HG_LL_APCORR1
	} else {
		aptWriteRegister(device, 0x326C, 0x1000);
		aptWriteMcu(device, 0xAB22, 0x0002);
	}
	aptWriteMcu(device, 0xA103, 0x0006);   // SEQ_CMD RefreshMode
	aptWaitMcuClr(device, 0xA103, 0x000F);
	aptWriteMcu(device, 0xA103, 0x0005);   // SEQ_CMD Refresh
	aptWaitMcuClr(device, 0xA103, 0x000F);
}

void aptinaActivate(u8 device) {
	aptClr(device, 0x0018, 0x0001);      // STANDBY_CONTROL bit0=0 (wakeup)
	aptWaitClr(device, 0x0018, 0x4000);  // attende WakeupDone
	aptWaitSet(device, 0x301A, 0x0004);
	aptWriteRegister(device, 0x3012, 0x0010); // COARSE_INTEGRATION_TIME (esposizione)
	aptSet(device, 0x001A, 0x0200);      // RESET_AND_MISC_CONTROL: parallel ON
	if (device == I2C_CAM1)
		i2cWriteRegister(0x4A, 0x31, 0x01);
	s_currentDevice = device;
}

void aptinaDeactivate(u8 device) {
	aptClr(device, 0x001A, 0x0200);      // parallel OFF
	aptSet(device, 0x0018, 0x0001);      // STANDBY_CONTROL bit0=1 (standby)
	aptWaitSet(device, 0x0018, 0x4000);  // attende StandbyDone
	aptWaitClr(device, 0x301A, 0x0004);
	if (device == I2C_CAM1)
		i2cWriteRegister(0x4A, 0x31, 0x00);
	s_currentDevice = I2C_CAM0;
}

void aptinaSetResolution(CaptureResolution mode) {
	aptWriteMcu(s_currentDevice, 0xA103, mode);
	aptWaitMcuClr(s_currentDevice, 0xA103, 0xFFFF);
}

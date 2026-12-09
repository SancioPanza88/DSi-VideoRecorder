// Thread ARM7 server PXI per i comandi fotocamera (canale User0).
// Adattato dal riferimento pubblico Epicpkmn11/dsi-camera (Unlicense).
#include "camera_i2c_handler.h"

#include "aptina.h"
#include "aptina_i2c.h"
#include "pxi_vars.h"

#include <calico/nds/pxi.h>
#include <nds.h>

Thread s_cameraI2cThread;
alignas(8) u8 s_cameraI2cThreadStack[1024];

int cameraI2cThreadMain(void *arg) {
	(void)arg;
	Mailbox mb;
	u32 mb_slots[4];
	mailboxPrepare(&mb, mb_slots, sizeof(mb_slots) / 4);
	pxiSetMailbox(PxiChannel_User0, &mb);

	for (;;) {
		u32 msg = mailboxRecv(&mb);
		u32 retval = 0;

		switch (msg) {
			case CAMCMD_INIT:
				aptinaInitSensor(I2C_CAM0);
				aptinaInitSensor(I2C_CAM1);
				retval = aptReadRegister(I2C_CAM0, 0); // chip-id atteso: 0x2280
				break;
			case CAMCMD0_ACTIVATE:
				aptinaActivate(I2C_CAM0);
				retval = CAMCMD0_ACTIVATE;
				break;
			case CAMCMD0_DEACTIVATE:
				aptinaDeactivate(I2C_CAM0);
				retval = CAMCMD0_DEACTIVATE;
				break;
			case CAMCMD1_ACTIVATE:
				aptinaActivate(I2C_CAM1);
				retval = CAMCMD1_ACTIVATE;
				break;
			case CAMCMD1_DEACTIVATE:
				aptinaDeactivate(I2C_CAM1);
				retval = CAMCMD1_DEACTIVATE;
				break;
			case CAMCMD_SET_MODE_PREVIEW:
				aptinaSetResolution(CAMRES_PREVIEW);
				retval = CAMRES_PREVIEW;
				break;
			case CAMCMD_SET_MODE_CAPTURE:
				aptinaSetResolution(CAMRES_CAPTURE);
				retval = CAMRES_CAPTURE;
				break;
			default:
				break;
		}

		pxiReply(PxiChannel_User0, retval);
	}

	return 0;
}

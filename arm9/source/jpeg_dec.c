// Wrapper portabile attorno a TJpgDec R0.03 (ChaN) per decodificare JPEG
// in memoria verso RGB565. Il pool di lavoro TJpgDec e' statico (la
// documentazione indica max ~3100 byte per la configurazione di default;
// qui ne allochiamo 8192): il decoder non e' rientrante e va usato da un
// solo thread, come avviene nell'applicazione.
#include "jpeg_dec.h"

#include "tjpgd.h"

#include <string.h>

typedef struct {
	const unsigned char *data;
	uint32_t size;
	uint32_t pos;
} MemInput;

typedef struct {
	MemInput in;
	JpegDecCallback callback;
	void *userCtx;
} DecodeCtx;

static JDEC s_decoder;
static unsigned char s_workPool[8192];

// Callback di input TJpgDec: buf==NULL significa "scarta ndata byte".
static size_t mem_input(JDEC *jd, uint8_t *buf, size_t len) {
	DecodeCtx *ctx = (DecodeCtx *)jd->device;
	if (ctx == NULL || ctx->in.pos >= ctx->in.size)
		return 0;
	size_t avail = (size_t)(ctx->in.size - ctx->in.pos);
	size_t n = len < avail ? len : avail;
	if (buf != NULL)
		memcpy(buf, ctx->in.data + ctx->in.pos, n);
	ctx->in.pos += (uint32_t)n;
	return n;
}

// Callback di output TJpgDec: ritorna 1=continua, 0=interrompi (JDR_INTR).
static int mem_output(JDEC *jd, void *bitmap, JRECT *rect) {
	DecodeCtx *ctx = (DecodeCtx *)jd->device;
	if (ctx == NULL || ctx->callback == NULL)
		return 0;
	int w = (int)rect->right - (int)rect->left + 1;
	int h = (int)rect->bottom - (int)rect->top + 1;
	if (w <= 0 || h <= 0)
		return 0;
	int cont = ctx->callback(ctx->userCtx, (const uint16_t *)bitmap, (int)rect->left,
	                         (int)rect->top, w, h);
	return cont ? 1 : 0;
}

int jpeg_decode_rgb565(const unsigned char *jpeg, uint32_t jpegSize, JpegDecCallback cb, void *ctx,
                       int *outWidth, int *outHeight) {
	if (jpeg == NULL || jpegSize < 4 || cb == NULL)
		return 0;

	DecodeCtx decodeCtx;
	memset(&decodeCtx, 0, sizeof(decodeCtx));
	decodeCtx.in.data = jpeg;
	decodeCtx.in.size = jpegSize;
	decodeCtx.in.pos = 0;
	decodeCtx.callback = cb;
	decodeCtx.userCtx = ctx;

	JRESULT res = jd_prepare(&s_decoder, mem_input, s_workPool, sizeof(s_workPool), &decodeCtx);
	if (res != JDR_OK)
		return 0;

	if (outWidth)
		*outWidth = (int)s_decoder.width;
	if (outHeight)
		*outHeight = (int)s_decoder.height;

	res = jd_decomp(&s_decoder, mem_output, 0); // scale 0 = 1/1 (nessun ridimensionamento)
	return res == JDR_OK ? 1 : 0;
}

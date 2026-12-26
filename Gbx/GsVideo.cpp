#include "GsVideo.h"
#include "Texture.h"
#include <kernel.h>

#define GS_PMODE (*(volatile uint64_t*)0x12000000)
#define GS_SMODE2 (*(volatile uint64_t*)0x12000020)
#define GS_DISPFB1 (*(volatile uint64_t*)0x12000070)
#define GS_DISPLAY1 (*(volatile uint64_t*)0x12000080)
#define GS_DISPFB2 (*(volatile uint64_t*)0x12000090)
#define GS_DISPLAY2 (*(volatile uint64_t*)0x120000a0)
#define GS_BGCOLOR (*(volatile uint64_t*)0x120000e0)
#define GS_CSR (*(volatile uint64_t*)0x12001000)

#define GIF_DMA_CHCR (*(volatile unsigned int*)0x1000a000)
#define GIF_DMA_MADR (*(volatile unsigned int*)0x1000a010)
#define GIF_DMA_QWC (*(volatile unsigned int*)0x1000a020)
#define GIF_DMA_TADR (*(volatile unsigned int*)0x1000a030)
#define DMA_STAT (*(volatile unsigned int*)0x1000e010)

#define INTC_VBLANK_START 2
#define GS_CSR_RESET 0x200

#define GS_CRT_NTSC 2
#define GS_CRT_PAL 3

int g_iGsVideoWidth = 512;
int g_iGsVideoHeight = 448;
int g_iGsViewCenterX, g_iGsViewCenterY;
gsViewport_t g_GsViewports[8];
gsVideoEnvironment_t g_GsVideoEnvironment;
gsVideoEnvironment_t* g_pGsVideoEnvironment;
int g_fGsVideoInitialized;
short g_iGsFrameBases[2];

/*
=============
GS_SetCrtMode
=============
*/
void GS_SetCrtMode( int pal )
{
	SetGsCrt(1, pal ? GS_CRT_PAL : GS_CRT_NTSC, 0);
}

/*
==================
GS_SelectVideoMode
==================
*/
void GS_SelectVideoMode( int pal )
{
	g_fTexturePAL = pal != 0;
	g_iGsVideoWidth = 512;
	g_iGsVideoHeight = pal ? 512 : 448;

	int height = g_iGsVideoHeight;
	int half = height / 2;
	int quarter = height / 4;

	g_iGsViewCenterX = 128;
	g_iGsViewCenterY = quarter;

	gsViewport_t viewports[8] =
	{
		{ 128, 0, 256, half },
		{ 128, half, 256, half },
		{ 0, 0, 512, half },
		{ 0, half, 512, half },
		{ 0, quarter, 256, half },
		{ 256, quarter, 256, half },
		{ 0, 0, 256, height },
		{ 256, 0, 256, height }
	};

	for (int i = 0; i < 8; i++)
		g_GsViewports[i] = viewports[i];
}

/*
================
GS_SetFrameBases
================
*/
void GS_SetFrameBases( gsVideoEnvironment_t* env, short width, short height )
{
	if (width == 512)
	{
		env->frameBase[1] = height == 512 ? 128 : 112;
	}
	else if (width == 640 && height != 512)
	{
		env->frameBase[1] = 140;
	}
	else
	{
		return;
	}

	env->frameBase[0] = 0;
	env->depthBase = 2 * env->frameBase[1];
}

/*
====================
GS_BuildDisplayPairs
====================
*/
void GS_BuildDisplayPairs( gsVideoEnvironment_t* env, short width, short height, short format, int pal )
{
	int magnify = (width + 2559) / width;
	int x = pal ? 656 : 636;
	int y = pal ? 72 : 50;
	uint64_t bounds = x | y << 12 | (magnify - 1) << 23 |

		(uint64_t)(magnify * width - 1) << 32 | (uint64_t)(height - 1) << 44;

	for (int i = 0; i < 2; i++)
	{
		gsDisplayEnvironment_t* display = &env->display[i];
		uint64_t framebuffer = (env->frameBase[i] & 511) | ((width + 63) / 64 & 63) << 9 | (format & 15) << 15;

		display->pmode = 0x8067;
		display->smode2 = 1;
		display->dispfb2 = framebuffer | 1ULL << 43;
		display->display2 = bounds - (1ULL << 44);
		display->bgcolor = 0;
		display->display1 = bounds;
		display->dispfb1 = framebuffer;
	}
}

/*
=================
GS_BuildDrawState
=================
*/
void GS_BuildDrawState( uint64_t* packet, short format, short frameBase, short width, short height,
	short depthTest, short depthFormat, short depthBase )
{
	uint64_t frame = frameBase | (Texture_Log2(width) - 1) << 16 | format << 24;
	uint64_t depth = depthBase | depthFormat << 24;
	uint64_t offset = 16 * (2048 - width / 2) | (uint64_t)(16 * (2048 - height / 2)) << 32;
	uint64_t bounds = (uint64_t)(width - 1) << 16 | (uint64_t)(height - 1) << 48;

	if (!depthTest)
		depth |= 1ULL << 32;

	uint64_t test = (depthTest ? depthTest : 1) << 17 | 1 << 16;
	uint64_t state[26] =
	{
		frame, 0x4c, frame, 0x4d,
		depth, 0x4e, depth, 0x4f,
		offset, 0x18, offset, 0x19,
		bounds, 0x40, bounds, 0x41,
		1, 0x1a, 1, 0x46, 0, 0x45,
		test, 0x47, test, 0x48
	};

	for (int i = 0; i < 26; i++)
		packet[i] = state[i];
}

/*
======================
GS_BuildClearPrimitive
======================
*/
void GS_BuildClearPrimitive( uint64_t* packet, short depthTest, short x, short y, short width, short height,
	unsigned char r, unsigned char g, unsigned char b, unsigned char a, unsigned int z )
{
	packet[0] = packet[1] = 0;
	packet[2] = 0x30000;
	packet[3] = 0x47;
	packet[4] = 6;
	packet[5] = 0;
	packet[6] = r | (unsigned int)g << 8 | (unsigned int)b << 16 | (unsigned int)a << 24 | 1ULL << 32;
	packet[7] = 1;
	packet[8] = 16 * x | (uint64_t)(16 * y) << 16 | (uint64_t)z << 32;
	packet[9] = 5;
	packet[10] = 16 * (x + width) | (uint64_t)(16 * (y + height)) << 16 | (uint64_t)z << 32;
	packet[11] = 5;
	packet[12] = depthTest << 17 | 1 << 16;
	packet[13] = 0x47;
	packet[14] = packet[15] = 0;
}

/*
========================
GS_BuildVideoEnvironment
========================
*/
void GS_BuildVideoEnvironment( gsVideoEnvironment_t* env, short width, short height,
	short format, short depthTest, short depthFormat, short, int pal )
{
	env->frameWidth = Texture_Log2(width) - 1;
	env->height = height;
	env->format = format;
	env->depthFormat = depthFormat;
	GS_SetFrameBases(env, width, height);
	GS_BuildDisplayPairs(env, width, height, format, pal);

	for (int i = 0; i < 2; i++)
	{
		uint64_t* packet = env->draw[i];

		packet[0] = 0x1000000000008015ULL;
		packet[1] = 0x0e;
		GS_BuildDrawState(packet + 2, format, env->frameBase[i], width, height, depthTest, depthFormat, env->depthBase);
		GS_BuildClearPrimitive(packet + 28, depthTest, 2048 - width / 2, 2048 - height / 2, width, height, 0, 0, 0, 0, 0);
	}
}

/*
========================
GS_ApplyDisplayEnvironment
========================
*/
void GS_ApplyDisplayEnvironment( gsVideoEnvironment_t* env, int buffer, int enable )
{
	gsDisplayEnvironment_t* disp = &env->display[buffer != 0];

	disp->pmode = (disp->pmode & ~1ULL) | (enable != 0) | 2;
	GS_PMODE = disp->pmode;
	GS_SMODE2 = disp->smode2;
	GS_DISPFB2 = disp->dispfb2;
	GS_DISPLAY2 = disp->display2;
	GS_BGCOLOR = disp->bgcolor;
	GS_DISPLAY1 = disp->display1;
	GS_DISPFB1 = disp->dispfb1;
}

/*
========================
GS_SubmitDrawEnvironment
========================
*/
void GS_SubmitDrawEnvironment( gsVideoEnvironment_t* env, int buffer, int clear )
{
	unsigned int count = clear ? 21 : 13;

	env->draw[0][0] = (env->draw[0][0] & ~0x7fffULL) | count;
	env->draw[1][0] = (env->draw[1][0] & ~0x7fffULL) | count;
	__sync_synchronize();
	DMA_STAT = 4;
	GIF_DMA_QWC = count + 1;
	GIF_DMA_MADR = (uintptr_t)env->draw[buffer != 0] & 0x0fffffff;
	GIF_DMA_TADR = 0;
	GIF_DMA_CHCR = 0x105;
	__sync_synchronize();
}

/*
=====================
GS_DisableClearWrites
=====================
*/
void GS_DisableClearWrites( gsVideoEnvironment_t* env )
{
	for (int i = 0; i < 2; i++)
	{
		uint64_t frame = env->frameWidth << 16 | env->frameBase[i] | env->format << 24;

		env->draw[i][28] = frame | 0xffffffff00000000ULL;
		env->draw[i][29] = 0x4c;
		env->draw[i][42] = frame;
		env->draw[i][43] = 0x4c;
	}
}

/*
===============
GS_SetVideoMode
===============
*/
void GS_SetVideoMode( int pal )
{
	if (g_fGsVideoInitialized)
		DisableIntc(INTC_VBLANK_START);

	GS_SelectVideoMode(pal);
	GS_CSR = GS_CSR_RESET;
	GsPutIMR(0xff00);
	GS_SetCrtMode(pal);
	g_pGsVideoEnvironment = &g_GsVideoEnvironment;
	GS_BuildVideoEnvironment(g_pGsVideoEnvironment, g_iGsVideoWidth, g_iGsVideoHeight, 0, 2, 58, 1, pal);
	FlushCache(WRITEBACK_DCACHE);

	g_iGsFrameBases[0] = g_iGsFrameBase = g_pGsVideoEnvironment->frameBase[0];
	g_iGsFrameBases[1] = g_pGsVideoEnvironment->frameBase[1];
	g_iGsFrameWidth = g_pGsVideoEnvironment->frameWidth;
	g_iGsFrameFormat = g_pGsVideoEnvironment->format;
	g_iGsDepthBase = g_pGsVideoEnvironment->depthBase;
	g_iGsDepthFormat = g_pGsVideoEnvironment->depthFormat;

	GS_ApplyDisplayEnvironment(g_pGsVideoEnvironment, 1, 1);
	GS_SubmitDrawEnvironment(g_pGsVideoEnvironment, 0, 1);
	GS_ApplyDisplayEnvironment(g_pGsVideoEnvironment, 0, 1);
	GS_SubmitDrawEnvironment(g_pGsVideoEnvironment, 1, 1);
	GS_DisableClearWrites(g_pGsVideoEnvironment);
	FlushCache(WRITEBACK_DCACHE);
	Texture_Init();

	if (g_fGsVideoInitialized)
		EnableIntc(INTC_VBLANK_START);
}

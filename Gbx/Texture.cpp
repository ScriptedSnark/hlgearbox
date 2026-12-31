#include "Texture.h"
#include <GL/gl.h>
#include <malloc.h>
#include <stdlib.h>
#include <string.h>
#include "Jade/Memory.h"

#define MAX_TEXTURE_PAGES 232
#define TEXTURE_BLOCKS_PER_PAGE 32
#define GL_PS2_RGBA 0x8801
#define GL_PS2_SEPARATE_RGB 0x2804

#define GS_DMA_CHCR (*(volatile unsigned int*)0x1000a000)
#define GS_DMA_MADR (*(volatile unsigned int*)0x1000a010)
#define GS_DMA_QWC (*(volatile unsigned int*)0x1000a020)
#define GS_DMA_TADR (*(volatile unsigned int*)0x1000a030)
#define GS_DMA_STAT (*(volatile unsigned int*)0x1000e010)

#define GS_REG_TEX0_1 0x06
#define GS_REG_CLAMP_1 0x08
#define GS_REG_AD 0x0e
#define GS_REG_TEX1_1 0x14
#define GS_REG_MIPTBP1_1 0x34
#define GS_REG_MIPTBP2_1 0x36
#define GS_REG_FOGCOL 0x3d
#define GS_REG_TEXFLUSH 0x3f
#define GS_REG_ALPHA_1 0x42
#define GS_REG_TEST_1 0x47
#define GS_REG_FRAME_1 0x4c
#define GS_REG_ZBUF_1 0x4e

typedef struct
{
	int wrapS, wrapT;
	int blendA, blendB, blendC, blendD, blendFix;
	int alphaTest, alphaFunc, alphaRef;
	int depthMask, depthFunc;
	unsigned int fogColor;
	int address, bufferWidth, format;
	int width, height, clut, lodBias;
	int frameBase;
	unsigned int frameMask;
} texturestate_t;

typedef ps2texture_t* texturepage_t[TEXTURE_BLOCKS_PER_PAGE];

unsigned char g_TexturePaletteOrder[32] =
{
	0, 1, 2, 3, 4, 5, 6, 7,
	16, 17, 18, 19, 20, 21, 22, 23,
	8, 9, 10, 11, 12, 13, 14, 15,
	24, 25, 26, 27, 28, 29, 30, 31
};

const unsigned char g_TextureBlockMasks[9] =
{
	0, 0x80, 0xc0, 0xe0, 0xf0, 0xf8, 0xfc, 0xfe, 0xff
};

const int g_TextureBlocks[32] =
{
	0, 1, 4, 5, 16, 17, 20, 21,
	2, 3, 6, 7, 18, 19, 22, 23,
	8, 9, 12, 13, 24, 25, 28, 29,
	10, 11, 14, 15, 26, 27, 30, 31
};

int g_iNextTexturePage;
ps2texture_t* g_pCurrentTexture;
ps2texture_t* g_pTextures;
texturepage_t* g_pTexturePages;
unsigned int* g_pTexturePageBits;
int g_iTextureVRAM;
int g_nTexturePages;
texturestate_t g_TextureState[2];
int g_iIntensityClut;
unsigned int* g_pIntensityPalette;

int g_iTextureUploadBuffer;
int g_OldTextureVRAM[2 + MAX_TEXTURE_MIPMAPS];

/*
============
Texture_Init
============
*/
void Texture_Init( void )
{
	if (!g_pTextures)
	{
		g_pTextures = (ps2texture_t*)malloc(MAX_PS2_TEXTURES * sizeof(*g_pTextures));
		memset(g_pTextures, 0, MAX_PS2_TEXTURES * sizeof(*g_pTextures));
	}

	if (!g_pTexturePages)
	{
		g_pTexturePages = (texturepage_t*)malloc(MAX_TEXTURE_PAGES * sizeof(*g_pTexturePages));
		memset(g_pTexturePages, 0, MAX_TEXTURE_PAGES * sizeof(*g_pTexturePages));
	}

	if (!g_pTexturePageBits)
	{
		g_pTexturePageBits = (unsigned int*)malloc(MAX_TEXTURE_PAGES * sizeof(*g_pTexturePageBits));
		memset(g_pTexturePageBits, 0, MAX_TEXTURE_PAGES * sizeof(*g_pTexturePageBits));
	}

	if (g_fTexturePAL)
	{
		g_iTextureVRAM = 655360;
		g_nTexturePages = 192;
	}
	else
	{
		g_iTextureVRAM = 573440;
		g_nTexturePages = MAX_TEXTURE_PAGES;
	}

	g_pCurrentTexture = g_pTextures;

	for (int i = 0; i < MAX_PS2_TEXTURES; i++)
		g_pTextures[i].name = i;

	Texture_InitIntensityPalette();

	for (int i = 0; i < 2; i++)
	{
		texturestate_t* state = &g_TextureState[i];

		state->wrapS = state->wrapT = -1;
		state->blendA = state->blendB = state->blendC = state->blendD = state->blendFix = -1;
		state->alphaTest = state->alphaFunc = state->alphaRef = -1;
		state->depthMask = state->depthFunc = state->fogColor = 0;
		state->address = state->bufferWidth = state->format = -1;
		state->width = state->height = state->clut = state->lodBias = -1;
		state->frameBase = state->frameMask = 0;
	}

	Texture_ClearVRAM();
}

/*
================
Texture_Shutdown
================
*/
void Texture_Shutdown( void )
{
}

/*
===================
Texture_GenTextures
===================
*/
void Texture_GenTextures( int count, unsigned int* names )
{
	for (int i = 1; i < MAX_PS2_TEXTURES; i++)
	{
		if (!g_pTextures[i].inuse)
		{
			*names++ = g_pTextures[i].name;
			count--;

			if (!count)
				break;
		}
	}
}

/*
======================
Texture_DeleteTextures
======================
*/
void Texture_DeleteTextures( int count, const unsigned int* names )
{
	for (int i = 0; i < count; i++)
	{
		ps2texture_t* texture = &g_pTextures[names[i]];

		if (!texture->inuse)
			continue;

		texture->inuse = texture->separateRGB = 0;
		texture->pixels = texture->palette = NULL;
		memset(texture->mipPixels, 0, sizeof(texture->mipPixels));

		for (int j = 0; j < 3; j++)
		{
			if (texture->rgb[j])
				Jade_AlignedFree(texture->rgb[j]);

			texture->rgb[j] = NULL;
		}

		Texture_Unload(texture);
	}
}

/*
=================
Texture_ClearVRAM
=================
*/
void Texture_ClearVRAM( void )
{
	g_iNextTexturePage = 0;
	g_iIntensityClut = 0;

	for (int i = 0; i < MAX_PS2_TEXTURES; i++)
	{
		ps2texture_t* texture = &g_pTextures[i];

		texture->vram = texture->clut = 0;
		memset(texture->rgbVRAM, 0, sizeof(texture->rgbVRAM));
		memset(texture->mipVRAM, 0, sizeof(texture->mipVRAM));
	}

	memset(g_pTexturePages, 0, MAX_TEXTURE_PAGES * sizeof(*g_pTexturePages));
	memset(g_pTexturePageBits, 0, MAX_TEXTURE_PAGES * sizeof(*g_pTexturePageBits));
}

/*
==================
Texture_PowerOfTwo
==================
*/
int Texture_PowerOfTwo( int value )
{
	int size = 1024;

	while (!(size & value))
	{
		size >>= 1;

		if (!size)
			return 2048;
	}

	if (size == value)
		return size;

	return size * 2;
}

/*
============
Texture_Log2
============
*/
int Texture_Log2( int value )
{
	int bits = 0;

	while ((value >>= 1) != 0 && bits < 32)
		bits++;

	return bits;
}

/*
===================
Texture_AllocBlocks
===================
*/
void Texture_AllocBlocks( ps2texture_t* texture, int* address, int width, int height, int format )
{
	int columns, rows;

	if (format)
	{
		columns = (width + 15) / 16;
		rows = (height + 15) / 16;
	}
	else
	{
		columns = (width + 7) / 8;
		rows = (height + 7) / 8;
	}

	unsigned char* pages = (unsigned char*)g_pTexturePageBits;
	unsigned char* next = pages;
	unsigned char* end = pages + g_nTexturePages * 4;
	int block = 0;

	if (columns > 8)
	{
		columns /= 8;

		if (rows < 4)
			rows = 4;

		while (1)
		{
			int row;

			for (row = 0; row < rows; row++)
			{
				unsigned char* entry = next + row / 4 * columns * 4 + row % 4;
				int column;

				for (column = 0; column < columns; column++)
				{
					if (entry[column * 4])
						break;
				}

				if (column != columns)
					break;
			}

			if (row == rows)
				break;

			next += 4;

			if (next + columns * rows > end)
			{
				next = pages + Texture_AllocImagePages(width, height, format) * 4;
				break;
			}
		}

		for (int row = 0; row < rows; row++)
		{
			unsigned char* entry = next + row / 4 * columns * 4 + row % 4;

			for (int column = 0; column < columns; column++)
				entry[column * 4] = 0xff;
		}
	}
	else
	{
		int roomAcross = 8 - columns;
		int roomDown = 4 - rows;
		unsigned char mask = g_TextureBlockMasks[columns];
		unsigned char* page = pages;

		if (roomDown < 0)
			roomDown = 0;

		while (1)
		{
			int row;

			for (row = 0; row < rows; row++)
			{
				if (next[row] & mask)
					break;
			}

			if (row == rows)
				break;

			if (roomAcross)
			{
				mask >>= columns;
				roomAcross -= columns;
			}
			else
			{
				mask = g_TextureBlockMasks[columns];
				roomAcross = 8 - columns;

				if (roomDown)
				{
					next = page + rows;
					roomDown -= rows;
				}
				else
				{
					page += 4;
					next = page;

					if (next + rows > end)
					{
						next = pages + Texture_AllocImagePages(width, height, format) * 4;
						break;
					}
				}
			}
		}

		for (int row = 0; row < rows; row++)
			next[row] |= mask;

		int column = 0;

		while (column < 8 && !(g_TextureBlockMasks[column + 1] & mask))
			column++;

		block = g_TextureBlocks[(next - pages) % 4 * 8 + column];
	}

	int page = (next - pages) / 4;

	*address = (g_iTextureVRAM + page * 2048) / 64 + block;

	for (int i = 0; i < (rows + 3) / 4; i++)
		g_pTexturePages[page + i][block] = texture;
}

/*
=======================
Texture_AllocImagePages
=======================
*/
int Texture_AllocImagePages( int width, int height, int format )
{
	if (format)
		return Texture_AllocPages((width + 127) / 128 * ((height + 63) / 64));

	return Texture_AllocPages((width + 63) / 64 * ((height + 31) / 32));
}

/*
==================
Texture_AllocPages
==================
*/
int Texture_AllocPages( int count )
{
	if (g_iNextTexturePage + count > g_nTexturePages)
		g_iNextTexturePage = 0;

	int first = g_iNextTexturePage;
	g_iNextTexturePage += count;

	for (int i = first; i != first + count; i++)
	{
		g_pTexturePageBits[i] = 0;

		for (int j = 0; j < TEXTURE_BLOCKS_PER_PAGE; j++)
		{
			if (g_pTexturePages[i][j])
			{
				Texture_Unload(g_pTexturePages[i][j]);
				g_pTexturePages[i][j] = NULL;
			}
		}
	}

	return first;
}

/*
========================
Texture_InitIntensityPalette
========================
*/
void Texture_InitIntensityPalette( void )
{
	g_pIntensityPalette = (unsigned int*)memalign(128, 256 * sizeof(unsigned int));

	for (int i = 0; i < 256; i++)
	{
		unsigned int gray = i / 2;
		int entry = (i & ~31) + g_TexturePaletteOrder[i & 31];

		g_pIntensityPalette[entry] = gray * 0x01010101;
	}
}

/*
===================
Texture_BuildUpload
===================
*/
uint64_t* Texture_BuildUpload( uint64_t* packet, int address, int bufferWidth, int format,
	int width, int height, const unsigned char* pixels )
{
	int quadwords;

	if (format)
		quadwords = width * height / 16;
	else
		quadwords = width * height / 4;

	packet[0] = 0x8000000010000006ULL;
	packet[2] = 0x1000000000008004ULL;
	packet[3] = 0x0e;
	packet[4] = (uint64_t)address << 32 | (uint64_t)bufferWidth << 48 | (uint64_t)format << 56;
	packet[5] = 0x50;
	packet[6] = 0;
	packet[7] = 0x51;
	packet[8] = (uint64_t)height << 32 | width;
	packet[9] = 0x52;
	packet[10] = 0;
	packet[11] = 0x53;
	packet[12] = 0x1800000000008000ULL | quadwords;
	packet[14] = (uint64_t)(uintptr_t)pixels << 32 | 0x30000000 | quadwords;

	return packet + 16;
}

/*
========================
Texture_BuildChannelState
========================
*/
uint64_t* Texture_BuildChannelState( uint64_t* packet, int address, int bufferWidth,
	int format, int width, int height, int clut, int loadClut, int minFilter, int magFilter,
	int mipmaps, int lodScale, int lodBias, const int*, const int*, int end )
{
	texturestate_t* state = &g_TextureState[g_iGsContext];

	packet[0] = 0x1000000000000004ULL | end << 15;
	packet[1] = GS_REG_AD;
	packet[3] = GS_REG_TEXFLUSH;
	packet[4] = (uint64_t)lodBias << 32 | lodScale << 19 | minFilter << 6 | magFilter << 5 | mipmaps << 2;
	packet[5] = GS_REG_TEX1_1 + g_iGsContext;
	packet[6] = address | bufferWidth << 14 | format << 20 | width << 26 |
		(uint64_t)height << 30 | 1ULL << 34 | (uint64_t)clut << 37 | (uint64_t)loadClut << 61;
	packet[7] = GS_REG_TEX0_1 + g_iGsContext;
	packet[8] = g_iGsFrameBase | g_iGsFrameWidth << 16 | g_iGsFrameFormat << 24 | (uint64_t)g_iGsFrameMask << 32;
	packet[9] = GS_REG_FRAME_1 + g_iGsContext;

	state->address = address;
	state->bufferWidth = bufferWidth;
	state->format = format;
	state->width = width;
	state->height = height;
	state->clut = clut;
	state->frameBase = g_iGsFrameBase;
	state->frameMask = g_iGsFrameMask;

	return packet + 10;
}

/*
==================
Texture_BuildState
==================
*/
uint64_t* Texture_BuildState( uint64_t* packet, int address, int bufferWidth, int format,
	int width, int height, int clut, int loadClut, int minFilter, int magFilter,
	int mipmaps, int, int lodBias, const int* mipAddresses, const int* mipWidths, int end )
{
	texturestate_t* state = &g_TextureState[g_iGsContext];

	if (state->address == address && state->bufferWidth == bufferWidth && state->format == format &&
		state->width == width && state->height == height && state->clut == clut && state->lodBias == lodBias &&
		state->fogColor == g_iGsFogColor && state->wrapS == g_iGsWrapS && state->wrapT == g_iGsWrapT &&
		state->blendA == g_iGsBlendA && state->blendB == g_iGsBlendB && state->blendC == g_iGsBlendC &&
		state->blendD == g_iGsBlendD && state->blendFix == g_iGsBlendFix &&
		state->frameBase == g_iGsFrameBase && state->frameMask == g_iGsFrameMask &&
		state->depthMask == g_iGsDepthMask && state->depthFunc == g_iGsDepthFunc &&
		state->alphaTest == g_iGsAlphaTest && state->alphaFunc == g_iGsAlphaFunc && state->alphaRef == g_iGsAlphaRef)
		return packet + 2;

	g_iGsContext = !g_iGsContext;
	state = &g_TextureState[g_iGsContext];

	packet[1] = GS_REG_AD;
	packet[3] = GS_REG_TEXFLUSH;
	packet[4] = (uint64_t)lodBias << 32 | minFilter << 6 | magFilter << 5 | mipmaps << 2;
	packet[5] = GS_REG_TEX1_1 + g_iGsContext;
	packet[6] = address | bufferWidth << 14 | format << 20 | width << 26 |
		(uint64_t)height << 30 | 1ULL << 34 | (uint64_t)clut << 37 | (uint64_t)loadClut << 61;
	packet[7] = GS_REG_TEX0_1 + g_iGsContext;

	uint64_t* out = packet + 8;

	if (mipmaps)
	{
		for (int i = 0; i < MAX_TEXTURE_MIPMAPS; i += 3)
		{
			out[0] = mipAddresses[i] | mipWidths[i] << 14 |
				(uint64_t)mipAddresses[i + 1] << 20 | (uint64_t)mipWidths[i + 1] << 34 |
				(uint64_t)mipAddresses[i + 2] << 40 | (uint64_t)mipWidths[i + 2] << 54;
			out[1] = GS_REG_MIPTBP1_1 + g_iGsContext + i / 3 * 2;
			out += 2;
		}
	}

	out[0] = g_iGsFogColor;
	out[1] = GS_REG_FOGCOL;
	out[2] = g_iGsWrapS | g_iGsWrapT << 2;
	out[3] = GS_REG_CLAMP_1 + g_iGsContext;
	out[4] = g_iGsBlendA | g_iGsBlendB << 2 | g_iGsBlendC << 4 | g_iGsBlendD << 6 | (uint64_t)g_iGsBlendFix << 32;
	out[5] = GS_REG_ALPHA_1 + g_iGsContext;
	out[6] = g_iGsFrameBase | g_iGsFrameWidth << 16 | g_iGsFrameFormat << 24 | (uint64_t)g_iGsFrameMask << 32;
	out[7] = GS_REG_FRAME_1 + g_iGsContext;
	out[8] = g_iGsDepthBase | g_iGsDepthFormat << 24 | (uint64_t)g_iGsDepthMask << 32;
	out[9] = GS_REG_ZBUF_1 + g_iGsContext;
	out[10] = g_iGsAlphaTest | g_iGsAlphaFunc << 1 | g_iGsAlphaRef << 4 | 1 << 16 | g_iGsDepthFunc << 17;
	out[11] = GS_REG_TEST_1 + g_iGsContext;
	out += 12;

	packet[0] = 0x1000000000000000ULL | end << 15 | ((out - packet) / 2 - 1);

	state->address = address;
	state->bufferWidth = bufferWidth;
	state->format = format;
	state->width = width;
	state->height = height;
	state->clut = clut;
	state->lodBias = lodBias;
	state->fogColor = g_iGsFogColor;
	state->wrapS = g_iGsWrapS;
	state->wrapT = g_iGsWrapT;
	state->blendA = g_iGsBlendA;
	state->blendB = g_iGsBlendB;
	state->blendC = g_iGsBlendC;
	state->blendD = g_iGsBlendD;
	state->blendFix = g_iGsBlendFix;
	state->frameBase = g_iGsFrameBase;
	state->frameMask = g_iGsFrameMask;
	state->depthMask = g_iGsDepthMask;
	state->depthFunc = g_iGsDepthFunc;
	state->alphaTest = g_iGsAlphaTest;
	state->alphaFunc = g_iGsAlphaFunc;
	state->alphaRef = g_iGsAlphaRef;

	return out;
}

/*
==================
Texture_ConvertRGB
==================
*/
void Texture_ConvertRGB( ps2texture_t* texture )
{
	if (!texture->rgb[0])
	{
		for (int i = 0; i < 3; i++)
			texture->rgb[i] = (unsigned char*)memalign(128, texture->size);
	}

	if (texture->name == INTENSITY_TEXTURE)
	{
		g_iIntensityClut = 0;
	}
	else
	{
		texture->vram = texture->clut = 0;
		memset(texture->rgbVRAM, 0, sizeof(texture->rgbVRAM));
		memset(texture->mipVRAM, 0, sizeof(texture->mipVRAM));
	}

	Texture_SplitRGB(texture->pixels,
		(unsigned char*)((uintptr_t)texture->rgb[2] | 0x30000000),
		(unsigned char*)((uintptr_t)texture->rgb[1] | 0x30000000),
		(unsigned char*)((uintptr_t)texture->rgb[0] | 0x30000000),
		texture->width * texture->height);
	__sync_synchronize();
}

/*
==============
Texture_Unload
==============
*/
void Texture_Unload( ps2texture_t* texture )
{
	if (texture->name == INTENSITY_TEXTURE)
	{
		g_iIntensityClut = 0;
		return;
	}

	texture->vram = texture->clut = 0;
	memset(texture->rgbVRAM, 0, sizeof(texture->rgbVRAM));
	memset(texture->mipVRAM, 0, sizeof(texture->mipVRAM));

	for (int i = 0; i < g_nTexturePages; i++)
	{
		for (int j = 0; j < TEXTURE_BLOCKS_PER_PAGE; j++)
		{
			if (g_pTexturePages[i][j] == texture)
				g_pTexturePages[i][j] = NULL;
		}
	}
}

/*
============
Texture_Size
============
*/
void Texture_Size( ps2texture_t* texture, int width, int height )
{
	texture->width = width;
	texture->height = height;
	texture->logWidth = Texture_Log2(width);
	texture->logHeight = Texture_Log2(height);
	texture->mipmaps = 0;
	texture->bufferWidth = width >> 6;
	if (!texture->bufferWidth)
		texture->bufferWidth = 1;

	Texture_Unload(texture);
}

/*
==================
Texture_SetIndexed
==================
*/
void Texture_SetIndexed( ps2texture_t* texture, unsigned char* pixels )
{
	texture->inuse = 1;
	texture->format = TEXTURE_PSMT8;
	texture->size = texture->width * texture->height;

	if (!((uintptr_t)pixels & 15))
		texture->pixels = pixels;

	if (texture->bufferWidth & 1)
		texture->bufferWidth++;
}

/*
===============
Texture_SetRGBA
===============
*/
void Texture_SetRGBA( ps2texture_t* texture, unsigned char* pixels )
{
	texture->inuse = 1;
	texture->format = TEXTURE_PSMCT32;
	texture->size = texture->width * texture->height * 4;

	if (!((uintptr_t)pixels & 15))
		texture->pixels = pixels;

	if (texture->separateRGB)
	{
		texture->format = TEXTURE_PSMT8;
		texture->size = texture->width * texture->height;
		Texture_ConvertRGB(texture);
	}
}

/*
==================
Texture_SetPS2RGBA
==================
*/
void Texture_SetPS2RGBA( ps2texture_t* texture, unsigned char* pixels )
{
	Texture_SetRGBA(texture, pixels);
}

/*
=================
Texture_SetMipmap
=================
*/
void Texture_SetMipmap( ps2texture_t* texture, int level, int width, int height, unsigned char* pixels )
{
	texture->mipWidth[level] = width;
	texture->mipHeight[level] = height;
	texture->mipBufferWidth[level] = width >> 6;

	if (!texture->mipBufferWidth[level])
		texture->mipBufferWidth[level] = 1;

	if (texture->mipBufferWidth[level] & 1)
		texture->mipBufferWidth[level]++;

	if (texture->mipmaps < level + 1)
		texture->mipmaps = level + 1;

	if (!((uintptr_t)pixels & 15))
		texture->mipPixels[level] = pixels;
}

/*
===================
Texture_UpdateImage
===================
*/
void Texture_UpdateImage( ps2texture_t* texture, unsigned char* pixels )
{
	texture->pixels = pixels;

	if (texture->separateRGB)
		Texture_ConvertRGB(texture);
}

/*
==================
Texture_SetPalette
==================
*/
void Texture_SetPalette( ps2texture_t* texture, unsigned char* palette )
{
	if (!((uintptr_t)palette & 15))
		texture->palette = palette;
}

/*
=================
Texture_EmitState
=================
*/
uint64_t* Texture_EmitState( ps2texture_t* texture, uint64_t* packet )
{
	if (texture->separateRGB)
		return Texture_BuildState(packet, texture->rgbVRAM[0], texture->bufferWidth, texture->format,
			texture->logWidth, texture->logHeight, g_iIntensityClut, 4, texture->minFilter,
			texture->magFilter, 0, 0, 0, NULL, NULL, 1);

	if (texture->format)
		return Texture_BuildState(packet, texture->vram, texture->bufferWidth, texture->format,
			texture->logWidth, texture->logHeight, texture->clut, 4, texture->minFilter,
			texture->magFilter, texture->mipmaps, texture->lodScale, texture->lodBias,
			texture->mipVRAM, texture->mipBufferWidth, 1);

	return Texture_BuildState(packet, texture->vram, texture->bufferWidth, 0, texture->logWidth,
		texture->logHeight, 0, 0, texture->minFilter, texture->magFilter, 0, 0, 0, NULL, NULL, 1);
}

/*
===================
Texture_EmitChannel
===================
*/
uint64_t* Texture_EmitChannel( ps2texture_t* texture, uint64_t* packet, int channel )
{
	switch (channel)
	{
	case 0:
		g_iGsFrameMask = 0xff00ffff;
		break;
	case 1:
		g_iGsFrameMask = 0xffff00ff;
		break;
	case 2:
		g_iGsFrameMask = 0xffffff00;
		break;
	}

	return Texture_BuildChannelState(packet, texture->rgbVRAM[channel], texture->bufferWidth,
		texture->format, texture->logWidth, texture->logHeight, g_iIntensityClut, 4,
		texture->minFilter, texture->magFilter, 0, 0, 0, NULL, NULL, 0);
}

/*
=======================
Texture_GetUploadBuffer
=======================
*/
uint64_t* Texture_GetUploadBuffer( void )
{
	if (g_iTextureUploadBuffer == 1)
	{
		g_iTextureUploadBuffer = 0;
		return (uint64_t*)0x70001000;
	}

	g_iTextureUploadBuffer = 1;
	return (uint64_t*)0x70000000;
}

/*
====================
Texture_SubmitUpload
====================
*/
void Texture_SubmitUpload( uint64_t* begin, uint64_t* end )
{
	if (begin < end)
	{
		end[0] = 0x8000000070000000ULL;
		__sync_synchronize();

		GS_DMA_STAT = 4;
		GS_DMA_QWC = 0;
		GS_DMA_MADR = 0;
		GS_DMA_TADR = (uintptr_t)begin | 0x80000000;
		GS_DMA_CHCR = 0x105;
		__sync_synchronize();
	}
}

/*
=================
Texture_UploadRGB
=================
*/
void Texture_UploadRGB( ps2texture_t* texture )
{
	uint64_t* begin = Texture_GetUploadBuffer();
	uint64_t* end = begin;

	g_OldTextureVRAM[1] = g_iIntensityClut;

	for (int i = 0; i < 3; i++)
		g_OldTextureVRAM[i + 2] = texture->rgbVRAM[i];

	for (int attempt = 0; attempt < 2; attempt++)
	{
		if (!g_iIntensityClut)
			Texture_AllocBlocks(g_pTextures + INTENSITY_TEXTURE, &g_iIntensityClut, 16, 16, 0);

		for (int i = 0; i < 3; i++)
		{
			if (!texture->rgbVRAM[i])
				Texture_AllocBlocks(texture, &texture->rgbVRAM[i], texture->width, texture->height, texture->format);
		}

		if (attempt == 0 && (!g_iIntensityClut || !texture->rgbVRAM[0] || !texture->rgbVRAM[1] || !texture->rgbVRAM[2]))
			Texture_AllocImagePages(Texture_PowerOfTwo(3 * texture->width + 32),
				Texture_PowerOfTwo(texture->height + 32), texture->format);
		else
			break;
	}

	if (g_iIntensityClut != g_OldTextureVRAM[1])
		end = Texture_BuildUpload(end, g_iIntensityClut, 1, 0, 16, 16, (unsigned char*)g_pIntensityPalette);

	for (int i = 0; i < 3; i++)
	{
		if (texture->rgbVRAM[i] != g_OldTextureVRAM[i + 2])
			end = Texture_BuildUpload(end, texture->rgbVRAM[i], texture->bufferWidth, texture->format,
				texture->width, texture->height, texture->rgb[i]);
	}

	Texture_SubmitUpload(begin, end);
}

/*
===================
Texture_UploadImage
===================
*/
void Texture_UploadImage( ps2texture_t* texture )
{
	if (!texture->inuse)
		return;

	uint64_t* begin = Texture_GetUploadBuffer();
	uint64_t* end = begin;

	if (texture->format)
	{
		g_OldTextureVRAM[0] = texture->vram;
		g_OldTextureVRAM[1] = texture->clut;

		for (int i = 0; i < MAX_TEXTURE_MIPMAPS; i++)
			g_OldTextureVRAM[i + 2] = texture->mipVRAM[i];

		for (int attempt = 0; attempt < 2; attempt++)
		{
			if (!texture->clut)
				Texture_AllocBlocks(texture, &texture->clut, 16, 16, 0);

			if (!texture->vram)
				Texture_AllocBlocks(texture, &texture->vram, texture->width, texture->height, texture->format);

			int i;

			for (i = 0; i < MAX_TEXTURE_MIPMAPS; i++)
			{
				if (texture->mipPixels[i] && !texture->mipVRAM[i])
					Texture_AllocBlocks(texture, &texture->mipVRAM[i], texture->mipWidth[i], texture->mipHeight[i], texture->format);
			}

			if (attempt)
				break;

			if (texture->clut && texture->vram)
			{
				for (i = 0; i < MAX_TEXTURE_MIPMAPS; i++)
				{
					if (texture->mipPixels[i] && !texture->mipVRAM[i])
						break;
				}

				if (i == MAX_TEXTURE_MIPMAPS)
					break;
			}

			Texture_AllocPages(2 * ((texture->width + 127) / 128) * ((texture->height + 63) / 64));
		}

		if (texture->clut != g_OldTextureVRAM[1])
			end = Texture_BuildUpload(end, texture->clut, 1, 0, 16, 16, texture->palette);

		if (texture->vram != g_OldTextureVRAM[0])
			end = Texture_BuildUpload(end, texture->vram, texture->bufferWidth, texture->format,
				texture->width, texture->height, texture->pixels);

		for (int i = 0; i < MAX_TEXTURE_MIPMAPS; i++)
		{
			if (texture->mipVRAM[i] != g_OldTextureVRAM[i + 2])
				end = Texture_BuildUpload(end, texture->mipVRAM[i], texture->mipBufferWidth[i],
					texture->format, texture->mipWidth[i], texture->mipHeight[i], texture->mipPixels[i]);
		}
	}
	else if (!texture->vram)
	{
		Texture_AllocBlocks(texture, &texture->vram, texture->width, texture->height, 0);
		end = Texture_BuildUpload(end, texture->vram, texture->bufferWidth, 0,
			texture->width, texture->height, texture->pixels);
	}

	Texture_SubmitUpload(begin, end);
}

/*
================
Texture_SplitRGB
================
*/
void Texture_SplitRGB( const unsigned char* src, unsigned char* red,
	unsigned char* green, unsigned char* blue, int count )
{
	__asm__ __volatile__(
		".set push\n"
		".set noreorder\n"
		"1:\n"
		"lq		$9, 0(%0)\n"
		"lq		$10, 16(%0)\n"
		"lq		$11, 32(%0)\n"
		"lq		$12, 48(%0)\n"
		"ppacb	$13, $10, $9\n"
		"ppacb	$14, $12, $11\n"
		"ppacb	$15, $14, $13\n"
		"psrlh	$13, $13, 8\n"
		"psrlh	$14, $14, 8\n"
		"sq		$15, 0(%1)\n"
		"ppacb	$15, $14, $13\n"
		"sq		$15, 0(%3)\n"
		"psrlh	$9, $9, 8\n"
		"psrlh	$10, $10, 8\n"
		"psrlh	$11, $11, 8\n"
		"psrlh	$12, $12, 8\n"
		"ppacb	$13, $10, $9\n"
		"ppacb	$14, $12, $11\n"
		"ppacb	$15, $14, $13\n"
		"sq		$15, 0(%2)\n"
		"addi	%4, %4, -16\n"
		"addi	%0, %0, 64\n"
		"addi	%1, %1, 16\n"
		"addi	%2, %2, 16\n"
		"addi	%3, %3, 16\n"
		"bgtz	%4, 1b\n"
		"nop\n"
		".set pop\n"
		: "+r" (src), "+r" (red), "+r" (green), "+r" (blue), "+r" (count)
		: : "$9", "$10", "$11", "$12", "$13", "$14", "$15", "memory");
}

/*
=====================
Texture_UploadCurrent
=====================
*/
void Texture_UploadCurrent( void )
{
	if (g_pCurrentTexture->separateRGB)
		Texture_UploadRGB(g_pCurrentTexture);
	else
		Texture_UploadImage(g_pCurrentTexture);
}

/*
===================
Texture_PrepareDraw
===================
*/
uint64_t* Texture_PrepareDraw( uint64_t* packet )
{
	uint64_t* end = Texture_EmitState(g_pCurrentTexture, packet + 2);
	int quadwords = (end - packet) / 2 - 1;

	if (quadwords < 2)
		return packet;

	packet[0] = 0x8000000010000000ULL | quadwords;
	packet[1] = (uint64_t)(0x51000000 | quadwords) << 32;

	return end;
}

/*
============
Texture_Bind
============
*/
void Texture_Bind( unsigned int, unsigned int name )
{
	g_pCurrentTexture = g_pTextures + name;
}

/*
==================
Texture_ColorTable
==================
*/
void Texture_ColorTable( unsigned int, unsigned int, int, unsigned int format, unsigned int, unsigned char* palette )
{
	if (format == GL_PS2_RGBA)
		Texture_SetPalette(g_pCurrentTexture, palette);
}

/*
===============
Texture_Image2D
===============
*/
void Texture_Image2D( unsigned int, int level, int, int width, int height, int,
	unsigned int format, unsigned int, unsigned char* pixels )
{
	if (level == 0)
	{
		Texture_Size(g_pCurrentTexture, width, height);

		switch (format)
		{
		case GL_COLOR_INDEX:
			Texture_SetIndexed(g_pCurrentTexture, pixels);
			break;
		case GL_RGBA:
			Texture_SetRGBA(g_pCurrentTexture, pixels);
			break;
		case GL_PS2_RGBA:
			Texture_SetPS2RGBA(g_pCurrentTexture, pixels);
			break;
		}
	}
	else if (format == GL_COLOR_INDEX)
	{
		Texture_SetMipmap(g_pCurrentTexture, level - 1, width, height, pixels);
	}
}

/*
==================
Texture_SubImage2D
==================
*/
void Texture_SubImage2D( unsigned int, int, int, int, int, int, unsigned int, unsigned int, unsigned char* pixels )
{
	Texture_UpdateImage(g_pCurrentTexture, pixels);
}

/*
==================
Texture_Parameterf
==================
*/
void Texture_Parameterf( unsigned int, unsigned int parameter, float value )
{
	switch (parameter)
	{
	case GL_TEXTURE_MIN_FILTER:
		switch ((int)value)
		{
		case GL_NEAREST:
			g_pCurrentTexture->minFilter = 0;
			break;
		case GL_LINEAR:
			g_pCurrentTexture->minFilter = 1;
			break;
		case GL_NEAREST_MIPMAP_NEAREST:
			g_pCurrentTexture->minFilter = 2;
			break;
		case GL_LINEAR_MIPMAP_NEAREST:
			g_pCurrentTexture->minFilter = 3;
			break;
		case GL_NEAREST_MIPMAP_LINEAR:
			g_pCurrentTexture->minFilter = 4;
			break;
		case GL_LINEAR_MIPMAP_LINEAR:
			g_pCurrentTexture->minFilter = 5;
			break;
		}

		break;
	case GL_TEXTURE_MAG_FILTER:
		if ((int)value == GL_NEAREST)
			g_pCurrentTexture->magFilter = 0;
		else if ((int)value == GL_LINEAR)
			g_pCurrentTexture->magFilter = 1;

		break;
	case GL_TEXTURE_WRAP_S:
		if (value == GL_REPEAT)
			g_iGsWrapS = 0;
		else if (value == GL_CLAMP)
			g_iGsWrapS = 1;

		break;
	case GL_TEXTURE_WRAP_T:
		if (value == GL_REPEAT)
			g_iGsWrapT = 0;
		else if (value == GL_CLAMP)
			g_iGsWrapT = 1;

		break;
	case GL_PS2_SEPARATE_RGB:
		g_pCurrentTexture->separateRGB = 1;
		break;
	}
}

/*
============
Texture_Envf
============
*/
void Texture_Envf( unsigned int, unsigned int, float value )
{
	switch ((int)value)
	{
	case GL_MODULATE:
		g_iTextureEnv = 0;
		break;
	case GL_REPLACE:
		g_iTextureEnv = 1;
		break;
	case GL_ALPHA:
		g_iTextureEnv = 2;
		break;
	}
}

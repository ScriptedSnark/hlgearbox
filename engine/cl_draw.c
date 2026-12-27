//
// cl_draw.c
//

typedef float vec3_t[3];
#include "const.h"
#include "wrect.h"
#include "cl_draw.h"
#include "console.h"
#include "gl_draw.h"
#include "host.h"
#include "render.h"
#include "sys.h"
#include "vid.h"
#include "zone.h"

#include <GL/gl.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "../Gbx/Jade/Memory.h"

typedef struct spritelist_s
{
	model_t* pSprite;
	char* pName;
	int frameCount;
} SPRITELIST;

SPRITELIST* gSpriteList;
int gSpriteCount;

msprite_t* gpSprite;

#define SPR_MAX_SPRITES		128

cvar_t gl_spriteblend = { "gl_spriteblend", "1" };

// Crosshair sprite and colors
int ghCrosshair[MAX_LOCAL_CLIENTS];
wrect_t gCrosshairRc[MAX_LOCAL_CLIENTS];
int gCrosshairR[MAX_LOCAL_CLIENTS];
int gCrosshairG[MAX_LOCAL_CLIENTS];
int gCrosshairB[MAX_LOCAL_CLIENTS];

/*
===============
SetCrosshair
===============
*/
void SetCrosshair( int hspr, wrect_t rc, int r, int g, int b, int localClient )
{
	ghCrosshair[localClient] = hspr;
	gCrosshairRc[localClient] = rc;
	gCrosshairR[localClient] = r;
	gCrosshairG[localClient] = g;
	gCrosshairB[localClient] = b;
}

/*
===============
DrawCrosshair

Draw the crosshair
===============
*/
void DrawCrosshair( int x, int y, int localClient )
{
	wrect_t* prc = &gCrosshairRc[localClient];

	if (!ghCrosshair[localClient])
		return;

	SPR_Set(ghCrosshair[localClient], gCrosshairR[localClient], gCrosshairG[localClient], gCrosshairB[localClient]);
	SPR_DrawAdditive(0, x - (prc->right - prc->left) / 2, y - (prc->bottom - prc->top) / 2, prc);
}

int gSpriteMipMap = 1;

/*
===============
SPR_Load

Loads a sprite by name
A maximum of 256 HUD sprites can be loaded at the same time
===============
*/
int SPR_Load( const char* pTextureName )
{
	int i;

	if (!pTextureName)
		return 0;

	if (!gSpriteList || gSpriteCount <= 0)
		return 0;

	//
	// Find a free model slot spot

	for (i = 0; i < gSpriteCount; i++)
	{
		if (!gSpriteList[i].pSprite)
		{
			Jade_PushMemoryHint();
			Jade_SetMemoryHint(MEMORY_LONG_LIVED);
			gSpriteList[i].pName = (char*)malloc(strlen(pTextureName) + 1);
			Jade_PopMemoryHint();
			strcpy(gSpriteList[i].pName, pTextureName);
		}

		if (!strcasecmp(pTextureName, gSpriteList[i].pName))
			break; // Found one
	}

	if (i >= gSpriteCount)
	{
		Sys_Error("cannot allocate more than %d HUD sprites\n", SPR_MAX_SPRITES);
		return 0;
	}

	gSpriteMipMap = 0;

	gSpriteList[i].pSprite = Mod_ForName(pTextureName, 0);

	gSpriteMipMap = 1;

	if (gSpriteList[i].pSprite)
	{
		gSpriteList[i].frameCount = ModelFrameCount(gSpriteList[i].pSprite);
		return i + 1;
	}

	return 0;
}

/*
===============
SPR_Shutdown
===============
*/
void SPR_Shutdown( void )
{
	int i;

	if (!host_initialized)
		return;

	if (gSpriteList)
	{
		for (i = 0; i < gSpriteCount; i++)
		{
			if (gSpriteList[i].pSprite)
				Mod_UnloadSpriteTextures(gSpriteList[i].pSprite);

			if (gSpriteList[i].pName)
				free(gSpriteList[i].pName);
		}

		free(gSpriteList);
	}

	gSpriteList = NULL;
	gSpriteCount = 0;
	gpSprite = NULL;
}

/*
===============
SPR_Get
===============
*/
SPRITELIST* SPR_Get( int hSprite )
{
	int spriteIndex;

	spriteIndex = hSprite - 1;

	if (spriteIndex < 0 || spriteIndex >= gSpriteCount)
		return NULL;

	return &gSpriteList[spriteIndex];
}

/*
===============
SPR_Pointer
===============
*/
msprite_t* SPR_Pointer( SPRITELIST* pList )
{
	return (msprite_t*)pList->pSprite->cache.data;
}

/*
===============
SPR_Init
===============
*/
void SPR_Init( int localClient )
{
	int listSize;

	ghCrosshair[localClient] = 0;

	if (gSpriteList || localClient != 0)
		return;

	gSpriteCount = SPR_MAX_SPRITES;

	listSize = SPR_MAX_SPRITES * sizeof(SPRITELIST);
	Jade_PushMemoryHint();
	Jade_SetMemoryHint(MEMORY_LONG_LIVED);
	gSpriteList = (SPRITELIST*)malloc(listSize);
	Jade_PopMemoryHint();
	memset(gSpriteList, 0, listSize);

	gpSprite = NULL;
}

/*
===============
R_GetSpriteFrame
===============
*/
mspriteframedesc_t* R_GetSpriteFrame( msprite_t* pSprite, int frame )
{
	if ((frame >= pSprite->numframes) || (frame < 0))
	{
		Con_Printf("Sprite: no such frame %d\n", frame);
		frame = 0;
	}

	return &pSprite->frames[frame];
}

/*
===============
SPR_Frames

Gets the number of frames in the sprite
===============
*/
int SPR_Frames( int hSprite )
{
	SPRITELIST* pList;

	pList = SPR_Get(hSprite);
	if (pList)
		return pList->frameCount;
	return 0;
}

/*
===============
SPR_Width

Gets the width of a given sprite frame
===============
*/
int SPR_Width( int hSprite, int frame )
{
	mspriteframedesc_t* pFrame;
	SPRITELIST* pList;
	msprite_t* pSprite;

	pList = SPR_Get(hSprite);
	if (pList)
	{
		pSprite = SPR_Pointer(pList);
		pFrame = R_GetSpriteFrame(pSprite, frame);
		if (pFrame)
			return pFrame->frame->width;
	}

	return 0;
}

/*
===============
SPR_Height

Gets the height of a given sprite frame
===============
*/
int SPR_Height( int hSprite, int frame )
{
	mspriteframedesc_t* pFrame;
	SPRITELIST* pList;
	msprite_t* pSprite;

	pList = SPR_Get(hSprite);
	if (pList)
	{
		pSprite = SPR_Pointer(pList);
		pFrame = R_GetSpriteFrame(pSprite, frame);
		if (pFrame)
			return pFrame->frame->height;
	}

	return 0;
}

/*
=============
UnpackPalette
=============
*/
void UnpackPalette( unsigned short* pDest, unsigned short* pSource, int r, int g, int b )
{
}

/*
===============
SPR_Set

Sets the sprite to draw, and its color
===============
*/
void SPR_Set( int hSprite, int r, int g, int b )
{
	SPRITELIST* pList;

	pList = SPR_Get(hSprite);
	if (pList)
	{
		gpSprite = SPR_Pointer(pList);
		if (gpSprite)
		{
			glColor4f(r * (1.0f / 255.0f), g * (1.0f / 255.0f), b * (1.0f / 255.0f), 1.0f);
		}
	}
}

/*
===============
SPR_Draw

Precondition: SPR_Set has already been called for a sprite
Draws the currently active sprite to the screen,
at position(x, y), where(0, 0) is the top left - hand corner of the screen
===============
*/
void SPR_Draw( int frame, int x, int y, const wrect_t* prc )
{
	mspriteframedesc_t* pFrame;

	if (gpSprite == NULL)
		return;

	if (x >= (int)vid.width || y >= (int)vid.height)
		return;

	pFrame = R_GetSpriteFrame(gpSprite, frame);
	if (pFrame == NULL)
		Sys_Error("SPR_Draw error:  invalid frame");

	Draw_SpriteFrame(pFrame, x, y, prc);
}

/*
===============
SPR_DrawHoles

Precondition: SPR_Set has already been called for a sprite
Draws the currently active sprite to the screen
Color index #255 is treated as transparent
===============
*/
void SPR_DrawHoles( int frame, int x, int y, const wrect_t* prc )
{
	mspriteframedesc_t* pFrame;

	if (gpSprite == NULL)
		return;

	if (x >= (int)vid.width || y >= (int)vid.height)
		return;

	pFrame = R_GetSpriteFrame(gpSprite, frame);

	Draw_SpriteFrameHoles(pFrame, x, y, prc);
}

/*
===============
SPR_DrawAdditive

Precondition: SPR_Set has already been called for a sprite
Draws the currently active sprite to the screen, adding it's color values to the background
===============
*/
void SPR_DrawAdditive( int frame, int x, int y, const wrect_t* prcSubRect )
{
	mspriteframedesc_t* pFrame;

	if (gpSprite == NULL)
		return;

	if (x >= (int)vid.width || y >= (int)vid.height)
		return;

	pFrame = R_GetSpriteFrame(gpSprite, frame);

	Draw_SpriteFrameAdditive(pFrame, x, y, prcSubRect);
}

/*
===============
SPR_EnableScissor

Creates a clipping rectangle
No pixels will be drawn outside the specified area
Will stay in effect until either the next frame, or SPR_DisableScissor is called
===============
*/
void SPR_EnableScissor( int x, int y, int width, int height )
{
	EnableScissorTest(x, y, width, height);
}

/*
===============
SPR_DisableScissor

Disables the effect of an SPR_EnableScissor call
===============
*/
void SPR_DisableScissor( void )
{
	DisableScissorTest();
}

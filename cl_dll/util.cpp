/***
*
*	Copyright (c) 1999, Valve LLC. All rights reserved.
*	
*	This product contains software technology licensed from Id 
*	Software, Inc. ("Id Technology").  Id Technology (c) 1996 Id Software, Inc. 
*	All Rights Reserved.
*
*   Use, distribution, and modification of this source code and/or resulting
*   object code is restricted to non-commercial enhancements to products from
*   Valve LLC.  All other use, distribution, or modification is prohibited
*   without written permission from Valve LLC.
*
****/
//
// util.cpp
//
// implementation of class-less helper functions
//

#include <stdio.h>
#include <stdlib.h>
#include <math.h>

#include "hud.h"
#include "util.h"
#include <string.h>

#define HUD_RANDOM_MULTIPLIER	1103515245U
#define HUD_RANDOM_INCREMENT	12345U
#define HUD_RANDOM_MAX		0x7FFFFFFF

unsigned int g_uiHudRandomSeed = 1;

HSPRITE LoadSprite( const char *pszName )
{
	int i;
	char sz[256]; 

	if (gHUD[0].m_scrinfo.iWidth < 512)
		i = 320;
	else
		i = 640;

	sprintf(sz, pszName, i);

	return SPR_Load(sz);
}

int HUD_Random( void )
{
	g_uiHudRandomSeed = g_uiHudRandomSeed * HUD_RANDOM_MULTIPLIER + HUD_RANDOM_INCREMENT;

	return g_uiHudRandomSeed & HUD_RANDOM_MAX;
}


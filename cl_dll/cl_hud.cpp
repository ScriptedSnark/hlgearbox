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
// cl_hud.cpp
//
// implementation of CHud class
//

#include "hud.h"
#include "util.h"
#include <string.h>
#include <stdio.h>
#include "parsemsg.h"
#include "../Gbx/Jade/Memory.h"

extern client_sprite_t *GetSpriteList(client_sprite_t *pList, const char *psz, int iRes, int iCount);

//DECLARE_MESSAGE(m_Logo, Logo)
int __MsgFunc_Logo( int localClient, const char *pszName, int iSize, void *pbuf )
{
	CHud *hud = HudForClient( localClient );
	return hud ? hud->MsgFunc_Logo( localClient, pszName, iSize, pbuf ) : 0;
}

//DECLARE_MESSAGE(m_Logo, Logo)
int __MsgFunc_ResetHUD( int localClient, const char *pszName, int iSize, void *pbuf )
{
	CHud *hud = HudForClient( localClient );
	return hud ? hud->MsgFunc_ResetHUD( localClient, pszName, iSize, pbuf ) : 0;
}

int __MsgFunc_InitHUD( int localClient, const char *pszName, int iSize, void *pbuf )
{
	CHud *hud = HudForClient( localClient );
	if ( !hud )
		return 0;
	hud->MsgFunc_InitHUD( localClient, pszName, iSize, pbuf );
	return 1;
}

int __MsgFunc_SetFOV( int localClient, const char *pszName, int iSize, void *pbuf )
{
	CHud *hud = HudForClient( localClient );
	return hud ? hud->MsgFunc_SetFOV( localClient, pszName, iSize, pbuf ) : 0;
}

int __MsgFunc_Concuss( int localClient, const char *pszName, int iSize, void *pbuf )
{
	CHud *hud = HudForClient( localClient );
	return hud ? hud->MsgFunc_Concuss( localClient, pszName, iSize, pbuf ) : 0;
}

int __MsgFunc_GameMode( int localClient, const char *pszName, int iSize, void *pbuf )
{
	CHud *hud = HudForClient( localClient );
	return hud ? hud->MsgFunc_GameMode( localClient, pszName, iSize, pbuf ) : 0;
}

int __MsgFunc_HudColor( int localClient, const char *pszName, int iSize, void *pbuf )
{
	CHud *hud = HudForClient( localClient );
	return hud ? hud->MsgFunc_HudColor( localClient, pszName, iSize, pbuf ) : 0;
}

// This is called every time the DLL is loaded
void CHud :: Init( int localClient )
{
	m_iHudRed = 255;
	m_iHudGreen = 160;
	m_iHudBlue = 0;

	HOOK_MESSAGE( Logo );
	HOOK_MESSAGE( ResetHUD );
	HOOK_MESSAGE( GameMode );
	HOOK_MESSAGE( InitHUD );
	HOOK_MESSAGE( SetFOV );
	HOOK_MESSAGE( Concuss );
	HOOK_MESSAGE( HudColor );

	m_iLogo = 0;
	m_iFOV = 0;

	CVAR_CREATE( "zoom_sensitivity_ratio", "1.2", 0, localClient );
	CVAR_CREATE( "default_fov", "90", 0, localClient );

	m_pSpriteList = NULL;

	// Clear any old HUD list
	if ( m_pHudList )
	{
		HUDLIST *pList;
		while ( m_pHudList )
		{
			pList = m_pHudList;
			m_pHudList = m_pHudList->pNext;
			free( pList );
		}
		m_pHudList = NULL;
	}

	// In case we get messages before the first update -- time will be valid
	m_flTime = 1.0;

	m_Ammo.Init( localClient );
	m_Health.Init( localClient );
	m_Geiger.Init( localClient );
	m_Train.Init( localClient );
	m_Battery.Init( localClient );
	m_Flash.Init( localClient );
	m_Crouch.Init( localClient );
	m_Message.Init( localClient );
	m_Scoreboard.Init( localClient );
	m_MOTD.Init( localClient );
	m_StatusBar.Init( localClient );
	m_DeathNotice.Init( localClient );
	m_AmmoSecondary.Init( localClient );
	m_TextMessage.Init( localClient );
	m_StatusIcons.Init( localClient );
	m_ISlave.Init( localClient );
	m_Button.Init( localClient );

	m_SayText.Init( localClient );
	m_Menu.Init( localClient );

	MsgFunc_ResetHUD( localClient, 0, 0, NULL );
}

// CHud destructor
// cleans up memory allocated for m_rg* arrays
CHud :: ~CHud()
{
	free( m_rghSprites );
	free( m_rgrcRects );
	free( m_rgszSpriteNames );
}

// GetSpriteIndex()
// searches through the sprite list loaded from hud.txt for a name matching SpriteName
// returns an index into the gHUD.m_rghSprites[] array
// returns 0 if sprite not found
int CHud :: GetSpriteIndex( const char *SpriteName )
{
	// look through the loaded sprite name list for SpriteName
	for ( int i = 0; i < m_iSpriteCount; i++ )
	{
		if ( strncmp( SpriteName, m_rgszSpriteNames + (i * MAX_SPRITE_NAME_LENGTH), MAX_SPRITE_NAME_LENGTH ) == 0 )
			return i;
	}

	return -1; // invalid sprite
}

void CHud :: VidInit( int localClient )
{
	m_scrinfo.iSize = sizeof(m_scrinfo);
	GetScreenInfo(&m_scrinfo);

	// ----------
	// Load Sprites
	// ---------
//	m_hsprFont = LoadSprite("sprites/%d_font.spr");

	m_hsprLogo = 0;

	m_iRes = ScreenWidth < 512 ? 320 : 640;
	int fLoadList = !m_pSpriteList;
	// Only load this once
	// we need to load the hud.txt, and all sprites within
	if ( fLoadList )
	{
		client_sprite_t *pSpriteList = SPR_GetList( "sprites/hud.txt", &m_iSpriteCountAllRes );
		if ( !pSpriteList )
			return;

		// count the number of sprites of the appropriate res
		int iSpriteCount = 0;
		for ( int i = 0; i < m_iSpriteCountAllRes; i++ )
		{
			if ( pSpriteList[i].iRes == m_iRes )
				iSpriteCount++;
		}

		if ( !iSpriteCount )
			return;

		// allocated memory for sprite handle arrays
		HSPRITE *pSprites = (HSPRITE *)malloc( iSpriteCount * sizeof(HSPRITE) );
		wrect_t *pRects = (wrect_t *)malloc( iSpriteCount * sizeof(wrect_t) );
		char *pszNames = (char *)malloc( iSpriteCount * MAX_SPRITE_NAME_LENGTH );
		if ( !pSprites || !pRects || !pszNames )
		{
			free( pSprites );
			free( pRects );
			free( pszNames );
			return;
		}

		free( m_rghSprites );
		free( m_rgrcRects );
		free( m_rgszSpriteNames );
		m_rghSprites = pSprites;
		m_rgrcRects = pRects;
		m_rgszSpriteNames = pszNames;
		m_iSpriteCount = iSpriteCount;
		m_pSpriteList = pSpriteList;
	}

	// we need to make sure all the sprites have been loaded (we've gone through a transition, or loaded a save game)
	int index = 0;
	client_sprite_t *p = m_pSpriteList;
	for ( int i = 0; i < m_iSpriteCountAllRes && index < m_iSpriteCount; i++, p++ )
	{
		if ( p->iRes == m_iRes )
		{
			char sz[256];
			sprintf( sz, "sprites/%s.spz", p->szSprite );
			m_rghSprites[index] = SPR_Load( sz );
			if ( fLoadList )
			{
				m_rgrcRects[index] = p->rc;
				strncpy( &m_rgszSpriteNames[index * MAX_SPRITE_NAME_LENGTH], p->szName, MAX_SPRITE_NAME_LENGTH );
			}
			index++;
		}
	}

	// assumption: number_1, number_2, etc, are all listed and loaded sequentially
	m_HUD_number_0 = GetSpriteIndex( "number_0" );

	m_iFontHeight = m_rgrcRects[m_HUD_number_0].bottom - m_rgrcRects[m_HUD_number_0].top;

	m_Ammo.VidInit( localClient );
	m_Health.VidInit( localClient );
	m_Geiger.VidInit( localClient );
	m_Train.VidInit( localClient );
	m_Battery.VidInit( localClient );
	m_Flash.VidInit( localClient );
	m_Crouch.VidInit( localClient );
	m_Message.VidInit( localClient );
	m_Scoreboard.VidInit( localClient );
	m_MOTD.VidInit( localClient );
	m_StatusBar.VidInit( localClient );
	m_DeathNotice.VidInit( localClient );
	m_SayText.VidInit( localClient );
	m_Menu.VidInit( localClient );
	m_AmmoSecondary.VidInit( localClient );
	m_TextMessage.VidInit( localClient );
	m_StatusIcons.VidInit( localClient );
	m_ISlave.VidInit( localClient );
	m_Button.VidInit( localClient );
}

int CHud::MsgFunc_Logo( int localClient, const char *pszName,  int iSize, void *pbuf)
{
	BEGIN_READ( pbuf, iSize );

	// update Train data
	m_iLogo = READ_BYTE();

	return 1;
}

int CHud::MsgFunc_SetFOV( int localClient, const char *pszName,  int iSize, void *pbuf)
{
	BEGIN_READ( pbuf, iSize );

	int newfov = READ_BYTE();
	int def_fov = CVAR_GET_FLOAT( "default_fov" );

	if ( newfov == 0 )
	{
		m_iFOV = def_fov;
	}
	else
	{
		m_iFOV = newfov;
	}

	// the clients fov is actually set in the client data update section of the hud

	// Set a new sensitivity
	if ( m_iFOV == def_fov )
	{
		// reset to saved sensitivity
		m_flMouseSensitivity = 0;
	}
	else
	{
		// set a new sensitivity that is proportional to the change from the FOV default
		m_flMouseSensitivity = CVAR_GET_FLOAT("sensitivity") * ((float)newfov / (float)def_fov) * CVAR_GET_FLOAT("zoom_sensitivity_ratio");
	}

	return 1;
}


void CHud::AddHudElem(CHudBase *phudelem)
{
	HUDLIST *pdl, *ptemp;

//phudelem->Think();

	if (!phudelem)
		return;

	pdl = (HUDLIST *)malloc(sizeof(HUDLIST));
	if (!pdl)
		return;

	memset(pdl, 0, sizeof(HUDLIST));
	pdl->p = phudelem;

	if (!m_pHudList)
	{
		m_pHudList = pdl;
		return;
	}

	ptemp = m_pHudList;

	while (ptemp->pNext)
		ptemp = ptemp->pNext;

	ptemp->pNext = pdl;
}

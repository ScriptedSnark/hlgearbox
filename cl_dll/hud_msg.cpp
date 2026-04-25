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
//  hud_msg.cpp
//

#include "hud.h"
#include "util.h"
#include "parsemsg.h"

/// USER-DEFINED SERVER MESSAGE HANDLERS

int CHud :: MsgFunc_ResetHUD( int localClient, const char *pszName, int iSize, void *pbuf )
{
	// clear all hud data
	HUDLIST *pList = m_pHudList;

	while ( pList )
	{
		if ( pList->p )
			pList->p->Reset( localClient );
		pList = pList->pNext;
	}

	// reset concussion effect
	m_iConcussionEffect = 0;

	// reset sensitivity
	m_flMouseSensitivity = 0;

	return 1;
}

void CHud :: MsgFunc_InitHUD( int localClient, const char *pszName, int iSize, void *pbuf )
{
	// prepare all hud data
	HUDLIST *pList = m_pHudList;

	while (pList)
	{
		if ( pList->p )
			pList->p->InitHUDData( localClient );
		pList = pList->pNext;
	}
}


int CHud :: MsgFunc_GameMode( int localClient, const char *pszName, int iSize, void *pbuf )
{
	BEGIN_READ( pbuf, iSize );
	m_Teamplay = READ_BYTE();

	return 1;
}

int CHud::MsgFunc_HudColor( int localClient, const char *pszName, int iSize, void *pbuf )
{
	if ( iSize < 3 || !pbuf )
		return 0;

	BEGIN_READ( pbuf, iSize );

	m_iHudRed = READ_BYTE();
	m_iHudGreen = READ_BYTE();
	m_iHudBlue = READ_BYTE();

	return 1;
}


int CHud :: MsgFunc_Damage( int localClient, const char *pszName, int iSize, void *pbuf )
{
	int		armor, blood;
	Vector	from;
	int		i;
	float	count;
	
	BEGIN_READ( pbuf, iSize );
	armor = READ_BYTE();
	blood = READ_BYTE();

	for (i=0 ; i<3 ; i++)
		from[i] = READ_COORD();

	count = (blood * 0.5) + (armor * 0.5);

	if (count < 10)
		count = 10;

	// TODO: kick viewangles,  show damage visually

	return 1;
}

int CHud :: MsgFunc_Concuss( int localClient, const char *pszName, int iSize, void *pbuf )
{
	if ( iSize < 1 || !pbuf )
		return 0;
	BEGIN_READ( pbuf, iSize );
	m_iConcussionEffect = READ_BYTE();
	if ( m_iConcussionEffect )
		m_StatusIcons.EnableIcon( "dmg_concuss", m_iHudRed, m_iHudGreen, m_iHudBlue, localClient );
	else
		m_StatusIcons.DisableIcon( "dmg_concuss" );
	return 1;
}


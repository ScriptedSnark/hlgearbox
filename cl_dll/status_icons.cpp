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
// status_icons.cpp
//
#include "hud.h"
#include "util.h"
#include "parsemsg.h"
#include <string.h>

DECLARE_MESSAGE( m_StatusIcons, StatusIcon );

int CHudStatusIcons::Init( int localClient )
{
	HOOK_MESSAGE( StatusIcon );

	gHUD[localClient].AddHudElem( this );

	Reset( localClient );

	return 1;
}

int CHudStatusIcons::VidInit( int localClient )
{

	return 1;
}

void CHudStatusIcons::Reset( int localClient )
{
	memset( m_IconList, 0, sizeof m_IconList );
	m_iFlags &= ~HUD_ACTIVE;
}

// Draw status icons along the left-hand side of the screen
int CHudStatusIcons::Draw( float flTime, int localClient, int iDrawFlags )
{
	if ( !(iDrawFlags & (HUD_DRAW_CENTER | HUD_DRAW_WIDE_CENTER)) )
		return 1;

	// find starting position to draw from, along right-hand side of screen
	int x = 13;
	int y = ScreenHeight / 2;
	
	// loop through icon list, and draw any valid icons drawing up from the middle of screen
	for ( int i = 0; i < MAX_ICONSPRITES; i++ )
	{
		if ( m_IconList[i].spr )
		{
			y -= ( m_IconList[i].rc.bottom - m_IconList[i].rc.top ) + 5;
			
			SPR_Set( m_IconList[i].spr, m_IconList[i].r, m_IconList[i].g, m_IconList[i].b );
			SPR_DrawAdditive( 0, x, y, &m_IconList[i].rc );
		}
	}
	
	return 1;
}

// Message handler for StatusIcon message
// accepts five values:
//		byte   : TRUE = ENABLE icon, FALSE = DISABLE icon
//		string : the sprite name to display
//		byte   : red
//		byte   : green
//		byte   : blue
int CHudStatusIcons::MsgFunc_StatusIcon( int localClient, const char *pszName, int iSize, void *pbuf )
{
	if ( !pbuf || iSize < 3 )
		return 0;

	BEGIN_READ( pbuf, iSize );
	int bEnable = READ_BYTE();
	int iNameSize = iSize - 1 - (bEnable ? 3 : 0);
	if ( iNameSize > MAX_ICONSPRITENAME_LENGTH )
		iNameSize = MAX_ICONSPRITENAME_LENGTH;
	char *pszIconName = (char *)pbuf + 1;
	if ( iNameSize < 2 || !*pszIconName || !memchr( pszIconName, 0, iNameSize ) )
		return 0;

	char *pszNameFromMessage = READ_STRING();
	if ( bEnable )
	{
		int r = READ_BYTE();
		int g = READ_BYTE();
		int b = READ_BYTE();
		EnableIcon( pszNameFromMessage, r, g, b, localClient );
		m_iFlags |= HUD_ACTIVE;
	}
	else
	{
		DisableIcon( pszNameFromMessage );
	}

	return 1;
}

// add the icon to the icon list, and set it's drawing color
void CHudStatusIcons::EnableIcon( const char *pszIconName, unsigned char red, unsigned char green, unsigned char blue, int localClient )
{
	if ( !pszIconName[0] || strlen( pszIconName ) >= MAX_ICONSPRITENAME_LENGTH )
		return;

	// check to see if the sprite is in the current list
	int i;
	for ( i = 0; i < MAX_ICONSPRITES; i++ )
	{
		if ( !strcasecmp( m_IconList[i].szSpriteName, pszIconName ) )
			break;
	}

	if ( i == MAX_ICONSPRITES )
	{
		// icon not in list, so find an empty slot to add to
		for ( i = 0; i < MAX_ICONSPRITES; i++ )
		{
			if ( !m_IconList[i].spr )
				break;
		}
	}

	// if we've run out of space in the list, overwrite the first icon
	if ( i == MAX_ICONSPRITES )
	{
		i = 0;
	}

	// Load the sprite and add it to the list
	// the sprite must be listed in hud.txt
	int spr_index = gHUD[localClient].GetSpriteIndex( pszIconName );
	m_IconList[i].spr = gHUD[localClient].GetSprite( spr_index );
	if ( spr_index >= 0 )
		m_IconList[i].rc = gHUD[localClient].GetSpriteRect( spr_index );
	m_IconList[i].r = red;
	m_IconList[i].g = green;
	m_IconList[i].b = blue;
	strcpy( m_IconList[i].szSpriteName, pszIconName );
}

void CHudStatusIcons::DisableIcon( const char *pszIconName )
{
	// find the sprite is in the current list
	for ( int i = 0; i < MAX_ICONSPRITES; i++ )
	{
		if ( !strcasecmp( m_IconList[i].szSpriteName, pszIconName ) )
		{
			// clear the item from the list
			memset( &m_IconList[i], 0, sizeof(icon_sprite_t) );
			return;
		}
	}
}

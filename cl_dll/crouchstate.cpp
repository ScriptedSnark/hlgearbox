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
// crouchstate.cpp
//

#include "hud.h"
#include "util.h"
#include "parsemsg.h"

DECLARE_MESSAGE( m_Crouch, CrouchState );

int CHudCrouch::Init( int localClient )
{
	Reset( localClient );
	HOOK_MESSAGE( CrouchState );

	m_iFlags |= HUD_ACTIVE;
	gHUD[localClient].AddHudElem( this );

	return 1;
}

int CHudCrouch::VidInit( int localClient )
{
	int iCrouch = gHUD[localClient].GetSpriteIndex( "crouch_on" );
	int iWalk = gHUD[localClient].GetSpriteIndex( "walk" );
	int iRun = gHUD[localClient].GetSpriteIndex( "run" );

	m_hsprCrouch = gHUD[localClient].GetSprite( iCrouch );
	m_hsprWalk = gHUD[localClient].GetSprite( iWalk );
	m_hsprRun = gHUD[localClient].GetSprite( iRun );

	m_prcCrouch = iCrouch >= 0 ? &gHUD[localClient].GetSpriteRect( iCrouch ) : NULL;
	m_prcWalk = iWalk >= 0 ? &gHUD[localClient].GetSpriteRect( iWalk ) : NULL;
	m_prcRun = iRun >= 0 ? &gHUD[localClient].GetSpriteRect( iRun ) : NULL;

	m_iWalkWidth = 0;

	if ( m_prcWalk )
		m_iWalkWidth = m_prcWalk->right - m_prcWalk->left;

	return 1;
}

void CHudCrouch::Reset( int localClient )
{
	m_iState = CROUCHSTATE_WALK;
}

int CHudCrouch::MsgFunc_CrouchState( int localClient, const char *pszName, int iSize, void *pbuf )
{
	if ( iSize < 1 || !pbuf )
		return 0;

	BEGIN_READ( pbuf, iSize );
	m_iState = READ_BYTE();

	return 1;
}

int CHudCrouch::Draw( float flTime, int localClient, int iDrawFlags )
{
	if ( !(iDrawFlags & (HUD_DRAW_RIGHT | HUD_DRAW_TOP)) ||
		 (gHUD[localClient].m_iHideHUDDisplay & (HIDEHUD_ALL | HIDEHUD_HEALTH | HIDEHUD_WEAPON_SELECTION)) ||
		 !(gHUD[localClient].m_iWeaponBits & (1u << WEAPON_SUIT)) ||
		 gHUD[0].m_Message.IsGameTitleActive() )
		return 1;

	HSPRITE hspr;
	wrect_t *pRect;

	switch ( m_iState )
	{
	case CROUCHSTATE_RUN:
		hspr = m_hsprRun;
		pRect = m_prcRun;
		break;

	case CROUCHSTATE_DUCK:
		hspr = m_hsprCrouch;
		pRect = m_prcCrouch;
		break;

	default:
		hspr = m_hsprWalk;
		pRect = m_prcWalk;
		break;
	}

	if ( !pRect || !m_prcCrouch || !m_prcWalk )
		return 1;

	int x = ScreenWidth - m_iWalkWidth - m_iWalkWidth / 2 - 8;
	int y = (m_prcCrouch->bottom - m_prcWalk->top) / 2 + 56;

	int r, g, b;

	UnpackRGB( r, g, b, gHUD[localClient].HudColor() );
	ScaleColors( r, g, b, 225 );

	SPR_Set( hspr, r, g, b );
	SPR_DrawAdditive( 0, x, y, pRect );

	return 1;
}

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
// Health.cpp
//
// implementation of CHudHealth class
//

#include <stdio.h>
#include <stdlib.h>
#include <math.h>

#include "hud.h"
#include "util.h"
#include "parsemsg.h"
#include "../engine/host.h"
#include "../engine/render.h"
#include <string.h>


DECLARE_MESSAGE(m_Health, Health )
DECLARE_MESSAGE(m_Health, Damage )

#define PAIN_NAME "sprites/%d_pain.spz"
unsigned int giDmgFlags[NUM_DMG_TYPES] =
{
	DMG_POISON,
	DMG_ACID,
	DMG_FREEZE|DMG_SLOWFREEZE,
	DMG_DROWN,
	DMG_BURN|DMG_SLOWBURN,
	DMG_NERVEGAS, 
	DMG_RADIATION,
	DMG_SHOCK,
	DMG_CALTROP,
	DMG_TRANQ,
	DMG_CONCUSS,
	DMG_HALLUC
};

int giDmgHeight, giDmgWidth;

int CHudHealth::Init( int localClient )
{
	HOOK_MESSAGE(Health);
	HOOK_MESSAGE(Damage);
	m_iHealth = 100;
	m_fFade = 0;
	m_iFlags = 0;
	m_bitsDamage = 0;
	m_fAttackFront = m_fAttackRear = m_fAttackRight = m_fAttackLeft = 0;
	giDmgHeight = 0;
	giDmgWidth = 0;

	memset(m_dmg, 0, sizeof(DAMAGE_IMAGE) * NUM_DMG_TYPES);


	gHUD[localClient].AddHudElem(this);
	return 1;
}

void CHudHealth::Reset( int localClient )
{
	// make sure the pain compass is cleared when the player respawns
	m_fAttackFront = m_fAttackRear = m_fAttackRight = m_fAttackLeft = 0;


	// force all the flashing damage icons to expire
	m_bitsDamage = 0;
	for ( int i = 0; i < NUM_DMG_TYPES; i++ )
	{
		m_dmg[i].fExpire = 0;
	}
}

int CHudHealth::VidInit( int localClient )
{
	m_hSprite = 0;

	m_HUD_dmg_bio = gHUD[localClient].GetSpriteIndex( "dmg_bio" ) + 1;
	m_HUD_cross = gHUD[localClient].GetSpriteIndex( "cross" );

	giDmgHeight = gHUD[localClient].GetSpriteRect(m_HUD_dmg_bio).right - gHUD[localClient].GetSpriteRect(m_HUD_dmg_bio).left;
	giDmgWidth = gHUD[localClient].GetSpriteRect(m_HUD_dmg_bio).bottom - gHUD[localClient].GetSpriteRect(m_HUD_dmg_bio).top;
	return 1;
}

int CHudHealth:: MsgFunc_Health( int localClient, const char *pszName,  int iSize, void *pbuf )
{
	// TODO: update local health data
	if ( iSize < 1 || !pbuf )
		return 0;

	BEGIN_READ( pbuf, iSize );
	int x = READ_BYTE();

	m_iFlags |= HUD_ACTIVE;

	// Only update the fade if we've changed health
	if (x != m_iHealth)
	{
		m_fFade = FADE_TIME;
		m_iHealth = x;
	}

	return 1;
}


int CHudHealth:: MsgFunc_Damage( int localClient, const char *pszName,  int iSize, void *pbuf )
{
	if ( iSize < 12 || !pbuf )
		return 0;

	BEGIN_READ( pbuf, iSize );

	int armor = READ_BYTE();	// armor
	int damageTaken = READ_BYTE();	// health
	unsigned int bitsDamage = READ_LONG(); // damage bits

	vec3_t vecFrom;

	for ( int i = 0 ; i < 3 ; i++)
		vecFrom[i] = READ_COORD();

	UpdateTiles( gHUD[localClient].m_flTime, bitsDamage, localClient );

	// Actually took damage?
	if ( damageTaken > 0 || armor > 0 )
		CalcDamageDirection( vecFrom, localClient );

	return 1;
}


// Returns back a color from the
// Green <-> Yellow <-> Red ramp
void CHudHealth::GetPainColor( int &r, int &g, int &b, int localClient )
{
	if (m_iHealth > 25)
	{
		UnpackRGB( r, g, b, gHUD[localClient].HudColor() );
	}
	else
	{
		r = 250;
		g = 0;
		b = 0;
	}
}

int CHudHealth::Draw( float flTime, int localClient, int iDrawFlags )
{
	int r, g, b;
	int a, x, y;
	int HealthWidth;

//	if (m_iHealth <= 0)
//		return 1;

	if ( (gHUD[localClient].m_iHideHUDDisplay & HIDEHUD_HEALTH) || gHUD[0].m_Message.IsGameTitleActive() )
		return 1;

	if ( !m_hSprite )
		m_hSprite = LoadSprite( PAIN_NAME );
	
	// Has health changed? Flash the health #
	if ( m_fFade )
		m_fFade = max(0, m_fFade - gHUD[localClient].m_flTimeDelta * 20);
	// Fade the health number back to dim
	a = MIN_ALPHA +  (m_fFade/FADE_TIME) * 128;

	// If health is getting low, make it bright red
	if (m_iHealth <= 15)
		a = 255;
		
	GetPainColor( r, g, b, localClient );
	ScaleColors(r, g, b, a );

	// Only draw health if we have the suit.
	if ( (iDrawFlags & (HUD_DRAW_CENTER | HUD_DRAW_BOTTOM)) && (gHUD[localClient].m_iWeaponBits & (1 << WEAPON_SUIT)) )
	{
		HealthWidth = gHUD[localClient].GetSpriteRect(gHUD[localClient].m_HUD_number_0).right - gHUD[localClient].GetSpriteRect(gHUD[localClient].m_HUD_number_0).left;
		int CrossWidth = gHUD[localClient].GetSpriteRect(m_HUD_cross).right - gHUD[localClient].GetSpriteRect(m_HUD_cross).left;

		y = ScreenHeight - gHUD[localClient].m_iFontHeight - gHUD[localClient].m_iFontHeight / 2 - 24;
		int iInset = 8;
		if ( host_numclients >= 2 )
		{
			if ( r_widescreen )
				iInset = 28;
			else
				iInset += ScreenWidth / 4;
		}
		x = CrossWidth / 2 + iInset;

		SPR_Set(gHUD[localClient].GetSprite(m_HUD_cross), r, g, b);
		SPR_DrawAdditive(0, x, y, &gHUD[localClient].GetSpriteRect(m_HUD_cross));

		x = CrossWidth + HealthWidth / 2 + iInset;

		x = gHUD[localClient].DrawHudNumber(x, y, DHN_3DIGITS | DHN_DRAWZERO, m_iHealth, r, g, b);

		x += HealthWidth/2;

		int iHeight = gHUD[localClient].m_iFontHeight;
		int iWidth = HealthWidth/10;
		UnpackRGB( r, g, b, gHUD[localClient].HudColor() );
		FillRGBA(x, y, iWidth, iHeight, r, g, b, a);
	}

	if ( iDrawFlags & (HUD_DRAW_LEFT | HUD_DRAW_WIDE_CENTER) )
		DrawDamage( flTime, localClient );
	if ( iDrawFlags & (HUD_DRAW_CENTER | HUD_DRAW_WIDE_CENTER) )
		return DrawPain( flTime, localClient );
	return 1;
}

void CHudHealth::CalcDamageDirection( vec3_t vecFrom, int localClient )
{
	vec3_t	forward, right, up;
	float	side, front;
	vec3_t vecOrigin, vecAngles;

	if (!vecFrom[0] && !vecFrom[1] && !vecFrom[2])
	{
		m_fAttackFront = m_fAttackRear = m_fAttackRight = m_fAttackLeft = 0;
		return;
	}


	memcpy(vecOrigin, gHUD[localClient].m_vecOrigin, sizeof(vec3_t));
	memcpy(vecAngles, gHUD[localClient].m_vecAngles, sizeof(vec3_t));


	VectorSubtract (vecFrom, vecOrigin, vecFrom);

	float flDistToTarget = vecFrom.Length();

	if ( flDistToTarget == 0 )
		vecFrom = Vector(0,0,1);
	else
		vecFrom = vecFrom * (1 / flDistToTarget);
	AngleVectors (vecAngles, forward, right, up);

	front = DotProduct (vecFrom, right);
	side = DotProduct (vecFrom, forward);

	if (flDistToTarget <= 50)
	{
		m_fAttackFront = m_fAttackRear = m_fAttackRight = m_fAttackLeft = 1;
	}
	else 
	{
		if (side > 0)
		{
			if (side > 0.3)
				m_fAttackFront = max(m_fAttackFront, side);
		}
		else
		{
			float f = fabs(side);
			if (f > 0.3)
				m_fAttackRear = max(m_fAttackRear, f);
		}

		if (front > 0)
		{
			if (front > 0.3)
				m_fAttackRight = max(m_fAttackRight, front);
		}
		else
		{
			float f = fabs(front);
			if (f > 0.3)
				m_fAttackLeft = max(m_fAttackLeft, f);
		}
	}
}

int CHudHealth::DrawPain( float flTime, int localClient )
{
	if (!(m_fAttackFront || m_fAttackRear || m_fAttackLeft || m_fAttackRight))
		return 1;

	int r, g, b;
	int x, y, a, shade;

	// TODO:  get the shift value of the health
	a = 255;	// max brightness until then

	float fFade = gHUD[localClient].m_flTimeDelta * 2;
	
	// SPR_Draw top
	if (m_fAttackFront > 0.4)
	{
		GetPainColor( r, g, b, localClient );
		shade = a * max( m_fAttackFront, 0.5 );
		ScaleColors(r, g, b, shade);
		SPR_Set(m_hSprite, r, g, b );

		x = ScreenWidth/2 - SPR_Width(m_hSprite, 0)/2;
		y = ScreenHeight/2 - SPR_Height(m_hSprite,0) * 3;
		SPR_DrawAdditive(0, x, y, NULL);
		m_fAttackFront = max( 0, m_fAttackFront - fFade );
	} else
		m_fAttackFront = 0;

	if (m_fAttackRight > 0.4)
	{
		GetPainColor( r, g, b, localClient );
		shade = a * max( m_fAttackRight, 0.5 );
		ScaleColors(r, g, b, shade);
		SPR_Set(m_hSprite, r, g, b );

		x = ScreenWidth/2 + SPR_Width(m_hSprite, 1) * 2;
		y = ScreenHeight/2 - SPR_Height(m_hSprite,1)/2;
		SPR_DrawAdditive(1, x, y, NULL);
		m_fAttackRight = max( 0, m_fAttackRight - fFade );
	} else
		m_fAttackRight = 0;

	if (m_fAttackRear > 0.4)
	{
		GetPainColor( r, g, b, localClient );
		shade = a * max( m_fAttackRear, 0.5 );
		ScaleColors(r, g, b, shade);
		SPR_Set(m_hSprite, r, g, b );

		x = ScreenWidth/2 - SPR_Width(m_hSprite, 2)/2;
		y = ScreenHeight/2 + SPR_Height(m_hSprite,2) * 2;
		SPR_DrawAdditive(2, x, y, NULL);
		m_fAttackRear = max( 0, m_fAttackRear - fFade );
	} else
		m_fAttackRear = 0;

	if (m_fAttackLeft > 0.4)
	{
		GetPainColor( r, g, b, localClient );
		shade = a * max( m_fAttackLeft, 0.5 );
		ScaleColors(r, g, b, shade);
		SPR_Set(m_hSprite, r, g, b );

		x = ScreenWidth/2 - SPR_Width(m_hSprite, 3) * 3;
		y = ScreenHeight/2 - SPR_Height(m_hSprite,3)/2;
		SPR_DrawAdditive(3, x, y, NULL);

		m_fAttackLeft = max( 0, m_fAttackLeft - fFade );
	} else
		m_fAttackLeft = 0;

	return 1;
}

int CHudHealth::DrawDamage( float flTime, int localClient )
{
	int r, g, b, a;
	DAMAGE_IMAGE *pdmg;

	if (!m_bitsDamage)
		return 1;

	UnpackRGB( r, g, b, gHUD[localClient].HudColor() );
	
	a = (int)( fabs(sin(flTime*2)) * 256.0);

	ScaleColors(r, g, b, a);

	// Draw all the items
	for (int i = 0; i < NUM_DMG_TYPES; i++)
	{
		if (m_bitsDamage & giDmgFlags[i])
		{
			pdmg = &m_dmg[i];
			SPR_Set(gHUD[localClient].GetSprite(m_HUD_dmg_bio + i), r, g, b );
			SPR_DrawAdditive(0, pdmg->x, pdmg->y, &gHUD[localClient].GetSpriteRect(m_HUD_dmg_bio + i));
		}
	}


	// check for bits that should be expired
	for ( int i = 0; i < NUM_DMG_TYPES; i++ )
	{
		DAMAGE_IMAGE *pdmg = &m_dmg[i];

		if ( m_bitsDamage & giDmgFlags[i] )
		{
			pdmg->fExpire = min( flTime + DMG_IMAGE_LIFE, pdmg->fExpire );

			if ( pdmg->fExpire <= flTime		// when the time has expired
				&& a < 40 )						// and the flash is at the low point of the cycle
			{
				pdmg->fExpire = 0;

				int y = pdmg->y;
				pdmg->x = pdmg->y = 0;

				// move everyone above down
				for (int j = 0; j < NUM_DMG_TYPES; j++)
				{
					pdmg = &m_dmg[j];
					if ((pdmg->y) && (pdmg->y < y))
						pdmg->y += giDmgHeight;

				}

				m_bitsDamage &= ~giDmgFlags[i];  // clear the bits
			}
		}
	}

	return 1;
}
 

void CHudHealth::UpdateTiles( float flTime, unsigned int bitsDamage, int localClient )
{	
	DAMAGE_IMAGE *pdmg;

	// Which types are new?
	unsigned int bitsOn = ~m_bitsDamage & bitsDamage;
	
	for (int i = 0; i < NUM_DMG_TYPES; i++)
	{
		pdmg = &m_dmg[i];

		// Is this one already on?
		if (m_bitsDamage & giDmgFlags[i])
		{
			pdmg->fExpire = flTime + DMG_IMAGE_LIFE; // extend the duration
			if (!pdmg->fBaseline)
				pdmg->fBaseline = flTime;
		}

		// Are we just turning it on?
		if (bitsOn & giDmgFlags[i])
		{
			// put this one at the bottom
			pdmg->x = giDmgWidth / 8 + 8;
			pdmg->y = ScreenHeight - giDmgHeight * 2 - 24;
			pdmg->fExpire=flTime + DMG_IMAGE_LIFE;
			
			// move everyone else up
			for (int j = 0; j < NUM_DMG_TYPES; j++)
			{
				if (j == i)
					continue;

				pdmg = &m_dmg[j];
				if (pdmg->y)
					pdmg->y -= giDmgHeight;

			}
			pdmg = &m_dmg[i];
		}	
	}	

	// damage bits are only turned on here;  they are turned off when the draw time has expired (in DrawDamage())
	m_bitsDamage |= bitsDamage;
}

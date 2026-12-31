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
// Ammo.cpp
//
// implementation of CHudAmmo class
//

#include "hud.h"
#include "util.h"
#include "parsemsg.h"
#include "ammohistory.h"
#include "../engine/host.h"
#include "../engine/render.h"

#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include "../Gbx/Jade/Memory.h"

client_sprite_t *GetSpriteList(client_sprite_t *pList, const char *psz, int iRes, int iCount);

wrect_t g_rcHideWeapon;
wrect_t g_rcNoWeapon;
WeaponsResource gWR[MAX_LOCAL_CLIENTS];
WEAPON *gpActiveSel[MAX_LOCAL_CLIENTS];
WEAPON *gpLastSel[MAX_LOCAL_CLIENTS];
int giBucketHeight, giBucketWidth, giABHeight, giABWidth; // Ammo Bar width and height
HSPRITE ghsprBuckets;					// Sprite for top row of weapons menu

void WeaponsResource :: LoadAllWeaponSprites( void )
{
	for (int i = 0; i < MAX_WEAPONS; i++)
	{
		if ( rgWeapons[i].iId )
			LoadWeaponSprites( &rgWeapons[i] );
	}
}

int WeaponsResource :: CountAmmo( int iId ) 
{ 
	if ( iId < 0 || iId >= MAX_AMMO_TYPES )
		return 0;

	return riAmmo[iId];
}

int WeaponsResource :: HasAmmo( WEAPON *p )
{
	if ( !p )
		return FALSE;

	// weapons with no max ammo can always be selected
	if ( p->iMax1 == -1 )
		return TRUE;

	if ( p->iAmmoType == -1 )
		return TRUE;

	return p->iClip > 0 || CountAmmo(p->iAmmoType)
		|| CountAmmo(p->iAmmo2Type) || ( p->iFlags & WEAPON_FLAGS_SELECTONEMPTY );
}


void WeaponsResource :: LoadWeaponSprites( WEAPON *pWeapon )
{
	int i, iRes;

	if (gHUD[0].m_scrinfo.iWidth < 512)
		iRes = 320;
	else
		iRes = 640;

	char sz[MAX_WEAPON_NAME + sizeof("sprites/.txt") - 1];

	if ( !pWeapon )
		return;

	memset( &pWeapon->rcActive, 0, sizeof(wrect_t) );
	memset( &pWeapon->rcInactive, 0, sizeof(wrect_t) );
	memset( &pWeapon->rcAmmo, 0, sizeof(wrect_t) );
	memset( &pWeapon->rcAmmo2, 0, sizeof(wrect_t) );
	pWeapon->hInactive = 0;
	pWeapon->hActive = 0;
	pWeapon->hAmmo = 0;
	pWeapon->hAmmo2 = 0;

	sprintf(sz, "sprites/%s.txt", pWeapon->szName);
	client_sprite_t *pList = SPR_GetList(sz, &i);

	if (!pList)
		return;

	client_sprite_t *p;
	
	p = GetSpriteList( pList, "crosshair", iRes, i );
	if (p)
	{
		sprintf(sz, "sprites/%s.spz", p->szSprite);
		pWeapon->hCrosshair = SPR_Load(sz);
		pWeapon->rcCrosshair = p->rc;
	}
	else
		pWeapon->hCrosshair = NULL;

	p = GetSpriteList( pList, "scrosshair", iRes, i );
	if (p)
	{
		sprintf(sz, "sprites/%s.spz", p->szSprite);
		pWeapon->hSmallCrosshair = SPR_Load(sz);
		pWeapon->rcSmallCrosshair = p->rc;
	}
	else
		pWeapon->hCrosshair = 0;

	p = GetSpriteList( pList, "autoaimold", iRes, i );
	if (p)
	{
		sprintf(sz, "sprites/%s.spz", p->szSprite);
		pWeapon->hAutoaimOld = SPR_Load(sz);
		pWeapon->rcAutoaimOld = p->rc;
	}
	else
		pWeapon->hAutoaimOld = 0;

	p = GetSpriteList(pList, "autoaim", iRes, i);
	if (p)
	{
		sprintf(sz, "sprites/%s.spz", p->szSprite);
		pWeapon->hAutoaim = SPR_Load(sz);
		pWeapon->rcAutoaim = p->rc;
	}
	else
		pWeapon->hAutoaim = 0;

	p = GetSpriteList( pList, "zoom", iRes, i );
	if (p)
	{
		sprintf(sz, "sprites/%s.spz", p->szSprite);
		pWeapon->hZoomedCrosshair = SPR_Load(sz);
		pWeapon->rcZoomedCrosshair = p->rc;
	}
	else
	{
		pWeapon->hZoomedCrosshair = pWeapon->hCrosshair; //default to non-zoomed crosshair
		pWeapon->rcZoomedCrosshair = pWeapon->rcCrosshair;
	}

	p = GetSpriteList(pList, "zoom_autoaim", iRes, i);
	if (p)
	{
		sprintf(sz, "sprites/%s.spz", p->szSprite);
		pWeapon->hZoomedAutoaim = SPR_Load(sz);
		pWeapon->rcZoomedAutoaim = p->rc;
	}
	else
	{
		pWeapon->hZoomedAutoaim = pWeapon->hZoomedCrosshair;  //default to zoomed crosshair
		pWeapon->rcZoomedAutoaim = pWeapon->rcZoomedCrosshair;
	}

	p = GetSpriteList(pList, "weapon", iRes, i);
	if (p)
	{
		sprintf(sz, "sprites/%s.spz", p->szSprite);
		pWeapon->hInactive = SPR_Load(sz);
		pWeapon->rcInactive = p->rc;

		gHR.iHistoryGap = max( gHR.iHistoryGap, pWeapon->rcActive.bottom - pWeapon->rcActive.top );
	}
	else
		pWeapon->hInactive = 0;

	p = GetSpriteList(pList, "weapon_s", iRes, i);
	if (p)
	{
		sprintf(sz, "sprites/%s.spz", p->szSprite);
		pWeapon->hActive = SPR_Load(sz);
		pWeapon->rcActive = p->rc;
	}
	else
		pWeapon->hActive = 0;

	p = GetSpriteList(pList, "ammo", iRes, i);
	if (p)
	{
		sprintf(sz, "sprites/%s.spz", p->szSprite);
		pWeapon->hAmmo = SPR_Load(sz);
		pWeapon->rcAmmo = p->rc;

		gHR.iHistoryGap = max( gHR.iHistoryGap, pWeapon->rcActive.bottom - pWeapon->rcActive.top );
	}
	else
		pWeapon->hAmmo = 0;

	p = GetSpriteList(pList, "ammo2", iRes, i);
	if (p)
	{
		sprintf(sz, "sprites/%s.spz", p->szSprite);
		pWeapon->hAmmo2 = SPR_Load(sz);
		pWeapon->rcAmmo2 = p->rc;

		gHR.iHistoryGap = max( gHR.iHistoryGap, pWeapon->rcActive.bottom - pWeapon->rcActive.top );
	}
	else
		pWeapon->hAmmo2 = 0;

	free( pList );
}

// Returns the first weapon for a given slot.
WEAPON *WeaponsResource :: GetFirstPos( int iSlot )
{
	WEAPON *pret = NULL;

	for (int i = 0; i < MAX_WEAPON_POSITIONS; i++)
	{
		if ( rgSlots[iSlot][i] && HasAmmo( rgSlots[iSlot][i] ) )
		{
			pret = rgSlots[iSlot][i];
			break;
		}
	}

	return pret;
}


WEAPON* WeaponsResource :: GetNextActivePos( int iSlot, int iSlotPos )
{
	if ( iSlotPos >= MAX_WEAPON_POSITIONS || iSlot >= MAX_WEAPON_SLOTS )
		return NULL;

	WEAPON *p = rgSlots[ iSlot ][ iSlotPos+1 ];
	
	if ( !p || !HasAmmo(p) )
		return GetNextActivePos( iSlot, iSlotPos + 1 );

	return p;
}


DECLARE_MESSAGE(m_Ammo, CurWeapon );	// Current weapon and clip
DECLARE_MESSAGE(m_Ammo, WeaponList);	// new weapon type
DECLARE_MESSAGE(m_Ammo, AmmoX);			// update known ammo type's count
DECLARE_MESSAGE(m_Ammo, WeapPickup);    // flashes a weapon pickup record
DECLARE_MESSAGE(m_Ammo, AmmoPickup);	// flashes an ammo pickup record

DECLARE_MESSAGE(m_Ammo, HideWeapon);	// hides the weapon, ammo, and crosshair displays temporarily
DECLARE_MESSAGE(m_Ammo, ItemPickup);
DECLARE_MESSAGE(m_Ammo, TankUse);
DECLARE_MESSAGE(m_Ammo, TankAmmo);

DECLARE_COMMAND(m_Ammo, Slot1);
DECLARE_COMMAND(m_Ammo, Slot2);
DECLARE_COMMAND(m_Ammo, Slot3);
DECLARE_COMMAND(m_Ammo, Slot4);
DECLARE_COMMAND(m_Ammo, Slot5);
DECLARE_COMMAND(m_Ammo, Slot6);
DECLARE_COMMAND(m_Ammo, Slot7);
DECLARE_COMMAND(m_Ammo, Slot8);
DECLARE_COMMAND(m_Ammo, Slot9);
DECLARE_COMMAND(m_Ammo, Slot10);
DECLARE_COMMAND(m_Ammo, Close);
DECLARE_COMMAND(m_Ammo, NextWeapon);
DECLARE_COMMAND(m_Ammo, PrevWeapon);
DECLARE_COMMAND(m_Ammo, NextSlot);
DECLARE_COMMAND(m_Ammo, PrevSlot);

// width of ammo fonts
#define AMMO_SMALL_WIDTH 10
#define AMMO_LARGE_WIDTH 20

#define HISTORY_DRAW_TIME	"5"

int CHudAmmo::Init( int localClient )
{
	gHUD[localClient].AddHudElem(this);

	HOOK_MESSAGE(CurWeapon);
	HOOK_MESSAGE(WeaponList);
	HOOK_MESSAGE(AmmoPickup);
	HOOK_MESSAGE(WeapPickup);
	HOOK_MESSAGE(ItemPickup);
	HOOK_MESSAGE(HideWeapon);
	HOOK_MESSAGE(AmmoX);
	HOOK_MESSAGE(TankUse);
	HOOK_MESSAGE(TankAmmo);

	if ( localClient == 0 )
	{
		HOOK_COMMAND("slot1", Slot1);
		HOOK_COMMAND("slot2", Slot2);
		HOOK_COMMAND("slot3", Slot3);
		HOOK_COMMAND("slot4", Slot4);
		HOOK_COMMAND("slot5", Slot5);
		HOOK_COMMAND("slot6", Slot6);
		HOOK_COMMAND("slot7", Slot7);
		HOOK_COMMAND("slot8", Slot8);
		HOOK_COMMAND("slot9", Slot9);
		HOOK_COMMAND("slot10", Slot10);
		HOOK_COMMAND("cancelselect", Close);
		HOOK_COMMAND("invnext", NextWeapon);
		HOOK_COMMAND("invprev", PrevWeapon);
		HOOK_COMMAND("nextslot", NextSlot);
		HOOK_COMMAND("prevslot", PrevSlot);
	}

	Reset( localClient );

	CVAR_CREATE( "hud_drawhistory_time", HISTORY_DRAW_TIME, 0, localClient );
	CVAR_CREATE( "hud_fastswitch", "0", FCVAR_ARCHIVE, localClient );		// controls whether or not weapons can be selected in one keypress

	m_iFlags |= HUD_ACTIVE; //!!!

	gWR[localClient].Init();
	gHR.Init();
	m_bUsingTank[localClient] = 0;
	m_iTankAmmo[localClient] = 0;
	m_flReloadDuration = 0;
	m_flReloadTime = 0;

	return 1;
};

void CHudAmmo::Reset( int localClient )
{
	m_fFade = 0;
	m_iFlags |= HUD_ACTIVE; //!!!

	gpActiveSel[localClient] = NULL;
	m_pWeapon = NULL;
	gHUD[localClient].m_iHideHUDDisplay = 0;

	gWR[localClient].Reset();
	gHR.Reset();
	m_flReloadTime = 0;
	m_flReloadDuration = 0;
	gHUD[localClient].m_Button.Reset( localClient );
	m_bUsingTank[localClient] = 0;

	//	VidInit();

}

int CHudAmmo::VidInit( int localClient )
{
	// Load sprites for buckets (top row of weapon menu)
	m_HUD_bucket0 = gHUD[localClient].GetSpriteIndex( "bucket1" );
	m_HUD_selection = gHUD[localClient].GetSpriteIndex( "selection" );

	ghsprBuckets = gHUD[localClient].GetSprite( m_HUD_bucket0 );
	giBucketWidth = gHUD[localClient].GetSpriteRect(m_HUD_bucket0).right - gHUD[localClient].GetSpriteRect(m_HUD_bucket0).left;
	giBucketHeight = gHUD[localClient].GetSpriteRect(m_HUD_bucket0).bottom - gHUD[localClient].GetSpriteRect(m_HUD_bucket0).top;

	gHR.iHistoryGap = max( gHR.iHistoryGap, gHUD[localClient].GetSpriteRect(m_HUD_bucket0).bottom - gHUD[localClient].GetSpriteRect(m_HUD_bucket0).top);

	// If we've already loaded weapons, let's get new sprites
	gWR[localClient].LoadAllWeaponSprites();

	if (ScreenWidth >= 512)
	{
		giABWidth = 20;
		giABHeight = 4;
	}
	else
	{
		giABWidth = 10;
		giABHeight = 2;
	}

	return 1;
}

//
// Think:
//  Used for selection of weapon menu item.
//
void CHudAmmo::Think( int localClient )
{
	WeaponsResource &weapons = gWR[localClient];
	WEAPON *&pActiveSelection = gpActiveSel[localClient];

	if ( gHUD[localClient].m_fPlayerDead )
		return;

	if ( gHUD[localClient].m_iWeaponBits != weapons.iOldWeaponBits )
	{
		weapons.iOldWeaponBits = gHUD[localClient].m_iWeaponBits;

		for (int i = MAX_WEAPONS-1; i > 0; i-- )
		{
			WEAPON *p = weapons.GetWeapon(i);

			if ( p )
			{
				if ( gHUD[localClient].m_iWeaponBits & ( 1u << p->iId ) )
					weapons.PickupWeapon( p );
				else
					weapons.DropWeapon( p );
			}
		}
	}

	if (!pActiveSelection)
		return;

	// has the player selected one?
	if (gHUD[localClient].m_iKeyBits & IN_ATTACK)
	{
		if (pActiveSelection != (WEAPON *)1)
			ServerCmd(pActiveSelection->szName, localClient );

		gpLastSel[localClient] = pActiveSelection;
		pActiveSelection = NULL;
		gHUD[localClient].m_iKeyBits &= ~IN_ATTACK;

		PlaySound( "common/wpn_select.wav", 1, localClient );
	}

}

//
// Helper function to return a Ammo pointer from id
//

HSPRITE* WeaponsResource :: GetAmmoPicFromWeapon( int iAmmoId, wrect_t& rect )
{
	for ( int i = 0; i < MAX_WEAPONS; i++ )
	{
		if ( rgWeapons[i].iAmmoType == iAmmoId )
		{
			rect = rgWeapons[i].rcAmmo;
			return &rgWeapons[i].hAmmo;
		}
		else if ( rgWeapons[i].iAmmo2Type == iAmmoId )
		{
			rect = rgWeapons[i].rcAmmo2;
			return &rgWeapons[i].hAmmo2;
		}
	}

	return NULL;
}


// Menu Selection Code

void WeaponsResource :: SelectSlot( int localClient, int iSlot, int fAdvance, int iDirection )
{
	CHud &hud = gHUD[localClient];
	if ( hud.m_iHideHUDDisplay & HIDEHUD_WEAPON_SELECTION )
		return;

	if ( hud.m_Menu.m_fMenuDisplayed && (fAdvance == FALSE) && (iDirection == 1) )
	{ // menu is overriding slot use commands
		hud.m_Menu.SelectMenuItem( iSlot + 1 );  // slots are one off the key numbers
		return;
	}

	if ( iSlot < 0 || iSlot > MAX_WEAPON_SLOTS )
		return;

	if ( hud.m_fPlayerDead || hud.m_iHideHUDDisplay & ( HIDEHUD_WEAPONS | HIDEHUD_ALL ) )
		return;

	if (!(hud.m_iWeaponBits & (1<<(WEAPON_SUIT)) ))
		return;

	if ( ! ( hud.m_iWeaponBits & ~(1<<(WEAPON_SUIT)) ))
		return;

	WEAPON *&pActiveSelection = gpActiveSel[localClient];
	WEAPON *p = NULL;

	if ( (pActiveSelection == NULL) || (pActiveSelection == (WEAPON *)1) || (iSlot != pActiveSelection->iSlot) )
	{
		PlaySound( "common/wpn_hudon.wav", 1, localClient );
		p = GetFirstPos( iSlot );

		if ( p && CVAR_GET_FLOAT( "hud_fastswitch" ) > 0 ) // check for fast weapon switch mode
		{
			// if fast weapon switch is on, then weapons can be selected in a single keypress
			// but only if there is only one item in the bucket
			WEAPON *p2 = GetNextActivePos( p->iSlot, p->iSlotPos );
			if ( !p2 )
			{	// only one active item in bucket, so change directly to weapon
				ServerCmd( p->szName, localClient );
				return;
			}
		}
	}
	else
	{
		PlaySound( "common/wpn_moveselect.wav", 1, localClient );
		if ( pActiveSelection )
			p = GetNextActivePos( pActiveSelection->iSlot, pActiveSelection->iSlotPos );
		if ( !p )
			p = GetFirstPos( iSlot );
	}

	
	if ( !p )  // if no selection found,  just display the weapon list
		pActiveSelection = (WEAPON *)1;
	else 
		pActiveSelection = p;
}


//------------------------------------------------------------------------
// Message Handlers
//------------------------------------------------------------------------

//
// AmmoX  -- Update the count of a known type of ammo
// 
int CHudAmmo::MsgFunc_AmmoX( int localClient, const char *pszName, int iSize, void *pbuf)
{
	if ( iSize != 2 || !pbuf )
		return 0;

	BEGIN_READ( pbuf, iSize );

	int iIndex = READ_BYTE();
	int iCount = READ_BYTE();

	if ( iIndex >= MAX_AMMO_TYPES )
		return 0;

	gWR[localClient].SetAmmo( iIndex, iCount );

	return 1;
}

int CHudAmmo::MsgFunc_TankAmmo( int localClient, const char *pszName, int iSize, void *pbuf )
{
	if ( iSize != 2 || !pbuf )
		return 0;

	BEGIN_READ( pbuf, iSize );
	m_iTankAmmo[localClient] = READ_SHORT();

	return 1;
}

int CHudAmmo::MsgFunc_WeapPickup( int localClient, const char *pszName, int iSize, void *pbuf )
{
	BEGIN_READ( pbuf, iSize );
	int iIndex = READ_BYTE();

	// Add the weapon to the history
	gHR.AddToHistory( localClient, HISTSLOT_WEAP, iIndex );

	return 1;
}

int CHudAmmo::MsgFunc_AmmoPickup( int localClient, const char *pszName, int iSize, void *pbuf )
{
	if ( iSize != 2 || !pbuf )
		return 0;

	BEGIN_READ( pbuf, iSize );
	int iIndex = READ_BYTE();
	int iCount = READ_BYTE();

	if ( iIndex >= MAX_AMMO_TYPES )
		return 0;

	// Add ammo to the history
	gHR.AddToHistory( localClient, HISTSLOT_AMMO, iIndex, iCount );

	return 1;
}

int CHudAmmo::MsgFunc_ItemPickup( int localClient, const char *pszName, int iSize, void *pbuf )
{
	BEGIN_READ( pbuf, iSize );
	const char *szName = READ_STRING();

	// Add the weapon to the history
	gHR.AddToHistory( localClient, HISTSLOT_ITEM, szName );

	return 1;
}


int CHudAmmo::MsgFunc_HideWeapon( int localClient, const char *pszName, int iSize, void *pbuf )
{
	if ( iSize != 1 || !pbuf )
		return 0;

	BEGIN_READ( pbuf, iSize );
	
	gHUD[localClient].m_iHideHUDDisplay = READ_BYTE();

	if ( gHUD[localClient].m_iHideHUDDisplay & ( HIDEHUD_WEAPONS | HIDEHUD_ALL ) )
	{
		gpActiveSel[localClient] = NULL;
		SetCrosshair( 0, g_rcHideWeapon, 0, 0, 0, localClient );
	}
	else if ( m_pWeapon )
	{
		int r, g, b;
		UnpackRGB( r, g, b, gHUD[localClient].HudColor() );
		SetCrosshair( m_pWeapon->hAutoaim, m_pWeapon->rcAutoaim, r, g, b, localClient );
	}
	else
		SetCrosshair( 0, g_rcHideWeapon, 0, 0, 0, localClient );

	return 1;
}

// 
//  CurWeapon: Update hud state with the current weapon and clip count. Ammo
//  counts are updated with AmmoX. Server assures that the Weapon ammo type 
//  numbers match a real ammo type.
//
int CHudAmmo::MsgFunc_CurWeapon( int localClient, const char *pszName, int iSize, void *pbuf )
{
	if ( iSize != 3 || !pbuf )
		return 0;

	BEGIN_READ( pbuf, iSize );

	int iState = READ_BYTE();
	int iId = READ_CHAR();
	int iClip = READ_CHAR();

	if ( iId < 1 )
	{
		if ( iId == -1 && iClip == -1 )
			gHUD[localClient].m_fPlayerDead = TRUE;
		SetCrosshair( 0, g_rcNoWeapon, 0, 0, 0, localClient );
		gpActiveSel[localClient] = NULL;
		m_pWeapon = NULL;
		return 1;
	}

	WEAPON *pWeapon = gWR[localClient].GetWeapon( iId );

	if ( !pWeapon )
		return 0;

	gHUD[localClient].m_fPlayerDead = FALSE;
	if ( iClip < -1 )
		pWeapon->iClip = abs(iClip);
	else
		pWeapon->iClip = iClip;


	if ( iState == 0 )	// we're not the current weapon, so update no more
		return 1;

	m_pWeapon = pWeapon;

	if ( !(gHUD[localClient].m_iHideHUDDisplay & ( HIDEHUD_WEAPONS | HIDEHUD_ALL )) )
	{
		if ( !m_pWeapon->hAutoaim )
			SetCrosshair( 0, g_rcNoWeapon, 0, 0, 0, localClient );
		else if ( iState == WEAPONSTATE_FRIEND )
			SetCrosshair( m_pWeapon->hAutoaim, m_pWeapon->rcAutoaim, 0, 255, 0, localClient );
		else if ( iState == WEAPONSTATE_TARGET )
			SetCrosshair( m_pWeapon->hAutoaim, m_pWeapon->rcAutoaim, 192, 0, 0, localClient );
		else
		{
			int r, g, b;
			UnpackRGB( r, g, b, gHUD[localClient].HudColor() );
			SetCrosshair( m_pWeapon->hAutoaim, m_pWeapon->rcAutoaim, r, g, b, localClient );
		}
	}

	m_fFade = 200.0f; //!!!
	m_iFlags |= HUD_ACTIVE;
	
	return 1;
}

//
// WeaponList -- Tells the hud about a new weapon type.
//
int CHudAmmo::MsgFunc_WeaponList( int localClient, const char *pszName, int iSize, void *pbuf )
{
	if ( iSize <= 8 || !pbuf )
		return 0;
	char *pszNameFromMessage = (char *)pbuf;
	char *pszNameEnd = (char *)memchr( pszNameFromMessage, 0, min( iSize - 8, MAX_WEAPON_NAME ) );
	if ( !pszNameEnd )
		return 0;

	BEGIN_READ( pbuf, iSize );
	char *pszWeapon = READ_STRING();
	if ( strlen( pszWeapon ) != (size_t)(pszNameEnd - pszNameFromMessage) )
		return 0;

	WEAPON Weapon;
	memset( &Weapon, 0, sizeof(Weapon) );
	strcpy( Weapon.szName, pszWeapon );
	Weapon.iAmmoType = READ_CHAR();
	
	Weapon.iMax1 = READ_BYTE();
	if (Weapon.iMax1 == 255)
		Weapon.iMax1 = -1;

	Weapon.iAmmo2Type = READ_CHAR();
	Weapon.iMax2 = READ_BYTE();
	if (Weapon.iMax2 == 255)
		Weapon.iMax2 = -1;

	Weapon.iSlot = READ_CHAR();
	Weapon.iSlotPos = READ_CHAR();
	Weapon.iId = READ_CHAR();
	Weapon.iFlags = READ_BYTE();

	if ( Weapon.iId < 1 || Weapon.iId >= MAX_WEAPONS ||
		 Weapon.iSlot < 0 || Weapon.iSlot > MAX_WEAPON_SLOTS ||
		 Weapon.iSlotPos < 0 || Weapon.iSlotPos > MAX_WEAPON_POSITIONS ||
		 Weapon.iAmmoType < -1 || Weapon.iAmmoType >= MAX_AMMO_TYPES ||
		 Weapon.iAmmo2Type < -1 || Weapon.iAmmo2Type >= MAX_AMMO_TYPES )
		return 0;

	gWR[localClient].AddWeapon( &Weapon );

	return 1;

}

int CHudAmmo::MsgFunc_TankUse( int localClient, const char *pszName, int iSize, void *pbuf )
{
	if ( iSize != 5 || !pbuf )
		return 0;

	BEGIN_READ( pbuf, iSize );
	m_bUsingTank[localClient] = READ_BYTE();
	m_iTankAmmo[localClient] = READ_SHORT();
	m_iTankAmmoCapacity[localClient] = READ_SHORT();

	return 1;
}

//------------------------------------------------------------------------
// Command Handlers
//------------------------------------------------------------------------

void CHudAmmo::UserCmd_Slot1( int localClient )
{
	gWR[localClient].SelectSlot(localClient, 0, FALSE, 1);
}

void CHudAmmo::UserCmd_Slot2( int localClient )
{
	gWR[localClient].SelectSlot(localClient, 1, FALSE, 1);
}

void CHudAmmo::UserCmd_Slot3( int localClient )
{
	gWR[localClient].SelectSlot(localClient, 2, FALSE, 1);
}

void CHudAmmo::UserCmd_Slot4( int localClient )
{
	gWR[localClient].SelectSlot(localClient, 3, FALSE, 1);
}

void CHudAmmo::UserCmd_Slot5( int localClient )
{
	gWR[localClient].SelectSlot(localClient, 4, FALSE, 1);
}

void CHudAmmo::UserCmd_Slot6( int localClient )
{
	gWR[localClient].SelectSlot(localClient, 5, FALSE, 1);
}

void CHudAmmo::UserCmd_Slot7( int localClient )
{
	gWR[localClient].SelectSlot(localClient, 6, FALSE, 1);
}

void CHudAmmo::UserCmd_Slot8( int localClient )
{
	gWR[localClient].SelectSlot(localClient, 7, FALSE, 1);
}

void CHudAmmo::UserCmd_Slot9( int localClient )
{
	gWR[localClient].SelectSlot(localClient, 8, FALSE, 1);
}

void CHudAmmo::UserCmd_Slot10( int localClient )
{
	gWR[localClient].SelectSlot(localClient, 9, FALSE, 1);
}

void CHudAmmo::UserCmd_Close( int localClient )
{
	WEAPON *&pActiveSelection = gpActiveSel[localClient];

	if ( pActiveSelection )
	{
		gpLastSel[localClient] = pActiveSelection;
		pActiveSelection = NULL;
		PlaySound( "common/wpn_hudoff.wav", 1, localClient );
	}
	else
	{
		char szCmd[32];
		sprintf( szCmd, "pause %d", localClient );
		ClientCmd( szCmd );
	}
}


// Selects the next item in the weapon menu
void CHudAmmo::UserCmd_NextWeapon( int localClient )
{
	WeaponsResource &weapons = gWR[localClient];
	WEAPON *&pActiveSelection = gpActiveSel[localClient];

	if ( gHUD[localClient].m_fPlayerDead || (gHUD[localClient].m_iHideHUDDisplay & (HIDEHUD_WEAPONS | HIDEHUD_ALL | HIDEHUD_WEAPON_SELECTION)) )
		return;

	if ( !pActiveSelection || pActiveSelection == (WEAPON*)1 )
		pActiveSelection = m_pWeapon;

	int pos = 0;
	int slot = 0;
	if ( pActiveSelection )
	{
		pos = pActiveSelection->iSlotPos + 1;
		slot = pActiveSelection->iSlot;
	}

	for ( int loop = 0; loop <= 1; loop++ )
	{
		for ( ; slot < MAX_WEAPON_SLOTS; slot++ )
		{
			for ( ; pos < MAX_WEAPON_POSITIONS; pos++ )
			{
				WEAPON *wsp = weapons.GetWeaponSlot( slot, pos );

				if ( wsp && weapons.HasAmmo(wsp) )
				{
					pActiveSelection = wsp;
					return;
				}
			}

			pos = 0;
		}

		slot = 0;  // start looking from the first slot again
	}

	pActiveSelection = NULL;
}

// Selects the previous item in the menu
void CHudAmmo::UserCmd_PrevWeapon( int localClient )
{
	WeaponsResource &weapons = gWR[localClient];
	WEAPON *&pActiveSelection = gpActiveSel[localClient];

	if ( gHUD[localClient].m_fPlayerDead || (gHUD[localClient].m_iHideHUDDisplay & (HIDEHUD_WEAPONS | HIDEHUD_ALL | HIDEHUD_WEAPON_SELECTION)) )
		return;

	if ( !pActiveSelection || pActiveSelection == (WEAPON*)1 )
		pActiveSelection = m_pWeapon;

	int pos = MAX_WEAPON_POSITIONS-1;
	int slot = MAX_WEAPON_SLOTS-1;
	if ( pActiveSelection )
	{
		pos = pActiveSelection->iSlotPos - 1;
		slot = pActiveSelection->iSlot;
	}
	
	for ( int loop = 0; loop <= 1; loop++ )
	{
		for ( ; slot >= 0; slot-- )
		{
			for ( ; pos >= 0; pos-- )
			{
				WEAPON *wsp = weapons.GetWeaponSlot( slot, pos );

				if ( wsp && weapons.HasAmmo(wsp) )
				{
					pActiveSelection = wsp;
					return;
				}
			}

			pos = MAX_WEAPON_POSITIONS-1;
		}
		
		slot = MAX_WEAPON_SLOTS-1;
	}

	pActiveSelection = NULL;
}

void CHudAmmo::UserCmd_NextSlot( int localClient )
{
	if ( gHUD[localClient].m_fPlayerDead || (gHUD[localClient].m_iHideHUDDisplay & (HIDEHUD_WEAPONS | HIDEHUD_ALL | HIDEHUD_WEAPON_SELECTION)) )
		return;

	WeaponsResource &weapons = gWR[localClient];
	WEAPON *&pActiveSelection = gpActiveSel[localClient];
	if ( !pActiveSelection || pActiveSelection == (WEAPON *)1 )
		pActiveSelection = m_pWeapon;

	int slot = pActiveSelection ? pActiveSelection->iSlot + 1 : 0;
	for ( int loop = 0; loop < 2; loop++ )
	{
		for ( ; slot < MAX_WEAPON_SLOTS; slot++ )
		{
			WEAPON *p = weapons.GetFirstPos( slot );
			if ( p )
			{
				pActiveSelection = p;
				return;
			}
		}
		slot = 0;
	}
	pActiveSelection = NULL;
}

void CHudAmmo::UserCmd_PrevSlot( int localClient )
{
	if ( gHUD[localClient].m_fPlayerDead || (gHUD[localClient].m_iHideHUDDisplay & (HIDEHUD_WEAPONS | HIDEHUD_ALL | HIDEHUD_WEAPON_SELECTION)) )
		return;

	WeaponsResource &weapons = gWR[localClient];
	WEAPON *&pActiveSelection = gpActiveSel[localClient];
	if ( !pActiveSelection || pActiveSelection == (WEAPON *)1 )
		pActiveSelection = m_pWeapon;

	int slot = pActiveSelection ? pActiveSelection->iSlot - 1 : MAX_WEAPON_SLOTS - 1;
	for ( int loop = 0; loop < 2; loop++ )
	{
		for ( ; slot >= 0; slot-- )
		{
			WEAPON *p = weapons.GetFirstPos( slot );
			if ( p )
			{
				pActiveSelection = p;
				return;
			}
		}
		slot = MAX_WEAPON_SLOTS - 1;
	}
	pActiveSelection = NULL;
}



//-------------------------------------------------------------------------
// Drawing code
//-------------------------------------------------------------------------

int CHudAmmo::Draw( float flTime, int localClient, int iDrawFlags )
{
	WeaponsResource &weapons = gWR[localClient];

	int a, x, y, r, g, b;
	int AmmoWidth;

	if (!(gHUD[localClient].m_iWeaponBits & (1<<(WEAPON_SUIT)) ))
		return 1;

	if ( (!m_bUsingTank[localClient] && (gHUD[localClient].m_iHideHUDDisplay & ( HIDEHUD_WEAPONS | HIDEHUD_ALL ))) ||
		 gHUD[0].m_Message.IsGameTitleActive() )
		return 1;

	// Draw Weapon Menu
	if ( iDrawFlags & (HUD_DRAW_LEFT | HUD_DRAW_TOP) )
		DrawWList( flTime, localClient );

	// Draw ammo pickup history
	if ( iDrawFlags & (HUD_DRAW_RIGHT | HUD_DRAW_WIDE_CENTER) )
		gHR.DrawAmmoHistory( flTime, localClient );

	if (!(m_iFlags & HUD_ACTIVE))
		return 0;

	if (!m_pWeapon)
		return 0;

	if ( host_numclients >= 2 && (iDrawFlags & (HUD_DRAW_LEFT | HUD_DRAW_BOTTOM)) )
		DrawWStatus( flTime, localClient );

	WEAPON *pw = m_pWeapon; // shorthand

	// SPR_Draw Ammo
	if ((pw->iAmmoType < 0) && (pw->iAmmo2Type < 0))
		return 0;

	int iFlags = DHN_DRAWZERO; // draw 0 values
	AmmoWidth = gHUD[localClient].GetSpriteRect(gHUD[localClient].m_HUD_number_0).right -
		gHUD[localClient].GetSpriteRect(gHUD[localClient].m_HUD_number_0).left;

	a = (int) max( MIN_ALPHA, m_fFade );

	if (m_fFade > 0)
		m_fFade -= (gHUD[localClient].m_flTimeDelta * 20);

	UnpackRGB( r, g, b, gHUD[localClient].HudColor() );

	ScaleColors(r, g, b, a );

	// Does this weapon have a clip?
	y = ScreenHeight - gHUD[localClient].m_iFontHeight - gHUD[localClient].m_iFontHeight/2 - 24;

	if ( m_bUsingTank[localClient] )
	{
		int dividerWidth = AmmoWidth / 10;

		x = ScreenWidth - 8 * AmmoWidth - 24;
		x = gHUD[localClient].DrawHudNumber( x, y, iFlags | DHN_4DIGITS,
			m_iTankAmmo[localClient], r, g, b ) + AmmoWidth / 2;

		UnpackRGB( r, g, b, gHUD[localClient].HudColor() );
		FillRGBA( x, y, dividerWidth, gHUD[localClient].m_iFontHeight, r, g, b, a );

		ScaleColors( r, g, b, a );
		x += dividerWidth + AmmoWidth / 2;
		gHUD[localClient].DrawHudNumber( x, y, iFlags | DHN_4DIGITS,
			m_iTankAmmoCapacity[localClient], r, g, b );
	}

	// Does weapon have any ammo at all?
	else if ( (iDrawFlags & (HUD_DRAW_RIGHT | HUD_DRAW_BOTTOM)) && m_pWeapon->iAmmoType > 0 )
	{
		int iIconWidth = m_pWeapon->rcAmmo.right - m_pWeapon->rcAmmo.left;

		if (pw->iClip >= 0)
		{
			// room for the number and the '|' and the current ammo

			x = ScreenWidth - (8 * AmmoWidth) - iIconWidth - 8;
			x = gHUD[localClient].DrawHudNumber(x, y, iFlags | DHN_3DIGITS, pw->iClip, r, g, b);

			wrect_t rc;
			rc.top = 0;
			rc.left = 0;
			rc.right = AmmoWidth;
			rc.bottom = 100;

			int iBarWidth =  AmmoWidth/10;

			x += AmmoWidth/2;

			UnpackRGB( r, g, b, gHUD[localClient].HudColor() );

			// draw the | bar
			FillRGBA(x, y, iBarWidth, gHUD[localClient].m_iFontHeight, r, g, b, a);

			x += iBarWidth + AmmoWidth/2;;

			// GL Seems to need this
			ScaleColors(r, g, b, a );
			x = gHUD[localClient].DrawHudNumber(x, y, iFlags | DHN_3DIGITS, weapons.CountAmmo(pw->iAmmoType), r, g, b);
		}
		else
		{
			// SPR_Draw a bullets only line
			x = ScreenWidth - 4 * AmmoWidth - iIconWidth - 8;
			x = gHUD[localClient].DrawHudNumber(x, y, iFlags | DHN_3DIGITS, weapons.CountAmmo(pw->iAmmoType), r, g, b);
		}

		// Draw the ammo Icon
		int iOffset = (m_pWeapon->rcAmmo.bottom - m_pWeapon->rcAmmo.top)/8;
		SPR_Set(m_pWeapon->hAmmo, r, g, b);
		SPR_DrawAdditive(0, x, y - iOffset, &m_pWeapon->rcAmmo);
	}

	if ( !m_bUsingTank[localClient] && (iDrawFlags & (HUD_DRAW_CENTER | HUD_DRAW_WIDE_CENTER)) )
	{
		HSPRITE hCrosshair = pw->hCrosshair;
		wrect_t *pRect = &pw->rcCrosshair;

		if ( host_numclients >= 2 )
		{
			hCrosshair = pw->hSmallCrosshair;
			pRect = &pw->rcSmallCrosshair;
		}

		if ( hCrosshair )
		{
			x = ScreenWidth / 2 - (pRect->right - pRect->left) / 2;
			int yCrosshair = ScreenHeight / 2 - (pRect->bottom - pRect->top) / 2;

			SPR_Set( hCrosshair, 255, 255, 255 );
			SPR_DrawHoles( 0, x, yCrosshair, pRect );
		}
	}

	// Does weapon have seconday ammo?
	if ( (iDrawFlags & (HUD_DRAW_RIGHT | HUD_DRAW_BOTTOM)) && pw->iAmmo2Type > 0 )
	{
		int iIconWidth = m_pWeapon->rcAmmo2.right - m_pWeapon->rcAmmo2.left;

		// Do we have secondary ammo?
		if ((pw->iAmmo2Type != 0) && (weapons.CountAmmo(pw->iAmmo2Type) > 0))
		{
			y -= gHUD[localClient].m_iFontHeight + gHUD[localClient].m_iFontHeight/4;
			x = ScreenWidth - 4 * AmmoWidth - iIconWidth - 8;
			x = gHUD[localClient].DrawHudNumber(x, y, iFlags|DHN_3DIGITS, weapons.CountAmmo(pw->iAmmo2Type), r, g, b);

			// Draw the ammo Icon
			SPR_Set(m_pWeapon->hAmmo2, r, g, b);
			int iOffset = (m_pWeapon->rcAmmo2.bottom - m_pWeapon->rcAmmo2.top)/8;
			SPR_DrawAdditive(0, x, y - iOffset, &m_pWeapon->rcAmmo2);
		}
	}

	return 1;
}

void HUD_SetReloadTime( int localClient, float flTime, float flDuration )
{
	CHud *pHud = HudForClient( localClient );
	if ( pHud )
	{
		pHud->m_Ammo.m_flReloadTime = flTime;
		pHud->m_Ammo.m_flReloadDuration = flDuration;
	}
}

//
// Draws the ammo bar on the hud
//
int DrawBar(int x, int y, int width, int height, float f, int localClient)
{
	int r, g, b;

	if (f < 0)
		f = 0;
	if (f > 1)
		f = 1;

	if (f)
	{
		int w = f * width;

		// Always show at least one pixel if we have ammo.
		if (w <= 0)
			w = 1;
		UnpackRGB(r, g, b, RGB_GREENISH);
		FillRGBA(x, y, w, height, r, g, b, 255);
		x += w;
		width -= w;
	}

	UnpackRGB( r, g, b, gHUD[localClient].HudColor() );

	FillRGBA(x, y, width, height, r, g, b, 128);

	return (x + width);
}



void DrawAmmoBar(WEAPON *p, int x, int y, int width, int height, int localClient)
{
	if ( !p )
		return;

	WeaponsResource &weapons = gWR[localClient];

	if (p->iAmmoType != -1)
	{
		if (!weapons.CountAmmo(p->iAmmoType))
			return;

		float f = (float)weapons.CountAmmo(p->iAmmoType)/(float)p->iMax1;
		
		x = DrawBar(x, y, width, height, f, localClient);


		// Do we have secondary ammo too?

		if (p->iAmmo2Type != -1)
		{
			f = (float)weapons.CountAmmo(p->iAmmo2Type)/(float)p->iMax2;

			x += 5; //!!!

			DrawBar(x, y, width, height, f, localClient);
		}
	}
}

void CHudAmmo::DrawWStatus( float flTime, int localClient )
{
	if ( !m_pWeapon || (gHUD[localClient].m_iHideHUDDisplay & HIDEHUD_WEAPON_SELECTION) )
		return;

	int y = ScreenHeight - (r_widescreen ? 150 : 94);
	int r, g, b;
	UnpackRGB( r, g, b, gHUD[localClient].HudColor() );

	if ( flTime < m_flReloadTime || m_flReloadTime < 0.1f || m_flReloadDuration < 0.1f ||
		 flTime >= m_flReloadTime + m_flReloadDuration )
	{
		m_flReloadTime = m_flReloadDuration = 0;
		if ( !gWR[localClient].HasAmmo( m_pWeapon ) )
			UnpackRGB( r, g, b, RGB_REDISH );
	}
	else
	{
		int w = (flTime - m_flReloadTime) / m_flReloadDuration * 100.0f;

		FillRGBA( 83, y + 58, 102, 2, r, g, b, 255 );
		FillRGBA( 83, y + 58, 2, 13, r, g, b, 255 );
		FillRGBA( 83, y + 70, 104, 2, r, g, b, 255 );
		FillRGBA( 185, y + 58, 2, 12, r, g, b, 255 );
		FillRGBA( 85, y + 60, w, 10, r, g, b, 255 );

		UnpackRGB( r, g, b, RGB_REDISH );
	}

	SPR_Set( m_pWeapon->hActive, r, g, b );
	SPR_DrawAdditive( 0, 50, y, &m_pWeapon->rcActive );

	UnpackRGB( r, g, b, gHUD[localClient].HudColor() );
	FillRGBA( 48, y - 2, 172, 2, r, g, b, 255 );
	FillRGBA( 48, y - 2, 2, 48, r, g, b, 255 );
	FillRGBA( 48, y + 45, 174, 2, r, g, b, 255 );
	FillRGBA( 220, y - 2, 2, 47, r, g, b, 255 );
}




//
// Draw Weapon Menu
//
int CHudAmmo::DrawWList( float flTime, int localClient )
{
	WeaponsResource &weapons = gWR[localClient];
	WEAPON *&pActiveSelection = gpActiveSel[localClient];

	int r,g,b,x,y,a,i;

	if ( !pActiveSelection )
		return 0;

	int iActiveSlot;

	if ( pActiveSelection == (WEAPON *)1 )
		iActiveSlot = -1;	// current slot has no weapons
	else 
		iActiveSlot = pActiveSelection->iSlot;

	x = 18; //!!!
	y = 34; //!!!
	

	// Ensure that there are available choices in the active slot
	if ( iActiveSlot > 0 )
	{
		if ( !weapons.GetFirstPos( iActiveSlot ) )
		{
			pActiveSelection = (WEAPON *)1;
			iActiveSlot = -1;
		}
	}
		
	// Draw top line
	for ( i = 0; i < MAX_WEAPON_SLOTS; i++ )
	{
		int iWidth;

		UnpackRGB( r, g, b, gHUD[localClient].HudColor() );
	
		if ( iActiveSlot == i )
			a = 255;
		else
			a = 192;

		ScaleColors(r, g, b, 255);
		SPR_Set(gHUD[localClient].GetSprite(m_HUD_bucket0 + i), r, g, b );

		// make active slot wide enough to accomodate gun pictures
		if ( i == iActiveSlot )
		{
			WEAPON *p = weapons.GetFirstPos(iActiveSlot);
			if ( p )
				iWidth = p->rcActive.right - p->rcActive.left;
			else
				iWidth = giBucketWidth;
		}
		else
			iWidth = giBucketWidth;

		SPR_DrawAdditive(0, x, y, &gHUD[localClient].GetSpriteRect(m_HUD_bucket0 + i));
		
		x += iWidth + 5;
	}


	a = 128; //!!!
	x = 18;

	// Draw all of the buckets
	for (i = 0; i < MAX_WEAPON_SLOTS; i++)
	{
		y = giBucketHeight + 34;

		// If this is the active slot, draw the bigger pictures,
		// otherwise just draw boxes
		if ( i == iActiveSlot )
		{
			WEAPON *p = weapons.GetFirstPos( i );
			int iWidth = giBucketWidth;
			if ( p )
				iWidth = p->rcActive.right - p->rcActive.left;

			for ( int iPos = 0; iPos < MAX_WEAPON_POSITIONS; iPos++ )
			{
				p = weapons.GetWeaponSlot( i, iPos );

				if ( !p || !p->iId )
					continue;

				UnpackRGB( r, g, b, gHUD[localClient].HudColor() );
			
				// if active, then we must have ammo.

				if ( pActiveSelection == p )
				{
					SPR_Set(p->hActive, r, g, b );
					SPR_DrawAdditive(0, x, y, &p->rcActive);

					SPR_Set(gHUD[localClient].GetSprite(m_HUD_selection), r, g, b );
					SPR_DrawAdditive(0, x, y, &gHUD[localClient].GetSpriteRect(m_HUD_selection));
				}
				else
				{
					// Draw Weapon if Red if no ammo

					if ( weapons.HasAmmo(p) )
						ScaleColors(r, g, b, 192);
					else
					{
						UnpackRGB(r,g,b, RGB_REDISH);
						ScaleColors(r, g, b, 128);
					}

					SPR_Set( p->hInactive, r, g, b );
					SPR_DrawAdditive( 0, x, y, &p->rcInactive );
				}

				// Draw Ammo Bar

				DrawAmmoBar(p, x + giABWidth/2, y, giABWidth, giABHeight, localClient);
				
				y += p->rcActive.bottom - p->rcActive.top + 5;
			}

			x += iWidth + 5;

		}
		else
		{
			// Draw Row of weapons.

			for ( int iPos = 0; iPos < MAX_WEAPON_POSITIONS; iPos++ )
			{
				WEAPON *p = weapons.GetWeaponSlot( i, iPos );
				
				if ( !p || !p->iId )
					continue;

				if ( weapons.HasAmmo(p) )
				{
					UnpackRGB( r, g, b, gHUD[localClient].HudColor() );
					a = 128;
				}
				else
				{
					UnpackRGB(r,g,b, RGB_REDISH);
					a = 96;
				}

				FillRGBA( x, y, giBucketWidth, giBucketHeight, r, g, b, a );

				y += giBucketHeight + 5;
			}

			x += giBucketWidth + 5;
		}
	}	

	return 1;

}


/* =================================
	GetSpriteList

Finds and returns the matching 
sprite name 'psz' and resolution 'iRes'
in the given sprite list 'pList'
iCount is the number of items in the pList
================================= */
client_sprite_t *GetSpriteList(client_sprite_t *pList, const char *psz, int iRes, int iCount)
{
	if (!pList)
		return NULL;

	int i = iCount;
	client_sprite_t *p = pList;

	while(i--)
	{
		if ((!strcmp(psz, p->szName)) && (p->iRes == iRes))
			return p;
		p++;
	}

	return NULL;
}


void HUD_ResetWeaponResources( void )
{
	for ( int i = 0; i < MAX_LOCAL_CLIENTS; i++ )
		gWR[i].Init();
}

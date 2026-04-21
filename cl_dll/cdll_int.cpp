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
//  cdll_int.c
//
// this implementation handles the linking of the engine to the DLL
//

#include "hud.h"
#include "util.h"
#include <string.h>

cl_enginefunc_t gEngfuncs;
CHud gHUD[MAX_LOCAL_CLIENTS];

CHud *HudForClient( int localClient )
{
	if ( localClient < 0 || localClient >= MAX_LOCAL_CLIENTS )
		return NULL;
	return &gHUD[localClient];
}


/*
========================== 
    Initialize

Called when the DLL is first loaded.
==========================
*/
int Initialize( cl_enginefunc_t *pEnginefuncs, int iVersion )
{
	gEngfuncs = *pEnginefuncs;

	//!!! mwh UNDONE We need to think about our versioning strategy. Do we want to try to be compatible
	// with previous versions, especially when we're only 'bonus' functionality? Should it be the engine
	// that decides if the DLL is compliant?

	if (iVersion != CLDLL_INTERFACE_VERSION)
		return 0;

	memcpy(&gEngfuncs, pEnginefuncs, sizeof(cl_enginefunc_t));

	return 1;
}


/*
==========================
	HUD_VidInit

Called when the game initializes
and whenever the vid_mode is changed
so the HUD can reinitialize itself.
==========================
*/

int HUD_VidInit( int localClient )
{
	CHud *hud = HudForClient( localClient );
	if ( !hud )
		return 0;
	hud->VidInit( localClient );
	return 1;
}

/*
==========================
	HUD_Init

Called whenever the client connects
to a server.  Reinitializes all 
the hud variables.
==========================
*/

int HUD_Init( int localClient )
{
	CHud *hud = HudForClient( localClient );
	if ( !hud )
		return 0;
	hud->Init( localClient );

	return 1;
}


/*
==========================
	HUD_Redraw

called every screen frame to
redraw the HUD.
===========================
*/

int HUD_Redraw( float time, int intermission, int localClient, int iDrawFlags )
{
	CHud *hud = HudForClient( localClient );
	if ( !hud )
		return 0;
	hud->Redraw( time, intermission, localClient, iDrawFlags );

	return 1;
}


/*
==========================
	HUD_UpdateClientData

called every time shared client
dll/engine data gets changed,
and gives the cdll a chance
to modify the data.

returns 1 if anything has been changed, 0 otherwise.
==========================
*/

int HUD_UpdateClientData( client_data_t *pcldata, float time, int localClient )
{
	CHud *hud = HudForClient( localClient );
	if ( !hud )
		return 0;
	return hud->UpdateClientData( pcldata, time, localClient );
}

/*
==========================
	HUD_Reset

Called at start and end of demos to restore to "non"HUD state.
==========================
*/

int HUD_Reset( int localClient )
{
	return HUD_VidInit( localClient );
}

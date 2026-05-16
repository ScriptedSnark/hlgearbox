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
// death notice
//
#include "hud.h"
#include "util.h"
#include "parsemsg.h"

#include <string.h>
#include <stdio.h>


DECLARE_MESSAGE( m_DeathNotice, DeathMsg );

struct DeathNoticeItem
{
	char szKiller[MAX_PLAYER_NAME_LENGTH];
	char szVictim[MAX_PLAYER_NAME_LENGTH];
	int iId;	// the index number of the associated sprite
	int iSuicide;
	int iTeamKill;
	float flDisplayTime;
	int localClient;
};

#define MAX_DEATHNOTICES	4
#define DEATHNOTICE_TOP		44

int DEATHNOTICE_DISPLAY_TIME = 6;
DeathNoticeItem rgDeathNoticeList[MAX_LOCAL_CLIENTS][MAX_DEATHNOTICES + 1];

int CHudDeathNotice :: Init( int localClient )
{
	gHUD[localClient].AddHudElem( this );

	HOOK_MESSAGE( DeathMsg );

	CVAR_CREATE( "hud_deathnotice_time", "6", 0, localClient );

	return 1;
}


void CHudDeathNotice :: InitHUDData( void )
{
	memset( rgDeathNoticeList, 0, sizeof(rgDeathNoticeList) );
}


void CHudDeathNotice :: Reset( int localClient )
{
	memset( rgDeathNoticeList, 0, sizeof(rgDeathNoticeList) );
}


int CHudDeathNotice :: VidInit( int localClient )
{
	m_HUD_d_skull = gHUD[localClient].GetSpriteIndex( "d_skull" );

	return 1;
}

int CHudDeathNotice :: Draw( float flTime, int localClient, int iDrawFlags )
{
	if ( !(iDrawFlags & HUD_DRAW_RIGHT) )
		return 1;

	DeathNoticeItem *pNotices = rgDeathNoticeList[localClient];
	int x, y, r, g, b;

	for ( int i = 0; i < MAX_DEATHNOTICES; i++ )
	{
		DeathNoticeItem &notice = pNotices[i];
		if ( notice.iId == 0 )
			break;  // we've gone through them all

		if ( notice.localClient != localClient )
			continue;

		if ( notice.flDisplayTime < flTime )
		{ // display time has expired
			// remove the current item from the list
			memmove( &notice, &pNotices[i+1], sizeof(DeathNoticeItem) * (MAX_DEATHNOTICES - i) );
			i--;  // continue on the next item;  stop the counter getting incremented
			continue;
		}

		notice.flDisplayTime = min( notice.flDisplayTime, gHUD[localClient].m_flTime + DEATHNOTICE_DISPLAY_TIME );

		// Draw the death notice

		y = DEATHNOTICE_TOP + (20 * i);  //!!!

		int id = (notice.iId == -1) ? m_HUD_d_skull : notice.iId;
		if ( id < 0 )
			continue;

		wrect_t &rc = gHUD[localClient].GetSpriteRect( id );
		x = ScreenWidth - ConsoleStringLen( notice.szVictim ) - (rc.right - rc.left) - 8;

		if ( !notice.iSuicide )
		{
			// Draw killers name
			x -= 5 + ConsoleStringLen( notice.szKiller );
			x = 5 + DrawConsoleString( x, y, notice.szKiller );
		}

		r = 255;  g = 80;	b = 0;
		if ( notice.iTeamKill )
		{
			r = 10;	g = 240; b = 10;  // display it in sickly green
		}

		// Draw death weapon
		SPR_Set( gHUD[localClient].GetSprite(id), r, g, b );
		SPR_DrawAdditive( 0, x, y, &rc );

		x += rc.right - rc.left;

		// Draw victims name
		DrawConsoleString( x, y, notice.szVictim );
	}

	return 1;
}

// This message handler may be better off elsewhere
int CHudDeathNotice :: MsgFunc_DeathMsg( int localClient, const char *pszName, int iSize, void *pbuf )
{
	if ( iSize < 2 || !pbuf )
		return 0;

	BEGIN_READ( pbuf, iSize );

	int killer = READ_BYTE();
	int victim = READ_BYTE();
	if ( killer > CHudScoreboard::MAX_PLAYERS || victim > CHudScoreboard::MAX_PLAYERS )
		return 0;

	m_iFlags |= HUD_ACTIVE;

	char killedwith[32];
	strcpy( killedwith, "d_" );
	strncat( killedwith, READ_STRING(), sizeof(killedwith) - 3 );

	gHUD[localClient].m_Scoreboard.GetAllPlayersInfo( localClient );
	gHUD[localClient].m_Scoreboard.DeathMsg( killer, victim, localClient );

	DeathNoticeItem *pNotices = rgDeathNoticeList[localClient];
	int i;
	for ( i = 0; i < MAX_DEATHNOTICES; i++ )
	{
		if ( pNotices[i].iId == 0 )
			break;
	}
	if ( i == MAX_DEATHNOTICES )
	{ // move the rest of the list forward to make room for this item
		memmove( pNotices, pNotices + 1, sizeof(DeathNoticeItem) * MAX_DEATHNOTICES );
		i = MAX_DEATHNOTICES - 1;
	}

	DeathNoticeItem &notice = pNotices[i];
	const char *killer_name = gHUD[localClient].m_Scoreboard.m_PlayerInfoList[ killer ].name;
	const char *victim_name = gHUD[localClient].m_Scoreboard.m_PlayerInfoList[ victim ].name;
	if ( !killer_name )
		killer_name = "";
	if ( !victim_name )
		victim_name = "";

	strncpy( notice.szKiller, killer_name, MAX_PLAYER_NAME_LENGTH - 1 );
	strncpy( notice.szVictim, victim_name, MAX_PLAYER_NAME_LENGTH - 1 );
	notice.szKiller[MAX_PLAYER_NAME_LENGTH - 1] = 0;
	notice.szVictim[MAX_PLAYER_NAME_LENGTH - 1] = 0;

	if ( killer == victim || killer == 0 )
		notice.iSuicide = TRUE;

	if ( !strcmp( killedwith, "d_teammate" ) )
		notice.iTeamKill = TRUE;

	// Find the sprite in the list
	notice.iId = gHUD[localClient].GetSpriteIndex( killedwith );

	DEATHNOTICE_DISPLAY_TIME = CVAR_GET_FLOAT( "hud_deathnotice_time" );
	notice.flDisplayTime = gHUD[localClient].m_flTime + DEATHNOTICE_DISPLAY_TIME;
	notice.localClient = localClient;

	// record the death notice in the console
	if ( notice.iSuicide )
	{
		ConsolePrint( notice.szVictim );

		if ( !strcmp( killedwith, "d_world" ) )
		{
			ConsolePrint( " died" );
		}
		else
		{
			ConsolePrint( " killed self" );
		}
	}
	else if ( notice.iTeamKill )
	{
		ConsolePrint( notice.szKiller );
		ConsolePrint( " killed his teammate " );
		ConsolePrint( notice.szVictim );
	}
	else
	{
		ConsolePrint( notice.szKiller );
		ConsolePrint( " killed " );
		ConsolePrint( notice.szVictim );
	}

	if ( *killedwith && (*killedwith > 13) && strcmp( killedwith, "d_world" ) && !notice.iTeamKill )
	{
		ConsolePrint( " with " );

		// replace the code names with the 'real' names
		if ( !strcmp( killedwith+2, "egon" ) )
			strcpy( killedwith, "d_gluon gun" );
		if ( !strcmp( killedwith+2, "gauss" ) )
			strcpy( killedwith, "d_tau cannon" );

		ConsolePrint( killedwith+2 ); // skip over the "d_" part
	}

	ConsolePrint( "\n" );

	return 1;
}





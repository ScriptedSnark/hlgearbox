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
// Scoreboard.cpp
//
// implementation of CHudScoreboard class
//

#include "hud.h"
#include "util.h"
#include "parsemsg.h"
#include "../engine/host.h"

#include <string.h>
#include <strings.h>
#include <stdio.h>

DECLARE_COMMAND( m_Scoreboard, ShowScores );
DECLARE_COMMAND( m_Scoreboard, HideScores );

DECLARE_MESSAGE( m_Scoreboard, ScoreInfo );
DECLARE_MESSAGE( m_Scoreboard, TeamInfo );
DECLARE_MESSAGE( m_Scoreboard, TeamScore );

char g_szScoreboardText[64];

int CHudScoreboard :: Init( int localClient )
{
	gHUD[localClient].AddHudElem( this );

	// Hook messages & commands here
	if ( localClient == 0 )
	{
		HOOK_COMMAND( "+showscores", ShowScores );
		HOOK_COMMAND( "-showscores", HideScores );
	}

	HOOK_MESSAGE( ScoreInfo );
	HOOK_MESSAGE( TeamScore );
	HOOK_MESSAGE( TeamInfo );

	InitHUDData( localClient );

	return 1;
}


int CHudScoreboard :: VidInit( int localClient )
{
	// Load sprites here

	return 1;
}

void CHudScoreboard :: InitHUDData( int localClient )
{
	memset( m_PlayerExtraInfo, 0, sizeof m_PlayerExtraInfo );
	m_iLastKilledBy = 0;
	m_fLastKillTime = 0;
	m_iPlayerNum = 0;
	m_iNumTeams = 0;
	m_iShowscoresHeld = 0;
	memset( m_TeamInfo, 0, sizeof m_TeamInfo );

	m_iFlags &= ~HUD_ACTIVE;  // starts out inactive

	m_iFlags |= HUD_INTERMISSION; // is always drawn during an intermission
}

/* The scoreboard
We have a minimum width of 1-320 - we could have the field widths scale with it?
*/

// Y positions
#define ROW_GAP  23
#define ROW_TOP  130
#define ROW_RANGE_MIN 24
#define ROW_RANGE_MAX ( ScreenHeight - 50 )

int CHudScoreboard :: Draw( float fTime, int localClient, int iDrawFlags )
{
	if ( (iDrawFlags & (HUD_DRAW_RIGHT | HUD_DRAW_TOP)) && !gHUD[localClient].m_Teamplay && host_numclients >= 2 )
	{
		wrect_t rect = gHUD[localClient].GetSpriteRect( gHUD[localClient].m_HUD_number_0 );
		int x = ScreenWidth - 3 * (rect.right - rect.left) - 24;
		int y = gHUD[localClient].m_iFontHeight / 2 + 24;
		int r, g, b;
		UnpackRGB( r, g, b, gHUD[localClient].HudColor() );
		gHUD[localClient].DrawHudNumber( x, y, DHN_DRAWZERO, m_PlayerExtraInfo[localClient + 1].frags, r, g, b );
	}

	if ( !(iDrawFlags & (HUD_DRAW_CENTER | HUD_DRAW_WIDE_CENTER | HUD_DRAW_INTERMISSION)) )
		return 1;

	if ( !m_iShowscoresHeld && (gHUD[localClient].m_Teamplay == 1 || (gHUD[localClient].m_Health.m_iHealth > 0 && !gHUD[localClient].m_iIntermission)) )
		return 1;

	GetAllPlayersInfo( localClient );

	// just sort the list on the fly
	// list is sorted first by frags, then by deaths
	float list_slot = 0;
	int xpos_rel = (ScreenWidth - 40 - (int)TextMessageGet( "SCORE_ACCURACY" )->y) / 2;
	client_textmessage_t *pPlayer = TextMessageGet( "SCORE_PLAYER" );

	// print the heading line
	int ypos = ROW_TOP + ROW_RANGE_MIN + (list_slot * ROW_GAP);
	int	xpos = (int)pPlayer->x + xpos_rel;

	if ( !gHUD[localClient].m_Teamplay )
		gHUD[localClient].DrawHudString( xpos, ypos, (int)pPlayer->y + xpos_rel, (char *)pPlayer->pMessage, 255, 140, 0, localClient );
	else
		gHUD[localClient].DrawHudString( xpos, ypos, (int)pPlayer->y + xpos_rel, (char *)pPlayer->pMessage, 255, 140, 0, localClient );

	client_textmessage_t *pKills = TextMessageGet( "SCORE_KILLS" );
	gHUD[localClient].DrawHudStringReverse( (int)pKills->y + xpos_rel, ypos, 0, (char *)pKills->pMessage, 255, 140, 0, localClient );
	gHUD[localClient].DrawHudString( (int)pKills->y + xpos_rel + 10, ypos, ScreenWidth, "/", 255, 140, 0, localClient );

	client_textmessage_t *pDeaths = TextMessageGet( "SCORE_DEATHS" );
	gHUD[localClient].DrawHudString( (int)pDeaths->x + xpos_rel + 5, ypos, ScreenWidth, (char *)pDeaths->pMessage, 255, 140, 0, localClient );

	client_textmessage_t *pDamage = TextMessageGet( "SCORE_DAMAGE" );
	gHUD[localClient].DrawHudString( (int)pDamage->y + xpos_rel - 35, ypos, ScreenWidth, (char *)pDamage->pMessage, 255, 140, 0, localClient );

	client_textmessage_t *pAccuracy = TextMessageGet( "SCORE_ACCURACY" );
	gHUD[localClient].DrawHudString( (int)pAccuracy->y + xpos_rel - 35, ypos, ScreenWidth, (char *)pAccuracy->pMessage, 255, 140, 0, localClient );

	list_slot += 1.2;
	ypos = ROW_TOP + ROW_RANGE_MIN + (list_slot * ROW_GAP);
	xpos = (int)pPlayer->x + xpos_rel;
	FillRGBA( xpos - 5, ypos, (int)pAccuracy->y + 35, 2, 255, 140, 0, 255 );  // draw the seperator line
	
	list_slot += 0.8;

	if ( !gHUD[localClient].m_Teamplay )
	{
		// it's not teamplay,  so just draw a simple player list
		DrawPlayers( localClient, iDrawFlags, xpos_rel, list_slot );
		return 1;
	}

	// clear out team scores
	for ( int i = 1; i <= m_iNumTeams; i++ )
	{
		if ( !m_TeamInfo[i].scores_overriden )
			m_TeamInfo[i].frags = m_TeamInfo[i].deaths = 0;
		m_TeamInfo[i].ping = m_TeamInfo[i].packetloss = 0;
	}

	// recalc the team scores, then draw them
	for ( int i = 1; i < MAX_PLAYERS; i++ )
	{
		if ( m_PlayerInfoList[i].name == NULL )
			continue; // empty player slot, skip

		if ( m_PlayerExtraInfo[i].teamname[0] == 0 )
			continue; // skip over players who are not in a team

		// find what team this player is in
		int j;
		for ( j = 1; j <= m_iNumTeams; j++ )
		{
			if ( !strncasecmp( m_PlayerExtraInfo[i].teamname, m_TeamInfo[j].name, MAX_TEAM_NAME ) )
				break;
		}
		if ( j > m_iNumTeams )  // player is not in a team, skip to the next guy
			continue;

		if ( !m_TeamInfo[j].scores_overriden )
		{
			m_TeamInfo[j].frags += m_PlayerExtraInfo[i].frags;
			m_TeamInfo[j].deaths += m_PlayerExtraInfo[i].deaths;
		}

		m_TeamInfo[j].ping += m_PlayerInfoList[i].ping;
		m_TeamInfo[j].packetloss += m_PlayerInfoList[i].packetloss;

		if ( m_PlayerInfoList[i].thisplayer )
			m_TeamInfo[j].ownteam = TRUE;
		else
			m_TeamInfo[j].ownteam = FALSE;
	}

	// find team ping/packetloss averages
	for ( int i = 1; i <= m_iNumTeams; i++ )
	{
		m_TeamInfo[i].already_drawn = FALSE;

		if ( m_TeamInfo[i].players > 0 )
		{
			m_TeamInfo[i].ping /= m_TeamInfo[i].players;  // use the average ping of all the players in the team as the teams ping
			m_TeamInfo[i].packetloss /= m_TeamInfo[i].players;  // use the average ping of all the players in the team as the teams ping
		}
	}

	// Draw the teams
	while ( 1 )
	{
		int highest_frags = -99999; int lowest_deaths = 99999;
		int best_team = 0;

		for ( int i = 1; i <= m_iNumTeams; i++ )
		{
			if ( m_TeamInfo[i].players < 0 )
				continue;

			if ( !m_TeamInfo[i].already_drawn && m_TeamInfo[i].frags >= highest_frags )
			{
				if ( m_TeamInfo[i].frags > highest_frags || m_TeamInfo[i].deaths < lowest_deaths )
				{
					best_team = i;
					lowest_deaths = m_TeamInfo[i].deaths;
					highest_frags = m_TeamInfo[i].frags;
				}
			}
		}

		// draw the best team on the scoreboard
		if ( !best_team )
			break;

		// draw out the best team
		team_info_t *team_info = &m_TeamInfo[best_team];

		ypos = ROW_TOP + ROW_RANGE_MIN + (list_slot * ROW_GAP);

		// check we haven't drawn too far down
		if ( ypos > ROW_RANGE_MAX )  // don't draw to close to the lower border
			break;

		xpos = (int)pPlayer->x + xpos_rel;
		int r = 255, g = 225, b = 55; // draw the stuff kinda yellowish

		if ( team_info->ownteam ) // if it is their team, draw the background different color
		{
			// overlay the background in blue,  then draw the score text over it
			FillRGBA( xpos - 5, ypos, (int)pAccuracy->y - 5, ROW_GAP, 0, 0, 255, 70 );
		}

		// draw their name (left to right)
		gHUD[localClient].DrawHudString( xpos, ypos, (int)pPlayer->y + xpos_rel, team_info->name, r, g, b, localClient );

		// draw kills (right to left)
		xpos = (int)pKills->x + xpos_rel;
		gHUD[localClient].DrawHudNumberString( xpos, ypos, (int)pKills->x + xpos_rel, team_info->frags, r, g, b, localClient );

		// draw divider
		xpos = (int)pKills->y + xpos_rel + 10;
		gHUD[localClient].DrawHudString( xpos, ypos, xpos + 20, "/", r, g, b, localClient );

		// draw deaths
		xpos = (int)pDeaths->x + xpos_rel;
		gHUD[localClient].DrawHudNumberString( xpos, ypos, (int)pDeaths->x + xpos_rel, team_info->deaths, r, g, b, localClient );

	/*  Packetloss removed on Kelly 'shipping nazi' Bailey's orders
		sprintf( buf, " %d", team_info->packetloss );
		gHUD[localClient].DrawHudString( xpos, ypos, xpos+50, buf, r, g, b, localClient );
	*/

		team_info->already_drawn = TRUE;  // set the already_drawn to be TRUE, so this team won't get drawn again
		list_slot++;

		// draw all the players that belong to this team, indented slightly
		list_slot = DrawPlayers( localClient, iDrawFlags, xpos_rel, list_slot, 10, team_info->name );
	}

	// draw all the players who are not in a team
	list_slot += 0.5;
	DrawPlayers( localClient, iDrawFlags, xpos_rel, list_slot, 0, "" );

	return 1;
}

// returns the ypos where it finishes drawing
int CHudScoreboard :: DrawPlayers( int localClient, int iDrawFlags, int xpos_rel, float list_slot, int nameoffset, char *team )
{
	// draw the players, in order,  and restricted to team if set
	while ( 1 )
	{
		// Find the top ranking player
		int highest_frags = -99999;	int lowest_deaths = 99999;
		int best_player = 0;

		for ( int i = 1; i < MAX_PLAYERS; i++ )
		{
			if ( m_PlayerInfoList[i].name && m_PlayerExtraInfo[i].frags >= highest_frags )
			{
				if ( !(team && strncasecmp(m_PlayerExtraInfo[i].teamname, team, MAX_TEAM_NAME)) )  // make sure it is the specified team
				{
					extra_player_info_t *pl_info = &m_PlayerExtraInfo[i];
					if ( pl_info->frags > highest_frags || pl_info->deaths < lowest_deaths )
					{
						best_player = i;
						lowest_deaths = pl_info->deaths;
						highest_frags = pl_info->frags;
					}
				}
			}
		}

		if ( !best_player )
			break;

		// draw out the best player
		hud_player_info_t *pl_info = &m_PlayerInfoList[best_player];

		int ypos = ROW_TOP + ROW_RANGE_MIN + (list_slot * ROW_GAP);

		// check we haven't drawn too far down
		if ( ypos > ROW_RANGE_MAX )  // don't draw to close to the lower border
			break;

		client_textmessage_t *pPlayer = TextMessageGet( "SCORE_PLAYER" );
		client_textmessage_t *pAccuracy = TextMessageGet( "SCORE_ACCURACY" );

		int xpos = (int)pPlayer->x + xpos_rel;
		int r = 255, g = 255, b = 255;
		int thisPlayer = pl_info->thisplayer && pl_info->localClient == localClient;
		if ( (iDrawFlags & (HUD_DRAW_CENTER | HUD_DRAW_WIDE_CENTER)) && best_player == m_iLastKilledBy && m_fLastKillTime && m_fLastKillTime > gHUD[localClient].m_flTime )
		{
			if ( thisPlayer )
			{  // green is the suicide color? i wish this could do grey...
				FillRGBA( (int)pPlayer->x + xpos_rel - 5, ypos, (int)pAccuracy->y - 5, ROW_GAP, 80, 155, 0, 70 );
			}
			else
			{  // Highlight the killers name - overlay the background in red,  then draw the score text over it
				FillRGBA( (int)pPlayer->x + xpos_rel - 5, ypos, (int)pAccuracy->y - 5, ROW_GAP, 255, 0, 0, (m_fLastKillTime - gHUD[localClient].m_flTime) * 15 );
			}
		}
		else if ( (iDrawFlags & (HUD_DRAW_CENTER | HUD_DRAW_WIDE_CENTER)) && thisPlayer && host_numclients >= 2 ) // if it is their name, draw it a different color
		{
			// overlay the background in blue,  then draw the score text over it
			FillRGBA( (int)pPlayer->x + xpos_rel - 5, ypos, (int)pAccuracy->y - 5, ROW_GAP, 0, 0, 255, 70 );
		}

		// draw their name (left to right)
		gHUD[localClient].DrawHudString( xpos + nameoffset, ypos, (int)pPlayer->y + xpos_rel, pl_info->name, r, g, b, localClient );

		// draw kills (right to left)
		client_textmessage_t *pKills = TextMessageGet( "SCORE_KILLS" );
		xpos = (int)pKills->y + xpos_rel;
		gHUD[localClient].DrawHudNumberString( xpos, ypos, (int)pKills->x + xpos_rel, m_PlayerExtraInfo[best_player].frags, r, g, b, localClient );

		// draw divider
		xpos = (int)pKills->y + xpos_rel + 10;
		gHUD[localClient].DrawHudString( xpos, ypos, xpos + 20, "/", r, g, b, localClient );

		// draw deaths
		client_textmessage_t *pDeaths = TextMessageGet( "SCORE_DEATHS" );
		xpos = (int)pDeaths->y + xpos_rel;
		gHUD[localClient].DrawHudNumberString( xpos, ypos, (int)pDeaths->x + xpos_rel, m_PlayerExtraInfo[best_player].deaths, r, g, b, localClient );

		client_textmessage_t *pDamage = TextMessageGet( "SCORE_DAMAGE" );
		xpos = (int)pDamage->y + xpos_rel;
		gHUD[localClient].DrawHudNumberString( xpos + 30, ypos, (int)pDamage->x + xpos_rel, m_PlayerExtraInfo[best_player].damage, r, g, b, localClient );

		pAccuracy = TextMessageGet( "SCORE_ACCURACY" );
		sprintf( g_szScoreboardText, "%d%%", (int)((1.0f / m_PlayerExtraInfo[best_player].shotsFired) * m_PlayerExtraInfo[best_player].shotsHit * 100) );
		xpos = ((int)pAccuracy->y - (int)pAccuracy->x) / 2 + (int)pAccuracy->x + xpos_rel;
		gHUD[localClient].DrawHudStringReverse( xpos + 55, ypos, xpos - 20, g_szScoreboardText, r, g, b, localClient );

	/*  Packetloss removed on Kelly 'shipping nazi' Bailey's orders
		if ( m_PlayerInfoList[best_player].packetloss >= 63 )
		{
			UnpackRGB( r, g, b, RGB_REDISH );
			sprintf( buf, " !!!!" );
		}
		else
		{
			sprintf( buf, " %d", m_PlayerInfoList[best_player].packetloss );
		}

		gHUD[localClient].DrawHudString( xpos, ypos, xpos+50, buf, r, g, b, localClient );
	*/

		pl_info->name = NULL;  // set the name to be NULL, so this client won't get drawn again
		list_slot++;
	}

	return list_slot;
}


void CHudScoreboard :: GetAllPlayersInfo( int localClient )
{
	for ( int i = 1; i < MAX_PLAYERS; i++ )
	{
		GetPlayerInfo( i, &m_PlayerInfoList[i], localClient );

		if ( m_PlayerInfoList[i].thisplayer && m_PlayerInfoList[i].localClient == localClient )
			m_iPlayerNum = i;  // !!!HACK: this should be initialized elsewhere... maybe gotten from the engine
	}
}

int CHudScoreboard :: MsgFunc_ScoreInfo( int localClient, const char *pszName, int iSize, void *pbuf )
{
	if ( iSize != 11 || !pbuf )
		return 0;

	m_iFlags |= HUD_ACTIVE;

	BEGIN_READ( pbuf, iSize );
	short cl = READ_BYTE();
	short frags = READ_SHORT();
	short deaths = READ_SHORT();
	short damage = READ_SHORT();
	short shotsFired = READ_SHORT();
	short shotsHit = READ_SHORT();

	if ( cl > 0 && cl <= MAX_PLAYERS )
	{
		extra_player_info_t &playerInfo = m_PlayerExtraInfo[cl];
		playerInfo.frags = frags;
		playerInfo.deaths = deaths;
		playerInfo.damage = damage;
		playerInfo.shotsFired = shotsFired;
		playerInfo.shotsHit = shotsHit;
	}

	return 1;
}

// Message handler for TeamInfo message
// accepts two values:
//		byte: client number
//		string: client team name
int CHudScoreboard :: MsgFunc_TeamInfo( int localClient, const char *pszName, int iSize, void *pbuf )
{
	if ( !pbuf || iSize < 2 )
		return 0;

	const char *name = (const char *)pbuf + 1;
	if ( !memchr( name, 0, iSize - 1 ) )
		return 0;

	BEGIN_READ( pbuf, iSize );
	short cl = READ_BYTE();
	
	if ( cl > 0 && cl <= MAX_PLAYERS )
	{  // set the players team
		strncpy( m_PlayerExtraInfo[cl].teamname, READ_STRING(), MAX_TEAM_NAME );
	}

	// rebuild the list of teams

	// clear out player counts from teams
	for ( int i = 1; i <= m_iNumTeams; i++ )
	{
		m_TeamInfo[i].players = 0;
	}

	// rebuild the team list
	GetAllPlayersInfo( localClient );
	m_iNumTeams = 0;
	for ( int i = 1; i < MAX_PLAYERS; i++ )
	{
		if ( m_PlayerInfoList[i].name == NULL )
			continue;

		if ( m_PlayerExtraInfo[i].teamname[0] == 0 )
			continue; // skip over players who are not in a team

		// is this player in an existing team?
		int j;
		for ( j = 1; j <= m_iNumTeams; j++ )
		{
			if ( m_TeamInfo[j].name[0] == '\0' )
				break;

			if ( !strncasecmp( m_PlayerExtraInfo[i].teamname, m_TeamInfo[j].name, MAX_TEAM_NAME ) )
				break;
		}

		if ( j > m_iNumTeams )
		{ // they aren't in a listed team, so make a new one
			// search through for an empty team slot
			for ( j = 1; j <= m_iNumTeams; j++ )
			{
				if ( m_TeamInfo[j].name[0] == '\0' )
					break;
			}
			m_iNumTeams = max( j, m_iNumTeams );

			strncpy( m_TeamInfo[j].name, m_PlayerExtraInfo[i].teamname, MAX_TEAM_NAME );
			m_TeamInfo[j].players = 0;
		}

		m_TeamInfo[j].players++;
	}

	// clear out any empty teams
	for ( int i = 1; i <= m_iNumTeams; i++ )
	{
		if ( m_TeamInfo[i].players < 1 )
			memset( &m_TeamInfo[i], 0, sizeof(team_info_t) );
	}

	return 1;
}

// Message handler for TeamScore message
// accepts three values:
//		string: team name
//		short: teams kills
//		short: teams deaths 
// if this message is never received, then scores will simply be the combined totals of the players.
int CHudScoreboard :: MsgFunc_TeamScore( int localClient, const char *pszName, int iSize, void *pbuf )
{
	if ( !pbuf || iSize < 5 )
		return 0;

	if ( !memchr( pbuf, 0, iSize - 4 ) )
		return 0;

	BEGIN_READ( pbuf, iSize );
	char *TeamName = READ_STRING();

	// find the team matching the name
	int i;
	for ( i = 1; i <= m_iNumTeams; i++ )
	{
		if ( !strncasecmp( TeamName, m_TeamInfo[i].name, MAX_TEAM_NAME ) )
			break;
	}
	if ( i > m_iNumTeams )
		return 1;

	// use this new score data instead of combined player scores
	m_TeamInfo[i].scores_overriden = TRUE;
	m_TeamInfo[i].frags = READ_SHORT();
	m_TeamInfo[i].deaths = READ_SHORT();
	
	return 1;
}

void CHudScoreboard :: DeathMsg( int killer, int victim, int localClient )
{
	// if we were the one killed,  or the world killed us, set the scoreboard to indicate suicide
	if ( victim == m_iPlayerNum || killer == 0 )
	{
		m_iLastKilledBy = killer ? killer : m_iPlayerNum;
		m_fLastKillTime = gHUD[localClient].m_flTime + 10;	// display who we were killed by for 10 seconds

		if ( killer == m_iPlayerNum )
			m_iLastKilledBy = m_iPlayerNum;
	}
}



void CHudScoreboard :: UserCmd_ShowScores( int localClient )
{
	m_iShowscoresHeld = TRUE;
}

void CHudScoreboard :: UserCmd_HideScores( int localClient )
{
	m_iShowscoresHeld = FALSE;
}

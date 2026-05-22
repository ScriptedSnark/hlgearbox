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
// saytext.cpp
//
// implementation of CHudSayText class
//

#include "hud.h"
#include "util.h"
#include "parsemsg.h"

#include <string.h>

#define MAX_LINES	5
#define MAX_CHARS_PER_LINE	256  /* it can be less than this, depending on char size */

// allow 20 pixels on either side of the text
#define MAX_LINE_WIDTH  ( ScreenWidth - 40 )
#define LINE_START  10

DECLARE_MESSAGE( m_SayText, SayText );

float SCROLL_SPEED = 5;
float flScrollTime;  // the time at which the lines next scroll up
int Y_START;
int line_height;
char g_szLineBuffer[MAX_LINES + 1][MAX_CHARS_PER_LINE];

int CHudSayText :: Init( int localClient )
{
	gHUD[localClient].AddHudElem( this );

	HOOK_MESSAGE( SayText );

	InitHUDData( localClient );

	CVAR_CREATE( "hud_saytext_time", "5", 0, localClient );

	return 1;
}


void CHudSayText :: InitHUDData( int localClient )
{
	memset( g_szLineBuffer, 0, sizeof g_szLineBuffer );
}

int CHudSayText :: VidInit( int localClient )
{
	return 1;
}


int ScrollTextUp( void )
{
	ConsolePrint( g_szLineBuffer[0] ); // move the first line into the console buffer
	g_szLineBuffer[MAX_LINES][0] = 0;
	memmove( g_szLineBuffer[0], g_szLineBuffer[1], sizeof(g_szLineBuffer) - sizeof(g_szLineBuffer[0]) ); // overwrite the first line
	g_szLineBuffer[MAX_LINES - 1][0] = 0;

	if ( g_szLineBuffer[0][0] == ' ' ) // also scroll up following lines
	{
		g_szLineBuffer[0][0] = 2;
		return 1 + ScrollTextUp();
	}
	return 1;
}

int CHudSayText :: Draw( float flTime, int localClient, int iDrawFlags )
{
	if ( !(iDrawFlags & (HUD_DRAW_CENTER | HUD_DRAW_WIDE_CENTER)) )
		return 1;

	int y = Y_START + 24;

	// make sure the scrolltime is within reasonable bounds,  to guard against the clock being reset
	flScrollTime = min( flScrollTime, flTime + SCROLL_SPEED );

	// make sure the scrolltime is within reasonable bounds,  to guard against the clock being reset
	flScrollTime = min( flScrollTime, flTime + SCROLL_SPEED );

	if ( flScrollTime <= flTime )
	{
		if ( *g_szLineBuffer[0] )
		{
			flScrollTime = flTime + SCROLL_SPEED;
			// push the console up
			ScrollTextUp();
		}
		else
		{ // buffer is empty,  just disable drawing of this section
			m_iFlags &= ~HUD_ACTIVE;
		}
	}

	for ( int i = 0; i < MAX_LINES; i++ )
	{
		if ( *g_szLineBuffer[i] )
			DrawConsoleString( LINE_START, y, g_szLineBuffer[i] );

		y += line_height;
	}


	return 1;
}

int CHudSayText :: MsgFunc_SayText( int localClient, const char *pszName, int iSize, void *pbuf )
{
	if ( !pbuf || iSize < 2 )
		return 0;

	if ( !memchr( (char *)pbuf + 1, 0, iSize - 1 ) )
		return 0;
	BEGIN_READ( pbuf, iSize );
	READ_BYTE();		// the client who spoke the message
	SayTextPrint( READ_STRING(), iSize - 1, localClient );
	return 1;
}

void CHudSayText :: SayTextPrint( const char *pszBuf, int iBufSize, int localClient )
{
	if ( iBufSize < 1 )
		return;

	// find an empty string slot
	int i;
	for ( i = 0; i < MAX_LINES; i++ )
	{
		if ( ! *g_szLineBuffer[i] )
			break;
	}
	if ( i == MAX_LINES )
	{
		// force scroll buffer up
		ScrollTextUp();
		i = MAX_LINES - 1;
	}

	strncpy( g_szLineBuffer[i], pszBuf, MAX_CHARS_PER_LINE - 1 );
	g_szLineBuffer[i][MAX_CHARS_PER_LINE - 1] = 0;

	// make sure the text fits in one line
	EnsureTextFitsInOneLineAndWrapIfHaveTo( i, localClient );

	// Set scroll time
	if ( i == 0 )
	{
		SCROLL_SPEED = CVAR_GET_FLOAT( "hud_saytext_time" );
		flScrollTime = gHUD[localClient].m_flTime + SCROLL_SPEED;
	}

	m_iFlags |= HUD_ACTIVE;
	PlaySound( "misc/talk.wav", 1, localClient );

	if ( ScreenHeight >= 480 )
		Y_START = ScreenHeight - 45;
	else
		Y_START = ScreenHeight - 35;
	Y_START -= (line_height * (MAX_LINES+1));

}

void CHudSayText :: EnsureTextFitsInOneLineAndWrapIfHaveTo( int line, int localClient )
{
	char *pszLine = g_szLineBuffer[line];
	int width = 0;
	GetConsoleStringSize( pszLine, &width, &line_height );
	if ( !*pszLine || width + LINE_START <= MAX_LINE_WIDTH )
		return;

	// string is too long to fit on line
	// scan the string until we find what word is too long,  and wrap the end of the sentence after the word
	int length = LINE_START;
	char *last_break = NULL;
	char *x;
	for ( x = pszLine; *x; x++ )
	{
		if ( *x == ' ' && x != pszLine )  // store each line break,  except for the very first character
			last_break = x;

		char buf[2] = { *x, 0 }; // get the length of the current character
		int tmp_len = 0;
		GetConsoleStringSize( buf, &tmp_len, &line_height );
		length += tmp_len;
		if ( length > MAX_LINE_WIDTH )  // needs to be broken up
			break;
	}
	if ( !*x )
		return;

	if ( !last_break )
		last_break = x > pszLine ? x - 1 : pszLine;
	char *first_break = pszLine + 1;
	if ( last_break < first_break )
		last_break = first_break;
	if ( !*last_break )
		return;

	// find an empty string slot
	int j;
	for ( j = 0; j < MAX_LINES && *g_szLineBuffer[j]; j++ )
		;
	if ( j == MAX_LINES )
	{
		int n = 1;
		while ( n < MAX_LINES && g_szLineBuffer[n][0] == ' ' )
			n++;
		if ( line < n )
		{
			*last_break = 0;
			return;
		}
		n = ScrollTextUp();
		last_break = g_szLineBuffer[line - n] + (last_break - pszLine);
		j -= n;
	}

	if ( *last_break == ' ' )
		strcpy( g_szLineBuffer[j], last_break );
	*last_break = 0; // cut off the last string
	EnsureTextFitsInOneLineAndWrapIfHaveTo( j, localClient );
}

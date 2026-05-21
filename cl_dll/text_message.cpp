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
// text_message.cpp
//
// implementation of CHudTextMessage class
//
// this class routes messages through titles.txt for localisation
//

#include "hud.h"
#include "util.h"
#include <string.h>
#include <stdio.h>
#include "parsemsg.h"

#define MAX_TEXTMSG_LENGTH 128

char g_szLocaliseTextName[255];
char g_szTextMessage[6][MAX_TEXTMSG_LENGTH];

DECLARE_MESSAGE( m_TextMessage, TextMsg );

int CHudTextMessage::Init( int localClient )
{
	HOOK_MESSAGE( TextMsg );

	gHUD[localClient].AddHudElem( this );

	Reset( localClient );

	return 1;
};

int CHudTextMessage::VidInit( int localClient )
{
	return 0;
}

int CHudTextMessage::Draw( float flTime, int localClient, int iDrawFlags )
{
	return 0;
}

// Searches through the string for any msg names (indicated by a '#')
// any found are looked up in titles.txt and the new message substituted
// the new value is pushed into dst_buffer
char *CHudTextMessage::LocaliseTextString( const char *msg, char *dst_buffer, int buffer_size )
{
	if ( buffer_size <= 0 )
		return dst_buffer;

	char *dst = dst_buffer;
	char *end = dst_buffer + buffer_size - 1;
	const char *src = msg;
	int remaining = buffer_size;

	while ( *src && remaining > 0 )
	{
		remaining--;

		if ( *src == '#' )
		{
			// cut msg name out of string
			const char *word = src + 1;
			const char *wordEnd = word;

			while ( *wordEnd >= 'A' && *wordEnd <= 'z' )
				wordEnd++;

			size_t length = wordEnd - word;

			if ( length < sizeof(g_szLocaliseTextName) )
			{
				memcpy( g_szLocaliseTextName, word, length );
				g_szLocaliseTextName[length] = 0;

				// lookup msg name in titles.txt
				client_textmessage_t *text = TextMessageGet( g_szLocaliseTextName );

				if ( text && text->pMessage )
				{
					// copy string into message over the msg name
					const char *replacement = text->pMessage;

					while ( *replacement && dst < end )
						*dst++ = *replacement++;

					src = wordEnd;
					continue;
				}
			}
		}

		if ( dst < end )
			*dst++ = *src;

		src++;
	}

	*dst = 0;

	if ( remaining > 0 && remaining - 1 < dst - dst_buffer )
		dst_buffer[remaining - 1] = 0;

	return dst_buffer;
}

char *CHudTextMessage::BufferedLocaliseTextString( const char *msg, char *dst_buffer )
{
	return LocaliseTextString( msg, dst_buffer, MAX_LOCALISED_TEXT_LENGTH );
}

// Simplified version of LocaliseTextString;  assumes string is only one word
const char *CHudTextMessage::LookupString( const char *msg, int *msg_dest )
{
	if ( !msg )
		return "";

	// '#' character indicates this is a reference to a string in titles.txt, and not the string itself
	if ( msg[0] == '#' ) 
	{
		// this is a message name, so look up the real message
		client_textmessage_t *clmsg = TextMessageGet( msg+1 );

		if ( !clmsg || !(clmsg->pMessage) )
			return msg; // lookup failed, so return the original string
		
		if ( msg_dest )
		{
			// check to see if titles.txt info overrides msg destination
			// if clmsg->effect is less than 0, then clmsg->effect holds -1 * message_destination
			if ( clmsg->effect < 0 )  // 
				*msg_dest = -clmsg->effect;
		}

		return clmsg->pMessage;
	}
	else
	{  // nothing special about this message, so just return the same string
		return msg;
	}
}

void StripEndNewlineFromString( char *str )
{
	size_t length = strlen( str );
	if ( length > 0 && (str[length - 1] == '\n' || str[length - 1] == '\r') )
		str[length - 1] = 0;
}

// converts all '\r' characters to '\n', so that the engine can deal with the properly
// returns a pointer to str
char* ConvertCRtoNL( char *str )
{
	for ( char *ch = str; *ch != 0; ch++ )
		if ( *ch == '\r' )
			*ch = '\n';
	return str;
}

// Message handler for text messages
// displays a string, looking them up from the titles.txt file, which can be localised
// parameters:
//   byte:   message direction  ( HUD_PRINTCONSOLE, HUD_PRINTNOTIFY, HUD_PRINTCENTER, HUD_PRINTTALK )
//   string: message
// optional parameters:
//   string: message parameter 1
//   string: message parameter 2
//   string: message parameter 3
//   string: message parameter 4
// any string that starts with the character '#' is a message name, and is used to look up the real message in titles.txt
// the next (optional) one to four strings are parameters for that string (which can also be message names if they begin with '#')
int CHudTextMessage::MsgFunc_TextMsg( int localClient, const char *pszName, int iSize, void *pbuf )
{
	BEGIN_READ( pbuf, iSize );

	int msg_dest = READ_BYTE();

	const char *format = LookupString( READ_STRING(), &msg_dest );
	strncpy( g_szTextMessage[0], format, MAX_TEXTMSG_LENGTH );
	g_szTextMessage[0][MAX_TEXTMSG_LENGTH - 1] = 0;

	// keep reading strings and using C format strings for subsituting the strings into the localised text string
	for ( int i = 1; i < 5; i++ )
	{
		const char *argument = LookupString( READ_STRING() );
		strncpy( g_szTextMessage[i], argument, MAX_TEXTMSG_LENGTH );
		g_szTextMessage[i][MAX_TEXTMSG_LENGTH - 1] = 0;

		StripEndNewlineFromString( g_szTextMessage[i] );  // these strings are meant for subsitution into the main strings, so cull the automatic end newlines
	}

	if ( msg_dest < HUD_PRINTNOTIFY || msg_dest > HUD_PRINTCENTER )
		return 1;

	char szLocalised[MAX_LOCALISED_TEXT_LENGTH];
	int prefix = msg_dest == HUD_PRINTNOTIFY;
	size_t capacity = (msg_dest == HUD_PRINTTALK ? 256 : sizeof(szLocalised)) - prefix;
	char *text = szLocalised + prefix;
	*text = 0;

	if ( prefix )
		szLocalised[0] = 1;  // mark this message to go into the notify buffer

	const char *p = g_szTextMessage[0];
	int iArguments = 0;
	int fValidFormat = TRUE;

	while ( *p )
	{
		if ( *p++ != '%' )
			continue;

		if ( *p == '%' )
		{
			p++;
			continue;
		}

		if ( *p == '-' )
			p++;

		size_t nWidth = strspn( p, "0123456789" );
		size_t nPrecision = 0;
		p += nWidth;

		if ( *p == '.' )
		{
			p++;
			nPrecision = strspn( p, "0123456789" );
			p += nPrecision;
		}

		if ( *p != 's' || nWidth > 3 || nPrecision > 3 || iArguments++ >= 4 )
		{
			fValidFormat = FALSE;
			break;
		}

		p++;
	}

	int length;

	if ( fValidFormat )
		length = snprintf( text, capacity, g_szTextMessage[0], g_szTextMessage[1], g_szTextMessage[2], g_szTextMessage[3], g_szTextMessage[4] );
	else
		length = snprintf( text, capacity, "%s", g_szTextMessage[0] );

	char *message = szLocalised;

	if ( length >= 0 && length < MAX_TEXTMSG_LENGTH - prefix )
	{
		message = g_szTextMessage[5];
		memcpy( message, szLocalised, length + prefix + 1 );
	}

	ConvertCRtoNL( message );

	switch ( msg_dest )
	{
	case HUD_PRINTCENTER:
		CenterPrint( message, localClient );
		break;

	case HUD_PRINTTALK:
		gHUD[localClient].m_SayText.SayTextPrint( message, MAX_TEXTMSG_LENGTH, localClient );
		break;

	case HUD_PRINTNOTIFY:
	case HUD_PRINTCONSOLE:
		ConsolePrint( message );
		break;
	}

	return 1;
}

// console.c

#include "console.h"
#include "cvar.h"
#include "client.h"
#include "cmd.h"
#include "common.h"
#include "host.h"
#include "keys.h"
#include "screen.h"
#include "server.h"
#include "sys.h"
#include "zone.h"
#include "../Gbx/Kernel.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../Gbx/Jade/Memory.h"

int Draw_Character( int x, int y, int num );
int Draw_String( int x, int y, char* str );
void Draw_ConsoleBackground( int lines );
int Font_GetHeight( font_t* font );
int Font_GetStringWidth( font_t* font, const char* text );

extern int g_iDisplayWidth;
extern int g_iDisplayHeight;
extern int scr_copytop;
extern int scr_disabled_for_loading;
extern cvar_t developer;

int			con_loading = FALSE;

int 		con_linewidth = 1;

float		con_cursorspeed = 4.0f;

#define		CON_TEXTSIZE	16384

int 		con_forcedup;		// because no entities to refresh

int			con_totallines;		// total lines in console scrollback
int			con_backscroll;		// lines up from bottom to display
int			con_current;		// where next message will be printed
int			con_x;				// offset in current line for next print
int			con_cr;
char* con_text = NULL;

cvar_t		con_notifytime = { "con_notifytime", "4" };		//seconds

#define	NUM_CON_TIMES 4
int con_num_times = NUM_CON_TIMES;

float* con_times;	// realtime time the line was generated
					// for transparent notify lines
int* con_time_lines;

int			con_vislines;
int			con_visrows;
int			con_notifylines;		// scan lines to clear for notify lines

int			con_debuglog;

int			con_initialized;

/*
================
Con_AllocNotify
================
*/
int Con_AllocNotify( int newtimes )
{
	float* times;
	int* lines;

	times = calloc(newtimes, sizeof(float));
	lines = calloc(newtimes, sizeof(int));
	if (!times || !lines)
	{
		free(times);
		free(lines);
		Sys_Error("Couldn't allocate space for %i console overlays.", newtimes);
		return FALSE;
	}

	free(con_times);
	free(con_time_lines);

	con_times = times;
	con_time_lines = lines;
	con_num_times = newtimes;

	return TRUE;
}

/*
================
Con_SetTimes_f
================
*/
void Con_SetTimes_f( void )
{
	int newtimes;

	if (Cmd_Argc() != 2)
	{
		Con_Printf("contimes <n>\nShow <n> overlay lines [4-64].\n%i current overlay lines.\n", con_num_times);
		return;
	}

	newtimes = atoi(Cmd_Argv(1));
	if (newtimes < NUM_CON_TIMES)
		newtimes = NUM_CON_TIMES;
	if (newtimes > 64)
		newtimes = 64;

	if (Con_AllocNotify(newtimes))
		Con_Printf("%i lines will overlay.\n", newtimes);
}

/*
================
Con_HideConsole_f

================
*/
void Con_HideConsole_f( void )
{
	if (key_dest == key_console)
	{
		// hide everything
		Con_ToggleConsole_f();
	}
}

/*
================
Con_ToggleConsole_f
================
*/
void Con_ToggleConsole_f( void )
{
	if (key_dest == key_console)
	{
		if (cls[0].state == ca_connected ||
			cls[0].state == ca_uninitialized ||
			cls[0].state == ca_active)
		{
			key_dest = key_game;
			key_lines[edit_line][1] = 0;	// clear any typing
			key_linepos = 1;
		}
		else
		{
			giActive = DLL_PAUSED;
		}
	}
	else
	{
		if ((giSubState & ENG_NOLOADCONSOLE) || con_loading)
			return;

		key_dest = key_console;
	}

	SCR_EndLoadingPlaque();

	if (con_times)
		con_times[0] = 0.0f;
	if (con_time_lines)
		con_time_lines[0] = 0;
}

/*
================
Con_Clear_f
================
*/
void Con_Clear_f( void )
{
	if (con_text)
		Q_memset(con_text, ' ', CON_TEXTSIZE);
}


/*
================
Con_ClearNotify
================
*/
void Con_ClearNotify( void )
{
	int		i;

	if (!con_times)
		return;

	for (i = 0; i < con_num_times; i++)
		con_times[i] = 0;
}


/*
================
Con_MessageMode_f
================
*/
void Con_MessageMode_f( void )
{
	key_dest = key_message;

	if (Cmd_Argc() == 2)
	{
		strncpy(message_type, Cmd_Argv(1), sizeof(message_type) - 1);
		message_type[sizeof(message_type) - 1] = 0;
	}
	else
	{
		strcpy(message_type, "say");
	}
}


/*
================
Con_MessageMode2_f
================
*/
void Con_MessageMode2_f( void )
{
	key_dest = key_message;
	strcpy(message_type, "say_team");
}


/*
================
Con_CheckResize

If the line width has changed, reformat the buffer.
================
*/
void Con_CheckResize( void )
{
	int		i, j, width, oldwidth, oldtotallines, numlines, numchars;
	char	tbuf[CON_TEXTSIZE];

	if (!con_text)
		return;

	width = ((g_iDisplayWidth - 16) >> 3) - 2;

	if (width > MAXCMDLINE)
		width = MAXCMDLINE;

	if (width == con_linewidth)
		return;

	if (width < 1)
	{
		width = 38;
		con_linewidth = width;
		con_totallines = CON_TEXTSIZE / con_linewidth;
		Q_memset(con_text, ' ', CON_TEXTSIZE);
	}
	else
	{
		oldwidth = con_linewidth;
		con_linewidth = width;
		oldtotallines = con_totallines;
		con_totallines = CON_TEXTSIZE / con_linewidth;
		numlines = oldtotallines;

		if (con_totallines < numlines)
			numlines = con_totallines;

		numchars = oldwidth;

		if (con_linewidth < numchars)
			numchars = con_linewidth;

		Q_memcpy(tbuf, con_text, CON_TEXTSIZE);
		Q_memset(con_text, ' ', CON_TEXTSIZE);

		for (i = 0; i < numlines; i++)
		{
			for (j = 0; j < numchars; j++)
			{
				con_text[(con_totallines - 1 - i) * con_linewidth + j] =
					tbuf[((con_current - i + oldtotallines) %
						oldtotallines) * oldwidth + j];
			}
		}

		Con_ClearNotify();
	}

	con_backscroll = 0;
	con_current = con_totallines - 1;
}


/*
================
Con_Init
================
*/
void Con_Init( void )
{
#define MAXGAMEDIRLEN	1000
	char	temp[MAXGAMEDIRLEN + 1];
	char* t2 = "/qconsole.log";

	con_debuglog = COM_CheckParm("-condebug");

	if (con_debuglog)
	{
		if (strlen(com_gamedir) < (MAXGAMEDIRLEN - strlen(t2)))
		{
			sprintf(temp, "%s%s", com_gamedir, t2);
		}
	}

	con_text = Hunk_AllocName(CON_TEXTSIZE, "context");
	if (!con_text)
		return;
	Q_memset(con_text, ' ', CON_TEXTSIZE);
	con_linewidth = -1;

	if (!Con_AllocNotify(con_num_times))
		return;

	Con_CheckResize();

	Con_Printf("Console initialized.\n");

//
// register our commands
//
	Cvar_RegisterVariable(&con_notifytime);

	Cmd_AddCommand("contimes", Con_SetTimes_f);
	Cmd_AddCommand("toggleconsole", Con_ToggleConsole_f);
	Cmd_AddCommand("hideconsole", Con_HideConsole_f);
	Cmd_AddCommand("messagemode", Con_MessageMode_f);
	Cmd_AddCommand("messagemode2", Con_MessageMode2_f);
	Cmd_AddCommand("clear", Con_Clear_f);
	con_initialized = TRUE;
}

/*
================
Con_Shutdown
================
*/
void Con_Shutdown( void )
{
	if (con_times)
		free(con_times);
	if (con_time_lines)
		free(con_time_lines);

	con_times = NULL;
	con_time_lines = NULL;

	con_initialized = FALSE;
}

/*
===============
Con_Linefeed
===============
*/
void Con_Linefeed( void )
{
	con_x = 0;
	con_current++;
	Q_memset(&con_text[con_linewidth * (con_current % con_totallines)]
		, ' ', con_linewidth);
}

/*
================
Con_Print

Handles cursor positioning, line wrapping, etc
All console printing must go through this in order to be logged to disk
If no console is visible, the notify window will pop up.
================
*/
void Con_Print( const char* txt )
{
	int		y;
	int		c, l;
	int		notify;

	if (!con_text || con_linewidth <= 0 || !con_totallines)
		return;

	con_backscroll = 0;

	notify = developer.value > 0.0f;

	if (txt[0] == 1)
	{
		notify = TRUE;
		txt++;
	}
	else if (txt[0] == 2)
	{
		txt++;
	}


	while ((c = *txt))
	{
		// count word length
		for (l = 0; l < con_linewidth; l++)
			if (txt[l] <= ' ')
				break;

		// word wrap
		if (l != con_linewidth && (con_x + l > con_linewidth))
			con_x = 0;

		txt++;

		if (con_cr)
		{
			con_current--;
			con_cr = FALSE;
		}


		if (!con_x)
		{
			Con_Linefeed();
			// mark time for transparent overlay
			if (notify && con_times && con_time_lines && con_current >= 0)
			{
				con_times[con_current % con_num_times] = realtime;
				con_time_lines[con_current % con_num_times] = con_current % con_totallines;
			}
		}

		switch (c)
		{
		case '\n':
			con_x = 0;
			break;

		case '\r':
			con_x = 0;
			con_cr = TRUE;
			break;

		default:	// display character and advance
			y = con_current % con_totallines;
			con_text[y * con_linewidth + con_x] = c;
			con_x++;
			if (con_x >= con_linewidth)
				con_x = 0;
			break;
		}

	}
}


extern char		outputbuf[1400];

char con_debugtext[1024];

/*
================
Con_DebugLog
================
*/
void Con_DebugLog( const char* file, const char* fmt, ... )
{
	va_list argptr;
	void* fp;

	va_start(argptr, fmt);
	vsnprintf(con_debugtext, sizeof(con_debugtext), fmt, argptr);
	va_end(argptr);

	fp = FS_Open(file, "wa");
	if (fp)
	{
		FS_Write(con_debugtext, strlen(con_debugtext), 1, fp);
		FS_Close(fp);
	}
}


/*
================
Con_Printf

Handles cursor positioning, line wrapping, etc
================
*/
#define	MAXPRINTMSG	4096
int g_fIsDebugPrint = FALSE;
int con_inupdate;

/*
============
Con_Printf
============
*/
void Con_Printf( const char* fmt, ... )
{
	va_list		argptr;
	char		msg[MAXPRINTMSG];
	char* text;
	int			len;

	va_start(argptr, fmt);
	vsnprintf(msg, sizeof(msg), fmt, argptr);
	va_end(argptr);

#if HLGBX_FIXES
	Sys_Printf("%.*s", (int)sizeof(con_debugtext) - 1, msg);	// also echo to debugging console
#else
	Sys_Printf("%s", msg);	// also echo to debugging console
#endif

	// Add to redirected message
	if (sv_redirected != RD_NONE)
	{
		text = msg;
		len = strlen(text);

		if (outputbuf[0] && len + strlen(outputbuf) >= sizeof(outputbuf))
		{
			Host_FlushRedirect();
		}

		while (len >= sizeof(outputbuf))
		{
			memcpy(outputbuf, text, sizeof(outputbuf) - 1);
			outputbuf[sizeof(outputbuf) - 1] = 0;
			Host_FlushRedirect();
			text += sizeof(outputbuf) - 1;
			len -= sizeof(outputbuf) - 1;
		}

		strcat(outputbuf, text);
		return;
	}

	// log all messages to file
	if (con_debuglog)
	{
		Con_DebugLog(va("%s/qconsole.log", com_gamedir), "%s", msg);
	}

	if (!con_initialized)
		return;

	if (cls[0].state == ca_dedicated)
		return;		// no graphics mode

	if ((!con_loading && !(giSubState & ENG_NOLOADCONSOLE)) || g_fIsDebugPrint)
	{
	// write it to the scrollable buffer
		Con_Print(msg);
	}

// update the screen if the console is displayed
	if (cls[0].signon != SIGNONS && !scr_disabled_for_loading)
	{
	// protect against infinite loop if something in SCR_UpdateScreen calls
	// Con_Printd
		if (!con_inupdate)
		{
			con_inupdate = TRUE;
			SCR_UpdateScreen();
			con_inupdate = FALSE;
		}
	}
}

/*
================
Con_DPrintf

A Con_Printf that only shows up if the "developer" cvar is set
================
*/
void Con_DPrintf( const char* fmt, ... )
{
	va_list		argptr;
	char		msg[MAXPRINTMSG];

	if (!developer.value)
		return;			// don't confuse non-developers with techie stuff...

	if (scr_con_current && cls[0].state == ca_active)
		return;

	va_start(argptr, fmt);
	vsnprintf(msg, sizeof(msg), fmt, argptr);
	va_end(argptr);

	g_fIsDebugPrint = TRUE;
	Con_Printf("%s", msg);
	g_fIsDebugPrint = FALSE;
}

/*
==================
Con_SafePrintf

Okay to call even when the screen can't be updated
==================
*/
void Con_SafePrintf( const char* fmt, ... )
{
	va_list		argptr;
	char		msg[1024];
	int			temp;

	va_start(argptr, fmt);
	vsnprintf(msg, sizeof(msg), fmt, argptr);
	va_end(argptr);

	temp = scr_disabled_for_loading;
	scr_disabled_for_loading = TRUE;
	g_fIsDebugPrint = TRUE;
	Con_Printf("%s", msg);
	scr_disabled_for_loading = temp;
	g_fIsDebugPrint = FALSE;
}


/*
==============================================================================

DRAWING

==============================================================================
*/


/*
================
Con_InputLine
================
*/
int Con_InputLine( int lines )
{
	int		y;

	y = g_iDisplayHeight - 24;
	if (y > lines)
		y = lines;
	y -= Font_GetHeight(con_font) + 4;
	if (y < 28)
		y = 28;

	return y;
}

/*
================
Con_DrawInput

The input line scrolls horizontally if typing goes beyond the right edge
================
*/
void Con_DrawInput( void )
{
	int		x, y;
	int		i;
	char* text;

	if (key_dest != key_console && !con_forcedup)
		return;		// don't draw anything

	text = key_lines[edit_line];

// add the cursor frame
	text[key_linepos] = 10 + ((int)(realtime * con_cursorspeed) & 1);

// fill out remainder with spaces
	for (i = key_linepos + 1; i < con_linewidth; i++)
		text[i] = ' ';

//	prestep if horizontally scrolling
	if (key_linepos >= con_linewidth)
		text += 1 + key_linepos - con_linewidth;

// draw it
	y = Con_InputLine(con_vislines);
	x = Font_GetStringWidth(con_font, "]") + 8;

	for (i = 0; i < con_linewidth; i++)
		x += Draw_Character(x, y, text[i]);

// remove cursor
	key_lines[edit_line][key_linepos] = 0;
}

/*
================
Con_GetInput

================
*/
int Con_GetInput( char* text, int linepos )
{
	int pos, count;

	pos = linepos;
	count = linepos;

	if (linepos >= con_linewidth)
		count = con_linewidth;

	strncpy(text, key_lines[edit_line], count);

	if (linepos >= con_linewidth)
		pos = con_linewidth;

	text[pos - 1] = 0;

	return con_linewidth;
}


/*
================
Con_DrawNotify

Draws the last few lines of output transparently over the game top
================
*/
void Con_DrawNotify( void )
{
	int		x, v;
	char* text;
	int		i, charpos;
	float	time;

	if (!con_text || !con_times || !con_time_lines)
		return;

	v = 28;
	for (i = con_current - con_num_times + 1; i <= con_current; i++)
	{
		if (i < 0)
			continue;
		time = con_times[i % con_num_times];
		if (time == 0)
			continue;
		time = realtime - time;
		if (time > con_notifytime.value)
			continue; // expired
		text = con_text + con_time_lines[i % con_num_times] * con_linewidth;

		clearnotify = 0;
		scr_copytop = 1;

		x = 16;
		for (charpos = 0; charpos < con_linewidth; charpos++)
		{
			x += Draw_Character(x, v, text[charpos]);
		}

		v += Font_GetHeight(con_font);
	}

	if (key_dest == key_message)
	{
		clearnotify = 0;
		scr_copytop = 1;

		charpos = 0;

		if ((g_iDisplayWidth / 10) < chat_bufferlen)
			charpos = chat_bufferlen - (g_iDisplayWidth / 10);

		x = 16;
		x = Draw_String(Draw_String(x, v, message_type), v, ": ");
		while (chat_buffer[charpos])
		{
			x += Draw_Character(x, v, chat_buffer[charpos]);
			charpos++;
		}
		Draw_Character((charpos + 5) << 3, v, 10 + ((int)(realtime * con_cursorspeed) & 1));
		v += Font_GetHeight(con_font);
	}

	if (v > con_notifylines)
		con_notifylines = v;
}

/*
================
Con_DrawConsole

Draws the console with the solid background
The typing input line at the bottom should only be drawn if typing is allowed
================
*/
void Con_DrawConsole( int lines, int drawinput )
{
	int				i, charpos, x, y;
	int				rows;
	char* text;
	int				j;

	if (lines <= 0)
		return;

// draw the background
	Draw_ConsoleBackground(lines);

	if ((giSubState & ENG_NOLOADCONSOLE) || con_loading)
		return;

	if (!con_text || !con_totallines)
		return;

// draw the text
	con_vislines = lines;

	rows = (lines - 28) / Font_GetHeight(con_font) - 1;		// rows of text to draw
	con_visrows = rows;
	y = Con_InputLine(lines) - rows * Font_GetHeight(con_font);

	for (i = con_current - rows + 1; i <= con_current; i++, y += Font_GetHeight(con_font))
	{
		if (y <= 28)
			continue;

		j = i - con_backscroll;
		if (j < 0)
			j = 0;
		text = con_text + (j % con_totallines) * con_linewidth;

		x = 16;
		for (charpos = 0; charpos < con_linewidth; charpos++)
		{
			x += Draw_Character(x, y, text[charpos]);
		}
	}

// draw the input prompt, user text, and cursor if desired
	if (drawinput)
		Con_DrawInput();
}

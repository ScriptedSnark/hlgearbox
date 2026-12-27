// keys.c

#include "keys.h"
#include "client.h"
#include "cmd.h"
#include "common.h"
#include "console.h"
#include "cvar.h"
#include "host.h"
#include "screen.h"
#include "sys.h"
#include "vid.h"

#include <stdio.h>
#include <string.h>

void Key_Frontend( int key );

/*

key up events are sent even if in console mode

*/


char	key_lines[32][MAXCMDLINE];
int		key_linepos;
int		shift_down = FALSE;
int		key_lastpress;

int		edit_line = 0;
int		history_line = 0;

keydest_t	key_dest = key_console;

int		consolekeys[MAX_KEYS];	// if true, can't be rebound while in console
int		menubound[MAX_KEYS];	// if true, can't be rebound while in menu
int		keyshift[MAX_KEYS];		// key to map to if shift held down in console
int		key_repeats[MAX_KEYS];	// if > 1, it is autorepeating
int		keydown[MAX_KEYS];

float	key_repeat_time;
float	key_repeat_delay;

typedef struct
{
	char* name;
	int		keynum;
} keyname_t;

keyname_t keynames[] =
{
	{"TAB", K_TAB},
	{"ENTER", K_ENTER},
	{"ESCAPE", K_ESCAPE},
	{"SPACE", K_SPACE},
	{"BACKSPACE", K_BACKSPACE},
	{"UPARROW", K_UPARROW},
	{"DOWNARROW", K_DOWNARROW},
	{"LEFTARROW", K_LEFTARROW},
	{"RIGHTARROW", K_RIGHTARROW},

	{"ALT", K_ALT},
	{"CTRL", K_CTRL},
	{"SHIFT", K_SHIFT},

	{"F1", K_F1},
	{"F2", K_F2},
	{"F3", K_F3},
	{"F4", K_F4},
	{"F5", K_F5},
	{"F6", K_F6},
	{"F7", K_F7},
	{"F8", K_F8},
	{"F9", K_F9},
	{"F10", K_F10},
	{"F11", K_F11},
	{"F12", K_F12},

	{"INS", K_INS},
	{"DEL", K_DEL},
	{"PGDN", K_PGDN},
	{"PGUP", K_PGUP},
	{"HOME", K_HOME},
	{"END", K_END},

	{"MOUSE1", K_MOUSE1},
	{"MOUSE2", K_MOUSE2},
	{"MOUSE3", K_MOUSE3},

	{"JOY1", K_JOY1},
	{"JOY2", K_JOY2},
	{"JOY3", K_JOY3},
	{"JOY4", K_JOY4},

	{"MWHEELUP", K_MWHEELUP},
	{"MWHEELDOWN", K_MWHEELDOWN},

	{"PAUSE", K_PAUSE},

	{"SEMICOLON", ';'},	// because a raw semicolon seperates commands

	{"DUALSHOCK_00_DPAD_UP", 210},
	{"DUALSHOCK_00_DPAD_DOWN", 211},
	{"DUALSHOCK_00_DPAD_LEFT", 212},
	{"DUALSHOCK_00_DPAD_RIGHT", 213},
	{"DUALSHOCK_00_TRIANGLE", 214},
	{"DUALSHOCK_00_X", 215},
	{"DUALSHOCK_00_SQUARE", 216},
	{"DUALSHOCK_00_CIRCLE", 217},
	{"DUALSHOCK_00_L1", 218},
	{"DUALSHOCK_00_L2", 219},
	{"DUALSHOCK_00_L3", 220},
	{"DUALSHOCK_00_R1", 221},
	{"DUALSHOCK_00_R2", 222},
	{"DUALSHOCK_00_R3", 223},
	{"DUALSHOCK_00_SELECT", 224},
	{"DUALSHOCK_00_START", 225},
	{"DUALSHOCK_00_LEFTSTICK_UP", 226},
	{"DUALSHOCK_00_LEFTSTICK_DOWN", 227},
	{"DUALSHOCK_00_LEFTSTICK_LEFT", 228},
	{"DUALSHOCK_00_LEFTSTICK_RIGHT", 229},
	{"DUALSHOCK_00_RIGHTSTICK_UP", 230},
	{"DUALSHOCK_00_RIGHTSTICK_DOWN", 231},
	{"DUALSHOCK_00_RIGHTSTICK_LEFT", 232},
	{"DUALSHOCK_00_RIGHTSTICK_RIGHT", 233},
	{"DUALSHOCK_00_LEFTSTICK_SMALL_MOVE", 234},
	{"DUALSHOCK_00_RIGHTSTICK_SMALL_MOVE", 235},

	{"DUALSHOCK_10_DPAD_UP", 310},
	{"DUALSHOCK_10_DPAD_DOWN", 311},
	{"DUALSHOCK_10_DPAD_LEFT", 312},
	{"DUALSHOCK_10_DPAD_RIGHT", 313},
	{"DUALSHOCK_10_TRIANGLE", 314},
	{"DUALSHOCK_10_X", 315},
	{"DUALSHOCK_10_SQUARE", 316},
	{"DUALSHOCK_10_CIRCLE", 317},
	{"DUALSHOCK_10_L1", 318},
	{"DUALSHOCK_10_L2", 319},
	{"DUALSHOCK_10_L3", 320},
	{"DUALSHOCK_10_R1", 321},
	{"DUALSHOCK_10_R2", 322},
	{"DUALSHOCK_10_R3", 323},
	{"DUALSHOCK_10_SELECT", 324},
	{"DUALSHOCK_10_START", 325},
	{"DUALSHOCK_10_LEFTSTICK_UP", 326},
	{"DUALSHOCK_10_LEFTSTICK_DOWN", 327},
	{"DUALSHOCK_10_LEFTSTICK_LEFT", 328},
	{"DUALSHOCK_10_LEFTSTICK_RIGHT", 329},
	{"DUALSHOCK_10_RIGHTSTICK_UP", 330},
	{"DUALSHOCK_10_RIGHTSTICK_DOWN", 331},
	{"DUALSHOCK_10_RIGHTSTICK_LEFT", 332},
	{"DUALSHOCK_10_RIGHTSTICK_RIGHT", 333},
	{"DUALSHOCK_10_LEFTSTICK_SMALL_MOVE", 334},
	{"DUALSHOCK_10_RIGHTSTICK_SMALL_MOVE", 335},
	{NULL, 0}
};

/*
==============================================================================

			LINE TYPING INTO THE CONSOLE

==============================================================================
*/

/*
===============
CheckForCommand
===============
*/
int CheckForCommand( void )
{
	char command[128];
	const char* cmd;
	char* s;
	int i;

	for (i = 0; i < sizeof(command) - 1; i++)
	{
		s = key_lines[edit_line];
		if (s[i + 1] <= ' ')
			break;
		command[i] = s[i + 1];
	}
	command[i] = 0;

	cmd = Cmd_CompleteCommand(command);
	if (!cmd || strcmp(cmd, command) != 0)
		cmd = Cvar_CompleteVariable(command);
	if (!cmd || strcmp(cmd, command) != 0)
		return FALSE; // just a chat message
	return TRUE;
}

/*
===============
CompleteCommand
===============
*/
void CompleteCommand( void )
{
	const char* cmd;
	char* s;

	s = key_lines[edit_line] + 1;
	if (*s == '\\' || *s == '/')
		s++;

	// command completion
	cmd = Cmd_CompleteCommand(s);
	if (!cmd)
		cmd = Cvar_CompleteVariable(s);
	if (cmd && Q_strlen(cmd) < MAXCMDLINE - 3)
	{
		key_lines[edit_line][1] = '/';
		Q_strcpy(key_lines[edit_line] + 2, cmd);
		key_linepos = Q_strlen(cmd) + 2;
		key_lines[edit_line][key_linepos] = ' ';
		key_linepos++;
		key_lines[edit_line][key_linepos] = 0;
	}
}

/*
============
Key_UpLine
============
*/
void Key_UpLine( void )
{
	do
	{
		history_line = (history_line - 1) & 31;
	} while (history_line != edit_line
		&& !key_lines[history_line][1]);
	if (history_line == edit_line)
		history_line = (edit_line + 1) & 31;
	Q_strcpy(key_lines[edit_line], key_lines[history_line]);
	key_linepos = Q_strlen(key_lines[edit_line]);
}

/*
====================
Key_Console

Interactive line editing and console scrollback
====================
*/
void Key_Console( int key )
{
	int		scroll;

	if (key == K_ENTER)
	{
		if (key_lines[edit_line][1] == '\\' || key_lines[edit_line][1] == '/')
		{
			Cbuf_AddText(key_lines[edit_line] + 2);
		}
		else
		{
			CheckForCommand();
			Cbuf_AddText(key_lines[edit_line] + 1);	// skip the >
		}
		Cbuf_AddText("\n");
		Con_Printf("%s\n", key_lines[edit_line]);
		edit_line = (edit_line + 1) & 31;
		history_line = edit_line;
		key_lines[edit_line][0] = ']';
		key_linepos = 1;
		if (cls[0].state == ca_disconnected)
			SCR_UpdateScreen();	// force an update, because the command
								// may take some time
		return;
	}

	if (key == K_TAB)
	{
		CompleteCommand();
		return;
	}

	if (key == K_BACKSPACE || key == K_LEFTARROW)
	{
		if (key_linepos > 1)
			key_linepos--;
		return;
	}

	if (key == K_UPARROW)
	{
		Key_UpLine();
		return;
	}

	if (key == K_DOWNARROW)
	{
		if (history_line == edit_line) return;
		do
		{
			history_line = (history_line + 1) & 31;
		} while (history_line != edit_line
			&& !key_lines[history_line][1]);
		if (history_line == edit_line)
		{
			key_lines[edit_line][0] = ']';
			key_linepos = 1;
		}
		else
		{
			Q_strcpy(key_lines[edit_line], key_lines[history_line]);
			key_linepos = Q_strlen(key_lines[edit_line]);
		}
		return;
	}

	if (key == K_PGUP)
	{
		scroll = con_visrows / 2;
		if (scroll < 4)
			scroll = 4;
		con_backscroll += scroll;
		if (con_backscroll > con_totallines - (int)(vid.height >> 3) - 1)
			con_backscroll = con_totallines - (int)(vid.height >> 3) - 1;
		return;
	}

	if (key == K_PGDN)
	{
		scroll = con_visrows / 2;
		if (scroll < 4)
			scroll = 4;
		con_backscroll -= scroll;
		if (con_backscroll < 0)
			con_backscroll = 0;
		return;
	}

	if (key == K_HOME)
	{
		con_backscroll = con_totallines - (int)(vid.height >> 3) - 1;
		return;
	}

	if (key == K_END)
	{
		con_backscroll = 0;
		return;
	}

	if (key < 32 || key >= K_BACKSPACE)
		return;	// non printable

	if (key_linepos < MAXCMDLINE - 1)
	{
		key_lines[edit_line][key_linepos] = key;
		key_linepos++;
		key_lines[edit_line][key_linepos] = 0;
	}
}

//============================================================================

char chat_buffer[120 + 1];
char message_type[32] = "say";
int chat_bufferlen = 0;

/*
============
Key_Message
============
*/
void Key_Message( int key )
{
	if (key == K_ENTER)
	{
		Cbuf_AddText(message_type);
		Cbuf_AddText(" \"");
		Cbuf_AddText(chat_buffer);
		Cbuf_AddText("\"\n");

		key_dest = key_game;
		chat_bufferlen = 0;
		chat_buffer[0] = 0;
		strcpy(message_type, "say");
		return;
	}

	if (key == K_ESCAPE)
	{
		key_dest = key_game;
		chat_bufferlen = 0;
		chat_buffer[0] = 0;
		return;
	}

	if (key == K_BACKSPACE)
	{
		if (chat_bufferlen)
		{
			chat_bufferlen--;
			chat_buffer[chat_bufferlen] = 0;
		}
		return;
	}

	if (key < 32 || key >= K_BACKSPACE)
		return;	// non printable

	if (chat_bufferlen == 120)
		return; // all full

	chat_buffer[chat_bufferlen++] = key;
	chat_buffer[chat_bufferlen] = 0;
}

//============================================================================


/*
===================
Key_StringToKeynum

Returns a key number to be used to index keybindings[] by looking at
the given string.  Single ascii characters return themselves, while
the K_* names are matched up.
===================
*/
int Key_StringToKeynum( const char* str )
{
	keyname_t* kn;

	if (!str || !str[0])
		return -1;
	if (!str[1])
		return str[0];

	for (kn = keynames; kn->name; kn++)
	{
		if (!Q_strcasecmp(str, kn->name))
			return kn->keynum;
	}
	return -1;
}

char keynum_string[2];

/*
===================
Key_KeynumToString

Returns a string (either a single ascii char, or a K_* name) for the
given keynum.
FIXME: handle quote special (general escape sequence?)
===================
*/
char* Key_KeynumToString( int keynum )
{
	keyname_t* kn;

	if (keynum == -1)
		return "<KEY NOT FOUND>";
	if (keynum > 32 && keynum < 127)
	{	// printable ascii
		keynum_string[0] = keynum;
		keynum_string[1] = 0;
		return keynum_string;
	}

	for (kn = keynames; kn->name; kn++)
		if (keynum == kn->keynum)
			return kn->name;

	return "<UNKNOWN KEYNUM>";
}


/*
===================
Key_Unbind_f
===================
*/
void Key_Unbind_f( void )
{
	int		b;

	if (Cmd_Argc() != 2)
	{
		Con_Printf("unbind <key> : remove commands from a key\n");
		return;
	}

	b = Key_StringToKeynum(Cmd_Argv(1));
	if (b < 0 || b >= MAX_KEYS)
	{
		Con_Printf("\"%s\" isn't a valid key\n", Cmd_Argv(1));
		return;
	}

	if (b == K_ESCAPE)
	{
		Con_Printf("Can't unbind ESCAPE key\n");
		return;
	}

	Key_SetBinding(b, "");
}

/*
===================
Key_Unbindall_f
===================
*/
void Key_Unbindall_f( void )
{
	int		i;

	for (i = 0; i < MAX_KEYS; i++)
		if (keybindings[i] && i != K_ESCAPE)
			Key_SetBinding(i, "");
}

/*
===================
Key_Escape_f
===================
*/
void Key_Escape_f( void )
{
	if (giSubState & ENG_ESCAPEEXITS)
	{
		Cbuf_AddText("disconnect\n");
		giActive = DLL_PAUSED;
		giStateInfo = STATE_ENDLOGO;
		giSubState = ENG_NORMAL;
		Cbuf_Execute();
	}
	else if (key_dest == key_game || key_dest == key_frontend || key_dest == key_frontend2)
	{
		giActive = DLL_PAUSED;
	}
	else if (key_dest == key_console)
	{
		Con_ToggleConsole_f();
	}
	else if (key_dest == key_message)
	{
		Key_Message(K_ESCAPE);
	}
	else
	{
		Sys_Error("Bad key_dest");
	}
}

/*
===================
Key_Bind_f
===================
*/
void Key_Bind_f( void )
{
	int			c, b;

	c = Cmd_Argc();

	if (c != 2 && c != 3)
	{
		Con_Printf("bind <key> [command] : attach a command to a key\n");
		return;
	}
	b = Key_StringToKeynum(Cmd_Argv(1));
	if (b < 0 || b >= MAX_KEYS)
	{
		Con_Printf("\"%s\" isn't a valid key\n", Cmd_Argv(1));
		return;
	}

	if (c == 2)
	{
		if (keybindings[b])
			Con_Printf("\"%s\" = \"%s\"\n", Cmd_Argv(1), keybindings[b]);
		else
			Con_Printf("\"%s\" is not bound\n", Cmd_Argv(1));
		return;
	}

	if (b == K_ESCAPE)
		Key_SetBinding(b, "cancelselect");
	else
		Key_SetBinding(b, Cmd_Argv(2));
}

/*
=================
Key_CountBindings
=================
*/
int Key_CountBindings( void )
{
	int		i;
	int		c = 0;

	for (i = 0; i < MAX_KEYS; i++)
	{
		if (keybindings[i] && keybindings[i][0])
			c++;
	}

	return c;
}

/*
===================
Key_Init
===================
*/
void Key_Init( void )
{
	int		i;

	for (i = 0; i < 32; i++)
	{
		key_lines[i][0] = ']';
		key_lines[i][1] = 0;
	}
	key_linepos = 1;

//
// init ascii characters in console mode
//
	for (i = 32; i < 128; i++)
		consolekeys[i] = TRUE;
	consolekeys[K_ENTER] = TRUE;
	consolekeys[K_TAB] = TRUE;
	consolekeys[K_LEFTARROW] = TRUE;
	consolekeys[K_RIGHTARROW] = TRUE;
	consolekeys[K_UPARROW] = TRUE;
	consolekeys[K_DOWNARROW] = TRUE;
	consolekeys[K_BACKSPACE] = TRUE;
	consolekeys[K_PGUP] = TRUE;
	consolekeys[K_PGDN] = TRUE;
	consolekeys[K_HOME] = TRUE;
	consolekeys[K_END] = TRUE;
	consolekeys[K_SHIFT] = TRUE;
	consolekeys[K_ALT] = TRUE;
	consolekeys[K_CTRL] = TRUE;
	consolekeys['`'] = FALSE;
	consolekeys['~'] = FALSE;

	for (i = 0; i < MAX_KEYS; i++)
		keyshift[i] = i;
	for (i = 'a'; i <= 'z'; i++)
		keyshift[i] = i - 'a' + 'A';
	keyshift['1'] = '!';
	keyshift['2'] = '@';
	keyshift['3'] = '#';
	keyshift['4'] = '$';
	keyshift['5'] = '%';
	keyshift['6'] = '^';
	keyshift['7'] = '&';
	keyshift['8'] = '*';
	keyshift['9'] = '(';
	keyshift['0'] = ')';
	keyshift['-'] = '_';
	keyshift['='] = '+';
	keyshift[','] = '<';
	keyshift['.'] = '>';
	keyshift['/'] = '?';
	keyshift[';'] = ':';
	keyshift['\''] = '"';
	keyshift['['] = '{';
	keyshift[']'] = '}';
	keyshift['`'] = '~';
	keyshift['\\'] = '|';

	menubound[K_ESCAPE] = TRUE;
	for (i = 0; i < 12; i++)
		menubound[K_F1 + i] = TRUE;

//
// register our functions
//
	Cmd_AddCommand("bind", Key_Bind_f);
	Cmd_AddCommand("unbind", Key_Unbind_f);
	Cmd_AddCommand("unbindall", Key_Unbindall_f);
	Cmd_AddCommand("escape", Key_Escape_f);
}

/*
===================
Key_QueueButton

Button commands add keynum as a parm
===================
*/
void Key_QueueButton( const char* kb, int key, int down )
{
	char	cmd[MAX_COM_TOKEN + 8];
	int		len;

	if (down)
		len = snprintf(cmd, sizeof(cmd), "%s %i\n", kb, key);
	else
		len = snprintf(cmd, sizeof(cmd), "-%s %i\n", kb + 1, key);

	if (len > 0 && len < sizeof(cmd))
		Cbuf_AddText(cmd);
}

/*
===================
Key_QueueBinding
===================
*/
void Key_QueueBinding( char* kb, int key, int down )
{
	char* next;

	while (kb)
	{
		next = strchr(kb, ';');
		if (next)
			*next = 0;

		if (kb[0] == '+')
		{
			Key_QueueButton(kb, key, down);
		}
		else if (down)
		{
			Cbuf_AddText(kb);
			Cbuf_AddText("\n");
		}

		if (!next)
			break;

		*next = ';';
		kb = next + 1;
	}
}

/*
===================
Key_Event

Called by the system between frames for both key up and key down events
Should NOT be called during an interrupt!
===================
*/
void Key_Event( int key, int down )
{
	char* kb;

	if (key < 0 || key >= MAX_KEYS)
		return;

	keydown[key] = down;

	if (!down)
		key_repeats[key] = 0;

	key_lastpress = key;

// update auto-repeat status
	if (down)
	{
		key_repeats[key]++;
		if (key_dest != key_frontend && key_dest != key_frontend2
			&& key != K_BACKSPACE && key != K_PAUSE && key_repeats[key] > 1)
		{
			return;	// ignore most autorepeats
		}

		if (key_repeats[key] == 1)
		{
			key_repeat_delay = 0.5f;
		}
		else
		{
			if (Sys_FloatTime() < key_repeat_time + key_repeat_delay)
			{
				key_repeats[key]--;
				return;
			}
			key_repeat_delay = 0.2f;
		}
		key_repeat_time = Sys_FloatTime();
	}

	if (key == K_SHIFT)
		shift_down = down;

//
// key up events only generate commands if the game key binding is
// a button command (leading + sign).  These will occur even in console mode,
// to keep the character from continuing an action started before a console
// switch.  Button commands include the kenum as a parameter, so multiple
// downs can be matched with ups
//
	if (!down)
	{
		Key_QueueBinding(keybindings[key], key, FALSE);

		if (keyshift[key] != key)
		{
			kb = keybindings[keyshift[key]];
			if (kb && kb[0] == '+')
				Key_QueueButton(kb, key, FALSE);
		}
		return;
	}

	if ((giSubState & ENG_ESCAPEEXITS) && key != K_ESCAPE)
		return;

//
// if not a consolekey, send to the interpreter no matter what mode is
//
	if ((key_dest == key_menu && menubound[key])
		|| (key_dest == key_console && !consolekeys[key])
		|| (key_dest == key_game && (!con_forcedup || !consolekeys[key])))
	{
		Key_QueueBinding(keybindings[key], key, TRUE);
		return;
	}

	if (shift_down)
	{
		key = keyshift[key];
	}

	switch (key_dest)
	{
	case key_message:
		Key_Message(key);
		break;

	case key_game:
	case key_console:
		Key_Console(key);
		break;

	case key_frontend:
	case key_frontend2:
		Key_Frontend(key);
		break;

	default:
		Sys_Error("Bad key_dest");
	}
}


/*
===================
Key_ClearStates
===================
*/
void Key_ClearStates( void )
{
	int		i;

	for (i = 0; i < MAX_KEYS; i++)
	{
		keydown[i] = FALSE;
		key_repeats[i] = 0;
	}
}

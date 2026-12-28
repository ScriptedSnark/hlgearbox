// cmd.c -- Quake script command processing module

#include "cmd.h"
#include "client.h"
#include "common.h"
#include "console.h"
#include "cvar.h"
#include "host.h"
#include "sys.h"
#include "zone.h"

#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "../Gbx/Jade/Memory.h"

// Forward declarations
void Cmd_CmdList_f( void );

#define	MAX_ALIAS_NAME	32
#define	MAX_CMD_LINE	1024

typedef struct cmdalias_s
{
	struct cmdalias_s* next;
	char	name[MAX_ALIAS_NAME];
	char* value;
} cmdalias_t;

cmdalias_t* cmd_alias;

int		cmd_wait;

//=============================================================================

/*
============
Cmd_Wait_f

Causes execution of the remainder of the command buffer to be delayed until
next frame.  This allows commands like:
bind g "impulse 5 ; +attack ; wait ; -attack ; impulse 2"
============
*/
void Cmd_Wait_f( void )
{
	cmd_wait = TRUE;
}

/*
=============================================================================

						COMMAND BUFFER

=============================================================================
*/

sizebuf_t	cmd_text;

/*
============
Cbuf_Init
============
*/
void Cbuf_Init( void )
{
	SZ_Alloc(&cmd_text, 12288);		// space for commands and script files
}


/*
============
Cbuf_AddText

Adds command text at the end of the buffer
============
*/
void Cbuf_AddText( const char* text )
{
	int		l;

	l = Q_strlen(text);

	if (cmd_text.cursize + l >= cmd_text.maxsize)
	{
		Con_Printf("Cbuf_AddText: overflow\n");
		return;
	}

	SZ_Write(&cmd_text, text, Q_strlen(text));
}


/*
============
Cbuf_InsertText

Adds command text immediately after the current command
Adds a \n to the text
FIXME: actually change the command buffer to do less copying
============
*/
void Cbuf_InsertText( const char* text )
{
	char* temp;
	int		templen;

// copy off any commands still remaining in the exec buffer
	templen = cmd_text.cursize;
	if (templen)
	{
		temp = Z_Malloc(templen);
		Q_memcpy(temp, cmd_text.data, templen);
		SZ_Clear(&cmd_text);
	}
	else
		temp = NULL;	// shut up compiler

// add the entire text of the file
	Cbuf_AddText(text);

// add the copied off data
	if (templen)
	{
		SZ_Write(&cmd_text, temp, templen);
		Z_Free(temp);
	}
}

/*
============
Cbuf_InsertTextLines

Adds command text immediately after the current command
============
*/
void Cbuf_InsertTextLines( const char* text )
{
	char* temp;
	int		templen;

// copy off any commands still remaining in the exec buffer
	templen = cmd_text.cursize;
	if (templen)
	{
		temp = Z_Malloc(templen);
		Q_memcpy(temp, cmd_text.data, templen);
		SZ_Clear(&cmd_text);
	}
	else
		temp = NULL;	// shut up compiler

// add the entire text of the file
	Cbuf_AddText("\n");
	Cbuf_AddText(text);
	Cbuf_AddText("\n");

// add the copied off data
	if (templen)
	{
		SZ_Write(&cmd_text, temp, templen);
		Z_Free(temp);
	}
}

/*
============
Cbuf_Execute
============
*/
void Cbuf_Execute( void )
{
	int		i;
	char* text;
	char	line[MAX_CMD_LINE];
	char* command;
	int		quotes;

	while (cmd_text.cursize)
	{
// find a \n or ; line break
		text = (char*)cmd_text.data;

		quotes = 0;
		for (i = 0; i < cmd_text.cursize; i++)
		{
			if (text[i] == '"')
				quotes++;
			if (!(quotes & 1) && text[i] == ';')
				break;	// don't break if inside a quoted string
			if (text[i] == '\n')
				break;
		}


		command = line;
		if (i >= MAX_CMD_LINE)
			command = Z_Malloc(i + 1);

		memcpy(command, text, i);
		command[i] = 0;

// delete the text from the command buffer and move remaining commands down
// this is necessary because commands (exec, alias) can insert data at the
// beginning of the text buffer

		if (i == cmd_text.cursize)
			cmd_text.cursize = 0;
		else
		{
			i++;
			cmd_text.cursize -= i;
			memmove(text, text + i, cmd_text.cursize);
		}

// execute the command line
		Cmd_ExecuteString(command, src_command);

		if (command != line)
			Z_Free(command);

		if (cmd_wait)
		{	// skip out while text still remains in buffer, leaving it
			// for next frame
			cmd_wait = FALSE;
			break;
		}
	}
}

/*
==============================================================================

						SCRIPT COMMANDS

==============================================================================
*/

/*
===============
Cmd_StuffCmds_f

Adds command line parameters as script statements
Commands lead with a +, and continue until a - or another +
quake +prog jctest.qp +cmd amlev1
quake -nosound +cmd amlev1
===============
*/
void Cmd_StuffCmds_f( void )
{
	int		i, j;
	int		s;
	char* text, * build, c;

	if (Cmd_Argc() != 1)
	{
		Con_Printf("stuffcmds : execute command line parameters\n");
		return;
	}

// build the combined string to parse from
	s = 0;
	for (i = 1; i < com_argc; i++)
	{
		if (!com_argv[i])
			continue;		// NEXTSTEP nulls out -NXHost
		s += Q_strlen(com_argv[i]) + 1;
	}
	if (!s)
		return;

	text = Z_Malloc(s + 1);
	text[0] = 0;
	for (i = 1; i < com_argc; i++)
	{
		if (!com_argv[i])
			continue;		// NEXTSTEP nulls out -NXHost
		Q_strcat(text, com_argv[i]);
		if (i != com_argc - 1)
			Q_strcat(text, " ");
	}

// pull out the commands
	build = Z_Malloc(s + 1);
	build[0] = 0;

	for (i = 0; i < s - 1; i++)
	{
		if (text[i] == '+')
		{
			i++;

			for (j = i; (text[j] != '+') && (text[j] != '-') && (text[j] != 0); j++)
				;

			c = text[j];
			text[j] = 0;

			Q_strcat(build, text + i);
			Q_strcat(build, "\n");
			text[j] = c;
			i = j - 1;
		}
	}

	if (build[0])
		Cbuf_InsertText(build);

	Z_Free(text);
	Z_Free(build);
}


/*
===============
Cmd_Exec_f
===============
*/
void Cmd_Exec_f( void )
{
	char* f;
	int		mark;
	const char* pszFileName;

	if (Cmd_Argc() != 2)
	{
		Con_Printf("exec <filename> : execute a script file\n");
		return;
	}

	pszFileName = Cmd_Argv(1);
	if (!pszFileName)
		return;

	mark = Hunk_LowMark();
	f = (char*)COM_LoadHunkFile(pszFileName);
	if (!f)
	{
		if (!strstr(pszFileName, "autoexec.cfg")
			&& !strstr(pszFileName, "hw/opengl.cfg")
			&& !strstr(pszFileName, "joystick.cfg")
			&& !strstr(pszFileName, "game.cfg"))
		{
			Con_Printf("couldn't exec %s\n", pszFileName);
		}
		return;
	}
	Con_DPrintf("execing %s\n", pszFileName);

	Cbuf_InsertTextLines(f);
	Hunk_FreeToLowMark(mark);
}


/*
===============
Cmd_Echo_f

Just prints the rest of the line to the console
===============
*/
void Cmd_Echo_f( void )
{
	int		i;

	for (i = 1; i < Cmd_Argc(); i++)
		Con_Printf("%s ", Cmd_Argv(i));
	Con_Printf("\n");
}

/*
===============
Cmd_Alias_f

Creates a new command that executes a command string (possibly ; seperated)
===============
*/

/*
============
CopyString
============
*/
char* CopyString( const char* in )
{
	char* out;

	out = Z_Malloc(strlen(in) + 1);
	strcpy(out, in);
	return out;
}

/*
============
Cmd_Alias_f
============
*/
void Cmd_Alias_f( void )
{
	cmdalias_t* a;
	char		cmd[1024];
	int			i, c;
	const char* s;

	if (Cmd_Argc() == 1)
	{
		Con_Printf("Current alias commands:\n");
		for (a = cmd_alias; a; a = a->next)
			Con_Printf("%s : %s\n", a->name, a->value);
		return;
	}

	s = Cmd_Argv(1);
	if (strlen(s) >= MAX_ALIAS_NAME)
	{
		Con_Printf("Alias name is too long\n");
		return;
	}

// copy the rest of the command line
	cmd[0] = 0;		// start out with a null string
	c = Cmd_Argc();
	for (i = 2; i < c; i++)
	{
#if HLGBX_FIXES
		if (strlen(cmd) + strlen(Cmd_Argv(i)) >= sizeof(cmd) - 2)
		{
			Con_Printf("Alias command is too long\n");
			return;
		}
#endif

		strcat(cmd, Cmd_Argv(i));
		strcat(cmd, " ");
	}
	strcat(cmd, "\n");

	// if the alias already exists, reuse it
	for (a = cmd_alias; a; a = a->next)
	{
		if (!strcmp(s, a->name))
		{
			if (!strcmp(a->value, cmd))
				return;

			Z_Free(a->value);
			break;
		}
	}

	if (!a)
	{
		a = Z_Malloc(sizeof(cmdalias_t));
		a->next = cmd_alias;
		cmd_alias = a;
	}
	strcpy(a->name, s);

	a->value = CopyString(cmd);
}

/*
=============================================================================

					COMMAND EXECUTION

=============================================================================
*/


#define	MAX_ARGS		80

int			cmd_argc;
char* cmd_argv[MAX_ARGS];
const char* cmd_null_string = "";
char* cmd_args = NULL;

cmd_source_t	cmd_source;


cmd_function_t* cmd_functions;		// possible commands to execute

/*
============
Cmd_Init
============
*/
void Cmd_Init( void )
{
//
// register our commands
//
	Cmd_AddCommand("stuffcmds", Cmd_StuffCmds_f);
	Cmd_AddCommand("exec", Cmd_Exec_f);
	Cmd_AddCommand("echo", Cmd_Echo_f);
	Cmd_AddCommand("alias", Cmd_Alias_f);
	Cmd_AddCommand("cmd", Cmd_ForwardToServer);
	Cmd_AddCommand("cmd2", Cmd_ForwardToServer2);
	Cmd_AddCommand("wait", Cmd_Wait_f);
	Cmd_AddCommand("cmdlist", Cmd_CmdList_f);
}

/*
============
Cmd_Argc
============
*/
int Cmd_Argc( void )
{
	return cmd_argc;
}

/*
============
Cmd_Argv
============
*/
const char* Cmd_Argv( int arg )
{
	if ((unsigned)arg >= cmd_argc)
		return cmd_null_string;
	return cmd_argv[arg];
}

/*
============
Cmd_Args
============
*/
const char* Cmd_Args( void )
{
	return cmd_args;
}


/*
============
Cmd_TokenizeString

Parses the given string into command line tokens.
============
*/
void Cmd_TokenizeString( char* text )
{
	int		i;

// clear the args from the last string
	for (i = 0; i < cmd_argc; i++)
		Z_Free(cmd_argv[i]);

	cmd_argc = 0;
	cmd_args = NULL;

	while (1)
	{
// skip whitespace up to a /n
		while (*text && *text <= ' ' && *text != '\n')
		{
			text++;
		}

		if (*text == '\n')
		{	// a newline seperates commands in the buffer
			text++;
			break;
		}

		if (!*text)
			return;

		if (cmd_argc == 1)
			cmd_args = text;

		text = COM_Parse(text);
		if (!text)
			return;

		if (cmd_argc < MAX_ARGS)
		{
			cmd_argv[cmd_argc] = CopyString(com_token);
			cmd_argc++;
		}
	}
}


/*
============
Cmd_AddCommand
============
*/
void	Cmd_AddCommand( const char* cmd_name, xcommand_t function )
{
	cmd_function_t* cmd;

	if (host_initialized)	// because hunk allocation would get stomped
	{
		Sys_Error("Cmd_AddCommand after host_initialized [%s]", cmd_name);
		return;
	}

// fail if the command is a variable name
	if (Cvar_VariableString(cmd_name)[0])
	{
		Con_Printf("Cmd_AddCommand: %s already defined as a var\n", cmd_name);
		return;
	}

// fail if the command already exists
	if (Cmd_Exists(cmd_name))
	{
		Con_Printf("Cmd_AddCommand: %s already defined\n", cmd_name);
		return;
	}

	cmd = Z_Malloc(sizeof(cmd_function_t));
	cmd->name = cmd_name;
	cmd->function = function;
	cmd->next = cmd_functions;
	cmd->huddll = FALSE;
	cmd_functions = cmd;
}

/*
============
Cmd_AddHUDCommand

============
*/
void	Cmd_AddHUDCommand( const char* cmd_name, xcommand_t function )
{
	cmd_function_t* cmd;

// fail if the command is a variable name
	if (Cvar_VariableString(cmd_name)[0])
	{
		Con_Printf("Cmd_AddCommand: %s already defined as a var\n", cmd_name);
		return;
	}

// fail if the command already exists
	if (Cmd_Exists(cmd_name))
	{
		Con_Printf("Cmd_AddCommand: %s already defined\n", cmd_name);
		return;
	}

	cmd = malloc(sizeof(cmd_function_t));
#if HLGBX_FIXES
	if (!cmd)
	{
		Sys_Error("Cmd_AddHUDCommand: allocation failed");
		return;
	}
#endif

	cmd->name = cmd_name;
	cmd->function = function;
	cmd->next = cmd_functions;
	cmd->huddll = TRUE;
	cmd_functions = cmd;
}

/*
============
Cmd_RemoveHudCmds
============
*/
void Cmd_RemoveHudCmds( void )
{
	cmd_function_t* cmd, * next;
	cmd_function_t* head;

	head = NULL;
	for (cmd = cmd_functions; cmd; cmd = next)
	{
		next = cmd->next;
		if (cmd->huddll)
		{
			free(cmd);
		}
		else
		{
			cmd->next = head;
			head = cmd;
		}
	}
	cmd_functions = head;
}

/*
============
Cmd_Exists
============
*/
int	Cmd_Exists( const char* cmd_name )
{
	cmd_function_t* cmd;

	for (cmd = cmd_functions; cmd; cmd = cmd->next)
	{
		if (!Q_strcmp(cmd_name, cmd->name))
			return TRUE;
	}

	return FALSE;
}


/*
============
Cmd_CompleteCommand
============
*/
const char* Cmd_CompleteCommand( const char* partial )
{
	cmd_function_t* cmd;
	int				len;

	len = Q_strlen(partial);

	if (!len)
		return NULL;

// check functions
	for (cmd = cmd_functions; cmd; cmd = cmd->next)
	{
		if (!Q_strncmp(partial, cmd->name, len))
		{
			if (Q_strlen(cmd->name) == len)
				return cmd->name;
		}
	}

	return NULL;
}

/*
============
Cmd_ExecuteString

A complete command line has been parsed, so try to execute it
FIXME: lookupnoadd the token to speed search?
============
*/
void	Cmd_ExecuteString( char* text, cmd_source_t src )
{
	cmd_function_t* cmd;
	cmdalias_t* a;

	cmd_source = src;
	Cmd_TokenizeString(text);

// execute the command line
	if (!Cmd_Argc())
		return;		// no tokens

// check functions
	for (cmd = cmd_functions; cmd; cmd = cmd->next)
	{
		if (!Q_strcasecmp(cmd_argv[0], cmd->name))
		{
			cmd->function();
			return;
		}
	}

// check alias
	for (a = cmd_alias; a; a = a->next)
	{
		if (!Q_strcasecmp(cmd_argv[0], a->name))
		{
			Cbuf_InsertText(a->value);
			return;
		}
	}

// check cvars
	if (Cvar_Command())
	{
		return;
	}

	// forward the command line to the server, so the entity DLL can parse it
	if (cls[0].state == ca_active ||
		cls[0].state == ca_connected ||
		cls[0].state == ca_uninitialized)
	{
		Cmd_ForwardToServer();
		return;
	}
}


/*
===================
Cmd_ForwardToServerForClient

Sends the entire command line over to the server
===================
*/
void Cmd_ForwardToServerForClient( int localClient, const char* pszCmd )
{
	client_static_t* client;

	client = &cls[localClient];

	if (client->state != ca_connected &&
		client->state != ca_uninitialized &&
		client->state != ca_active)
	{
		if (Q_strcasecmp(Cmd_Argv(0), "setinfo") != 0)
			Con_Printf("Can't \"%s\", not connected\n", Cmd_Argv(0));
		return;
	}

	if (isDedicated)
		return;		// not really connected

	MSG_WriteByte(&client->netchan.message, clc_stringcmd);
	if (Q_strcasecmp(Cmd_Argv(0), pszCmd) != 0)
	{
		SZ_Print(&client->netchan.message, Cmd_Argv(0));
		SZ_Print(&client->netchan.message, " ");
	}
	if (Cmd_Argc() > 1)
		SZ_Print(&client->netchan.message, Cmd_Args());
	else
		SZ_Print(&client->netchan.message, "\n");
}

/*
===================
Cmd_ForwardToServer
===================
*/
void Cmd_ForwardToServer( void )
{
	Cmd_ForwardToServerForClient(0, "cmd");
}

/*
===================
Cmd_ForwardToServer2
===================
*/
void Cmd_ForwardToServer2( void )
{
	Cmd_ForwardToServerForClient(1, "cmd2");
}


/*
================
Cmd_CheckParm

Returns the position (1 to argc-1) in the command's argument list
where the given parameter apears, or 0 if not present
================
*/
int Cmd_CheckParm( const char* parm )
{
	int i;

	if (!parm)
	{
		Sys_Error("Cmd_CheckParm: NULL");
		return 0;
	}

	for (i = 1; i < Cmd_Argc(); i++)
		if (!Q_strcasecmp(parm, Cmd_Argv(i)))
			return i;

	return 0;
}

/*
===============
Cmd_CmdList_f

Prints out the list of commands, can log them to a file if specified to do so, as well as can find commands by partial name specified.
===============
*/
void Cmd_CmdList_f( void )
{
	cmd_function_t* cmd;
	int		iCmds = 0;
	int		iArgs;
	const char* partial = NULL, * arg1;
	int		ipLen = 0;

	iArgs = Cmd_Argc();
	if (iArgs >= 2)
	{
		arg1 = Cmd_Argv(1);

		if (!strcasecmp(arg1, "?"))
		{
			Con_Printf(
				"CmdList           : List all commands\n"
				"CmdList [Partial] : List commands starting with 'Partial'\n"
				"CmdList log logfile [Partial] : Logs commands to file c:\\logfile.\n"
				"NOTE:  No relative paths allowed!");
			return;
		}

		partial = arg1;
		ipLen = strlen(partial);
	}

	// Banner
	Con_Printf("Command List\n--------------\n");

	// Loop through cmds...
	for (cmd = cmd_functions; cmd; cmd = cmd->next)
	{
		if (partial)  // Partial string searching?
		{
			if (!strncasecmp(cmd->name, partial, ipLen))
			{
				Con_Printf("%-16.16s\n", cmd->name);
				iCmds++;
			}
		}
		else		  // List all cmds
		{
			Con_Printf("%-16.16s\n", cmd->name);
			iCmds++;
		}
	}

	// Show total and syntax help...
	if (iArgs == 2 && partial && partial[0])
	{
		Con_Printf("--------------\n%3i Commands for [%s]\nCmdList ? for syntax\n", iCmds, partial);
	}
	else
	{
		Con_Printf("--------------\n%3i Total Commands\nCmdList ? for syntax\n", iCmds);
	}
}

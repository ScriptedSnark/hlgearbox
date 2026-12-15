// sv_log.c

#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

typedef float vec3_t[3];
#include "const.h"
#include "cmd.h"
#include "common.h"
#include "console.h"
#include "cvar.h"
#include "server.h"
#include "sv_log.h"

int FS_FPrintf( void* file, const char* fmt, ... );
void* FS_Open( const char* path, const char* mode );
void FS_Close( void* file );
void COM_FixSlashes( char* pname );

cvar_t mp_logfile = { "mp_logfile", "1", FCVAR_SERVER };  // Log multiplayer frags to server logfile
cvar_t mp_logecho = { "mp_logecho", "1", FCVAR_SERVER };  // Log multiplayer frags to console

/*
==================
Log_Printf

Prints a frag log message to the server's frag log file, console, and possible a UDP port.
==================
*/
void Log_Printf( const char* fmt, ... )
{
	va_list			argptr;
	static char		string[1024];
	char* p;
	time_t ltime;
	struct tm* today;

	if (!svs.log.active || svs.maxclients < 2)
		return;

	va_start(argptr, fmt);

	time(&ltime);
	today = localtime(&ltime);

	snprintf(string, sizeof(string), "L %02i/%02i/%04i - %02i:%02i:%02i: ",
		today->tm_mon + 1, today->tm_mday, 1900 + today->tm_year,
		today->tm_hour, today->tm_min, today->tm_sec);

	p = &string[strlen(string)];
	vsnprintf(p, sizeof(string) - strlen(string), fmt, argptr);

	if (mp_logecho.value)
		Con_Printf("%s", string);

	if (svs.log.file)
	{
		if (mp_logfile.value)
			FS_FPrintf(svs.log.file, "%s", string);
	}

	if (svs.log.net_log)
	{
		Netchan_OutOfBandPrint(NS_SERVER, svs.log.net_address, NS_CLIENT, "log %s", string);
	}

	va_end(argptr);
}

/*
==================
Log_PrintServerVars

==================
*/
void Log_PrintServerVars( void )
{
	cvar_t* var;

	if (!svs.log.active)
		return;

	Log_Printf("server cvars start\n");

	for (var = cvar_vars; var; var = var->next)
	{
		if (var->flags & FCVAR_SERVER)
		{
			Log_Printf("\"%s\" = \"%s\"\n", var->name, var->string);
		}
	}

	Log_Printf("server cvars end\n");
}

/*
====================
Log_Close

Close logging file.
====================
*/
void Log_Close( void )
{
	if (svs.log.file)
	{
		Log_Printf("Log closed.\n");
		FS_Close(svs.log.file);
	}
	svs.log.file = NULL;
}

/*
====================
Log_Open

Open frag logging file.
====================
*/
void Log_Open( void )
{
	time_t ltime;
	struct tm* today;
	char szFileBase[MAX_OSPATH];
	char szTestFile[MAX_OSPATH + 16];
	int i;
	void* fp = NULL;

	if (!svs.log.active)
		return;

	Log_Close();

	// Find a new log file slot
	time(&ltime);
	today = localtime(&ltime);

	snprintf(szFileBase, sizeof(szFileBase), "%s/logs/L%02i%02i", com_gamedir, today->tm_mon + 1, today->tm_mday);

	for (i = 0; i < 1000; i++)
	{
		snprintf(szTestFile, sizeof(szTestFile), "%s%03i.log", szFileBase, i);
		COM_FixSlashes(szTestFile);

		fp = FS_Open(szTestFile, "r");
		if (!fp)
		{
			fp = FS_Open(szTestFile, "wt");
			if (!fp)
			{
				i = 1000;
			}
			else
			{
				Con_Printf("Server logging data to file %s\n", szTestFile);
			}
			break;
		}
		FS_Close(fp);
	}

	if (i == 1000)
	{
		Con_Printf("Unable to open logfiles under %s\nLogging disabled\n", szFileBase);
		svs.log.active = FALSE;
		return;
	}

	svs.log.file = fp;

	Log_Printf("Log file started.\n");
}

/*
==================
SV_SetLogAddress_f

==================
*/
void SV_SetLogAddress_f( void )
{
	const char* s;
	int nPort;
	char szAdr[MAX_OSPATH];
	netadr_t adr;

	if (Cmd_Argc() != 3)
	{
		Con_Printf("logaddress:  usage\nlogaddress ip port\n");

		if (svs.log.net_log)
		{
			Con_Printf("current:  %s\n", NET_AdrToString(svs.log.net_address));
		}
		return;
	}

	nPort = Q_atoi(Cmd_Argv(2));
	if (!nPort)
	{
		Con_Printf("logaddress:  must specify a valid port\n");
		return;
	}

	s = Cmd_Argv(1);
	if (!s || !s[0])
	{
		Con_Printf("logaddress:  unparseable address\n");
		return;
	}

	snprintf(szAdr, sizeof(szAdr), "%s:%i", s, nPort);

	if (!NET_StringToAdr(szAdr, &adr))
	{
		Con_Printf("logaddress:  unable to resolve %s\n", szAdr);
		return;
	}

	svs.log.net_log = TRUE;
	svs.log.net_address = adr;

	Con_Printf("logaddress:  %s\n", NET_AdrToString(adr));
}

/*
====================
SV_ServerLog_f

====================
*/
void SV_ServerLog_f( void )
{
	if (Cmd_Argc() != 2)
	{
		Con_Printf("usage:  log < on | off >\n");
		if (svs.log.active)
			Con_Printf("currently logging\n");
		else
			Con_Printf("not currently logging\n");

		return;
	}

	if (!Q_strcasecmp(Cmd_Argv(1), "off"))
	{
		if (svs.log.active)
		{
			if (svs.log.file)
				Log_Close();

			Con_Printf("Server logging disabled.\n");
			svs.log.active = FALSE;
		}
	}
	else if (!Q_strcasecmp(Cmd_Argv(1), "on"))
	{
		svs.log.active = TRUE;
		Log_Open();
	}
	else
	{
		Con_Printf("log:  unknown parameter %s, 'on' and 'off' are valid\n", Cmd_Argv(1));
	}
}

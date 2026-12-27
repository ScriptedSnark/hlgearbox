#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "../engine/sys.h"
#include "Kernel.h"
#include "Logger.h"

void* g_pLogFile = NULL;
int g_iLogDepth = 0;
int g_fNewLog = 1;

/*
============
Logger_Enter
============
*/
void Logger_Enter( const char* fmt, ... )
{
	char message[2048];
	char line[2048] = "ENTER  - ";
	va_list argptr;

	va_start(argptr, fmt);
	vsprintf(message, fmt, argptr);
	va_end(argptr);

	strcat(line, message);
	Logger_Printf(line);
	g_iLogDepth++;
}

/*
============
Logger_Leave
============
*/
void Logger_Leave( const char* fmt, ... )
{
	char message[2048];
	char line[2048] = "LEAVE  - ";
	va_list argptr;

	va_start(argptr, fmt);
	vsprintf(message, fmt, argptr);
	va_end(argptr);

	strcat(line, message);
	g_iLogDepth--;
	Logger_Printf(line);
}

/*
=============
Logger_Printf
=============
*/
void Logger_Printf( const char* fmt, ... )
{
	char message[2048];
	va_list argptr;
	int i;

	va_start(argptr, fmt);
	vsprintf(message, fmt, argptr);
	va_end(argptr);

	if (!g_pLogFile)
	{
		if (g_fNewLog == 1)
		{
			g_fNewLog = 0;
			g_pLogFile = FS_Open("logger.txt", "w");
		}
		else
		{
			g_pLogFile = FS_Open("logger.txt", "a");
		}
	}

	FS_FPrintf(g_pLogFile, "[%10d] -- ", (int)Sys_Milliseconds());

	for (i = 0; i < g_iLogDepth; i++)
		FS_FPrintf(g_pLogFile, "\t");

	FS_FPrintf(g_pLogFile, message);
	FS_FPrintf(g_pLogFile, "\n");
}

/*
============
Logger_Close
============
*/
void Logger_Close( void )
{
	FS_Close(g_pLogFile);
	g_pLogFile = NULL;
}

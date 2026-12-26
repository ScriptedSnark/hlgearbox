// sys_win.c -- Win32 system interface code

#include <setjmp.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

typedef float vec3_t[3];
#include "const.h"
#include "Progs.h"
#include "client.h"
#include "cmd.h"
#include "common.h"
#include "console.h"
#include "exefuncs.h"
#include "host.h"
#include "keys.h"
#include "net.h"
#include "pr_cmds.h"
#include "server.h"
#include "sys.h"
#include "vid.h"

#define MAX_NUM_ARGVS		50

#define ENG_RESET			(1 << 1)

extern jmp_buf host_abortserver;

qboolean			g_bInStartup = FALSE;
qboolean			g_bInactive = FALSE;

// 0 = not active, 1 = active, 2 = pause
int					giActive;
int					giStateInfo;
int					giSubState;

int					scr_skipupdate;

static float		pfreq;
float				curtime = 0.0f;
float				lastcurtime = 0.0f;
static int			lowshift;
int			isDedicated;

void	(*VID_LockBuffer)( void );
void	(*VID_UnlockBuffer)( void );
void	(*VID_Shutdown)( void );
void	(*VID_Update)( struct vrect_s* rects );
int		(*VID_ForceUnlockedAndReturnState)( void );
void	(*VID_SetDefaultMode)( void );
char*	(*VID_GetExtModeDescription)( int mode );
int		(*VID_ForceLockState)( int lk );
void	(*VID_GetVID)( struct viddef_s* pvid );
int		(*D_SurfaceCacheForRes)( int width, int height );
void	(*D_BeginDirectRect)( int x, int y, unsigned char* pbitmap, int width, int height );
void	(*D_EndDirectRect)( int x, int y, int width, int height );
void	(*AppActivate)( int fActive, int minimize );
void	(*CDAudio_Pause)( void );
void	(*CDAudio_Resume)( void );
void	(*CDAudio_Update)( void );
void	(*ErrorMessage)( int nLevel, const char* pszErrorMessage );
void	(*Console_Printf)( char* fmt, ... );
void	(*Launcher_InitCmds)( void );
void	(*Launcher_GetCDKey)( char* pszCDKey, int* nLength, int* bDedicated );
char*	(*Launcher_VerifyMessage)( int nLength, unsigned char* pKey, int nMsgLength, char* pMsg, int nSignLength, unsigned char* pSign );
int		(*Launcher_GetCertificate)( void* pBuffer, int* nLength );
int		(*Launcher_RequestNewClientCertificate)( void );
int		(*Launcher_ValidateClientCertificate)( void* pBuffer, int nLength );
int		(*Launcher_GetConnectionAuthData)( void* pBuffer, int* nLength );
int		(*Launcher_unused1)( void );
int		(*Launcher_unused2)( void );
int		(*Launcher_ValidGame)( void );
void	(*Launcher_ChangeGameDirectory)( const char* pszNewDirectory );
int		(*Launcher_GetVersion)( void );

int					gHasMMXTechnology;
int					gProcessorSpeed;

volatile int		sys_checksum;
static qboolean		bReentry = FALSE; // Don't meltdown

static char* argv0 = "";

int			gfBackground;
int			gfUseLANAuthentication = FALSE;
int			g_bForceReloadOnCA_Active = FALSE;

int					g_bPaused = 0;
int					gLauncherPause = 0;

qboolean			Win32AtLeastV4;

static char	cwd[1024];
static char	szCmdLine[1024];

char* argv[MAX_NUM_ARGVS];

char				g_szProfileName[64];

/*
================
Sys_GetProcessorSpeed
================
*/
int Sys_GetProcessorSpeed( void )
{
	return gProcessorSpeed;
}

/*
================
Sys_PageIn
================
*/
void Sys_PageIn( void* ptr, int size )
{
	byte* x;
	int		m, n;

// touch all the memory to make sure it's there. The 16-page skip is to
// keep Win 95 from thinking we're trying to page ourselves in (we are
// doing that, of course, but there's no reason we shouldn't)
	x = (byte*)ptr;

	for (n = 0; n < 4; n++)
	{
		for (m = 0; m < (size - 16 * 0x1000); m += 4)
		{
			sys_checksum += *(int*)&x[m];
			sys_checksum += *(int*)&x[m + 16 * 0x1000];
		}
	}
}

/*
===============================================================================

SYSTEM IO

===============================================================================
*/

/*
================
Sys_MakeCodeWriteable
================
*/
void Sys_MakeCodeWriteable( unsigned long startaddr, unsigned long length )
{
}

/*
================
Sys_SetFPCW
================
*/
void Sys_SetFPCW( void )
{
}

/*
================
Sys_PushFPCW_SetHigh
================
*/
void Sys_PushFPCW_SetHigh( void )
{
}

/*
================
Sys_PopFPCW
================
*/
void Sys_PopFPCW( void )
{
}

/*
================
MaskExceptions
================
*/
void MaskExceptions( void )
{
}

/*
================
Sys_TruncateFPU
================
*/
void Sys_TruncateFPU( void )
{
}

/*
================
Sys_Init
================
*/
void Sys_Init( void )
{
	unsigned int	lowpart, highpart;

// get 32 out of the 64 time bits such that we have around
// 1 microsecond resolution
	lowpart = 294912000;
	highpart = 0;
	lowshift = 0;

	while (highpart || (lowpart > 2000000.0f))
	{
		lowshift++;
		lowpart >>= 1;
		lowpart |= (highpart & 1) << 31;
		highpart >>= 1;
	}

	pfreq = 1.0f / (float)lowpart;

	Sys_InitFloatTime();
}

/*
================
Sys_Error
================
*/
void Sys_Error( const char* error, ... )
{
	va_list		argptr;
	char		text[1024];

	va_start(argptr, error);
	vsprintf(text, error, argptr);
	va_end(argptr);

	if (bReentry)
	{
		longjmp(host_abortserver, 2);
	}

	bReentry = TRUE;
}

/*
================
Sys_Warning
================
*/
void Sys_Warning( const char* fmt, ... )
{
	va_list		argptr;
	char		text[1024];

	VID_ForceUnlockedAndReturnState();

	va_start(argptr, fmt);
	vsprintf(text, fmt, argptr);
	va_end(argptr);

	if (isDedicated)
	{
		if (Console_Printf)
		{
			Console_Printf("WARNING:  %s\n", text);
		}
	}
	else
	{
		if (ErrorMessage)
		{
			ErrorMessage(1, text);
		}
	}

	giActive = DLL_PAUSED;
}

/*
================
Sys_Printf
================
*/
void Sys_Printf( const char* fmt, ... )
{
	va_list		argptr;
	char		text[1024];

	va_start(argptr, fmt);
	vsprintf(text, fmt, argptr);
	va_end(argptr);
}

/*
================
Sys_Quit
================
*/
void Sys_Quit( void )
{
	VID_ForceUnlockedAndReturnState();

	Host_Shutdown();

	giActive = DLL_CLOSE;

	longjmp(host_abortserver, 1);
}

/*
================
Sys_FloatTime
================
*/
float Sys_FloatTime( void )
{
	return Sys_Milliseconds() * 0.001f;
}

/*
================
Sys_InitFloatTime
================
*/
void Sys_InitFloatTime( void )
{
	int		j;

	Sys_FloatTime();

	j = COM_CheckParm("-starttime");

	if (j)
	{
		curtime = Q_atof(com_argv[j + 1]);
	}
	else
	{
		curtime = 0.0f;
	}

	lastcurtime = curtime;
}

/*
================
Sys_Sleep
================
*/
void Sys_Sleep( void )
{
}

/*
================
Sys_SendKeyEvents
================
*/
void Sys_SendKeyEvents( void )
{
}

/*
================
GetEngineState
================
*/
int GetEngineState( void )
{
	return cls[0].state;
}

/*
================
Dispatch_Substate
================
*/
void Dispatch_Substate( int iSubState )
{
	giSubState = iSubState;
}

/*
================
GameSetSubState
================
*/
void GameSetSubState( int iSubState )
{
	if (iSubState & ENG_RESET)
	{
		Dispatch_Substate(ENG_NORMAL);
	}
	else if (iSubState != 1)
	{
		Dispatch_Substate(iSubState);
	}
}

/*
================
GameSetState
================
*/
void GameSetState( int iState )
{
	giActive = iState;
}

/*
================
GameSetBackground
================
*/
void GameSetBackground( int bNewSetting )
{
	gfBackground = bNewSetting;
}

/*
================
GameInit

Called when the game starts up
================
*/
int GameInit( char* lpCmdLine, unsigned char* pMem, int iSize, exefuncs_t* pef, char* profile, int bIsDedicated )
{
	quakeparms_t	parms;

	memset(&gmodinfo, 0, sizeof(gmodinfo));

	strcpy(szCmdLine, lpCmdLine);
	lpCmdLine = szCmdLine;

	host_initialized = FALSE;

	memset(g_szProfileName, 0, sizeof(g_szProfileName));
	strcpy(g_szProfileName, profile);

	// Initialize exe funcs
	Console_Printf							= pef->Console_Printf;

	VID_LockBuffer							= pef->VID_LockBuffer;
	VID_UnlockBuffer						= pef->VID_UnlockBuffer;
	VID_Shutdown							= pef->VID_Shutdown;
	VID_Update								= pef->VID_Update;
	VID_ForceLockState						= pef->VID_ForceLockState;
	VID_ForceUnlockedAndReturnState			= pef->VID_ForceUnlockedAndReturnState;
	VID_SetDefaultMode						= pef->VID_SetDefaultMode;
	VID_GetExtModeDescription				= pef->VID_GetExtModeDescription;

	D_SurfaceCacheForRes					= pef->D_SurfaceCacheForRes;

	VID_GetVID								= pef->VID_GetVID;

	D_BeginDirectRect						= pef->D_BeginDirectRect;
	D_EndDirectRect							= pef->D_EndDirectRect;

	AppActivate								= pef->AppActivate;

	CDAudio_Resume							= pef->CDAudio_Resume;
	CDAudio_Pause							= pef->CDAudio_Pause;
	CDAudio_Update							= pef->CDAudio_Update;

	gHasMMXTechnology						= pef->fMMX;
	gProcessorSpeed							= pef->iCPUMhz;

	ErrorMessage							= pef->ErrorMessage;

	Launcher_InitCmds						= pef->Launcher_InitCmds;
	Launcher_GetCDKey						= pef->Launcher_GetCDKey;
	Launcher_VerifyMessage					= pef->Launcher_VerifyMessage;

	Launcher_GetCertificate					= pef->Launcher_GetCertificate;
	Launcher_RequestNewClientCertificate	= pef->Launcher_RequestNewClientCertificate;
	Launcher_ValidateClientCertificate		= pef->Launcher_ValidateClientCertificate;
	Launcher_GetConnectionAuthData			= pef->Launcher_GetConnectionAuthData;
	Launcher_unused1						= pef->Launcher_unused1;
	Launcher_unused2						= pef->Launcher_unused2;
	Launcher_ValidGame						= pef->Launcher_ValidGame;
	Launcher_ChangeGameDirectory			= pef->Launcher_ChangeGameDirectory;
	Launcher_GetVersion						= pef->Launcher_GetVersion;

	if (bIsDedicated)
		Launcher_ValidGame = NULL;

	Win32AtLeastV4 = TRUE;

	SeedRandomNumberGenerator();

	Sys_TruncateFPU();

	cwd[0] = 0;

	if (cwd[0] && cwd[Q_strlen(cwd) - 1] == '/')
		cwd[Q_strlen(cwd) - 1] = 0;

	parms.basedir = cwd;
	parms.cachedir = NULL;

	parms.argc = 1;
	argv[0] = argv0;

	while (*lpCmdLine && (parms.argc < MAX_NUM_ARGVS))
	{
		while (*lpCmdLine && ((*lpCmdLine <= 32) || (*lpCmdLine > 126)))
			lpCmdLine++;

		if (*lpCmdLine)
		{
			argv[parms.argc] = lpCmdLine;
			parms.argc++;

			while (*lpCmdLine && ((*lpCmdLine > 32) && (*lpCmdLine <= 126)))
				lpCmdLine++;

			if (*lpCmdLine)
			{
				*lpCmdLine = 0;
				lpCmdLine++;
			}

		}
	}

	parms.argv = argv;

	COM_InitArgv(parms.argc, parms.argv);

	parms.argc = com_argc;
	parms.argv = com_argv;

	// Remember that this is a dedicated server
	isDedicated = bIsDedicated;

	parms.membase = pMem;
	parms.memsize = iSize;

	Sys_Init();

	Sys_Printf("Host_Init\n");
	if (!Host_Init(&parms))
		return FALSE;

	Sys_InitializeGameDLL();

	if (isDedicated)
	{
		Sys_InitializeGameDLL();

		// Start up networking
		NET_Config(TRUE);
	}

	/* return success of application */
	return TRUE;
}

/*
==============================
ExecuteProfileSettings

==============================
*/
void ExecuteProfileSettings( const char* pszProfileName )
{
	Cbuf_AddText("exec config.cfg\n");
	Cbuf_Execute();
	Key_SetBinding(K_ESCAPE, "cancelselect");
}

/*
================
ForceReloadProfile
================
*/
void ForceReloadProfile( char* pszName )
{
	memset(g_szProfileName, 0, sizeof(g_szProfileName));
	strcpy(g_szProfileName, pszName);

	g_bForceReloadOnCA_Active = FALSE;
	ExecuteProfileSettings(pszName);
}

/*
================
SetStartupMode
================
*/
void SetStartupMode( int bMode )
{
	g_bInStartup = bMode;
}

/*
================
SetMessagePumpDisableMode
================
*/
void SetMessagePumpDisableMode( int bMode )
{
	g_bInactive = bMode;
}

/*
================
SetPauseState
================
*/
void SetPauseState( int bPause )
{
	if (bPause)
	{
		if (!gLauncherPause)
			g_bPaused = sv.paused;

		sv.paused = TRUE;
		gLauncherPause = TRUE;
	}
	else
	{
		if (gLauncherPause)
			sv.paused = g_bPaused;

		gLauncherPause = FALSE;
	}
}

/*
================
GetPauseState
================
*/
int GetPauseState( void )
{
	return sv.paused;
}

/*
================
Keyboard_ReturnToGame
================
*/
void Keyboard_ReturnToGame( void )
{
	Con_DPrintf("KB Reset\n");
}

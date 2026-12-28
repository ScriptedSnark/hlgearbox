#include "HalfLife.h"
#include "GUIRuntime.h"
#include "../Gbx/CDRead.h"
#include "../Gbx/CDSound.h"
#include "../Gbx/FrontendSound.h"
#include "../Gbx/HL1Compress.h"
#include "../Gbx/HLPak.h"
#include "../Gbx/Kernel.h"
#include "../Gbx/MemFileSystem.h"
#include "../Gbx/MemoryCard.h"
#include "../Gbx/Pad.h"
#include "../Gbx/PauseMenu.h"
#include "../Gbx/SPUMemory.h"
#include "../Gbx/USBKeyboard.h"
#include "../Gbx/USBMouse.h"
#include "../engine/cmd.h"
#include "../engine/common.h"
#include "../engine/console.h"
#include "../engine/cl_input.h"
#include "../engine/client.h"
#include "../engine/cvar.h"
#include "../engine/exefuncs.h"
#include "../engine/host.h"
#include "../engine/keys.h"
#include "../engine/model.h"
#include "../engine/sys.h"
#include "../engine/vid.h"
#include <malloc.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "../Gbx/Jade/Memory.h"

#define ENGINE_HEAP_SIZE			18830848
#define SURFCACHE_SIZE_AT_320X200	0x200000
#define MEMORY_END					0x1ffeff0
#define MEMORY_RESERVED				0x81000
#define FRONTEND_INPUT_DEPTH		10
#define FRONTEND_PAD2_FIRST			310
#define FRONTEND_PAD2_END			336
#define INPUT_REFRESH_FRAMES		10

extern "C" char _end[];

CGUI* g_pGUI;
char g_szFrontendPack[56];
char g_szFrontendDefinition[56];
char g_szFrontendScreen[56];
viddef_t g_LauncherVid;
void* g_pEngineHeap;
int g_iEngineHeapSize = 0x2000000;
int g_iLauncherFrame;
int g_fInGameFrame;

int			( *pfnSaveGame )					( const char* pszSlot, const char* pszComment );
void		( *pfnHost_Shutdown )				( void );
void		( *pfnKey_Event )					( int key, int down );
void		( *pfnKey_ClearStates )				( void );
float		( *pfnSys_FloatTime )				( void );
void		( *pfnIN_ClearStates )				( void );
void		( *pfnIN_MouseEvent )				( int mstate );
void		( *pfnIN_ActivateMouse )			( void );
void		( *pfnIN_ShowMouse )				( void );
void		( *pfnIN_DeactivateMouse )			( void );
void		( *pfnS_UnblockSound )				( void );
void		( *pfnS_BlockSound )				( void );
void		( *pfnS_ClearBuffer )				( void );
void		( *pfnCon_Printf )					( const char* fmt, ... );
int			( *pfnLoadGame )					( const char* pName );
void		( *pfnCon_SafePrintf )				( const char* fmt, ... );
int			( *pfnGameInit )					( char* lpCmdLine, unsigned char* pMem, int iSize, struct exefuncs_s* pef, char* profile, int bIsDedicated );
void		( *pfnVID_UpdateVID )				( viddef_t* pvid );
void		( *pfnGameSetState )				( int iState );
void		( *pfnVID_UpdateWindowVars )		( wndrect_t* prc, int x, int y );
void		( *pfnGameSetBackground )			( int bNewSetting );
void		( *pfnCvar_Set )					( const char* var_name, const char* value );
void		( *pfnGameSetSubState )				( int iSubState );
int			( *pfnHost_Frame )					( float time, int iState, int* stateInfo );
void		( *pfnCvar_SetValue )				( const char* var_name, float value );
float		( *pfnCvar_VariableValue )			( const char* var_name );
int			( *pfnCvar_VariableInt )			( const char* var_name );
const char*	( *pfnCvar_VariableString )			( const char* var_name );
const char*	( *pfnCvar_CompleteVariable )		( const char* partial );
int			( *pfnGetEngineState )				( void );
void		( *pfnCbuf_AddText )				( const char* text );
void		( *pfnCbuf_InsertText )				( const char* text );
void		( *pfnCmd_AddCommand )				( const char* cmd_name, xcommand_t function );
int			( *pfnCmd_Argc )					( void );
const char*	( *pfnCmd_Argv )					( int arg );
const char*	( *pfnCmd_Args )					( void );
void		( *pfnGL_Init )						( void );
void		( *pfnForceReloadProfile )			( char* pszName );
void		( *pfnSetStartupMode )				( int bMode );
int			( *pfnGetPauseState )				( void );
void		( *pfnSetPauseState )				( int bPause );
void		( *pfnKeyboard_ReturnToGame )		( void );
void		( *pfnSetMessagePumpDisableMode )	( int bMode );
void		( *pfnWriteConfiguration )			( void );

int g_iInputModes[FRONTEND_INPUT_DEPTH];
int g_iInputModeDepth;
unsigned int g_iInputFrame;
CGUI* g_pInputGUIs[FRONTEND_INPUT_DEPTH];
int g_iInputGUIDepth;

int g_iWindowX = 0;
int g_iWindowY = 0;
int g_iWindowWidth = 512;
int g_iWindowHeight = 448;

int g_iWindowLeft;
int g_iWindowTop;
int g_iWindowSizeX;
int g_iWindowSizeY;

exefuncs_t g_ExeFuncs;

#if HLGBX_DEBUG
char g_szCommandLine[1024];
static const char* g_pszDebugMap;
#else
char g_szCommandLine[1];
#endif

void HalfLife_InitEngineFuncs( void );
void HalfLife_ClearKeys( void );
void HalfLife_InitExeFuncs( void );
void ErrorMessage( int nLevel, const char* pszErrorMessage );
void VID_Update( struct vrect_s* rects );
void VID_Shutdown( void );
void VID_LockBuffer( void );
void VID_UnlockBuffer( void );
int VID_ForceUnlockedAndReturnState( void );
int VID_ForceLockState( int lk );
void D_BeginDirectRect( int x, int y, unsigned char* pbitmap, int width, int height );
void D_EndDirectRect( int x, int y, int width, int height );
void VID_GetVID( struct viddef_s* pvid );
void VID_SetDefaultMode( void );
char* VID_GetExtModeDescription( int mode );
int Launcher_ValidGame( void );
char* Launcher_VerifyMessage( int nLength, unsigned char* pKey, int nMsgLength, char* pMsg, int nSignLength, unsigned char* pSign );
void Launcher_GetCDKey( char* pszCDKey, int* nLength, int* bDedicated );
int Launcher_GetCertificate( void* pBuffer, int* nLength );
int Launcher_GetVersion( void );
int Launcher_ValidateClientCertificate( void* pBuffer, int nLength );
int Launcher_RequestNewClientCertificate( void );
void Console_Printf( char* fmt, ... );
void Launcher_InitCmds( void );
void Launcher_ChangeGameDirectory( const char* pszNewDirectory );
int Launcher_unused2( void );
int Launcher_GetConnectionAuthData( void* pBuffer, int* nLength );
int Launcher_unused1( void );
void AppActivate( int fActive, int minimize );
void CDAudio_Pause( void );
void CDAudio_Resume( void );
void CDAudio_Update( void );
int D_SurfaceCacheForRes( int width, int height );
int HalfLife_GameFrame( float* previousTime, int* stateInfo );
float HalfLife_FloatTime( void );

cvar_t GravityCheat = { "GravityCheat", "0.0", FCVAR_SYSTEM, 0, NULL };
cvar_t GodCheat = { "GodCheat", "0.0", FCVAR_SYSTEM, 0, NULL };
cvar_t AmmoCheat = { "AmmoCheat", "0.0", FCVAR_SYSTEM, 0, NULL };
cvar_t InvisibleCheat = { "InvisibleCheat", "0.0", FCVAR_SYSTEM, 0, NULL };
cvar_t SlowMotionCheat = { "SlowMotionCheat", "0.0", FCVAR_SYSTEM, 0, NULL };
cvar_t AlienModeCheat = { "AlienModeCheat", "0.0", FCVAR_SYSTEM, 0, NULL };
cvar_t AddOnState = { "AddOnState", "0.0", FCVAR_SYSTEM, 0, NULL };
cvar_t GravityCheatOn = { "GravityCheatOn", "0.0", 0, 0, NULL };
cvar_t GodCheatOn = { "GodCheatOn", "0.0", 0, 0, NULL };
cvar_t AmmoCheatOn = { "AmmoCheatOn", "0.0", 0, 0, NULL };
cvar_t InvisibleCheatOn = { "InvisibleCheatOn", "0.0", 0, 0, NULL };
cvar_t SlowMotionCheatOn = { "SlowMotionCheatOn", "0.0", 0, 0, NULL };
cvar_t AlienModeCheatOn = { "AlienModeCheatOn", "0.0", 0, 0, NULL };
cvar_t NumDecayPlayers = { "NumDecayPlayers", "1.0", 0, 0, NULL };

/*
==============================
HalfLife_SetFrontendDefinition
==============================
*/
void HalfLife_SetFrontendDefinition( const char* definition )
{
	strcpy(g_szFrontendDefinition, definition);
}

/*
==========================
HalfLife_SetFrontendScreen
==========================
*/
void HalfLife_SetFrontendScreen( const char* screen )
{
	strcpy(g_szFrontendScreen, screen ? screen : "");
}

/*
==========================
HalfLife_HasFrontendScreen
==========================
*/
int HalfLife_HasFrontendScreen( void )
{
	return g_szFrontendScreen[0] != 0;
}

/*
===================
HalfLife_InitEngine
===================
*/
int HalfLife_InitEngine( char* cmdline )
{
	wndrect_t rect;

	HalfLife_InitEngineFuncs();

	memset(&g_LauncherVid, 0, sizeof(g_LauncherVid));
	g_LauncherVid.width = 320;
	g_LauncherVid.height = 240;
	g_LauncherVid.aspect = 1.0;
	g_LauncherVid.numpages = 1;
	g_LauncherVid.recalc_refdef = 1;
	g_LauncherVid.conwidth = 320;
	g_LauncherVid.conheight = 240;
	g_LauncherVid.maxwarpwidth = 320;
	g_LauncherVid.maxwarpheight = 200;
	pfnVID_UpdateVID(&g_LauncherVid);

	pfnGameSetState(DLL_ACTIVE);

	rect.left = g_iWindowX;
	rect.top = g_iWindowY;
	rect.right = g_iWindowX + g_iWindowWidth;
	rect.bottom = g_iWindowY + g_iWindowHeight;
	pfnVID_UpdateWindowVars(&rect, g_iWindowWidth, g_iWindowHeight);

	pfnIN_ActivateMouse();
	pfnGL_Init();
	HalfLife_ClearKeys();
	pfnGameSetBackground(0);

	g_iEngineHeapSize = ENGINE_HEAP_SIZE;
	g_pEngineHeap = memalign(64, g_iEngineHeapSize);
	HalfLife_InitExeFuncs();

	if (!pfnGameInit(cmdline, (unsigned char*)g_pEngineHeap, g_iEngineHeapSize, &g_ExeFuncs, "Player", 0))
		return 0;

	pfnSetStartupMode(1);
	pfnForceReloadProfile("Player");
	pfnIN_ActivateMouse();

	return 1;
}

/*
==================
HalfLife_GameFrame
==================
*/
int HalfLife_GameFrame( float* previousTime, int* stateInfo )
{
	float time, elapsed;
	int state, engineState;

	HalfLife_UpdateInput(g_iInputModes[g_iInputModeDepth]);
	PauseMenu_CheckInput();

	g_fInGameFrame = 1;

	time = HalfLife_FloatTime();
	elapsed = time - *previousTime;
	*previousTime = time;

	state = pfnHost_Frame(elapsed, DLL_ACTIVE, stateInfo);
	g_fInGameFrame = 0;
	engineState = pfnGetEngineState();

	g_iLauncherFrame++;
	CD_WaitDiscFailure();

	return state;
}

/*
================
HalfLife_RunGame
================
*/
void HalfLife_RunGame( void )
{
	float previousTime;
	int state, stateInfo;

	HalfLife_PushInputMode();
	HalfLife_SetInputMode(GAME_INPUT_MODE);
	pfnGameSetState(DLL_ACTIVE);

	previousTime = HalfLife_FloatTime();
	CD_ResumeMusic();

	do
	{
		state = HalfLife_GameFrame(&previousTime, &stateInfo);
	} while (state != DLL_PAUSED && state != DLL_CLOSE);

	pfnCvar_SetValue("pause_sound", 0);
	Pad_ClearActuators();

	if (state == DLL_PAUSED)
		CD_PauseMusic();
	else
		CD_StopMusic();

	HalfLife_PopInputMode();
}

/*
==================
HalfLife_FloatTime
==================
*/
float HalfLife_FloatTime( void )
{
	return Sys_Milliseconds() * 0.001f;
}

/*
=====================
HalfLife_InitExeFuncs
=====================
*/
void HalfLife_InitExeFuncs( void )
{
	memset(&g_ExeFuncs, 0, sizeof(g_ExeFuncs));

	g_ExeFuncs.fMMX = 1;
	g_ExeFuncs.iCPUMhz = 2249;

	g_ExeFuncs.VID_LockBuffer = VID_LockBuffer;
	g_ExeFuncs.VID_UnlockBuffer = VID_UnlockBuffer;
	g_ExeFuncs.VID_Shutdown = VID_Shutdown;
	g_ExeFuncs.VID_Update = VID_Update;
	g_ExeFuncs.VID_ForceLockState = VID_ForceLockState;
	g_ExeFuncs.VID_ForceUnlockedAndReturnState = VID_ForceUnlockedAndReturnState;

	g_ExeFuncs.VID_SetDefaultMode = VID_SetDefaultMode;
	g_ExeFuncs.VID_GetExtModeDescription = VID_GetExtModeDescription;
	g_ExeFuncs.VID_GetVID = VID_GetVID;

	g_ExeFuncs.D_BeginDirectRect = D_BeginDirectRect;
	g_ExeFuncs.D_EndDirectRect = D_EndDirectRect;

	g_ExeFuncs.AppActivate = AppActivate;

	g_ExeFuncs.CDAudio_Pause = CDAudio_Pause;
	g_ExeFuncs.CDAudio_Resume = CDAudio_Resume;
	g_ExeFuncs.CDAudio_Update = CDAudio_Update;

	g_ExeFuncs.Launcher_InitCmds = Launcher_InitCmds;
	g_ExeFuncs.ErrorMessage = ErrorMessage;
	g_ExeFuncs.D_SurfaceCacheForRes = D_SurfaceCacheForRes;
	g_ExeFuncs.Console_Printf = Console_Printf;

	g_ExeFuncs.Launcher_GetCDKey = Launcher_GetCDKey;
	g_ExeFuncs.Launcher_VerifyMessage = Launcher_VerifyMessage;
	g_ExeFuncs.Launcher_GetCertificate = Launcher_GetCertificate;
	g_ExeFuncs.Launcher_RequestNewClientCertificate = Launcher_RequestNewClientCertificate;
	g_ExeFuncs.Launcher_ValidateClientCertificate = Launcher_ValidateClientCertificate;
	g_ExeFuncs.Launcher_GetConnectionAuthData = Launcher_GetConnectionAuthData;

	g_ExeFuncs.Launcher_unused1 = Launcher_unused1;
	g_ExeFuncs.Launcher_unused2 = Launcher_unused2;
	g_ExeFuncs.Launcher_ValidGame = Launcher_ValidGame;
	g_ExeFuncs.Launcher_ChangeGameDirectory = Launcher_ChangeGameDirectory;
	g_ExeFuncs.Launcher_GetVersion = Launcher_GetVersion;
}

/*
=========================
HalfLife_UpdateWindowVars
=========================
*/
void HalfLife_UpdateWindowVars( void )
{
	wndrect_t rect;

	rect.left = g_iWindowLeft;
	rect.top = g_iWindowTop;
	rect.right = g_iWindowLeft + g_iWindowSizeX;
	rect.bottom = g_iWindowTop + g_iWindowSizeY;

	pfnVID_UpdateWindowVars(&rect, g_iWindowLeft + g_iWindowSizeX / 2, g_iWindowTop + g_iWindowSizeY / 2);
}

/*
============
VID_Update
============
*/
void VID_Update( struct vrect_s* rects )
{
}

/*
============
VID_Shutdown
============
*/
void VID_Shutdown( void )
{
}

/*
==============
VID_LockBuffer
==============
*/
void VID_LockBuffer( void )
{
}

/*
================
VID_UnlockBuffer
================
*/
void VID_UnlockBuffer( void )
{
}

/*
===============================
VID_ForceUnlockedAndReturnState
===============================
*/
int VID_ForceUnlockedAndReturnState( void )
{
	return 0;
}

/*
==================
VID_ForceLockState
==================
*/
int VID_ForceLockState( int lk )
{
	return 0;
}

/*
=================
D_BeginDirectRect
=================
*/
void D_BeginDirectRect( int x, int y, unsigned char* pbitmap, int width, int height )
{
}

/*
===============
D_EndDirectRect
===============
*/
void D_EndDirectRect( int x, int y, int width, int height )
{
}

/*
============
VID_GetVID
============
*/
void VID_GetVID( struct viddef_s* pvid )
{
	if (pvid)
		*pvid = g_LauncherVid;
}

/*
==================
VID_SetDefaultMode
==================
*/
void VID_SetDefaultMode( void )
{
	pfnIN_DeactivateMouse();
}

/*
=========================
VID_GetExtModeDescription
=========================
*/
char* VID_GetExtModeDescription( int mode )
{
	return "Sean Mode";
}

/*
==================
Launcher_ValidGame
==================
*/
int Launcher_ValidGame( void )
{
	return 1;
}

/*
======================
Launcher_VerifyMessage
======================
*/
char* Launcher_VerifyMessage( int nLength, unsigned char* pKey, int nMsgLength, char* pMsg, int nSignLength, unsigned char* pSign )
{
	return pMsg;
}

/*
=================
Launcher_GetCDKey
=================
*/
void Launcher_GetCDKey( char* pszCDKey, int* nLength, int* bDedicated )
{
	*bDedicated = 0;
	*nLength = 13;
	memcpy(pszCDKey, "2712128302580", 13);
}

/*
=======================
Launcher_GetCertificate
=======================
*/
int Launcher_GetCertificate( void* pBuffer, int* nLength )
{
	return 2;
}

/*
===================
Launcher_GetVersion
===================
*/
int Launcher_GetVersion( void )
{
	return 2249;
}

/*
==================================
Launcher_ValidateClientCertificate
==================================
*/
int Launcher_ValidateClientCertificate( void* pBuffer, int nLength )
{
	return 1;
}

/*
====================================
Launcher_RequestNewClientCertificate
====================================
*/
int Launcher_RequestNewClientCertificate( void )
{
	return 1;
}

/*
==============
Console_Printf
==============
*/
void Console_Printf( char* fmt, ... )
{
	va_list argptr;
	char text[1024];

	va_start(argptr, fmt);
	vsprintf(text, fmt, argptr);
	va_end(argptr);
}

/*
=================
Launcher_InitCmds
=================
*/
void Launcher_InitCmds( void )
{
}

/*
============================
Launcher_ChangeGameDirectory
============================
*/
void Launcher_ChangeGameDirectory( const char* pszNewDirectory )
{
}

/*
================
Launcher_unused2
================
*/
int Launcher_unused2( void )
{
	return 2;
}

/*
==============================
Launcher_GetConnectionAuthData
==============================
*/
int Launcher_GetConnectionAuthData( void* pBuffer, int* nLength )
{
	return 2;
}

/*
================
Launcher_unused1
================
*/
int Launcher_unused1( void )
{
	return 2;
}

/*
============
AppActivate
============
*/
void AppActivate( int fActive, int minimize )
{
	HalfLife_ClearKeys();
}

/*
=============
CDAudio_Pause
=============
*/
void CDAudio_Pause( void )
{
}

/*
==============
CDAudio_Resume
==============
*/
void CDAudio_Resume( void )
{
}

/*
==============
CDAudio_Update
==============
*/
void CDAudio_Update( void )
{
}

/*
====================
D_SurfaceCacheForRes
====================
*/
int D_SurfaceCacheForRes( int width, int height )
{
	int size, pix;

	size = SURFCACHE_SIZE_AT_320X200;

	pix = width * height * 2;
	if (pix > 64000)
		size += (pix - 64000) * 3;

	return size;
}

/*
======================
HalfLife_RegisterCvars
======================
*/
void HalfLife_RegisterCvars( void )
{
	Cvar_RegisterVariable(&GravityCheat);
	Cvar_RegisterVariable(&GodCheat);
	Cvar_RegisterVariable(&AmmoCheat);
	Cvar_RegisterVariable(&InvisibleCheat);
	Cvar_RegisterVariable(&SlowMotionCheat);
	Cvar_RegisterVariable(&AlienModeCheat);
	Cvar_RegisterVariable(&AddOnState);
	Cvar_RegisterVariable(&GravityCheatOn);
	Cvar_RegisterVariable(&GodCheatOn);
	Cvar_RegisterVariable(&AmmoCheatOn);
	Cvar_RegisterVariable(&InvisibleCheatOn);
	Cvar_RegisterVariable(&SlowMotionCheatOn);
	Cvar_RegisterVariable(&AlienModeCheatOn);
	Cvar_RegisterVariable(&NumDecayPlayers);
}

/*
===================
HalfLife_MemorySize
===================
*/
int HalfLife_MemorySize( void )
{
	return MEMORY_END - ((int)_end + MEMORY_RESERVED);
}

/*
=============
HalfLife_Init
=============
*/
int HalfLife_Init( const char* executable )
{
	Jade_InitMemory((HalfLife_MemorySize() - Jade_GetMemoryTrackSize()) & ~15);
	Jade_SetMemoryHint(MEMORY_SHORT_LIVED);

	Sys_InitMilliseconds();

	Jade_PushMemoryHint();
	Jade_SetMemoryHint(MEMORY_LONG_LIVED);
	Sys_SetDiscMode(0);

	if (!Sys_InitIOP())
		return 0;

	Jade_OpenOutOfMemoryReport("Out Of Memory Report.txt");
	FrontendSound_Init();

	if (!CD_InitRPC() || !GlobalPak_Init())
		return 0;

	MemFS_Init();
	SPUMemory_Init();
	Jade_InitMiscMemory(MISC_MEMORY_SIZE);
	Pad_Init();
	USBKeyboard_Init();
	FrontendSound_Load();
	PauseMenu_Init();

	if (!GL_InitVideo(0) || !SystemPak_Init())
		return 0;

	HL1_InitDictionaries();
	LocalClients_InitCvars();
	Mod_Init();

	if (!GlobalPak_Load() || !HalfLife_InitEngine(g_szCommandLine))
		return 0;

	HalfLife_RegisterCvars();
	MemoryCard_Init(executable);
	GamePak_Init();
	Jade_PopMemoryHint();

	return 1;
}

/*
=====================
HalfLife_SetInputMode
=====================
*/
void HalfLife_SetInputMode( int mode )
{
	g_iInputModes[g_iInputModeDepth] = mode;
}

/*
======================
HalfLife_PushInputMode
======================
*/
void HalfLife_PushInputMode( void )
{
	g_iInputModes[g_iInputModeDepth + 1] = g_iInputModes[g_iInputModeDepth];
	g_iInputModeDepth++;
}

/*
=====================
HalfLife_PopInputMode
=====================
*/
void HalfLife_PopInputMode( void )
{
	g_iInputModeDepth--;
}

/*
====================
HalfLife_SetInputGUI
====================
*/
void HalfLife_SetInputGUI( CGUI* pGUI )
{
	g_pInputGUIs[g_iInputGUIDepth] = pGUI;
}

/*
=====================
HalfLife_PushInputGUI
=====================
*/
void HalfLife_PushInputGUI( void )
{
	g_pInputGUIs[g_iInputGUIDepth + 1] = g_pInputGUIs[g_iInputGUIDepth];
	g_iInputGUIDepth++;
}

/*
====================
HalfLife_PopInputGUI
====================
*/
void HalfLife_PopInputGUI( void )
{
	g_pInputGUIs[g_iInputGUIDepth] = NULL;
	g_iInputGUIDepth--;
}

/*
============
Key_Frontend
============
*/
extern "C" void Key_Frontend( int key )
{
	CGUI* pGUI;
	int mode = g_iInputModes[g_iInputModeDepth];
	int secondPad = key >= FRONTEND_PAD2_FIRST && key < FRONTEND_PAD2_END;

	if ((mode == FRONTEND_PAD1_ONLY && secondPad) || (mode == FRONTEND_PAD2_ONLY && !secondPad))
		return;

	pGUI = g_pInputGUIs[g_iInputGUIDepth];
	if (pGUI && !pGUI->GetExit())
		pGUI->KeyEvent(key);
}

/*
=====================
HalfLife_InitFrontend
=====================
*/
void HalfLife_InitFrontend( hlpak_t* pak )
{
	delete g_pGUI;

	g_pGUI = NULL;
	g_pGUI = new CGUI;
	g_pGUI->Initialize(pak, g_szFrontendDefinition, 1);

	if (HalfLife_HasFrontendScreen())
		g_pGUI->SetScreen(g_szFrontendScreen);
}

/*
========================
HalfLife_UpdatePadNotice
========================
*/
void HalfLife_UpdatePadNotice( int mode )
{
	if ((mode == GAME_INPUT_MODE || mode == FRONTEND_PAD1_ONLY || mode == FRONTEND_PAD2_ONLY)
		&& !padReady[0] && !g_fKeyboardConnected && !g_fMouseConnected && padFrontendNotice[0] != 3)
		padFrontendNotice[0] = 2;

	if ((padReady[0] == 1 || g_fKeyboardConnected == 1 || g_fMouseConnected == 1) && padFrontendNotice[0] == 2)
		padFrontendNotice[0] = 1;
}

/*
====================
HalfLife_UpdateInput
====================
*/
void HalfLife_UpdateInput( int mode )
{
	Pad_Update(mode);
	int refresh = g_iInputFrame++ % INPUT_REFRESH_FRAMES == 0;

	USBKeyboard_Update(refresh);
	USBMouse_Update(refresh);
	USBMouse_Dispatch();
	HalfLife_UpdatePadNotice(mode);
}

/*
==================
HalfLife_LastInput
==================
*/
uint64_t HalfLife_LastInput( void )
{
	uint64_t pad = Pad_LastInput();
	uint64_t keyboard = USBKeyboard_LastInput();
	uint64_t mouse = USBMouse_LastInput();
	uint64_t latest = keyboard > mouse ? keyboard : mouse;

	return latest > pad ? latest : pad;
}

/*
==========================
HalfLife_RunFrontendFrames
==========================
*/
void HalfLife_RunFrontendFrames( void )
{
	while (!g_pGUI->GetExit())
	{
		HalfLife_UpdateInput(g_iInputModes[g_iInputModeDepth]);
		g_pGUI->DrawBegin();
		g_pGUI->Update();
		g_pGUI->DrawEnd();
	}
}

/*
========================
HalfLife_RunMenuFrontend
========================
*/
int HalfLife_RunMenuFrontend( void )
{
	hlpak_t pak;
	int hunkmark;

	do
	{
		CD_PlayMusic("FELoop", 1);
		hunkmark = Hunk_LowMark();

		HLPak_Init(&pak);
		pak.mode = HLPAK_HUNK;

#if HLGBX_FIXES
		if (!HLPak_Load(&pak, g_szFrontendPack) || HLPak_FindFile(&pak, g_szFrontendDefinition) < 0)
		{
			CD_StopMusic();
			Hunk_FreeToLowMark(hunkmark);
			Sys_Error("Could not load frontend pak %s", g_szFrontendPack);
			return 0;
		}
#else
		HLPak_Load(&pak, g_szFrontendPack);
#endif

		HalfLife_InitFrontend(&pak);
		HalfLife_PushInputGUI();
		HalfLife_SetInputGUI(g_pGUI);
		HalfLife_RunFrontendFrames();

		CD_StopMusic();
		HalfLife_PopInputGUI();
		Hunk_FreeToLowMark(hunkmark);
	} while (g_pGUI->GetRestart());

	return 1;
}

/*
==========================
HalfLife_RunPausedFrontend
==========================
*/
int HalfLife_RunPausedFrontend( void )
{
	hlpak_t pak;

	do
	{
		Pad_ResetIdleTime();
		HLPak_Init(&pak);

		pak.data = (unsigned char*)GlobalPak_Borrow();
		pak.length = globalpak.length;
		pak.mode = HLPAK_FIXED;

#if HLGBX_FIXES
		if (!HLPak_Load(&pak, g_szFrontendPack) || HLPak_FindFile(&pak, g_szFrontendDefinition) < 0)
		{
			GlobalPak_Restore();
			Sys_Error("Could not load frontend pak %s", g_szFrontendPack);
			return 0;
		}
#else
		HLPak_Load(&pak, g_szFrontendPack);
#endif

		HalfLife_InitFrontend(&pak);
		HalfLife_PushInputGUI();
		HalfLife_SetInputGUI(g_pGUI);
		HalfLife_RunFrontendFrames();
		HalfLife_PopInputGUI();

		HLPak_Close(&pak);

#if HLGBX_FIXES
		if (!GlobalPak_Restore())
		{
			Sys_Error("Could not restore the global pak");
			return 0;
		}
#else
		GlobalPak_Restore();
#endif
	} while (g_pGUI->GetRestart());

	return 1;
}

/*
====================
HalfLife_RunFrontend
====================
*/
int HalfLife_RunFrontend( void )
{
	int port, finished;

	HalfLife_PushInputMode();
	HalfLife_SetInputMode(FRONTEND_INPUT_MODE);
	Jade_SetMemoryCheck(0);
	g_pGUI = NULL;

	if (giActive == DLL_PAUSED)
		finished = HalfLife_RunPausedFrontend();
	else
		finished = HalfLife_RunMenuFrontend();

	delete g_pGUI;
	g_pGUI = NULL;

	Jade_SetMemoryCheck(1);
	Jade_CheckMemory();
	HalfLife_PopInputMode();

	for (port = 0; port < PAD_PORTS; port++)
	{
		if (padGameNotice[port] == 2)
		{
			padGameNotice[port] = 1;

			if (padFrontendNotice[port] != 3)
				padFrontendNotice[port] = 2;
		}
	}

	return finished;
}

/*
============
ErrorMessage
============
*/
void ErrorMessage( int nLevel, const char* pszErrorMessage )
{
}

/*
============
main
============
*/
int main( int argc, char** argv )
{
	keydest_t previousDestination;
	const char* executable = argc > 0 && argv && argv[0] ? argv[0] : "";

#if HLGBX_DEBUG
	if (argc > 1 && argv && argv[0])
	{
		for (int i = 1; i < argc - 1; i++)
		{
			if (!strcmp(argv[i], "+map"))
			{
				g_pszDebugMap = argv[i + 1];
				argc -= 2;

				for (; i < argc; i++)
					argv[i] = argv[i + 2];
			}
		}

		for (int i = 1; i < argc; i++)
		{
			if (strlen(g_szCommandLine) + strlen(argv[i]) + 2 > sizeof(g_szCommandLine))
				break;

			strcat(g_szCommandLine, argv[i]);
			strcat(g_szCommandLine, " ");
		}
	}
#endif

	if (!HalfLife_Init(executable))
		return 1;

	HalfLife_SetFrontend("GUIDATA\\FRONTEND.PAK", "guidef.txt", NULL);

	for (;;)
	{
		previousDestination = key_dest;
		key_dest = key_frontend;

#if HLGBX_DEBUG
		if (!g_pszDebugMap && !HalfLife_RunFrontend())
			return 1;
#else
		if (!HalfLife_RunFrontend())
			return 1;
#endif

		GamePak_Update();
		key_dest = previousDestination;

#if HLGBX_DEBUG
		if (g_pszDebugMap)
		{
			Cbuf_AddText("map ");
			Cbuf_AddText(g_pszDebugMap);
			Cbuf_AddText("\n");
			g_pszDebugMap = NULL;
		}
#endif

		HalfLife_RunGame();
	}
}

/*
====================
HalfLife_SetFrontend
====================
*/
void HalfLife_SetFrontend( const char* pack, const char* definition, const char* screen )
{
	HalfLife_SetFrontendPack(pack);
	HalfLife_SetFrontendDefinition(definition);
	HalfLife_SetFrontendScreen(screen);
}

/*
========================
HalfLife_SetFrontendPack
========================
*/
void HalfLife_SetFrontendPack( const char* pack )
{
	char* p;

	sprintf(g_szFrontendPack, "%s;1", pack);

	for (p = g_szFrontendPack; *p; p++)
	{
		if (*p >= 'a' && *p <= 'z')
			*p -= 'a' - 'A';

		if (*p == '/')
			*p = '\\';
	}
}

/*
========================
HalfLife_InitEngineFuncs
========================
*/
void HalfLife_InitEngineFuncs( void )
{
	pfnSaveGame = SaveGame;
	pfnHost_Shutdown = Host_Shutdown;
	pfnKey_Event = Key_Event;
	pfnKey_ClearStates = Key_ClearStates;
	pfnSys_FloatTime = Sys_FloatTime;
	pfnIN_ClearStates = IN_ClearStates;
	pfnIN_MouseEvent = IN_MouseEvent;
	pfnIN_ActivateMouse = IN_ActivateMouse;
	pfnIN_ShowMouse = IN_ShowMouse;
	pfnIN_DeactivateMouse = IN_DeactivateMouse;
	pfnS_UnblockSound = S_UnblockSound;
	pfnS_BlockSound = S_BlockSound;
	pfnS_ClearBuffer = S_ClearBuffer;
	pfnCon_Printf = Con_Printf;
	pfnLoadGame = LoadGame;
	pfnCon_SafePrintf = Con_SafePrintf;
	pfnGameInit = GameInit;
	pfnVID_UpdateVID = VID_UpdateVID;
	pfnGameSetState = GameSetState;
	pfnVID_UpdateWindowVars = VID_UpdateWindowVars;
	pfnGameSetBackground = GameSetBackground;
	pfnCvar_Set = Cvar_Set;
	pfnGameSetSubState = GameSetSubState;
	pfnHost_Frame = Host_Frame;
	pfnCvar_SetValue = Cvar_SetValue;
	pfnCvar_VariableValue = Cvar_VariableValue;
	pfnCvar_VariableInt = Cvar_VariableInt;
	pfnCvar_VariableString = Cvar_VariableString;
	pfnCvar_CompleteVariable = Cvar_CompleteVariable;
	pfnGetEngineState = GetEngineState;
	pfnCbuf_AddText = Cbuf_AddText;
	pfnCbuf_InsertText = Cbuf_InsertText;
	g_fInGameFrame = 0;
	pfnCmd_AddCommand = Cmd_AddCommand;
	pfnCmd_Argc = Cmd_Argc;
	pfnCmd_Argv = Cmd_Argv;
	pfnCmd_Args = Cmd_Args;
	pfnGL_Init = GL_Init;
	pfnForceReloadProfile = ForceReloadProfile;
	pfnSetStartupMode = SetStartupMode;
	pfnGetPauseState = GetPauseState;
	pfnSetPauseState = SetPauseState;
	pfnKeyboard_ReturnToGame = Keyboard_ReturnToGame;
	pfnSetMessagePumpDisableMode = SetMessagePumpDisableMode;
	pfnWriteConfiguration = WriteConfiguration;
}

unsigned char scantokey[128] =
{
//	0			1			2			3			4			5			6			7
//	8			9			A			B			C			D			E			F
	0,			27,			'1',		'2',		'3',		'4',		'5',		'6',
	'7',		'8',		'9',		'0',		'-',		'=',		K_BACKSPACE,9,			// 0
	'q',		'w',		'e',		'r',		't',		'y',		'u',		'i',
	'o',		'p',		'[',		']',		13,			K_CTRL,		'a',		's',		// 1
	'd',		'f',		'g',		'h',		'j',		'k',		'l',		';',
	'\'',		'`',		K_SHIFT,	'\\',		'z',		'x',		'c',		'v',		// 2
	'b',		'n',		'm',		',',		'.',		'/',		K_SHIFT,	'*',
	K_ALT,		' ',		0,			K_F1,		K_F2,		K_F3,		K_F4,		K_F5,		// 3
	K_F6,		K_F7,		K_F8,		K_F9,		K_F10,		K_PAUSE,	0,			K_HOME,
	K_UPARROW,	K_PGUP,		'-',		K_LEFTARROW,'5',		K_RIGHTARROW,'+',		K_END,		// 4
	K_DOWNARROW,K_PGDN,		K_INS,		K_DEL,		0,			0,			0,			K_F11,
	K_F12,		0,			0,			0,			0,			0,			0,			0,			// 5
	0,			0,			0,			0,			0,			0,			0,			0,
	0,			0,			0,			0,			0,			0,			0,			0,			// 6
	0,			0,			0,			0,			0,			0,			0,			0,
	0,			0,			0,			0,			0,			0,			0,			0			// 7
};

/*
============
MapKey
============
*/
int MapKey( int key )
{
	key = (key >> 16) & 255;
	if (key > 127)
		return 0;

	return scantokey[key];
}

/*
==================
HalfLife_ClearKeys
==================
*/
void HalfLife_ClearKeys( void )
{
	int i;

	for (i = 0; i < 256; i++)
		pfnKey_Event(i, 0);

	pfnKey_ClearStates();
	pfnIN_ClearStates();
}

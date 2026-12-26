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
#include "../engine/cl_input.h"
#include "../engine/cvar.h"
#include "../engine/host.h"
#include "../engine/keys.h"
#include "../engine/model.h"
#include "../engine/sys.h"
#include "../engine/vid.h"
#include <malloc.h>
#include <stdio.h>
#include <string.h>
#include "../Gbx/Jade/Memory.h"

#define ENGINE_HEAP_SIZE			18830848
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

int g_iInputModes[FRONTEND_INPUT_DEPTH];
int g_iInputModeDepth;
unsigned int g_iInputFrame;
CGUI* g_pInputGUIs[FRONTEND_INPUT_DEPTH];
int g_iInputGUIDepth;

char g_szEngineBaseDirectory[] = "";
char* g_pszEngineArgv[] = { g_szEngineBaseDirectory, NULL };

#if HLGBX_DEBUG
static int g_iDebugArgc = 1;
static char** g_ppDebugArgv = g_pszEngineArgv;
static const char* g_pszDebugMap;
#endif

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
==================
HalfLife_InitVideo
==================
*/
void HalfLife_InitVideo( void )
{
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
}

/*
=====================
HalfLife_GetVideoMode
=====================
*/
void HalfLife_GetVideoMode( viddef_t* mode )
{
	if (mode)
		*mode = g_LauncherVid;
}

/*
==================
HalfLife_ValidGame
==================
*/
int HalfLife_ValidGame( void )
{
	return 1;
}

/*
=====================
HalfLife_Authenticate
=====================
*/
int HalfLife_Authenticate( void )
{
	return 1;
}

void HalfLife_GetCDKey( char* key, int* length, int* dedicated );

/*
===================
HalfLife_InitEngine
===================
*/
int HalfLife_InitEngine( void )
{
	quakeparms_t parms;
	int i;

	HalfLife_InitVideo();
	vid = g_LauncherVid;
	giActive = DLL_ACTIVE;
	g_fInGameFrame = 0;

	IN_ActivateMouse();
	GL_Init();

	for (i = 0; i < 256; i++)
		Key_Event(i, 0);

	Key_ClearStates();
	IN_ClearStates();

	g_iEngineHeapSize = ENGINE_HEAP_SIZE;
	g_pEngineHeap = memalign(64, g_iEngineHeapSize);
	if (!g_pEngineHeap)
		return 0;

	Launcher_GetCDKey = HalfLife_GetCDKey;
	pfnLauncherValidGame = HalfLife_ValidGame;
	pfnLauncherAuthenticate = HalfLife_Authenticate;

	parms.basedir = g_szEngineBaseDirectory;
	parms.cachedir = NULL;
#if HLGBX_DEBUG
	parms.argc = g_iDebugArgc;
	parms.argv = g_ppDebugArgv;
#else
	parms.argc = 1;
	parms.argv = g_pszEngineArgv;
#endif
	COM_InitArgv(parms.argc, parms.argv);
	parms.argc = com_argc;
	parms.argv = com_argv;

	parms.membase = g_pEngineHeap;
	parms.memsize = g_iEngineHeapSize;

	Sys_Printf("Host_Init\n");

	if (!Host_Init(&parms) || !Sys_InitializeGameDLL())
		return 0;

	ExecuteProfileSettings("Player");
	IN_ActivateMouse();
	return 1;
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

	Sys_InitFloatTime();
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
	Mod_Init();

	if (!GlobalPak_Load() || !HalfLife_InitEngine())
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

		if (!HLPak_Load(&pak, g_szFrontendPack) || HLPak_FindFile(&pak, g_szFrontendDefinition) < 0)
		{
			CD_StopMusic();
			Hunk_FreeToLowMark(hunkmark);
			Sys_Error("Could not load frontend pak %s", g_szFrontendPack);
			return 0;
		}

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

		if (!HLPak_Load(&pak, g_szFrontendPack) || HLPak_FindFile(&pak, g_szFrontendDefinition) < 0)
		{
			GlobalPak_Restore();
			Sys_Error("Could not load frontend pak %s", g_szFrontendPack);
			return 0;
		}

		HalfLife_InitFrontend(&pak);
		HalfLife_PushInputGUI();
		HalfLife_SetInputGUI(g_pGUI);
		HalfLife_RunFrontendFrames();
		HalfLife_PopInputGUI();

		HLPak_Close(&pak);

		if (!GlobalPak_Restore())
		{
			Sys_Error("Could not restore the global pak");
			return 0;
		}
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
==================
HalfLife_GameFrame
==================
*/
int HalfLife_GameFrame( float* previousTime, int* stateInfo )
{
	float time, elapsed;
	int state;

	HalfLife_UpdateInput(g_iInputModes[g_iInputModeDepth]);
	PauseMenu_CheckInput();
	g_fInGameFrame = 1;
	time = Sys_FloatTime();
	elapsed = time - *previousTime;
	*previousTime = time;
	state = Host_Frame(elapsed, DLL_ACTIVE, stateInfo);
	g_fInGameFrame = 0;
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
	giActive = DLL_ACTIVE;
	previousTime = Sys_FloatTime();
	CD_ResumeMusic();

	do
	{
		state = HalfLife_GameFrame(&previousTime, &stateInfo);
	} while (state != DLL_PAUSED && state != DLL_CLOSE);

	Cvar_SetValue("pause_sound", 0);
	Pad_ClearActuators();

	if (state == DLL_PAUSED)
		CD_PauseMusic();
	else
		CD_StopMusic();

	HalfLife_PopInputMode();
}

/*
=================
HalfLife_GetCDKey
=================
*/
void HalfLife_GetCDKey( char* key, int* length, int* dedicated )
{
	*dedicated = 0;
	*length = 13;
	memcpy(key, "2712128302580", 13);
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

		g_iDebugArgc = argc;
		g_ppDebugArgv = argv;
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

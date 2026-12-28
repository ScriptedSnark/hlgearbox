#include "PauseMenu.h"
#include "HLPak.h"
#include "Pad.h"
#include "../Launcher/HalfLife.h"
#include "../Launcher/GUIRuntime.h"
#include "../engine/client.h"
#include "../engine/cmd.h"
#include "../engine/cvar.h"
#include "../engine/host.h"
#include "../engine/gl_tex.h"
#include "../engine/render.h"
#include "../engine/server.h"
#include "../engine/sys.h"
#include <GL/gl.h>
#include <stdio.h>
#include <string.h>
#include "Jade/Memory.h"

extern int g_iGUIViewportX, g_iGUIViewportY;
extern int g_iGUIViewportWidth, g_iGUIViewportHeight;

cvar_t WhichPlayerPaused = { "WhichPlayerPaused", "0", 0, 0, NULL };
char g_szPauseMenuPack[56];
char g_szPauseMenuDefinition[56];
char g_szPauseMenuScreen[56];
int g_fPauseMenuFirstUse = 1;
CGUI* g_pPauseMenu;
hlpak_t g_PauseMenuPak;

/*
=================
PauseMenu_SetPack
=================
*/
void PauseMenu_SetPack( const char* pack )
{
	strcpy(g_szPauseMenuPack, pack);
}

/*
=======================
PauseMenu_SetDefinition
=======================
*/
void PauseMenu_SetDefinition( const char* definition )
{
	strcpy(g_szPauseMenuDefinition, definition);
}

/*
===================
PauseMenu_SetScreen
===================
*/
void PauseMenu_SetScreen( const char* screen )
{
	strcpy(g_szPauseMenuScreen, screen ? screen : "");
}

/*
=============
PauseMenu_Set
=============
*/
void PauseMenu_Set( const char* pack, const char* definition, const char* screen )
{
	PauseMenu_SetPack(pack);
	PauseMenu_SetDefinition(definition);
	PauseMenu_SetScreen(screen);
}

/*
==============
PauseMenu_Init
==============
*/
void PauseMenu_Init( void )
{
	int port;

	for (port = 0; port < PAD_PORTS; port++)
	{
		padGameNotice[port] = 1;
		padFrontendNotice[port] = 1;
	}
}

/*
======================
PauseMenu_ResetNotices
======================
*/
void PauseMenu_ResetNotices( void )
{
	int port;

	for (port = 0; port < PAD_PORTS; port++)
	{
		if (padFrontendNotice[port] == 3)
			padFrontendNotice[port] = 2;
	}
}

/*
==============
PauseMenu_Open
==============
*/
void PauseMenu_Open( int localClient )
{
	void* pData;
	int length;

	if (g_fPauseMenuFirstUse)
	{
		g_fPauseMenuFirstUse = 0;
		Cvar_RegisterVariable(&WhichPlayerPaused);
	}

	HalfLife_PushInputMode();

	if (g_pPauseMenu)
		return;

	if (localClient == 0)
	{
		HalfLife_SetInputMode(FRONTEND_PAD1_ONLY);
		Cvar_Set("WhichPlayerPaused", "1");
	}
	else if (localClient == 1)
	{
		HalfLife_SetInputMode(FRONTEND_PAD2_ONLY);
		Cvar_Set("WhichPlayerPaused", "2");
	}

	HLPak_Init(&g_PauseMenuPak);

#if HLGBX_FIXES
	if (!GamePak_FindFile(g_szPauseMenuPack, &pData, &length) || !HLPak_Attach(&g_PauseMenuPak, pData, length))
	{
		HalfLife_PopInputMode();
		Cvar_Set("WhichPlayerPaused", "0");
		Sys_Error("Could not load pause menu pak %s", g_szPauseMenuPack);
		return;
	}
#else
	GamePak_FindFile(g_szPauseMenuPack, &pData, &length);
	HLPak_Attach(&g_PauseMenuPak, pData, length);
#endif

	Jade_SetMemoryCheck(0);
	g_pPauseMenu = new CGUI;
	g_pPauseMenu->Initialize(&g_PauseMenuPak, g_szPauseMenuDefinition, 0);

	if (g_szPauseMenuScreen[0])
		g_pPauseMenu->SetScreen(g_szPauseMenuScreen);

	Jade_SetMemoryCheck(1);
	Jade_CheckMemory();
	HalfLife_PushInputGUI();
	HalfLife_SetInputGUI(g_pPauseMenu);
}

/*
===============
PauseMenu_Close
===============
*/
void PauseMenu_Close( void )
{
	if (g_pPauseMenu)
	{
		HalfLife_PopInputGUI();
		HalfLife_PopInputMode();
		Jade_SetMemoryCheck(0);
		delete g_pPauseMenu;
		g_pPauseMenu = NULL;
		Jade_SetMemoryCheck(1);
		Jade_CheckMemory();
	}

	Cvar_Set("WhichPlayerPaused", "0");
}

/*
==============
PauseMenu_Draw
==============
*/
void PauseMenu_Draw( void )
{
	if (!g_pPauseMenu)
		return;

	glViewport(0, 0, glwidth, glheight);
	glMatrixMode(GL_PROJECTION);
	glPushMatrix();
	glLoadIdentity();
	glOrtho(g_iGUIViewportX, g_iGUIViewportX + g_iGUIViewportWidth,
		g_iGUIViewportY + g_iGUIViewportHeight, g_iGUIViewportY, -99999, 99999);
	glMatrixMode(GL_MODELVIEW);
	glPushMatrix();
	glLoadIdentity();

	glDisable(GL_ALPHA_TEST);
	glDisable(GL_DEPTH_TEST);
	glDisable(GL_TEXTURE_2D);
	glEnable(GL_BLEND);
	GL_Bind(0);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glColor4f(0, 0, 0, 0.5);
	glBegin(GL_POLYGON);
	glVertex2f(0, 0);
	glVertex2f(g_iGUIViewportWidth, 0);
	glVertex2f(g_iGUIViewportWidth, g_iGUIViewportHeight);
	glVertex2f(0, g_iGUIViewportHeight);
	glEnd();
	glDisable(GL_BLEND);
	glEnable(GL_TEXTURE_2D);
	glEnable(GL_DEPTH_TEST);
	glEnable(GL_ALPHA_TEST);

	glMatrixMode(GL_PROJECTION);
	glPopMatrix();
	glMatrixMode(GL_MODELVIEW);
	glPopMatrix();
	g_pPauseMenu->Update();
}

/*
====================
PauseMenu_CheckInput
====================
*/
void PauseMenu_CheckInput( void )
{
	char command[32];
	int localClient;

	if (sv.paused || sv_canpause != 1)
		return;

	for (localClient = 0; localClient < host_numclients && localClient < PAD_PORTS; localClient++)
	{
		if (padFrontendNotice[localClient] == 2 && cls[localClient].state >= ca_connected && cls[localClient].state <= ca_active)
		{
			sprintf(command, "pause %d\n", localClient);
			Cbuf_AddText(command);
			padFrontendNotice[localClient] = 3;
			break;
		}
	}
}

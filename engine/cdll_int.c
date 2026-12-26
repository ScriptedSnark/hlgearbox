//
//  cdll_int.c
//
// 4-23-98
// JOHN:  implementation of interface between client-side DLL and game engine.
//  The cdll shouldn't have to know anything about networking or file formats.
//

#include "../Gbx/HLPak.h"
#include "../Gbx/Pad.h"

typedef float vec3_t[3];
typedef unsigned char byte;
#include "const.h"
#include "wrect.h"
#include "cdll_int.h"
#include "cl_draw.h"
#include "cl_input.h"
#include "client.h"
#include "cmd.h"
#include "common.h"
#include "console.h"
#include "cvar.h"
#include "gl_draw.h"
#include "hud_handlers.h"
#include "mathlib.h"
#include "shake.h"
#include "sys.h"
#include "tmessage.h"

#include <stdlib.h>
#include <string.h>
#include "../Gbx/Jade/Memory.h"

client_sprite_t* SPR_GetList( char* psz, int* piCount );

// Global table of exported engine functions to client dll
cl_enginefunc_t cl_engfuncs =
{
	SPR_Load,
	SPR_Frames,
	SPR_Height,
	SPR_Width,
	SPR_Set,
	SPR_Draw,
	SPR_DrawHoles,
	SPR_DrawAdditive,
	SPR_EnableScissor,
	SPR_DisableScissor,
	SPR_GetList,
	Draw_FillRGBA,
	GetScreenInfo,
	SetCrosshair,
	hudRegisterVariable,
	hudGetCvarFloat,
	hudGetCvarString,
	hudAddCommand,
	hudHookUserMsg,
	hudServerCmd,
	hudClientCmd,
	Cmd_Argv,
	Cmd_Argc,
	hudGetPlayerInfo,
	hudPlaySoundByName,
	hudPlaySoundByNameSecondary,
	hudPlaySoundByIndex,
	AngleVectors,
	TextMessageGet,
	TextMessageDrawCharacter,
	Draw_String,
	hudDrawConsoleStringLen,
	hudConsolePrint,
	hudCenterPrint
};

// Pointers to the exported client functions themselves
typedef struct
{
	int  (*pInitFunc)(struct cl_enginefuncs_s* pEnginefuncs, int iVersion);
	int  (*pHudInitFunc)(int localClient);
	int  (*pHudVidInitFunc)(int localClient);
	int  (*pHudRedrawFunc)(float time, int intermission, int localClient, int drawMask);
	int  (*pHudUpdateClientDataFunc)(client_data_t* cdat, float time, int localClient);
	int  (*pHudResetFunc)(int localClient);
} cldll_func_t;

cldll_func_t cl_funcs;

float scr_fov_value[MAX_LOCAL_CLIENTS] = { 90, 90 };	// 10 - 170
float view_idlescale;
float mouse_sensitivity;

/*
==============
ClientDLL_Init
==============
*/
void ClientDLL_Init( void )
{
	int		i;

	cl_funcs.pInitFunc = Initialize;
	cl_funcs.pHudVidInitFunc = HUD_VidInit;
	cl_funcs.pHudInitFunc = HUD_Init;
	cl_funcs.pHudRedrawFunc = HUD_Redraw;
	cl_funcs.pHudUpdateClientDataFunc = HUD_UpdateClientData;
	cl_funcs.pHudResetFunc = HUD_Reset;

	for (i = 0; i < MAX_LOCAL_CLIENTS; i++)
		HookServerMsg("ScreenShake", V_ScreenShake, i);

	for (i = 0; i < MAX_LOCAL_CLIENTS; i++)
		HookServerMsg("ScreenFade", V_ScreenFade, i);

	for (i = 0; i < MAX_LOCAL_CLIENTS; i++)
		HookServerMsg("SetActuator", MsgFunc_SetActuator, i);

	cl_funcs.pInitFunc(&cl_engfuncs, CLDLL_INTERFACE_VERSION);
}

/*
==============
ClientDLL_Shutdown
==============
*/
void ClientDLL_Shutdown( void )
{
	int		i;

	SPR_Shutdown();

	memset(&cl_funcs, 0, sizeof(cl_funcs));

	Cvar_RemoveHudCvars();
	Cmd_RemoveHudCmds();

	for (i = 0; i < MAX_LOCAL_CLIENTS; i++)
		CL_ClearUserMessages(i);
}

/*
==============
ClientDLL_HudVidInit

Called when the game initializes and whenever the vid_mode is changed
 so the HUD can reinitialize itself.
==============
*/
void ClientDLL_HudVidInit( int localClient )
{
	if (!cl_funcs.pHudVidInitFunc)
		Sys_Error("engine/cdll_int.c, line %d: could not link client DLL for HUD Vid initialization", 262);

	SPR_Init(localClient);

	cl_funcs.pHudVidInitFunc(localClient);
}

/*
==============
ClientDLL_HudInit

Called to initialize the client library
This occurs after the engine has loaded the client and has initialized all other systems
==============
*/
void ClientDLL_HudInit( int localClient )
{
	if (!cl_funcs.pHudInitFunc)
		Sys_Error("engine/cdll_int.c, line %d: could not link client DLL for HUD initialization", 279);

	cl_funcs.pHudInitFunc(localClient);
}

/*
==============
ClientDLL_HudRedraw

Called to redraw the HUD
==============
*/
void ClientDLL_HudRedraw( int intermission, int localClient, int drawMask )
{
	cl_funcs.pHudRedrawFunc(cl[localClient].time, intermission, localClient, drawMask);
}

/*
==============
ClientDLL_UpdateClientData

Called every frame while running a map
==============
*/
void ClientDLL_UpdateClientData( int localClient )
{
	client_state_t* pcl;
	client_data_t cdat;
	cl_entity_t* ent;
	int bits;

	if (localClient < 0 || localClient >= MAX_LOCAL_CLIENTS || !cl_funcs.pHudUpdateClientDataFunc)
		return;

	pcl = &cl[localClient];

	if (!cl_entities[localClient] || pcl->viewentity < 0 || pcl->viewentity >= pcl->num_entities)
		return;

	if (!pcl->spectator)
	{
		memset(&cdat, 0, sizeof(cdat));

		cdat.viewheight = pcl->viewheight;
		cdat.maxspeed = pcl->maxspeed;

		VectorCopy(pcl->viewangles, cdat.viewangles);
		VectorCopy(pcl->punchangle, cdat.punchangle);

		ent = &((cl_entity_t*)cl_entities[localClient])[pcl->viewentity];
		VectorCopy(ent->origin, cdat.origin);

		cdat.iKeyBits = CL_ButtonBits(0, localClient);
		bits = cdat.iKeyBits;

		cdat.fov = scr_fov_value[localClient];
		cdat.iWeaponBits = pcl->weapons;

		cdat.view_idlescale = view_idlescale;
		cdat.mouse_sensitivity = sensitivity[localClient].value;

		if (cl_funcs.pHudUpdateClientDataFunc(&cdat, pcl->time, localClient))
		{
			pcl->viewheight = cdat.viewheight;
			pcl->maxspeed = cdat.maxspeed;

			VectorCopy(cdat.viewangles, pcl->viewangles);
			VectorCopy(cdat.punchangle, pcl->punchangle);

			scr_fov_value[localClient] = cdat.fov;

			mouse_sensitivity = cdat.mouse_sensitivity;
			view_idlescale = cdat.view_idlescale;

			if (bits != cdat.iKeyBits && cdat.iKeyBits - bits != -1)
				Con_DPrintf("HUD changed ikeybits, xor %i diff %i\n", cdat.iKeyBits ^ bits, cdat.iKeyBits - bits);

			CL_ResetButtonBits(cdat.iKeyBits, localClient);
		}
	}
}

/*
==============
ClientDLL_DemoUpdateClientData

Updates client data for demo
==============
*/
void ClientDLL_DemoUpdateClientData( client_data_t* cdat, int localClient )
{
	client_state_t* pcl;

	if (cl_funcs.pHudUpdateClientDataFunc(cdat, cl[localClient].time, localClient))
	{
		pcl = &cl[localClient];

		pcl->viewheight = cdat->viewheight;
		pcl->maxspeed = cdat->maxspeed;

		VectorCopy(cdat->viewangles, pcl->viewangles);
		VectorCopy(cdat->punchangle, pcl->punchangle);

		scr_fov_value[localClient] = cdat->fov;

		CL_ResetButtonBits(cdat->iKeyBits, localClient);
	}
}

/*
==============
ClientDLL_HudReset

==============
*/
void ClientDLL_HudReset( int localClient )
{
	cl_funcs.pHudResetFunc(localClient);
}

/*
=================
SPR_GetList

Loads a sprite list. This is a text file defining a list of HUD elements
Free the returned list with COM_FreeFile
=================
*/
client_sprite_t* SPR_GetList( char* psz, int* piCount )
{
	void* pfile;
	int		length;
	int		iCount, i;
	client_sprite_t* ps, * pret;

	if (!GlobalPak_FindFile(psz, &pfile, &length))
		pfile = COM_LoadTempFile(psz, NULL);

	pfile = COM_Parse(pfile);
	iCount = atoi(com_token);
	if (!iCount)
		return NULL;

	pret = (client_sprite_t*)calloc(iCount, sizeof(client_sprite_t));
	if (pret)
	{
		ps = pret;

		for (i = 0; i < iCount; i++, ps++)
		{
			pfile = COM_Parse(pfile);
			strcpy(ps->szName, com_token);

			pfile = COM_Parse(pfile);
			ps->iRes = atoi(com_token);

			pfile = COM_Parse(pfile);
			strcpy(ps->szSprite, com_token);

			pfile = COM_Parse(pfile);
			ps->rc.left = atoi(com_token);
			pfile = COM_Parse(pfile);
			ps->rc.top = atoi(com_token);
			pfile = COM_Parse(pfile);
			ps->rc.right = ps->rc.left + atoi(com_token);
			pfile = COM_Parse(pfile);
			ps->rc.bottom = ps->rc.top + atoi(com_token);
		}

		if (piCount)
			*piCount = iCount;
	}

	return pret;
}

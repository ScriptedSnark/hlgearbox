//
// cdll_exp.c
//
// 4-23-98  JOHN
//  this file implements the functions exported the the client-side (HUD-drawing) DLL
//

typedef float vec3_t[3];
typedef unsigned char byte;
#include "const.h"
#include "wrect.h"
#include "cdll_int.h"
#include "client.h"
#include "cmd.h"
#include "console.h"
#include "cvar.h"
#include "gl_draw.h"
#include "hud_handlers.h"
#include "render.h"
#include "screen.h"
#include "sound.h"
#include "vid.h"
#include "zone.h"

#include <string.h>

#define CHAN_HUDSECONDARY	7

/*
=============
GetScreenInfo
=============
*/
int GetScreenInfo( SCREENINFO* pscrinfo )
{
	if (!pscrinfo)
		return 0;

	if (pscrinfo->iSize != sizeof(SCREENINFO))
		return 0;

	pscrinfo->iWidth = vid.width;
	pscrinfo->iHeight = vid.height;
	pscrinfo->iFlags = SCRINFO_SCREENFLASH;
	pscrinfo->iCharHeight = Draw_MessageFontInfo(pscrinfo->charWidths);
	return sizeof(SCREENINFO);
}

/*
===================
hudRegisterVariable
===================
*/
int hudRegisterVariable( char* szName, char* szValue, int flags )
{
	cvar_t* cv;

	cv = (cvar_t*)Z_Malloc(sizeof(cvar_t));
	cv->name = szName;
	cv->string = szValue;
	cv->flags = flags | FCVAR_CLIENTDLL;

	Cvar_RegisterVariable(cv);

	return 1;
}

/*
===============
hudGetCvarFloat
===============
*/
float hudGetCvarFloat( char* szName )
{
	cvar_t* cv;

	cv = Cvar_FindVar(szName);
	if (!cv)
		return 0.0f;

	return cv->value;
}

/*
================
hudGetCvarString
================
*/
char* hudGetCvarString( char* szName )
{
	cvar_t* cv;

	cv = Cvar_FindVar(szName);
	if (!cv)
		return NULL;

	return cv->string;
}

/*
=============
hudAddCommand
=============
*/
int hudAddCommand( char* cmd_name, void (*function)(void) )
{
	Cmd_AddHUDCommand(cmd_name, function);
	return 1;
}

/*
============
hudServerCmd
============
*/
int hudServerCmd( const char* pszCmdString, int localClient )
{
	char buf[256];
	// just like the client typed "cmd xxxxx" at the console

	if (localClient == 1)
		strcpy(buf, "cmd2 ");
	else
		strcpy(buf, "cmd ");
	strncat(buf, pszCmdString, 250);

	Cmd_TokenizeString(buf);
	if (localClient == 0)
		Cmd_ForwardToServer();
	else if (localClient == 1)
		Cmd_ForwardToServer2();

	return 1;
}

/*
============
hudClientCmd
============
*/
int hudClientCmd( const char* pszCmdString )
{
	if (!pszCmdString)
		return 0;

	Cbuf_AddText(pszCmdString);
	Cbuf_AddText("\n");
	return 1;
}

/*
==============
hudHookUserMsg
==============
*/
int hudHookUserMsg( const char* szMsgName, pfnUserMsgHook pfn, int localClient )
{
	return HookServerMsg(szMsgName, pfn, localClient) != NULL;
}

/*
================
hudGetPlayerInfo

player info handler
================
*/
void hudGetPlayerInfo( int ent_num, hud_player_info_t* pinfo, int localClient )
{
	client_state_t* pcl = &cl[localClient];

	ent_num -= 1; // player list if offset by 1 from ents

	if (ent_num >= pcl->maxclients ||
		 ent_num < 0 ||
		 !pcl->players[ent_num].name[0])
	{
		pinfo->name = NULL;
		return;
	}

	pinfo->name = pcl->players[ent_num].name;
	pinfo->ping = pcl->players[ent_num].ping;
	pinfo->thisplayer = ent_num == pcl->playernum;
	pinfo->spectator = pcl->players[ent_num].spectator;
	pinfo->packetloss = pcl->players[ent_num].packet_loss;

	if (pinfo->thisplayer)
		pinfo->localClient = localClient;

	pinfo->model = pcl->players[ent_num].model;
	pinfo->topcolor = pcl->players[ent_num].topcolor;
	pinfo->bottomcolor = pcl->players[ent_num].bottomcolor;
}

/*
==================
hudPlaySoundByName

Plays a sound by name
==================
*/
void hudPlaySoundByName( const char* szSound, float volume, int localClient )
{
	sfx_t* sfx;

	if (volume < 0)
		volume = 0;
	else if (volume > 1)
		volume = 1;

	sfx = S_PrecacheSound(szSound);
	if (!sfx)
	{
		Con_DPrintf("invalid sound %s\n", szSound);
		return;
	}

	S_StartDynamicSound(cl[localClient].viewentity, CHAN_ITEM, sfx, r_origin, volume, 1.0f, 0, PITCH_NORM, localClient);
}

/*
========================
hudPlaySoundByNameSecondary
========================
*/
void hudPlaySoundByNameSecondary( const char* szSound, float volume, int localClient )
{
	sfx_t* sfx;

	if (volume < 0)
		volume = 0;
	else if (volume > 1)
		volume = 1;

	sfx = S_PrecacheSound(szSound);
	if (!sfx)
	{
		Con_DPrintf("invalid sound %s\n", szSound);
		return;
	}

	S_StartDynamicSound(cl[localClient].viewentity, CHAN_HUDSECONDARY, sfx, r_origin, volume, 1.0f, 0, PITCH_NORM, localClient);
}

/*
===================
hudPlaySoundByIndex

Plays a sound by index
===================
*/
void hudPlaySoundByIndex( int iSound, float volume, int localClient )
{
	if (volume < 0)
		volume = 0;
	else if (volume > 1)
		volume = 1;

	if (iSound < 0 || iSound >= MAX_SOUNDS)
	{
		Con_DPrintf("invalid sound %i\n", iSound);
		return;
	}

	S_StartDynamicSound(cl[localClient].viewentity, CHAN_ITEM, cl[localClient].sound_precache[iSound], r_origin, volume, 1.0f, 0, PITCH_NORM, localClient);
}

/*
=======================
hudDrawConsoleStringLen

Gets the length in pixels of a string if it were drawn onscreen
=======================
*/
void hudDrawConsoleStringLen( const char* string, int* length, int* height )
{
	*length = Font_GetStringWidth(con_font, string);
	*height = con_font->rowHeight;
}

/*
===============
hudConsolePrint
===============
*/
void hudConsolePrint( const char* string )
{
	Con_Print(string);
}

/*
==============
hudCenterPrint
==============
*/
void hudCenterPrint( const char* string, int localClient )
{
	SCR_CenterPrint(string, localClient);
}

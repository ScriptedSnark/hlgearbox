// sys_dll.c -- Win32 system interface code

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

typedef float vec3_t[3];
#include "const.h"
#include "Progs.h"
#include "eiface.h"

#include "client.h"
#include "cmd.h"
#include "console.h"
#include "crc.h"
#include "cvar.h"
#include "decal.h"
#include "host.h"
#include "mathlib.h"
#include "pmove.h"
#include "pr_cmds.h"
#include "pr_edict.h"
#include "r_studio.h"
#include "server.h"
#include "sv_log.h"
#include "sv_move.h"
#include "sys.h"

void AlertMessage( ALERT_TYPE atype, char* szFmt, ... );

extern cvar_t developer;

int g_bIsGameDllInitialized;


/*
========================
CRC32_ProcessBufferForDll
========================
*/
void CRC32_ProcessBufferForDll( CRC32_t* crc, void* buffer, int length )
{
	CRC32_ProcessBuffer(crc, buffer, length);
}

/*
=============
PF_RandomLong
=============
*/
long PF_RandomLong( long low, long high )
{
	return RandomLong(low, high);
}

/*
================
PF_LoadFileForMe
================
*/
byte* PF_LoadFileForMe( char* filename, int* length )
{
	return COM_LoadFileForMe(filename, length);
}

/*
================
FunctionFromName

Gets the index of an exported function
================
*/
unsigned long FunctionFromName( const char* pName )
{
	Con_Printf("Can't find proc: %s\n", pName);
	return 0;
}

/*
===============
NameForFunction

Gets the name of an exported function
===============
*/
const char* NameForFunction( unsigned long function )
{
	Con_Printf("Can't find address: %08lx\n", function);
	return NULL;
}

enginefuncs_t g_engfuncsExportedToDlls =
{
	PF_precache_model_I,
	PF_precache_sound_I,
	PF_setmodel_I,
	SV_ModelIndex,
	ModelFrames,
	PF_setsize_I,
	PF_changelevel_I,
	PF_changemap_I,
	PF_setspawnparms_I,
	SaveSpawnParms,
	PF_vectoyaw_I,
	PF_vectoangles_I,
	SV_MoveToOrigin_I,
	PF_changeyaw_I,
	PF_changepitch_I,
	FindEntityByString,
	GetEntityIllum,
	FindEntityInSphere,
	PF_checkclient_I,
	PVSFindEntities,
	PF_makevectors_I,
	AngleVectors,
	ED_Alloc,
	ED_Free,
	CreateNamedEntity,
	PF_makestatic_I,
	PF_checkbottom_I,
	PF_droptofloor_I,
	PF_walkmove_I,
	PF_setorigin_I,
	PF_sound_I,
	PF_ambientsound_I,
	PF_traceline_DLL,
	PF_tracelineEx_DLL,
	PF_TraceToss_DLL,
	TraceMonsterHull,
	TraceHull,
	TraceModel,
	TraceTexture,
	TraceSphere,
	PF_aim_I,
	PF_localcmd_I,
	PF_localexec_I,
	PF_stuffcmd_I,
	PF_particle_I,
	PF_lightstyle_I,
	Draw_DecalIndexFromName,
	PF_pointcontents_I,
	PF_MessageBegin_I,
	PF_MessageEnd_I,
	PF_WriteByte_I,
	PF_WriteChar_I,
	PF_WriteShort_I,
	PF_WriteLong_I,
	PF_WriteAngle_I,
	PF_WriteCoord_I,
	PF_WriteString_I,
	PF_WriteEntity_I,
	CVarRegister,
	CVarGetFloat,
	CVarGetString,
	CVarSetFloat,
	CVarSetString,
	AlertMessage,
	EngineFprintf,
	PvAllocEntPrivateData,
	PvEntPrivateData,
	FreeEntPrivateData,
	SzFromIndex,
	AllocEngineString,
	GetVarsOfEnt,
	PEntityOfEntOffset,
	EntOffsetOfPEntity,
	IndexOfEdict,
	PEntityOfEntIndex,
	FindEntityByVars,
	GetModelPtr,
	PF_RegUserMsg,
	AnimationAutomove,
	GetBonePosition,
	FunctionFromName,
	NameForFunction,
	ClientPrintf,
	ServerPrint,
	Cmd_Args,
	Cmd_Argv,
	Cmd_Argc,
	GetAttachment,
	CRC32_Init,
	CRC32_ProcessBufferForDll,
	CRC32_ProcessByte,
	CRC32_Final,
	PF_RandomLong,
	RandomFloat,
	PF_setview_I,
	Sys_FloatTime,
	PF_crosshairangle_I,
	PF_LoadFileForMe,
	COM_FreeFile,
	Host_EndSection,
	COM_CompareFileTime,
	COM_GetGameDir,
	Cvar_RegisterVariable,
	PF_FadeVolume,
	PF_SetClientMaxspeed,
	PF_CreateFakeClient_I,
	PF_RunPlayerMove_I,
	PF_NumberOfEntities_I,
	PF_GetInfoKeyBuffer_I,
	PF_InfoKeyValue_I,
	PF_SetKeyValue_I,
	PF_SetClientKeyValue_I,
	PF_IsMapValid_I,
	PF_StaticDecal,
	PF_precache_generic_I,
	PF_GetPlayerUserId,
	PF_BuildSoundMsg_I,
	PF_IsDedicatedServer,
	Cvar_FindVar,
	PF_GetPlayerWONId,
	PF_SetLocalClientTarget,
};

/*
==============
LoadEntityDLLs
==============
*/
int LoadEntityDLLs( void )
{
	const char* description;

	GiveFnptrsToDll(&g_engfuncsExportedToDlls, &gGlobalVariables);
	if (!GetEntityAPI(&gEntityInterface, INTERFACE_VERSION))
	{
		Sys_Error("Invalid DLL version!");
		return 0;
	}

	Con_Printf("----------------------\n");
	description = gEntityInterface.pfnGetGameDescription();
	Con_Printf("Dlls loaded for game:\n%s\n", description);
	Con_Printf(" -- unmodified game.\n");
	Con_Printf("----------------------\n");
	return 1;
}

/*
============
AlertMessage

Outputs a message to the server console
If aType is at_logged and this is a multiplayer game, logs the message to the log file
============
*/
void AlertMessage( ALERT_TYPE atype, char* szFmt, ... )
{
	va_list		argptr;
	static char szOut[1024];

	va_start(argptr, szFmt);

	if (atype == at_logged && svs.maxclients > 1)
	{
		vsnprintf(szOut, sizeof(szOut), szFmt, argptr);
		Log_Printf("%s", szOut);
	}
	else if (developer.value && (atype != at_aiconsole || developer.value >= 2))
	{
		switch (atype)
		{
		case at_notice:
			strcpy(szOut, "NOTE:  ");
			break;
		case at_console:
		case at_aiconsole:
			szOut[0] = 0;
			break;
		case at_warning:
			strcpy(szOut, "WARNING:  ");
			break;
		case at_error:
			strcpy(szOut, "ERROR:  ");
			break;
		default:
			break;
		}

		vsnprintf(&szOut[strlen(szOut)], sizeof(szOut) - strlen(szOut), szFmt, argptr);
		Con_Printf("%s", szOut);
	}

	va_end(argptr);
}

/*
=====================
Sys_InitializeGameDLL
=====================
*/
int Sys_InitializeGameDLL( void )
{
	Cbuf_Execute();
	if (g_bIsGameDllInitialized)
	{
		Con_DPrintf("Sys_InitializeGameDLL called twice, skipping second call\n");
		return 1;
	}

	g_bIsGameDllInitialized = 1;
	if (!LoadEntityDLLs())
	{
		g_bIsGameDllInitialized = 0;
		return 0;
	}
	gEntityInterface.pfnGameInit();
	Cbuf_Execute();
	return 1;
}

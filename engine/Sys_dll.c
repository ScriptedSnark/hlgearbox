// sys_dll.c -- Win32 system interface code

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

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
#include "pr_dlls.h"
#include "pr_edict.h"
#include "r_studio.h"
#include "server.h"
#include "sv_log.h"
#include "sv_move.h"
#include "sys.h"
#include "../Gbx/Kernel.h"

void AlertMessage( ALERT_TYPE atype, char* szFmt, ... );

extern cvar_t developer;

int g_bIsGameDllInitialized;

extensiondll_t g_rgextdll[MAX_EXT_DLLS];
int g_iextdllMac;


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
GetDispatch

Gets a dllexported function from the first DLL that exports it
Returns functions to dispatch events to entities
================
*/
void* GetDispatch( char* pname )
{
	return NULL;
}

/*
================
FindAddressInTable
================
*/
char* FindAddressInTable( extensiondll_t* pDll, unsigned int function )
{
	int	i;

	for (i = 0; i < pDll->functionCount; i++)
	{
		if (pDll->functionTable[i].pFunction == function)
			return pDll->functionTable[i].pFunctionName;
	}

	return NULL;
}

/*
================
FindNameInTable
================
*/
unsigned int FindNameInTable( extensiondll_t* pDll, const char* pName )
{
	int	i;

	for (i = 0; i < pDll->functionCount; i++)
	{
		if (!strcmp(pName, pDll->functionTable[i].pFunctionName))
			return pDll->functionTable[i].pFunction;
	}

	return 0;
}

/*
================
FunctionFromName

Gets the index of an exported function
================
*/
unsigned long FunctionFromName( const char* pName )
{
	int	i;
	unsigned int function;

	for (i = 0; i < g_iextdllMac; i++)
	{
		function = FindNameInTable(&g_rgextdll[i], pName);
		if (function)
			return function;
	}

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
	int i;
	char* pName;

	for (i = 0; i < g_iextdllMac; i++)
	{
		pName = FindAddressInTable(&g_rgextdll[i], function);
		if (pName)
			return pName;
	}

	Con_Printf("Can't find address: %08lx\n", function);
	return NULL;
}

/*
===============
GetIOFunction

Gets a dllexported function from the first DLL that exports it
===============
*/
void* GetIOFunction( char* pName )
{
	return GetDispatch(pName);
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
	PF_DecalIndex,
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
DLL_SetModKey
==============
*/
void DLL_SetModKey( modinfo_t* pinfo, char* pkey, char* pvalue )
{
	if (!strcasecmp(pkey, "url_info"))
	{
		pinfo->bIsMod = TRUE;
		strcpy(pinfo->szInfo, pvalue);
	}
	else if (!strcasecmp(pkey, "url_dl"))
	{
		pinfo->bIsMod = TRUE;
		strcpy(pinfo->szDL, pvalue);
	}
	else if (!strcasecmp(pkey, "version"))
	{
		pinfo->bIsMod = TRUE;
		pinfo->version = atoi(pvalue);
	}
	else if (!strcasecmp(pkey, "size"))
	{
		pinfo->bIsMod = TRUE;
		pinfo->size = atoi(pvalue);
	}
	else if (!strcasecmp(pkey, "svonly"))
	{
		pinfo->bIsMod = TRUE;
		pinfo->svonly = atoi(pvalue) ? TRUE : FALSE;
	}
	else if (!strcasecmp(pkey, "cldll"))
	{
		pinfo->bIsMod = TRUE;
		pinfo->cldll = atoi(pvalue) ? TRUE : FALSE;
	}
	else if (!strcasecmp(pkey, "hlversion"))
	{
		strcpy(pinfo->szHLVersion, pvalue);
	}

	Con_Printf("DLL:  %s - %s\n", pkey, pvalue);
}

/*
==============
LoadEntityDLLs
==============
*/
int LoadEntityDLLs( const char* szBaseDir )
{
	const char* description;

	SV_ResetModInfo();

	g_iextdllMac = 0;
	memset(g_rgextdll, 0, sizeof(g_rgextdll));

	LoadThisDll(NULL);

	if (!GetEntityAPI(&gEntityInterface, INTERFACE_VERSION))
	{
		Sys_Error("Invalid DLL version!");
		return 0;
	}

	Con_Printf("----------------------\n");
	description = gEntityInterface.pfnGetGameDescription();
	Con_Printf("Dlls loaded for game:\n%s\n", description);

	if (gmodinfo.bIsMod)
	{
		Con_Printf("Modification info:\n");
		Con_Printf("Site:  %s\n", gmodinfo.szInfo);
		Con_Printf("D/L :  %s\n", gmodinfo.szDL);
		Con_Printf("Ver.:  %i\n", gmodinfo.version);
		Con_Printf("Size:  %.2f MB\n", gmodinfo.size / (1024.0f * 1024.0f));

		if (gmodinfo.svonly)
			Con_Printf("Server side\n");
		if (gmodinfo.cldll)
			Con_Printf("New client.dll\n");
	}
	else
	{
		Con_Printf(" -- unmodified game.\n");
	}

	Con_Printf("----------------------\n");
	return 1;
}

/*
==============
LoadThisDll

Try to load a single DLL.  If it conforms to spec, keep it loaded, and add relevant
info to the DLL directory.  If not, ignore it entirely.
==============
*/
void LoadThisDll( const char* szDllFilename )
{
	extensiondll_t* pextdll;

	GiveFnptrsToDll(&g_engfuncsExportedToDlls, &gGlobalVariables);

	pextdll = &g_rgextdll[g_iextdllMac++];

	memset(pextdll, 0, sizeof(*pextdll));
	pextdll->lDLLHandle = (void*)1;
}

/*
==============
ReleaseEntityDlls

Release all entity dlls
==============
*/
void ReleaseEntityDlls( void )
{
	g_bIsGameDllInitialized = FALSE;
}

/*
==============
EngineFprintf
==============
*/
void EngineFprintf( FILE* pfile, char* szFmt, ... )
{
	va_list		argptr;
	static char szOut[1024];

	va_start(argptr, szFmt);
	vsprintf(szOut, szFmt, argptr);
	va_end(argptr);

	FS_FPrintf(pfile, "%s", szOut);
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

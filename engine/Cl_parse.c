// cl_parse.c  -- parse a message received from the server

#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>

typedef float vec3_t[3];
#include "const.h"
#include "Progs.h"
#include "client.h"
#include "wrect.h"
#include "cdll_int.h"
#include "cl_tent.h"
#include "cmd.h"
#include "common.h"
#include "console.h"
#include "cvar.h"
#include "decal.h"
#include "gl_draw.h"
#include "host.h"
#include "info.h"
#include "mathlib.h"
#include "resource.h"
#include "r_part.h"
#include "r_trans.h"
#include "screen.h"
#include "sound.h"
#include "sys.h"
#include "tmessage.h"
#include "usermsg.h"
#include "vid.h"
#include "view.h"
#include "zone.h"
#include "../Gbx/CDRead.h"
#include "../Gbx/Jade/Memory.h"

#define MAX_CLIENT_USER_MSGS	72
#define MAX_USER_MSG_DATA	192
#define MAX_USERMSGS		128

#define MAX_SVC_TEXT		2048

#define MAX_RESOURCES		1280
#define MAX_DECAL_NAMES		(512 + 512)

#define UPDATE_BACKUP		8		// copies of entity_state_t to keep buffered

#define ENTITY_NORMAL		0

#define PN_SPECTATOR		128		// extra playernum flag to determine if we joined as spectator

extern void	(*CDAudio_Pause)( void );
extern void	(*CDAudio_Resume)( void );
extern void	(*Launcher_ChangeGameDirectory)( const char* pszNewDirectory );

void CL_RestoreDecals( const char* fileName );
void R_NewMap( int localClient );

UserMsg gClientUserMsgs[MAX_LOCAL_CLIENTS][MAX_CLIENT_USER_MSGS];
int gClientUserMsgCount[MAX_LOCAL_CLIENTS];
byte gClientUserMsgData[MAX_USER_MSG_DATA];

int gHostSpawnCount;

int		last_data[MAX_DATA_HISTORY];
int		msg_buckets[MAX_DATA_HISTORY];
int		total_data[MAX_DATA_HISTORY];


const char* svc_strings[] =
{
	"svc_bad",
	"svc_nop",
	"svc_disconnect",
	"svc_updatestat",
	"svc_version",				// [long] server version
	"svc_setview",				// [short] entity number
	"svc_sound",				// <see code>
	"svc_time",					// [float] server time
	"svc_print",				// [string] null terminated string
	"svc_stufftext",			// [string] stuffed into client's console buffer
									// the string should be \n terminated
	"svc_setangle",				// [vec3] set the view angle to this absolute value

	"svc_serverinfo",			// [long] version
									// [string] signon string
									// [string]..[0]model cache [string]...[0]sounds cache
									// [string]..[0]item cache
	"svc_lightstyle",			// [byte] [string]
	"svc_updateuserinfo",		// [byte] slot [long] uid [string] userinfo
	"svc_updatefrags",			// [byte] [short]
	"svc_clientdata",			// <shortbits + data>
	"svc_stopsound",			// <see code>
	"svc_updatecolors",			// [byte] [byte]
	"svc_particle",				// [vec3] <variable>
	"svc_damage",				// [byte] impact [byte] blood [vec3] from

	"svc_spawnstatic",
	"OBSOLETE svc_spawnbinary",
	"svc_spawnbaseline",

	"svc_temp_entity",			// <variable>
	"svc_setpause",				// [byte] on / off
	"svc_signonnum",			// [byte]  used for the signon sequence
	"svc_centerprint",			// [string] to put in center of the screen
	"svc_killedmonster",
	"svc_foundsecret",
	"svc_spawnstaticsound",		// [coord3] [byte] samp [byte] vol [byte] aten
	"svc_intermission",			// [string] music
	"svc_finale",				// [string] music [string] text
	"svc_cdtrack",				// [byte] track [byte] looptrack
	"svc_restore",
	"svc_cutscene",
	"svc_weaponanim",
	"svc_decalname",			// [byte] index [string] name
	"svc_roomtype",				// [byte] roomtype (dsp effect)
	"svc_addangle",				// [angle3] set the view angle to this absolute value
	"svc_newusermsg",
	"svc_download",
	"svc_packetentities",		// [...]  Non-delta compressed entities
	"svc_deltapacketentities",	// [...]  Delta compressed entities
	"svc_playerinfo",
	"svc_choke",				// # of packets held back on channel because too much data was flowing.
	"svc_resourcelist",
	"svc_newmovevars",
	"svc_nextupload",
	"svc_resourcerequest",
	"svc_customization",
	"svc_crosshairangle",		// [char] pitch * 5 [char] yaw * 5
	"svc_soundfade",			// char percent, char holdtime, char fadeouttime, char fadeintime
	"svc_clientmaxspeed",
	"svc_skippedupdate"		// [byte] sequence
};

//=============================================================================

/*
===============
CL_EntityNum

This error checks and tracks the total number of entities
===============
*/
cl_entity_t* CL_EntityNum( int num, int localClient )
{
	if (num < 0 || num >= cl[localClient].num_entities)
	{
		if (num < 0 || num >= cl[localClient].max_edicts)
			Host_Error("CL_EntityNum: %i is an invalid number, cl.max_edicts is %i", num, cl[localClient].max_edicts);
		cl[localClient].num_entities = num + 1;
	}

	return (cl_entity_t*)cl_entities[localClient] + num;
}

/*
=====================
CL_InitUserMessages

=====================
*/
void CL_InitUserMessages( void )
{
	memset(gClientUserMsgs, 0, sizeof(gClientUserMsgs));
	memset(gClientUserMsgCount, 0, sizeof(gClientUserMsgCount));
}

/*
=====================
CL_ClearUserMessages

=====================
*/
void CL_ClearUserMessages( int localClient )
{
	if (localClient >= 0 && localClient < MAX_LOCAL_CLIENTS)
		gClientUserMsgCount[localClient] = 0;
}

/*
================
CL_PlayerDropped
================
*/
void CL_PlayerDropped( int nPlayerNumber, int localClient )
{
	COM_ClearCustomizationList(&cl[localClient].players[nPlayerNumber].customdata, TRUE);
}

/*
=====================
AddNewUserMsg

Registers a new user message on the client
=====================
*/
void AddNewUserMsg( int localClient )
{
	UserMsg* pList;
	UserMsg umsg;
	char	name[MAX_USER_MSG_NAME + 4];
	int	i;
	int	fFound = 0;

	memset(&umsg, 0, sizeof(umsg));

	umsg.iMsg = MSG_ReadByte();
	umsg.iSize = MSG_ReadByte();
	umsg.pfn = NULL;

	if (umsg.iSize == 255)
		umsg.iSize = -1;

	if (MSG_ReadBuf(sizeof(name), name) == -1 || msg_badread)
		return;

	if (localClient < 0 || localClient >= MAX_LOCAL_CLIENTS ||
		umsg.iMsg <= svc_lastmsg || umsg.iMsg >= MAX_USERMSGS || !memchr(name, 0, MAX_USER_MSG_NAME))
	{
		msg_badread = TRUE;
		return;
	}

	memcpy(umsg.szName, name, sizeof(umsg.szName));

	// Scan all user messages
	for (i = 0; i < gClientUserMsgCount[localClient]; i++)
	{
		pList = &gClientUserMsgs[localClient][i];

		if (!strcasecmp(pList->szName, umsg.szName))
		{
			fFound = 1;
			pList->iMsg = umsg.iMsg;
			pList->iSize = umsg.iSize;
		}
	}

	if (!fFound && gClientUserMsgCount[localClient] < MAX_CLIENT_USER_MSGS)
	{
		memcpy(&gClientUserMsgs[localClient][gClientUserMsgCount[localClient]], &umsg, sizeof(UserMsg));
		gClientUserMsgCount[localClient]++;
	}
}

/*
=================
DispatchUserMsg
=================
*/
void DispatchUserMsg( int iMsg, int localClient )
{
	int MsgSize = 0;
	int fFound = 0;
	int i;
	UserMsg* pList;

	if (iMsg <= svc_lastmsg || iMsg >= MAX_USERMSGS)
	{
		Con_DPrintf("Illegal User Msg %d\n", iMsg);
		return;
	}

	if (localClient < 0 || localClient >= MAX_LOCAL_CLIENTS)
		return;

	for (i = 0; i < gClientUserMsgCount[localClient]; i++)
	{
		pList = &gClientUserMsgs[localClient][i];

		if (pList->iMsg == iMsg)
		{
			MsgSize = pList->iSize;
			if (!fFound)
			{
				if (MsgSize == -1)
					MsgSize = MSG_ReadByte();

				if (MsgSize > MAX_USER_MSG_DATA || MSG_ReadBuf(MsgSize, gClientUserMsgData) == -1)
				{
					msg_badread = TRUE;
					return;
				}
			}

			fFound = 1;

			if (pList->pfn)
				pList->pfn(localClient, pList->szName, MsgSize, gClientUserMsgData);
			else
				Con_DPrintf("DispatchUserMsg: UserMsgClParse: No pfn %s %d\n", pList->szName, iMsg);
		}
	}

	if (!fFound)
	{
		Con_DPrintf("UserMsgClParse: Not Present on Client %d\n", iMsg);
	}
}

/*
===============
DispatchDirectUserMsg

===============
*/
void DispatchDirectUserMsg( const char* pszName, int iSize, void* pBuf, int localClient )
{
	UserMsg* pList;
	int	iMsgSize;
	int	i;

	if (!pszName || iSize < 0 || localClient < 0 || localClient >= MAX_LOCAL_CLIENTS)
		return;

	for (i = 0; i < gClientUserMsgCount[localClient]; i++)
	{
		pList = &gClientUserMsgs[localClient][i];

		if (!strcasecmp(pszName, pList->szName))
		{
			iMsgSize = pList->iSize;
			if (iMsgSize == -1)
				iMsgSize = iSize;

			if (iMsgSize > iSize)
				continue;

			if (!pList->pfn)
			{
				Con_DPrintf("DispatchDirectUserMsg: UserMsgClParse: No pfn %s %d\n", pList->szName, pList->iMsg);
				continue;
			}

			pList->pfn(localClient, pList->szName, iMsgSize, pBuf);
		}
	}
}

/*
===============
HookServerMsg

===============
*/
pfnUserMsgHook HookServerMsg( const char* pszName, pfnUserMsgHook pfn, int localClient )
{
	UserMsg* pList;
	int	i;

	if (!pszName || strlen(pszName) >= MAX_USER_MSG_NAME || localClient < 0 || localClient >= MAX_LOCAL_CLIENTS)
		return NULL;

	for (i = 0; i < gClientUserMsgCount[localClient]; i++)
	{
		pList = &gClientUserMsgs[localClient][i];

		if (!strcasecmp(pszName, pList->szName) && pList->pfn == pfn)
			return pList->pfn;
	}

	if (gClientUserMsgCount[localClient] == MAX_CLIENT_USER_MSGS)
		return NULL;

	pList = &gClientUserMsgs[localClient][gClientUserMsgCount[localClient]];
	gClientUserMsgCount[localClient]++;

	memset(pList, 0, sizeof(UserMsg));
	strcpy(pList->szName, pszName);
	pList->pfn = pfn;

	return NULL;
}

/*
=================
CL_UserMsgs_f
=================
*/
void CL_UserMsgs_f( void )
{
	UserMsg* pMsg;
	int		i;

	for (i = 0, pMsg = gClientUserMsgs[0]; i < gClientUserMsgCount[0]; i++, pMsg++)
		Con_Printf("%i:%s Sz %i\n", pMsg->iMsg, pMsg->szName, pMsg->iSize);
}

///////////////////////////////////////////////////
//
// SOUND
//
//

/*
==================
CL_ParseStartSoundPacket
==================
*/
void CL_ParseStartSoundPacket( int localClient )
{
	vec3_t	pos;
	int		channel, ent;
	int		sound_num;
	float	volume;
	int		field_mask;
	float 	attenuation;
	int		pitch;
	int		i;
	sfx_t* sfx;
	sfx_t sfxsentence;

	MSG_StartBitReading();

	field_mask = MSG_ReadBits(9);

	if (field_mask & SND_VOLUME)
		volume = MSG_ReadBits(8) / 255.0f;		// reduce back to 0.0 - 1.0 range
	else
		volume = DEFAULT_SOUND_PACKET_VOLUME / 255.0f;

	if (field_mask & SND_ATTENUATION)
		attenuation = MSG_ReadBits(8) / 64.0f;
	else
		attenuation = DEFAULT_SOUND_PACKET_ATTENUATION;

	channel = MSG_ReadBits(3);
	ent = MSG_ReadBits(10);

	if (field_mask & SND_LARGE_INDEX)
		sound_num = MSG_ReadBits(16);
	else
		sound_num = MSG_ReadBits(8);

	for (i = 0; i < 3; i++)
		pos[i] = MSG_ReadSignedBits(16) * 0.125f;

	if (field_mask & SND_PITCH)
		pitch = MSG_ReadBits(8);
	else
		pitch = DEFAULT_SOUND_PACKET_PITCH;

	MSG_EndBitReading();

	if (msg_badread)
		return;

	if (ent >= cl[localClient].max_edicts)
		Host_Error("CL_ParseStartSoundPacket: ent = %i", ent);

	if (sound_num >= ((field_mask & SND_SENTENCE) ? cszrawsentences : MAX_SOUNDS))
	{
		msg_badread = TRUE;
		return;
	}

	if (field_mask & SND_SENTENCE)
	{
		// make dummy sfx for sentences
		sfx = &sfxsentence;
		memset(sfx, 0, sizeof(sfx_t));
		strcpy(sfx->name, "!");
		strncat(sfx->name, rgpszrawsentence[sound_num], sizeof(sfx->name) - 2);
	}
	else
	{
		sfx = cl[localClient].sound_precache[sound_num];
	}

	if (channel == CHAN_STATIC)
	{
		S_StartStaticSound(ent, channel, sfx, pos, volume, attenuation, field_mask, pitch, localClient);
	}
	else
	{
		S_StartDynamicSound(ent, channel, sfx, pos, volume, attenuation, field_mask, pitch, localClient);
	}
}

//////////////////////////////////////////////////////
//
// USERINFO
//
//

/*
=================
CL_UpdateUserinfo

Parse information about a particular client
=================
*/
void CL_UpdateUserinfo( int localClient )
{
	int		slot, userid;
	player_info_t* player;
	char	userinfo[MAX_SVC_TEXT];

	slot = MSG_ReadByte();
	if (slot >= MAX_CLIENTS)
		Host_EndGame("CL_ParseServerMessage: svc_updateuserinfo > MAX_CLIENTS");

	if (slot < 0 || slot >= MAX_CLIENTS)
	{
		msg_badread = TRUE;
		return;
	}

	userid = MSG_ReadLong();
	if (msg_badread || MSG_ReadString(userinfo, sizeof(userinfo)) < 0)
		return;

	player = &cl[localClient].players[slot];
	player->userid = userid;
	strncpy(player->userinfo, userinfo, sizeof(player->userinfo) - 1);
	player->userinfo[sizeof(player->userinfo) - 1] = 0;

	strncpy(player->name, Info_ValueForKey(player->userinfo, "name"), sizeof(player->name) - 1);
	player->name[sizeof(player->name) - 1] = 0;
	strncpy(player->model, Info_ValueForKey(player->userinfo, "model"), sizeof(player->model) - 1);
	player->model[sizeof(player->model) - 1] = 0;
	player->topcolor = Q_atoi(Info_ValueForKey(player->userinfo, "topcolor"));
	player->bottomcolor = Q_atoi(Info_ValueForKey(player->userinfo, "bottomcolor"));

	if (Info_ValueForKey(player->userinfo, "*spectator")[0])
		player->spectator = TRUE;
	else
		player->spectator = FALSE;

	if (!player->userinfo[0] || !player->name[0])
		CL_PlayerDropped(slot, localClient);
}

/*
============
CL_CheckFile
============
*/
int CL_CheckFile( char* pszFileName )
{
	return TRUE;
}

/*
==================
CL_UpdateDownloadCount

==================
*/
void CL_UpdateDownloadCount( void )
{
	downloadtime_t* pStats;

	if (!cl_downloadinterval.value)
		return;

	if (cl_downloadinterval.value < 0)
		Cvar_SetValue("cl_downloadinterval", 1);

	if ((realtime - cls[0].fLastDownloadTime) < cl_downloadinterval.value)
		return;

	cls[0].fLastDownloadTime = realtime;

	pStats = &cls[0].rgDownloads[cls[0].downloadnumber & (MAX_DL_STATS - 1)];
	cls[0].downloadnumber++;

	pStats->fTime = realtime;
	pStats->bUsed = TRUE;
	pStats->nBytesRemaining = cls[0].nRemainingToTransfer;
}

/*
================
CL_ParseDownload
================
*/
void CL_ParseDownload( int localClient )
{
}

/*
====================
CL_PrintResource
====================
*/
void CL_PrintResource( int index, resource_t* pResource )
{
	static char type[16];
	static char fatal[4];

	if (pResource->ucFlags & RES_FATALIFMISSING)
		sprintf(fatal, "Y");
	else
		sprintf(fatal, "N");

	switch (pResource->type)
	{
	case t_sound:
		sprintf(type, "sound");
		break;
	case t_skin:
		sprintf(type, "skin");
		break;
	case t_model:
		sprintf(type, "model");
		break;
	case t_decal:
		sprintf(type, "decal");
		break;
	case t_generic:
		sprintf(type, "generic");
		break;
	default:
		sprintf(type, "unknown");
		break;
	}

	Con_Printf("%3i %s:%15s %i %s\n", index, type, pResource->szFileName, pResource->nIndex, fatal);
}

/*
====================
CL_CountResourceList
====================
*/
int CL_CountResourceList( resource_t* pList )
{
	resource_t* p;
	int nCount;

	nCount = 0;
	for (p = pList->pNext; p != pList; p = p->pNext)
		nCount++;

	return nCount;
}

/*
============
CL_CheckCRCs
============
*/
int CL_CheckCRCs( char* pszMap )
{
	return TRUE;
}

/*
==================
CL_RegisterResources

Clean up and move to next part of sequence.
==================
*/
void CL_RegisterResources( int localClient )
{
	if (cls[localClient].custom)
	{
		cls[localClient].custom = FALSE;
		return;
	}

	if (!cl[localClient].model_precache[1] || !cl_entities[localClient])
	{
		Sys_Error("Client world model is NULL\n");
		return;
	}

	cl[localClient].worldmodel = cl[localClient].model_precache[1];

	((cl_entity_t*)cl_entities[localClient])->model = cl[localClient].worldmodel;

	Con_DPrintf("Setting up renderer...\n");

	R_NewMap(localClient);			// Tell rendering system we have a new set of models.

	Hunk_Check();		// make sure nothing is hurt

	noclip_anglehack = FALSE;		// noclip is turned off at start

	if (!cls[localClient].mapchecked && !CL_CheckCRCs(cl[localClient].worldmodel->name))
		return;

	MSG_WriteByte(&cls[localClient].netchan.message, clc_stringcmd);

	// Done with all resources, issue spawn command.
	// Include server count in case server disconnects and changes level during d/l
	MSG_WriteString(&cls[localClient].netchan.message, va("prespawn %i 0", cl[localClient].servercount));
}

/*
======================
COM_SizeofResourceList
======================
*/
int COM_SizeofResourceList( resource_t* pList, int* nWorldSize, int* nModelsSize, int* nDecalsSize, int* nSoundsSize, int* nSkinsSize, int* nGenericSize )
{
	resource_t* p;
	int nSize;

	nSize = 0;

	*nModelsSize = 0;
	*nWorldSize = 0;
	*nDecalsSize = 0;
	*nSoundsSize = 0;
	*nSkinsSize = 0;
	*nGenericSize = 0;

	for (p = pList->pNext; p != pList; p = p->pNext)
	{
		nSize++;

		switch (p->type)
		{
		case t_sound:
			*nSoundsSize += 1;
			break;
		case t_skin:
			*nSkinsSize += 1;
			break;
		case t_model:
			if (p->nIndex == 1) // worldmodel always take 1 slot
			{
				*nWorldSize = 1;
			}
			else
			{
				*nModelsSize += 1;
			}
			break;
		case t_decal:
			*nDecalsSize += 1;
			break;
		case t_generic:
			*nGenericSize += 1;
			break;
		}
	}

	return nSize;
}

/*
===============
CL_AddToResourceList
===============
*/
void CL_AddToResourceList( resource_t* pResource, resource_t* pList )
{
	if (pResource->pPrev || pResource->pNext)
	{
		Con_Printf("Resource already linked\n");
		return;
	}

	if (!pList->pPrev || !pList->pNext)
	{
		Sys_Error("Resource list corrupted.\n");
	}

	pResource->pPrev = pList->pPrev;
	pList->pPrev->pNext = pResource;
	pList->pPrev = pResource;
	pResource->pNext = pList;
}

/*
===============
CL_ClearResourceList
===============
*/
void CL_ClearResourceList( resource_t* pList )
{
	resource_t* p, * n = NULL;

	for (p = pList->pNext; p && p != pList; p = n)
	{
		n = p->pNext;

		CL_RemoveFromResourceList(p);
	}

	pList->pPrev = pList;
	pList->pNext = pList;
}

/*
===============
CL_RemoveFromResourceList
===============
*/
void CL_RemoveFromResourceList( resource_t* pResource )
{
	if (!pResource->pPrev || !pResource->pNext)
	{
		Sys_Error("Mislinked resource in CL_RemoveFromResourceList");
	}

	if (pResource->pNext == pResource || pResource->pPrev == pResource)
	{
		Sys_Error("Attempt to free last entry in list.");
	}

	pResource->pPrev->pNext = pResource->pNext;
	pResource->pNext->pPrev = pResource->pPrev;
	pResource->pPrev = NULL;
	pResource->pNext = NULL;
}

/*
================
CL_RequestMissingResources

This is used to perform repeated checks on the local player to see
if it has loaded all the required resources
================
*/
int CL_RequestMissingResources( int localClient )
{
	if (localClient < 0 || localClient >= MAX_LOCAL_CLIENTS)
		return FALSE;

	if (cls[localClient].download || cls[localClient].downloadinprogress)
		return FALSE;

	if (!cls[localClient].custom && cls[localClient].state != ca_uninitialized)
		return FALSE;

	if (cls[localClient].doneregistering)
		return FALSE;

	Con_DPrintf("Resource propagation complete.\n");
	CL_RegisterResources(localClient);
	cls[localClient].doneregistering = TRUE;
	return FALSE;
}

/*
===============
CL_StartResourceDownloading

Begin resource downloading, set incoming transfer data
===============
*/
void CL_StartResourceDownloading( const char* pszMessage, qboolean bCustom, int localClient )
{
	if (pszMessage)
		Con_DPrintf(pszMessage);

	cls[localClient].nTotalToTransfer = 0;

	if (bCustom)
	{
		cls[localClient].custom = TRUE;
	}
	else
	{
		cls[localClient].state = ca_uninitialized;
		cls[localClient].custom = FALSE;
	}

	cls[localClient].doneregistering = FALSE;
	cls[localClient].downloadinprogress = FALSE;

	cls[localClient].fLastStatusUpdate = realtime;
	cls[localClient].fLastDownloadTime = realtime;
	cls[localClient].nRemainingToTransfer = cls[localClient].nTotalToTransfer;

	memset(cls[localClient].rgDownloads, 0, sizeof(cls[localClient].rgDownloads));
	cls[localClient].downloadnumber = 0;
}

/*
==================
CL_PrecacheResource
==================
*/
int CL_PrecacheResource( resource_t* pResource, int localClient )
{
	switch (pResource->type)
	{
	case t_sound:
		S_BeginPrecaching();
		cl[localClient].sound_precache[pResource->nIndex] = S_PrecacheSound(pResource->szFileName);
		S_EndPrecaching();
		if (!cl[localClient].sound_precache[pResource->nIndex] && (pResource->ucFlags & RES_FATALIFMISSING))
		{
			Con_Printf("Cannot continue without sound %s, disconnecting\n", pResource->szFileName);
			return FALSE;
		}
		break;
	case t_skin:
	case t_generic:
		break;
	case t_model:
		cl[localClient].model_precache[pResource->nIndex] = Mod_ForName(pResource->szFileName, FALSE);
		if (!cl[localClient].model_precache[pResource->nIndex])
		{
			Con_Printf("Model %s not found\n", pResource->szFileName);
			if (pResource->ucFlags & RES_FATALIFMISSING)
			{
				Con_Printf("Cannot continue without model %s, disconnecting\n", pResource->szFileName);
				return FALSE;
			}
		}
		break;
	case t_decal:
		if (!(pResource->ucFlags & RES_CUSTOM))
		{
			Draw_DecalSetName(pResource->nIndex, pResource->szFileName);
		}
		break;
	default:
		Con_DPrintf("Unknown resource type\n");
		break;
	}

	return TRUE;
}

/*
=========================
CL_PlayerHasCustomization
=========================
*/
customization_t* CL_PlayerHasCustomization( int nPlayerNum, resourcetype_t type )
{
	return NULL;
}

/*
======================
CL_RemoveCustomization
======================
*/
void CL_RemoveCustomization( int nPlayerNum, customization_t* pRemove )
{
}

/*
=====================
CL_ParseCustomization
=====================
*/
void CL_ParseCustomization( int localClient )
{
}

/*
===============
CL_ReadResource

===============
*/
int CL_ReadResource( resource_t* resource )
{
	int		type, index, flags;

	type = MSG_ReadByte();
	if (MSG_ReadString(resource->szFileName, sizeof(resource->szFileName)) < 0)
		return FALSE;

	index = MSG_ReadShort();
	flags = MSG_ReadByte();
	if (msg_badread)
		return FALSE;

	if (index < 0 || (type == t_sound && index >= MAX_SOUNDS) ||
		(type == t_model && index >= MAX_MODELS) ||
		(type == t_decal && !(flags & RES_CUSTOM) && index >= MAX_DECAL_NAMES))
	{
		msg_badread = TRUE;
		return FALSE;
	}

	resource->type = type;
	resource->nIndex = index;
	resource->pNext = resource->pPrev = NULL;
	resource->ucFlags = flags & ~RES_WASMISSING;

	return TRUE;
}

/*
===============
CL_ParseResourceList

Parse the list of resources received from the server
===============
*/
void CL_ParseResourceList( int localClient )
{
	int		i, start, total;
	int		totalsize;
	resource_t* resources;

	totalsize = MSG_ReadShort();
	start = MSG_ReadShort();
	total = MSG_ReadShort();

	if (msg_badread || totalsize < 0 || totalsize > MAX_RESOURCES || start < 0 ||
		start != cl[localClient].num_resources || total < start || total > totalsize)
	{
		msg_badread = TRUE;
		return;
	}

	if (total > start)
	{
		resources = (resource_t*)malloc(sizeof(resource_t) * (total - start));
#if HLGBX_FIXES
		if (!resources)
		{
			Sys_Error("CL_ParseResourceList: could not allocate %i resources", total - start);
			return;
		}
#endif

		for (i = 0; i < total - start; i++)
		{
			if (!CL_ReadResource(&resources[i]))
			{
				free(resources);
				return;
			}
		}

		for (i = 0; i < total - start; i++)
		{
			if (!CL_PrecacheResource(&resources[i], localClient))
			{
				free(resources);
				CL_Disconnect(localClient);
				return;
			}
		}

		free(resources);
	}

	cl[localClient].num_resources = total;

	if (total < totalsize)
	{
		cls[localClient].state = ca_connected;
	}
	else
	{
		CL_StartResourceDownloading("Verifying and downloading resources...\n", FALSE, localClient);
	}
}

/*
================
CL_DeallocateDynamicData

================
*/
void CL_DeallocateDynamicData( int localClient )
{
	if (cl_entities[localClient])
	{
		free(cl_entities[localClient]);
		cl_entities[localClient] = NULL;
	}

	R_DestroyObjects(localClient);
}

/*
================
CL_ReallocateDynamicData

================
*/
void CL_ReallocateDynamicData( int nMaxClients, int localClient )
{
	cl[localClient].max_edicts = COM_EntsForPlayerSlots(nMaxClients);
	if (cl[localClient].max_edicts <= 0)
		Sys_Error("CL_ReallocateDynamicData allocating 0 entities");

	cl[localClient].num_entities = cl[localClient].max_edicts;

	if (cl_entities[localClient])
		Con_Printf("CL_Reallocate cl_entities\n");

	Jade_PushMemoryHint();
	Jade_SetMemoryHint(MEMORY_SHORT_LIVED);
	cl_entities[localClient] = (byte*)malloc(sizeof(cl_entity_t) * cl[localClient].max_edicts);
	Jade_PopMemoryHint();
#if HLGBX_FIXES
	if (!cl_entities[localClient])
	{
		Sys_Error("CL_ReallocateDynamicData failed to allocate %i entities", cl[localClient].max_edicts);
		return;
	}
#endif
	memset(cl_entities[localClient], 0, sizeof(cl_entity_t) * cl[localClient].max_edicts);

	R_AllocObjects(cl[localClient].max_edicts, localClient);

	cl_update_backup[localClient] = UPDATE_BACKUP;
	cl_update_mask[localClient] = UPDATE_BACKUP - 1;
	cl[localClient].parsecountmod &= cl_update_mask[localClient];

	if (cl[localClient].frames)
		free(cl[localClient].frames);

	cl[localClient].frames = (frame_t*)malloc(sizeof(frame_t) * cl_update_backup[localClient]);
	if (!cl[localClient].frames)
	{
		Sys_Error("CL_ReallocateDynamicData failed to allocate %i frames", cl_update_backup[localClient]);
		return;
	}
	memset(cl[localClient].frames, 0, sizeof(frame_t) * cl_update_backup[localClient]);
}

/*
==================
CL_ChangeGameDirectory
==================
*/
void CL_ChangeGameDirectory( const char* gamedir )
{
	int		i;
	char	szGameDir[MAX_OSPATH];

	if (!gamedir || !gamedir[0])
	{
		Con_Printf("Server didn't specify a gamedir, assuming no change\n");
		return;
	}

	COM_FileBase(com_gamedir, szGameDir);
	if (!strcasecmp(szGameDir, gamedir))
		return;

	Host_WriteConfiguration();

	COM_SetGameDirectory(gamedir);
	if (Launcher_ChangeGameDirectory)
		Launcher_ChangeGameDirectory(gamedir);

	Draw_InitDecals();
	Draw_InitFonts();
	TextMessageInit();

	ClientDLL_Init();
	for (i = 0; i < host_numclients; i++)
		ClientDLL_HudInit(i);
	for (i = 0; i < host_numclients; i++)
		ClientDLL_HudVidInit(i);

	Cbuf_AddText("exec config.cfg\n");
	Con_Printf("Changed to game %s\n", gamedir);
}

/*
=================
CL_Parse_ServerInfo

Read in server info packet.
=================
*/
void CL_ParseServerInfo( int localClient )
{
	client_state_t* client = &cl[localClient];
	char	str[MAX_MAPSTRING];
	int		i;
	cvar_t* pCvar;

	Con_DPrintf("Serverinfo packet received.\n");
//
// wipe the client_state_t struct
//
	CL_ClearState(FALSE, localClient);

	// Re-init hud video, especially if we changed game directories
	ClientDLL_HudVidInit(localClient);

	// parse protocol version number
	i = MSG_ReadLong();
	if (i != net_protocol)
	{
		Con_Printf("Server returned version %i, not %i\n", i, net_protocol);
		return;
	}

	// Parse servercount (i.e., # of servers spawned since server .exe started)
	// So that we can detect new server startup during download, etc.
	client->servercount = MSG_ReadLong();

	// The CRC of the server map must match the CRC of the client map. or else
	//  the client is probably cheating.
	client->serverCRC = MSG_ReadLong();
	client->clientdllCRC = MSG_ReadLong();

	client->maxclients = MSG_ReadByte();

	if (client->maxclients < 1 || client->maxclients > MAX_CLIENTS)
	{
		Con_Printf("Bad maxclients (%u) from server\n", client->maxclients);
		return;
	}

	pCvar = Cvar_FindVar("mp_decals");
	if (client->maxclients >= 2 && pCvar && pCvar->value < r_decals.value)
		Cvar_SetValue("r_decals", pCvar->value);

	CL_DeallocateDynamicData(localClient);
	CL_ReallocateDynamicData(client->maxclients, localClient);

	client->playernum = MSG_ReadByte();
	if (client->playernum & PN_SPECTATOR)
	{
		client->spectator = TRUE;
		client->playernum &= ~PN_SPECTATOR;
	}

	// parse gametype
	client->gametype = MSG_ReadByte();

	if (MSG_ReadString(str, sizeof(str)) < 0)
		return;

	if (!localClient)
		CL_ChangeGameDirectory(str);

	cls[localClient].mapchecked = FALSE;

	if (MSG_ReadString(str, sizeof(str)) < 0)
		return;

	if (str[0])
	{
		cls[localClient].mapchecked = TRUE;
		if (!CL_CheckCRCs(str))
			return;
	}

	// receive level name
	if (MSG_ReadString(str, sizeof(str)) < 0)
		return;
	strncpy(client->levelname, str, sizeof(client->levelname) - 1);

	client->num_resources = 0;

	Con_DPrintf("Requesting resourcelist from server.\n");

	MSG_WriteByte(&cls[localClient].netchan.message, clc_stringcmd);
	MSG_WriteString(&cls[localClient].netchan.message, va("resourcelist %i 0", client->servercount));

	gHostSpawnCount = client->servercount;

	// During a level transition the client remained active which could cause problems.
	// knock it back down to 'connected'
	cls[localClient].state = ca_connected;
}

/*
==================
CL_ParseBaseline
==================
*/
void CL_ParseBaseline( cl_entity_t* ent )
{
	entity_state_t* baseline = (entity_state_t*)ent->baseline;
	int			i;

	baseline->entityType = MSG_ReadByte();
	baseline->modelindex = MSG_ReadShort();
	baseline->sequence = MSG_ReadByte();
	baseline->frame = MSG_ReadByte();

	if (baseline->entityType == ENTITY_NORMAL)
		baseline->scale = MSG_ReadWord() * (1.0f / 256.0f);
	else
		baseline->scale = MSG_ReadByte() * (1.0f / 10.0f);

	baseline->colormap = MSG_ReadWord();
	baseline->skin = MSG_ReadShort();
	baseline->solid = MSG_ReadByte();

	for (i = 0; i < 3; i++)
	{
		baseline->origin[i] = MSG_ReadCoord();
		baseline->angles[i] = MSG_ReadFloat();
		baseline->mins[i] = MSG_ReadCoord();
		baseline->maxs[i] = MSG_ReadCoord();
	}

	baseline->rendermode = MSG_ReadByte();
	baseline->renderamt = MSG_ReadByte();
	baseline->rendercolor.r = MSG_ReadByte();
	baseline->rendercolor.g = MSG_ReadByte();
	baseline->rendercolor.b = MSG_ReadByte();
	baseline->renderfx = MSG_ReadByte();
}

/*
==================
CL_ParseClientdata

Server information pertaining to this client only
==================
*/
void CL_ParseClientdata( int bits, int localClient )
{
	client_state_t* client = &cl[localClient];
	int				i;
	int				weapons, weapon, health;
	float		latency;
	float		viewheight, idealpitch;
	vec3_t		punchangle, mvelocity;
	frame_t* frame;

	if (msg_badread)
		return;

	if (bits & SU_VIEWHEIGHT)
		viewheight = MSG_ReadChar();
	else
		viewheight = DEFAULT_VIEWHEIGHT;

	if (bits & SU_IDEALPITCH)
		idealpitch = MSG_ReadChar();
	else
		idealpitch = 0;

	for (i = 0; i < 3; i++)
	{
		if (bits & (SU_PUNCH1 << i))
			punchangle[i] = MSG_ReadHiresAngle();
		else
			punchangle[i] = 0;
		if (bits & (SU_VELOCITY1 << i))
			mvelocity[i] = MSG_ReadChar() * 16;
		else
			mvelocity[i] = 0;
	}

	if (bits & SU_WEAPONS)
		weapons = MSG_ReadLong();
	else
		weapons = client->weapons;

	if (bits & SU_ITEMS)
		weapon = MSG_ReadShort();
	else
		weapon = 0;

	health = MSG_ReadShort();

	if (msg_badread)
		return;

// calculate simulated time of message
	i = cls[localClient].netchan.incoming_acknowledged;
	client->parsecount = i;
	i &= cl_update_mask[localClient];
	client->parsecountmod = i;

	if (client->frames && i >= 0 && i < cl_update_backup[localClient])
	{
		frame = &client->frames[i];
		client->parsecounttime = frame->senttime;

		frame->receivedtime = realtime;

		frame->playerinfobytes = 0;
		frame->packetentitybytes = 0;
		frame->tentitybytes = 0;
		frame->soundbytes = 0;
		frame->msgbytes = 0;

// calculate latency
		latency = frame->receivedtime - frame->senttime;

		if (latency < 0 || latency > 1.0f)
		{
//			Con_Printf("Odd latency: %5.2f\n", latency);
		}
		else
		{
			// drift the average latency towards the observed latency

			if (latency < cls[localClient].latency)
				cls[localClient].latency = latency;
			else
				cls[localClient].latency += 0.001f;	// drift up, so correction are needed
		}
	}

	client->viewheight = viewheight;
	client->idealpitch = idealpitch;

	VectorCopy(client->mvelocity[0], client->mvelocity[1]);
	VectorCopy(mvelocity, client->mvelocity[0]);
	VectorCopy(punchangle, client->punchangle);

	client->weapons = weapons;

	client->onground = (bits & SU_ONGROUND) != 0;
	client->inwater = (bits & SU_INWATER) != 0;

	if (client->inwater)
	{
		if (bits & SU_FULLYINWATER)
			client->waterlevel = 3;
		else
			client->waterlevel = 2;
	}
	else
	{
		client->waterlevel = 0;
	}

	client->stats[STAT_WEAPON] = weapon;
	client->stats[STAT_HEALTH] = health;
}

/*
==============
CL_ParseStatic
==============
*/
void CL_ParseStatic( int localClient )
{
}

/*
===================
CL_ParseStaticSound

===================
*/
void CL_ParseStaticSound( int localClient )
{
	vec3_t		org;
	int			sound_num;
	float		vol, atten;
	int			i;
	int			ent;
	int			pitch;
	int			flags;
	sfx_t* sfx;
	sfx_t sfxsentence;

	for (i = 0; i < 3; i++)
		org[i] = MSG_ReadCoord();
	sound_num = MSG_ReadShort();
	vol = MSG_ReadByte() / 255.0f;		// reduce back to 0.0 - 1.0 range
	atten = MSG_ReadByte() / 64.0f;
	ent = MSG_ReadShort();
	pitch = MSG_ReadByte();
	flags = MSG_ReadByte();

	if (msg_badread || COM_CheckParm("-nosound"))
		return;

	if (sound_num < 0 || sound_num >= ((flags & SND_SENTENCE) ? cszrawsentences : MAX_SOUNDS))
	{
		msg_badread = TRUE;
		return;
	}

	if (flags & SND_SENTENCE)
	{
		// make dummy sfx for sentences
		sfx = &sfxsentence;
		memset(sfx, 0, sizeof(sfx_t));
		strcpy(sfx->name, "!");
		strncat(sfx->name, rgpszrawsentence[sound_num], sizeof(sfx->name) - 2);
	}
	else
	{
		sfx = cl[localClient].sound_precache[sound_num];
	}

	S_StartStaticSound(ent, CHAN_STATIC, sfx, org, vol, atten, flags, pitch, localClient);
}

/*
===================
CL_ParseMovevars
===================
*/
void CL_ParseMovevars( int localClient )
{
	movevars_t	vars;
	cvar_t* pCvar;

	memset(&vars, 0, sizeof(vars));

	vars.gravity			= MSG_ReadFloat();
	vars.stopspeed			= MSG_ReadFloat();
	vars.maxspeed			= MSG_ReadFloat();
	vars.spectatormaxspeed	= MSG_ReadFloat();
	vars.accelerate			= MSG_ReadFloat();
	vars.airaccelerate		= MSG_ReadFloat();
	vars.wateraccelerate	= MSG_ReadFloat();
	vars.friction			= MSG_ReadFloat();
	vars.edgefriction		= MSG_ReadFloat();
	vars.waterfriction		= MSG_ReadFloat();
	vars.entgravity			= MSG_ReadFloat();
	vars.bounce				= MSG_ReadFloat();
	vars.stepsize			= MSG_ReadFloat();
	vars.maxvelocity		= MSG_ReadFloat();
	vars.zmax				= MSG_ReadFloat();
	vars.waveHeight			= MSG_ReadFloat();

	if (msg_badread || MSG_ReadString(vars.skyName, sizeof(vars.skyName)) < 0)
		return;

	movevars = vars;

	pCvar = Cvar_FindVar("cl_skyname");
	if (pCvar && strcmp(movevars.skyName, pCvar->string))
		Cvar_Set("cl_skyname", movevars.skyName);

	pCvar = Cvar_FindVar("gl_zmax");
	if (pCvar && movevars.zmax != pCvar->value)
		Cvar_SetValue("gl_zmax", movevars.zmax);

	pCvar = Cvar_FindVar("gl_wateramp");
	if (pCvar && pCvar->value != movevars.waveHeight)
		Cvar_SetValue("gl_wateramp", movevars.waveHeight);

	if (cl_entities[localClient])
		((cl_entity_t*)cl_entities[localClient])->scale = pCvar ? pCvar->value : movevars.waveHeight;
}

/*
===============
CL_ParseSoundFade

===============
*/
void CL_ParseSoundFade( int localClient )
{
	int percent;
	int inTime, holdTime, outTime;

	percent = MSG_ReadByte();
	holdTime = MSG_ReadByte();
	inTime = MSG_ReadByte();
	outTime = MSG_ReadByte();

	if (msg_badread)
		return;

	cls[localClient].soundfade.soundFadeStartTime = realtime;
	cls[localClient].soundfade.nStartPercent = percent;
	cls[localClient].soundfade.soundFadeHoldTime = holdTime;
	cls[localClient].soundfade.soundFadeInTime = inTime;
	cls[localClient].soundfade.soundFadeOutTime = outTime;
}

/*
===============
CL_Restore

Restores a saved game.
===============
*/
void CL_Restore( const char* fileName )
{
	int		i, mapCount;
	char	mapName[MAX_QPATH];

	CL_RestoreDecals(fileName);

	mapCount = MSG_ReadByte();

	for (i = 0; i < mapCount; i++)
	{
		if (MSG_ReadString(mapName, sizeof(mapName)) < 0)
			return;

		// JAY UNDONE:  Actually load decals that transferred through the transition!!!
		Con_Printf("Loading decals from %s\n", mapName);
	}
}

/*
=================
CL_DumpMessageLoad_f
=================
*/
void CL_DumpMessageLoad_f( void )
{
	int		i, total;

	total = 0;

	Con_Printf("-------- Message Load ---------\n");

	for (i = 0; i < MAX_DATA_HISTORY - 1; i++)
	{
		if (i > svc_lastmsg)
		{
			Con_Printf("%i:%s: %i msgs:%.2fK\n", i, "bogus #", msg_buckets[i], total_data[i] / 1024.0);
		}
		else
		{
			Con_Printf("%i:%s: %i msgs:%.2fK\n", i, svc_strings[i], msg_buckets[i], total_data[i] / 1024.0);
		}

		total += msg_buckets[i];
	}

	Con_Printf("User messages:  %i:%.2fK\n", msg_buckets[MAX_DATA_HISTORY - 1], total_data[MAX_DATA_HISTORY - 1] / 1024.0);
	Con_Printf("------ End:  %i Total----\n", msg_buckets[MAX_DATA_HISTORY - 1] + total);
}

/*
=================
CL_BitCounts_f
=================
*/
void CL_BitCounts_f( void )
{
	int		i, bits;

	bits = 0;

	Con_Printf("------- Bit Counts -------\n");
	Con_Printf("Bit    Delta   Player  Custom\n");

	for (i = 0; i < (32 + 8); i++)
	{
		if (i >= 32)
		{
			Con_Printf("(1<<%2i) %6.6i\n", bits, bitcounts[i]);
		}
		else
		{
			Con_Printf("(1<<%2i) %6.6i  %6.6i  %6.6i\n", bits, bitcounts[i], playerbitcounts[i], custombitcounts[i]);
		}
		bits++;
	}

	Con_Printf("--------------------------\n");
}

/*
=================
CL_TransferMessageData
=================
*/
void CL_TransferMessageData( void )
{
	int i;

	for (i = 0; i < MAX_DATA_HISTORY; i++)
	{
		total_data[i] += last_data[i];
	}
}

/*
=================
CL_ParseServerMessage

Parse incoming message from server.
=================
*/
void CL_ParseServerMessage( int localClient )
{
	client_state_t* client;
	frame_t* frame;
	// Index of svc_ or user command to issue.
	int	cmd;
	static int lastcmds[3];
	int	i, j;
	char	str[MAX_SVC_TEXT];
	// For determining data parse sizes
	int bufStart, bufEnd;

	if (localClient < 0 || localClient >= MAX_LOCAL_CLIENTS ||
		msg_readcount < 0 || msg_readcount > net_message.cursize ||
		net_message.cursize > NET_MessageCapacity() ||
		(net_message.cursize && !net_message.data))
	{
		msg_badread = TRUE;
		return;
	}

	client = &cl[localClient];
	client->onground = FALSE;	// unless the server says otherwise

	memset(last_data, 0, sizeof(last_data));

//
// parse the message
//
	while (1)
	{
		if (msg_badread)
			Host_Error("CL_ParseServerMessage: Bad server message");

		// Mark start position
		bufStart = msg_readcount;

		cmd = MSG_ReadByte();

		if (cmd == -1)
			break;		// end of message

		if (cmd > svc_lastmsg)
		{
			msg_buckets[MAX_DATA_HISTORY - 1]++;

			DispatchUserMsg(cmd, localClient);

			last_data[MAX_DATA_HISTORY - 1] += msg_readcount - bufStart;
			continue;
		}

		lastcmds[0] = lastcmds[1];
		lastcmds[1] = lastcmds[2];
		lastcmds[2] = cmd;

		msg_buckets[cmd]++;

	// other commands
		switch (cmd)
		{
		default:
			Con_DPrintf("Last 3 messages parsed.\n");
			Con_DPrintf("%s\n", svc_strings[lastcmds[0]]);
			Con_DPrintf("%s\n", svc_strings[lastcmds[1]]);
			Con_DPrintf("%s\n", svc_strings[lastcmds[2]]);
			Con_DPrintf("BAD:  %3i:%s\n", msg_readcount - 1, svc_strings[cmd]);
			Host_Error("CL_ParseServerMessage: Illegible server message\n");
			break;

		case svc_nop:
//			Con_Printf("svc_nop\n");
			break;

		case svc_disconnect:
			SCR_EndLoadingPlaque();
			Host_EndGame("Server disconnected\n");
			break;

		case svc_updatestat:
			i = MSG_ReadByte();
			if (i < 0 || i >= MAX_CL_STATS)
				Sys_Error("svc_updatestat: %i is invalid", i);
			client->stats[i] = MSG_ReadLong();
			break;

		case svc_version:
			i = MSG_ReadLong();
			if (i != net_protocol)
				Host_Error("CL_ParseServerMessage: Server is protocol %i instead of %i\n", i, net_protocol);
			break;

		case svc_setview:
			client->viewentity = MSG_ReadShort();
			break;

		case svc_sound:
			CL_ParseStartSoundPacket(localClient);
			break;

		case svc_time:
			client->mtime[1] = client->mtime[0];
			client->mtime[0] = MSG_ReadFloat();
			break;

		case svc_print:
			if (MSG_ReadString(str, sizeof(str)) >= 0)
				Con_Printf("%s", str);
			break;

		case svc_stufftext:
			if (MSG_ReadString(str, sizeof(str)) >= 0)
				Cbuf_AddText(str);
			break;

		case svc_setangle:
			for (i = 0; i < 3; i++)
			{
				client->viewangles[i] = MSG_ReadHiresAngle();
			}
			break;

		case svc_serverinfo:
			CL_ParseServerInfo(localClient);
			vid.recalc_refdef = TRUE;	// leave intermission full screen
			break;

		case svc_lightstyle:
			i = MSG_ReadByte();
			if (i < 0 || i >= MAX_LIGHTSTYLES)
				Sys_Error("svc_lightstyle > MAX_LIGHTSTYLES");
			j = MSG_ReadString(str, MAX_STYLESTRING);
			if (j >= 0)
			{
				Q_strcpy(cl_lightstyle[i].map, str);
				cl_lightstyle[i].length = j;
			}
			break;

		case svc_updateuserinfo:
			CL_UpdateUserinfo(localClient);
			break;

		case svc_clientdata:
			i = MSG_ReadShort();
			CL_ParseClientdata(i, localClient);
			break;

		case svc_stopsound:
			i = MSG_ReadShort();
			if (!msg_badread)
				S_StopSound(i >> 3, i & 7, localClient);
			break;

		case svc_particle:
			R_ParseParticleEffect(localClient);
			break;

		case svc_damage:
			break;

		case svc_spawnstatic:
			CL_ParseStatic(localClient);
			break;

		case svc_spawnbaseline:
			i = MSG_ReadShort();
			// must use CL_EntityNum() to force cl.num_entities up
			if (!msg_badread)
				CL_ParseBaseline(CL_EntityNum(i, localClient));
			break;

		case svc_temp_entity:
			CL_ParseTEnt(localClient);
			break;

		case svc_setpause:
			client->paused = MSG_ReadByte();
			if (client->paused)
				CDAudio_Pause();
			else
				CDAudio_Resume();
			break;

		case svc_signonnum:
			i = MSG_ReadByte();
			if (i <= cls[localClient].signon)
				Host_Error("Received signon %i when at %i", i, cls[localClient].signon);
			cls[localClient].signon = i;
			CL_SignonReply(localClient);
			break;

		case svc_centerprint:
			if (MSG_ReadString(str, sizeof(str)) >= 0)
				SCR_CenterPrint(str, localClient);
			break;

		case svc_killedmonster:
			break;

		case svc_foundsecret:
			break;

		case svc_spawnstaticsound:
			CL_ParseStaticSound(localClient);
			break;

		case svc_intermission:
			client->intermission = 1;
			client->completed_time = client->time;
			vid.recalc_refdef = TRUE;	// go to full screen
			break;

		case svc_finale:
			client->intermission = 2;
			client->completed_time = client->time;
			vid.recalc_refdef = TRUE;	// go to full screen
			if (MSG_ReadString(str, sizeof(str)) >= 0)
				SCR_CenterPrint(str, localClient);
			break;

		case svc_cutscene:
			client->intermission = 3;
			client->completed_time = client->time;
			vid.recalc_refdef = TRUE;	// go to full screen
			if (MSG_ReadString(str, sizeof(str)) >= 0)
				SCR_CenterPrint(str, localClient);
			break;

		case svc_cdtrack:
			client->cdtrack = MSG_ReadByte();
			client->looptrack = MSG_ReadByte();
			CD_PlayTrack(client->cdtrack, TRUE);
			break;

		case svc_restore:
			if (MSG_ReadString(str, sizeof(str)) >= 0)
				CL_Restore(str);
			break;

		case svc_weaponanim:
			client->weaponstarttime = 0.0f;
			client->weaponsequence = MSG_ReadByte();
			client->viewent.body = MSG_ReadByte();
			break;

		case svc_decalname:
			i = MSG_ReadByte();
			if (MSG_ReadString(str, sizeof(str)) >= 0)
				Draw_DecalSetName(i, str);
			break;

		case svc_roomtype:
			Cvar_SetValue("room_type", MSG_ReadShort());
			break;

		case svc_addangle:
			client->viewangles[YAW] += MSG_ReadHiresAngle();
			break;

		case svc_newusermsg:
			AddNewUserMsg(localClient);
			break;

		case svc_download:
			CL_ParseDownload(localClient);
			break;

		case svc_packetentities:
			CL_ParsePacketEntities(FALSE, localClient);
			CL_SetSolidEntities(localClient);
			break;

		case svc_deltapacketentities:
			CL_ParsePacketEntities(TRUE, localClient);
			CL_SetSolidEntities(localClient);
			break;

		case svc_playerinfo:
			CL_ParsePlayerinfo(localClient);
			break;

		case svc_choke:
			i = MSG_ReadByte();
			if (msg_badread || !client->frames)
				break;
			for (j = 0; j < i; j++)
				client->frames[(cls[localClient].netchan.incoming_acknowledged - 1 - j) & cl_update_mask[localClient]].receivedtime = -2.0f;
			break;

		case svc_resourcelist:
			CL_ParseResourceList(localClient);
			break;

		case svc_newmovevars:
			CL_ParseMovevars(localClient);
			break;

		case svc_nextupload:
			break;

		case svc_resourcerequest:
			CL_SendResourceListBlock();
			break;

		case svc_customization:
			CL_ParseCustomization(localClient);
			break;

		case svc_crosshairangle:
			client->crosshairangle[PITCH] = MSG_ReadChar() * 0.2f;
			client->crosshairangle[YAW] = MSG_ReadChar() * 0.2f;
			break;

		case svc_soundfade:
			CL_ParseSoundFade(localClient);
			break;

		case svc_clientmaxspeed:
			i = MSG_ReadByte();
			if (i < 0 || i >= client->maxclients)
				Host_Error("CL_ParseServerMessage: svc_clientmaxspeed >= cl[clientId].maxclients");

			client->players[i].maxspeed = MSG_ReadFloat();
			if (client->players[i].maxspeed > movevars.maxspeed)
				client->players[i].maxspeed = movevars.maxspeed;
			break;

		case svc_skippedupdate:
			i = MSG_ReadByte();
			if (msg_badread || !client->frames)
				break;

			i &= cl_update_mask[localClient];
			if (i < 0 || i >= cl_update_backup[localClient])
				break;

			frame = &client->frames[i];
			if (frame->receivedtime == -1.0f || frame->receivedtime == -2.0f)
				frame->receivedtime = -3.0f;
			break;
		}

		// Mark end position
		bufEnd = msg_readcount;

		last_data[cmd] += bufEnd - bufStart;

		if (!client->frames || client->parsecountmod < 0 || client->parsecountmod >= cl_update_backup[localClient])
			continue;

		frame = &client->frames[client->parsecountmod];

		switch (cmd)
		{
		case svc_packetentities:
		case svc_deltapacketentities:
			frame->packetentitybytes += bufEnd - bufStart;
			break;

		case svc_playerinfo:
			frame->playerinfobytes += bufEnd - bufStart;
			break;

		case svc_temp_entity:
			frame->tentitybytes += bufEnd - bufStart;
			break;

		case svc_sound:
			frame->soundbytes += bufEnd - bufStart;
			break;
		}
	}

	// Latch in total message size
	if (client->frames && client->parsecountmod >= 0 && client->parsecountmod < cl_update_backup[localClient])
	{
		client->frames[client->parsecountmod].msgbytes += net_message.cursize;
	}

	CL_TransferMessageData();

	CL_SetSolidEntities(localClient);
}

/*
==================
Host_SoundFade_f

==================
*/
void Host_SoundFade_f( void )
{
	int percent;
	int inTime, holdTime, outTime;

	if (Cmd_Argc() != 3 && Cmd_Argc() != 5)
	{
		Con_Printf("soundfade <percent> <hold> [<out> <int>]\n");
		return;
	}

	percent = Q_atoi(Cmd_Argv(1));

	if (percent > 100)
		percent = 100;
	if (percent < 0)
		percent = 0;

	holdTime = Q_atoi(Cmd_Argv(2));

	if (holdTime > 255)
		holdTime = 255;

	inTime = 0;
	outTime = 0;
	if (Cmd_Argc() == 5)
	{
		outTime = Q_atoi(Cmd_Argv(3));
		if (outTime > 255)
			outTime = 255;

		inTime = Q_atoi(Cmd_Argv(4));
		if (inTime > 255)
			inTime = 255;
	}

	cls[0].soundfade.nStartPercent = percent;
	cls[0].soundfade.soundFadeStartTime = realtime;
	cls[0].soundfade.soundFadeOutTime = outTime;
	cls[0].soundfade.soundFadeHoldTime = holdTime;
	cls[0].soundfade.soundFadeInTime = inTime;
}

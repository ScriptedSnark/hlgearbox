// sv_upld.c

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef float vec3_t[3];
#include "const.h"
#include "custom.h"

#include "cmd.h"
#include "common.h"
#include "console.h"
#include "cvar.h"
#include "host.h"
#include "server.h"
#include "sys.h"
#include "../Gbx/Jade/Memory.h"

cvar_t sv_uploadinterval = { "sv_uploadinterval", "1.0" };

/*
==================
SV_CheckOrUploadFile

==================
*/
int SV_CheckOrUploadFile( char* filename )
{
	return TRUE;
}

/*
==================
SV_UpdateUploadCount

==================
*/
void SV_UpdateUploadCount( void )
{
	downloadtime_t* pStats;

	if (!sv_uploadinterval.value)
		return;

	if (sv_uploadinterval.value < 0)
		Cvar_SetValue("sv_uploadinterval", 1);

	if ((realtime - host_client->fLastUploadTime) < sv_uploadinterval.value)
		return;

	host_client->fLastUploadTime = realtime;

	pStats = &host_client->rgUploads[host_client->nCurUpload & (MAX_DL_STATS - 1)];
	host_client->nCurUpload++;

	pStats->bUsed = TRUE;
	pStats->fTime = realtime;
	pStats->nBytesRemaining = host_client->nRemainingToTransfer;
}

/*
==================
SV_ParseUpload

==================
*/
void SV_ParseUpload( void )
{
}

/*
==================
SV_PrintResource

==================
*/
void SV_PrintResource( int index, resource_t* pResource )
{
	static char type[12];
	static char fatal[8];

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
==================
SV_PrintResourceLists_f

==================
*/
void SV_PrintResourceLists_f( void )
{
	int		i;
	resource_t* pResource;

	i = 1;

	Con_Printf("- Needed -------------------------------------------\n");
	Con_Printf("#   Name                  Size Type Index Fatal\n");

	for (pResource = host_client->resourcesneeded.pNext; pResource != &host_client->resourcesneeded; pResource = pResource->pNext)
	{
		SV_PrintResource(i, pResource);
		i++;
	}

	Con_Printf("- On hand ------------------------------------------\n");
	Con_Printf("#   Name                  Size Type Index Fatal\n");

	for (pResource = host_client->resourcesonhand.pNext; pResource != &host_client->resourcesonhand; pResource = pResource->pNext)
	{
		SV_PrintResource(i, pResource);
		i++;
	}

	Con_Printf("--------------------------------------------\n\n");
}

/*
==================
SV_ClearResourceLists

==================
*/
void SV_ClearResourceLists( client_t* cl )
{
	if (!cl)
		Sys_Error("SV_ClearResourceLists with NULL client!");

	SV_ClearResourceList(&cl->resourcesneeded);
	SV_ClearResourceList(&cl->resourcesonhand);
}

/*
==================
SV_PrintCusomizations_f

==================
*/
void SV_PrintCusomizations_f( void )
{
	int		i;
	int		nIndex;
	client_t* cl;
	customization_t* pCust;

	if (cmd_source == src_command && !sv.active)
	{
		Cmd_ForwardToServer();
		return;
	}

	if (!NET_IsLocalAddress(net_from))
		Host_BeginRedirect(RD_CLIENT, &net_from);

	for (i = 0, cl = svs.clients; i < svs.maxclients; i++, cl++)
	{
		if (!cl->active && !cl->spawned)
			continue;
		if (!cl->customdata)
			continue;

		nIndex = 1;
		Con_DPrintf("SV Customizations:\nPlayer %i:%s\n", nIndex, cl->name);

		for (pCust = cl->customdata; pCust; pCust = pCust->pNext)
		{
			if (pCust->bInUse)
			{
				SV_PrintResource(nIndex, &pCust->resource);
				nIndex++;
			}
		}

		Con_DPrintf("-----------------\n\n");
	}

	if (!NET_IsLocalAddress(net_from))
		Host_EndRedirect();
}

/*
==================
SV_CreateCustomizationList

==================
*/
void SV_CreateCustomizationList( client_t* pHost )
{
}

/*
==================
SV_RegisterResources

Creates customizations list for the current player and sends resources to other players
==================
*/
void SV_RegisterResources( void )
{
	resource_t* pResource;
	client_t* pHost;

	pHost = host_client;
	pHost->uploading = FALSE;

	for (pResource = pHost->resourcesonhand.pNext; pResource != &pHost->resourcesonhand; pResource = pResource->pNext)
	{
		SV_CreateCustomizationList(pHost);
		SV_Customization(pHost, pResource, TRUE);
	}

	host_client = pHost;
}

/*
==================
SV_MoveToOnHandList

==================
*/
void SV_MoveToOnHandList( resource_t* pResource )
{
	if (!pResource)
	{
		Con_DPrintf("Null resource passed to SV_MoveToOnHandList\n");
		return;
	}

	if (pResource->type > t_generic)
		Con_DPrintf("Unknown resource type\n");

	SV_RemoveFromResourceList(pResource);
	SV_AddToResourceList(pResource, &host_client->resourcesonhand);
}

/*
===============
SV_SizeofResourceList

===============
*/
int SV_SizeofResourceList( resource_t* pList, int* nWorldSize, int* nModelsSize, int* nDecalsSize, int* nSoundsSize, int* nSkinsSize, int* nGenericSize )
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
			(*nSoundsSize)++;
			break;
		case t_skin:
			(*nSkinsSize)++;
			break;
		case t_model:
			if (p->nIndex == 1) // worldmodel always take 1 slot
			{
				*nWorldSize = 1;
			}
			else
			{
				(*nModelsSize)++;
			}
			break;
		case t_decal:
			(*nDecalsSize)++;
			break;
		case t_generic:
			(*nGenericSize)++;
			break;
		}
	}

	return nSize;
}

/*
==================
SV_AddToResourceList

==================
*/
void SV_AddToResourceList( resource_t* pResource, resource_t* pList )
{
	if (pResource->pPrev || pResource->pNext)
	{
		Con_Printf("Resource already linked\n");
		return;
	}

	pResource->pPrev = pList->pPrev;
	pResource->pNext = pList;
	pList->pPrev->pNext = pResource;
	pList->pPrev = pResource;
}

/*
==================
SV_ClearResourceList

==================
*/
void SV_ClearResourceList( resource_t* pList )
{
	resource_t* p, * n = NULL;

	for (p = pList->pNext; p && p != pList; p = n)
	{
		n = p->pNext;

		SV_RemoveFromResourceList(p);
		free(p);
	}

	pList->pPrev = pList;
	pList->pNext = pList;
}

/*
==================
SV_RemoveFromResourceList

==================
*/
void SV_RemoveFromResourceList( resource_t* pResource )
{
	pResource->pPrev->pNext = pResource->pNext;
	pResource->pNext->pPrev = pResource->pPrev;
	pResource->pPrev = NULL;
	pResource->pNext = NULL;
}

/*
==================
SV_EstimateNeededResources

Returns the size of needed resources to download
==================
*/
int SV_EstimateNeededResources( void )
{
	return 0;
}

/*
==================
SV_RequestMissingResourcesFromClients

==================
*/
void SV_RequestMissingResourcesFromClients( void )
{
	int		i;

	for (i = 0, host_client = svs.clients; i < svs.maxclients; i++, host_client++)
	{
		if (!host_client->active && !host_client->spawned)
			continue;

		while (SV_RequestMissingResources());
	}
}

/*
==================
SV_RequestMissingResources

This is used to perform repeated checks on the current player to see
if it has uploaded all the required resources
==================
*/
int SV_RequestMissingResources( void )
{
	resource_t* p;

	if (host_client->upload || host_client->uploadinprogress)
		return FALSE;

	if (!host_client->uploading)
		return FALSE;

	if (host_client->uploaddoneregistering)
		return FALSE;

	p = host_client->resourcesneeded.pNext;
	host_client->uploadresource = p;

	if (p == &host_client->resourcesneeded)
	{
		SV_RegisterResources();
		SV_PropagateCustomizations();
		Con_DPrintf("Custom resource propagation complete.\n");
		host_client->uploaddoneregistering = TRUE;
		return FALSE;
	}

	if (!(p->ucFlags & RES_WASMISSING))
	{
		SV_MoveToOnHandList(p);
		return TRUE;
	}

	if (p->type == t_decal)
	{
		if (SV_CheckOrUploadFile(p->szFileName))
			SV_MoveToOnHandList(p);
	}

	return TRUE;
}

/*
==================
SV_ParseResourceList
==================
*/
void SV_ParseResourceList( void )
{
	int		i, total;
	int		totalsize;
	int		worldSize, modelsSize, decalsSize, soundsSize, skinsSize, genericSize;
	resource_t* resource;

	totalsize = MSG_ReadShort();
	i = MSG_ReadShort();
	total = MSG_ReadShort();

	for (; i < total; i++)
	{
		resource = (resource_t*)malloc(sizeof(resource_t));
		memset(resource, 0, sizeof(resource_t));

		resource->type = MSG_ReadByte();
		MSG_ReadString(resource->szFileName, sizeof(resource->szFileName));
		resource->nIndex = MSG_ReadShort();
		resource->pNext = resource->pPrev = NULL;
		resource->ucFlags = MSG_ReadByte() & ~RES_WASMISSING;

		if (i == 0)
		{
			SV_ClearResourceList(&host_client->resourcesneeded);
			SV_ClearResourceList(&host_client->resourcesonhand);
		}

		// Add new entry in the linked list
		SV_AddToResourceList(resource, &host_client->resourcesneeded);
	}

	if (total < totalsize)
	{
		host_client->uploading = FALSE;
	}
	else
	{
		Con_DPrintf("Verifying and uploading resources...\n");

		host_client->nTotalSize = SV_SizeofResourceList(&host_client->resourcesneeded, &worldSize, &modelsSize, &decalsSize, &soundsSize, &skinsSize, &genericSize);
		host_client->nTotalToTransfer = SV_EstimateNeededResources();

		if (host_client->nTotalSize != 0)
		{
			Con_DPrintf("Custom resources total %.2fK\n", host_client->nTotalSize / 1024.0);

			if (modelsSize != 0)
				Con_DPrintf("  Models:  %.2fK\n", modelsSize / 1024.0);
			if (soundsSize != 0)
				Con_DPrintf("  Sounds:  %.2fK\n", soundsSize / 1024.0);
			if (decalsSize != 0)
				Con_DPrintf("  Decals:  %.2fK\n", decalsSize / 1024.0);
			if (skinsSize != 0)
				Con_DPrintf("  Skins :  %.2fK\n", skinsSize / 1024.0);
			if (genericSize != 0)
				Con_DPrintf("  Generic :  %.2fK\n", genericSize / 1024.0);

			Con_DPrintf("----------------------\n");

			if (host_client->nTotalToTransfer > 1024)
				Con_DPrintf("Resources to request: %iK\n", host_client->nTotalToTransfer / 1024);
			else
				Con_DPrintf("Resources to request: %i bytes\n", host_client->nTotalToTransfer);
		}

		host_client->uploading = TRUE;

		host_client->uploaddoneregistering = FALSE;
		host_client->uploadinprogress = FALSE;

		host_client->fLastStatusUpdate = realtime;
		host_client->fLastUploadTime = realtime;

		host_client->nRemainingToTransfer = host_client->nTotalToTransfer;

		memset(host_client->rgUploads, 0, sizeof(host_client->rgUploads));
		host_client->nCurUpload = 0;
	}
}

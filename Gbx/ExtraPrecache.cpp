#include "ExtraPrecache.h"
#include "HLPak.h"
#include "../engine/client.h"
#include "../engine/host.h"
#include "../engine/server.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "Jade/Memory.h"

#define EPC_MAX_SEQUENCE_GROUP 30

struct ExtraPrecacheMap
{
	char* pszName;
	int iOffset;
};

struct ExtraPrecacheModel
{
	int fPlayerModel;
	int iName;
	unsigned int iSequenceGroups;
};

int g_fExtraPrecacheLoaded;
unsigned char* g_pExtraPrecacheData;
int g_iExtraPrecacheOffset;
int g_nExtraPrecacheStrings;
char** g_pExtraPrecacheStrings;
int g_nExtraPrecacheMaps;
ExtraPrecacheMap* g_pExtraPrecacheMaps;

/*
==================
ExtraPrecache_Init
==================
*/
void ExtraPrecache_Init( void )
{
	if (g_fExtraPrecacheLoaded == 1)
		ExtraPrecache_Shutdown();

	int iLength;
	g_iExtraPrecacheOffset = 0;

	if (!GamePak_FindFile("ExtraPrecache.epc", (void**)&g_pExtraPrecacheData, &iLength))
		return;

	memcpy(&g_nExtraPrecacheStrings, g_pExtraPrecacheData + g_iExtraPrecacheOffset, sizeof(int));
	g_iExtraPrecacheOffset += sizeof(int);
	g_pExtraPrecacheStrings = (char**)malloc(g_nExtraPrecacheStrings * sizeof(char*));

	int i;

	for (i = 0; i < g_nExtraPrecacheStrings; i++)
	{
		int iSize;

		memcpy(&iSize, g_pExtraPrecacheData + g_iExtraPrecacheOffset, sizeof(int));
		g_iExtraPrecacheOffset += sizeof(int);
		g_pExtraPrecacheStrings[i] = (char*)g_pExtraPrecacheData + g_iExtraPrecacheOffset;
		g_iExtraPrecacheOffset += iSize;
	}

	memcpy(&g_nExtraPrecacheMaps, g_pExtraPrecacheData + g_iExtraPrecacheOffset, sizeof(int));
	g_iExtraPrecacheOffset += sizeof(int);
	g_pExtraPrecacheMaps = (ExtraPrecacheMap*)malloc(g_nExtraPrecacheMaps * sizeof(ExtraPrecacheMap));

	for (i = 0; i < g_nExtraPrecacheMaps; i++)
	{
		int iName, iCount;

		memcpy(&iName, g_pExtraPrecacheData + g_iExtraPrecacheOffset, sizeof(int));
		g_iExtraPrecacheOffset += sizeof(int);
		g_pExtraPrecacheMaps[i].iOffset = g_iExtraPrecacheOffset;
		g_pExtraPrecacheMaps[i].pszName = g_pExtraPrecacheStrings[iName];
		memcpy(&iCount, g_pExtraPrecacheData + g_iExtraPrecacheOffset, sizeof(int));
		g_iExtraPrecacheOffset += sizeof(int) + sizeof(ExtraPrecacheModel) * iCount;
	}

	g_fExtraPrecacheLoaded = 1;
}

/*
========================
ExtraPrecache_PrecacheModels
========================
*/
void ExtraPrecache_PrecacheModels( const char* pszMapName )
{
	if (!g_fExtraPrecacheLoaded)
		return;

	int iMap;

	for (iMap = 0; iMap < g_nExtraPrecacheMaps; iMap++)
	{
		if (!strcasecmp(g_pExtraPrecacheMaps[iMap].pszName, pszMapName))
			break;
	}

	if (iMap == g_nExtraPrecacheMaps)
		return;

	const unsigned char* pData = g_pExtraPrecacheData + g_pExtraPrecacheMaps[iMap].iOffset;
	int iCount;

	memcpy(&iCount, pData, sizeof(iCount));
	pData += sizeof(iCount);

	for (int i = 0; i < iCount; i++)
	{
		ExtraPrecacheModel model;

		memcpy(&model, pData, sizeof(model));
		pData += sizeof(model);

		char* pszName = g_pExtraPrecacheStrings[model.iName];

		if (model.fPlayerModel)
		{
			char szModel[208];

			sprintf(szModel, "models/player/%s/%s.dol", cl_model[0].string, cl_model[0].string);

			if (strcasecmp(szModel, pszName))
			{
				if (host_numclients < 2)
					continue;

				sprintf(szModel, "models/player/%s/%s.dol", cl_model[1].string, cl_model[1].string);

				if (strcasecmp(szModel, pszName))
					continue;
			}
		}

		int iModel = PF_precache_model_I(pszName);

		for (int iGroup = 1; iGroup <= EPC_MAX_SEQUENCE_GROUP; iGroup++)
		{
			if (model.iSequenceGroups & (1 << iGroup))
				R_PrecacheStudioSeqGroup(sv.models[iModel], iGroup);
		}
	}
}

/*
======================
ExtraPrecache_Shutdown
======================
*/
void ExtraPrecache_Shutdown( void )
{
	free(g_pExtraPrecacheStrings);
	g_pExtraPrecacheStrings = NULL;
	free(g_pExtraPrecacheMaps);
	g_pExtraPrecacheMaps = NULL;
	g_fExtraPrecacheLoaded = 0;
}

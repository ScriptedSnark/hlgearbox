#include "GameSave.h"
#include "HLPak.h"
#include "MemFileSystem.h"
#include "MemoryCard.h"
#include "SystemSaveInitialize.h"
#include "../Launcher/GUI.h"
#include "../Launcher/GUIRuntime.h"
#include "../Launcher/HalfLife.h"
#include <ctype.h>
#include <math.h>
#include <osd_config.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

typedef float vec3_t[3];
typedef struct rect_s
{
	int left, right, top, bottom;
} wrect_t;

#include "../engine/const.h"
#include "../engine/Progs.h"
#include "../engine/cdll_int.h"
#include "Jade/Memory.h"

extern "C" client_textmessage_t* TextMessageGet( const char* pszName );

#define GAMESAVE_CARD_TRIES 5
#define GAMESAVE_CHECK_FREE_BYTES (400 * 1024)
#define GAMESAVE_GROWTH 5
#define GAMESAVE_MAX_GROUP_SAVES 13
#define GAMESAVE_ICON_BYTES 964
#define GAMESAVE_DIRECTORY_BYTES 2048
#define GAMESAVE_ICON_TITLE_OFFSET 192
#define GAMESAVE_ICON_TITLE_BYTES 68
#define GAMESAVE_ICON_TITLE_LIMIT 60

typedef struct
{
	int fExists;
	int fValid;
	char szName[32];
	int iNumber;
	int iCount;
} game_save_group_t;

typedef struct
{
	int iSlot;
	int iState;
	int iCount;
	int iCapacity;
	game_save_entry_t* pEntries;
	int iGroupCount;
	int iGroupCapacity;
	game_save_group_t* pGroups;
	int iFreeSpace;
} game_save_list_t;

char g_szGameSaveMarker[] = "Visit http://www.gearboxsoftware.com";
char g_szGameSaveName[8];
char g_szGameSaveDirectory[260];
char g_szGameSaveUnusedData[100];
int g_fGameSaveCopiedTempSave;
unsigned int g_iGameSaveAvailabilityFrames;
unsigned int g_iGameSaveCheckFrames;
int g_iGameSaveFirstCard;
game_save_list_t g_GameSaveList;

hlpak_t g_GameSaveIconPak;
int g_fGameSaveIconPak;

/*
===================
GameSave_Initialize
===================
*/
void GameSave_Initialize( void )
{
	client_textmessage_t* pMessage = TextMessageGet("GAMESAVE_UNUSED_DATA");

	strcpy(g_szGameSaveUnusedData, pMessage ? pMessage->pMessage : "-- Unused Data --");

	g_GameSaveList.iCount = 0;
	g_GameSaveList.iCapacity = 0;
	g_GameSaveList.pEntries = NULL;
	g_GameSaveList.iGroupCount = 0;
	g_GameSaveList.iGroupCapacity = 0;
	g_GameSaveList.pGroups = NULL;
	g_GameSaveList.iFreeSpace = 0;
}

/*
=================
GameSave_Shutdown
=================
*/
void GameSave_Shutdown( void )
{
	g_GameSaveList.iCapacity = 0;
	g_GameSaveList.iCount = 0;
	free(g_GameSaveList.pEntries);
	g_GameSaveList.pEntries = NULL;

	g_GameSaveList.iGroupCapacity = 0;
	g_GameSaveList.iGroupCount = 0;
	free(g_GameSaveList.pGroups);
	g_GameSaveList.pGroups = NULL;
}

/*
====================
GameSave_SetGameName
====================
*/
void GameSave_SetGameName( const char* pszName )
{
	strcpy(g_szGameSaveName, pszName);
}

/*
=====================
GameSave_GetDirectory
=====================
*/
const char* GameSave_GetDirectory( void )
{
	memset(g_szGameSaveDirectory, 0, sizeof(g_szGameSaveDirectory));
	sprintf(g_szGameSaveDirectory, "/%s/SAVE/", g_szGameSaveName);
	return g_szGameSaveDirectory;
}

/*
====================
GameSave_SaveToMemFS
====================
*/
void GameSave_SaveToMemFS( void )
{
	if (MemFS_Exists("TempMCSave.sav"))
		return;

	char szPath[256], szComment[80] = "";
	sprintf(szPath, "%s%s", GameSave_GetDirectory(), "TempMCSave.sav");
	Host_SavegameComment(szComment);
	Host_SaveGame("TempMCSave.sav", szComment);
	MemFS_Rename(szPath, "TempMCSave.sav");
	g_fGameSaveCopiedTempSave = 0;
}

/*
========================
GameSave_DeleteMemFSSave
========================
*/
void GameSave_DeleteMemFSSave( void )
{
	if (MemFS_Exists("TempMCSave.sav") != 1)
		return;

	if (g_fGameSaveCopiedTempSave == 1)
	{
		char szPath[208];

		sprintf(szPath, "%s%s", GameSave_GetDirectory(), "LatestMCSave.sav");

		if (MemFS_Exists(szPath) == 1)
			MemFS_Remove(szPath);

		MemFS_Rename("TempMCSave.sav", szPath);
	}
	else
		MemFS_Remove("TempMCSave.sav");
}

/*
========================
GameSave_UpdateCardAvailability
========================
*/
void GameSave_UpdateCardAvailability( void )
{
	if (!(g_iGameSaveAvailabilityFrames % 10))
	{
		if (MemoryCard_CardChanged(0) == 1)
		{
			MemoryCard_UpdateSlot(0);
			int fAvailable = MemoryCard_HasCard(0) == 1 && MemoryCard_GetType(0) == MEMORYCARD_TYPE_PS2;
			g_pGUI->SetVariable("Slot1Available", fAvailable ? "1" : "0");
		}

		if (MemoryCard_CardChanged(1) == 1)
		{
			MemoryCard_UpdateSlot(1);
			int fAvailable = MemoryCard_HasCard(1) == 1 && MemoryCard_GetType(1) == MEMORYCARD_TYPE_PS2;
			g_pGUI->SetVariable("Slot2Available", fAvailable ? "1" : "0");
		}
	}

	g_iGameSaveAvailabilityFrames++;
}

/*
===================
GameSave_FormatCard
===================
*/
int GameSave_FormatCard( int iSlot )
{
	return SystemSave_FormatSlot(iSlot == 1 ? 1 : 2);
}

/*
==================
GameSave_CheckCard
==================
*/
int GameSave_CheckCard( int iSlot )
{
	int iResult;

	for (int iTry = 0; iTry < GAMESAVE_CARD_TRIES; iTry++)
	{
		MemoryCard_UpdateSlot(iSlot);

		if (!MemoryCard_IsPS2Card(iSlot))
			iResult = 1;
		else if (MemoryCard_GetFormat(iSlot) != MEMORYCARD_FORMATTED)
			iResult = 2;
		else
		{
			char szPath[80], szName[32];

			sprintf(szPath, "%svalve*", g_szMemoryCardDirectory);

			int iSearch;

			if (!MemoryCard_FindFirst(iSlot, szPath, &iSearch, szName) && iSearch != -1)
			{
				MemoryCard_FindClose(iSearch);
				iResult = 3;
			}
			else
				iResult = MemoryCard_FreeSpace(iSlot) > GAMESAVE_CHECK_FREE_BYTES ? 3 : 4;
		}
	}

	return iResult;
}

/*
====================
GameSave_ChooseCards
====================
*/
int GameSave_ChooseCards( int iFirst, int iSecond )
{
	if (iFirst == 1)
		return iSecond == 4 ? 6 : 4;

	if (iFirst == 4)
		return 5;

	return 4;
}

/*
=================
GameSave_RunCheck
=================
*/
int GameSave_RunCheck( int iState )
{
	int fChanged = 0;

	if (!(g_iGameSaveCheckFrames % 10) && iState >= 4 && iState < 7)
		fChanged = MemoryCard_CardChanged(0) == 1 || MemoryCard_CardChanged(1) == 1;

	g_iGameSaveCheckFrames++;

	if (fChanged)
		return 1;

	switch (iState)
	{
	case 1:
		return 2;
	case 2:
		g_iGameSaveFirstCard = GameSave_CheckCard(0);
		return g_iGameSaveFirstCard == 1 || g_iGameSaveFirstCard == 4 ? 3 : 8;
	case 3:
		{
			int iSecond = GameSave_CheckCard(1);

			if (iSecond == 1 || iSecond == 4)
				return GameSave_ChooseCards(g_iGameSaveFirstCard, iSecond);

			return 8;
		}
	case 4:
	case 5:
	case 6:
	case 7:
	case 8:
		return iState;
	}

	return 0;
}

/*
========================
GameSave_VerifyCardPresence
========================
*/
int GameSave_VerifyCardPresence( void )
{
	return MemoryCard_CardChanged(g_GameSaveList.iSlot) != 1;
}

/*
====================
GameSave_IsOverwrite
====================
*/
int GameSave_IsOverwrite( int iSave )
{
	return g_GameSaveList.pEntries[iSave].fUsed == 1;
}

/*
====================
GameSave_VerifySpace
====================
*/
int GameSave_VerifySpace( int iSave )
{
	game_save_entry_t* pSave = &g_GameSaveList.pEntries[iSave];

	if (pSave->fUsed != 1)
		return 1;

	int iSpace = pSave->iSpace + g_GameSaveList.iFreeSpace;
	return MemoryCard_AllocatedFileBytes(MemFS_Size("TempMCSave.sav")) < iSpace;
}

/*
===================
GameSave_GrowGroups
===================
*/
int GameSave_GrowGroups( int iGrowth )
{
	if (g_GameSaveList.iGroupCount != g_GameSaveList.iGroupCapacity)
		return 1;

	int iCapacity = g_GameSaveList.iGroupCount + iGrowth;
	game_save_group_t* pGroups = (game_save_group_t*)realloc(g_GameSaveList.pGroups, iCapacity * sizeof(*pGroups));

	if (!pGroups)
		return 0;

	g_GameSaveList.iGroupCapacity = iCapacity;
	g_GameSaveList.pGroups = pGroups;
	return 1;
}

/*
====================
GameSave_GrowEntries
====================
*/
int GameSave_GrowEntries( int iGrowth )
{
	if (g_GameSaveList.iCount != g_GameSaveList.iCapacity)
		return 1;

	int iCapacity = g_GameSaveList.iCount + iGrowth;
	game_save_entry_t* pEntries = (game_save_entry_t*)realloc(g_GameSaveList.pEntries, iCapacity * sizeof(*pEntries));

	if (!pEntries)
		return 0;

	g_GameSaveList.iCapacity = iCapacity;
	g_GameSaveList.pEntries = pEntries;
	return 1;
}

/*
===================
GameSave_FindGroups
===================
*/
int GameSave_FindGroups( void )
{
	char szPath[80], szName[32];

	sprintf(szPath, "%s%s*", g_szMemoryCardDirectory, g_szGameSaveName);
	g_GameSaveList.iGroupCount = 0;

	int iSearch;

	if (MemoryCard_FindFirst(g_GameSaveList.iSlot, szPath, &iSearch, szName))
		return 0;

	if (iSearch == -1)
		return 1;

	int fFound;
	int fScanned = 0;

	do
	{
		if (!GameSave_GrowGroups(GAMESAVE_GROWTH))
			break;

		game_save_group_t* pGroup = &g_GameSaveList.pGroups[g_GameSaveList.iGroupCount++];
		strcpy(pGroup->szName, szName);
		pGroup->iCount = 0;
		pGroup->fExists = 1;
		pGroup->fValid = 0;

		if (MemoryCard_FindNext(iSearch, &fFound, szName))
			break;

		if (!fFound)
			fScanned = 1;
	} while (fFound);

	MemoryCard_FindClose(iSearch);
	return fScanned;
}

/*
====================
GameSave_CheckGroups
====================
*/
void GameSave_CheckGroups( void )
{
	for (int i = 0; i < g_GameSaveList.iGroupCount; i++)
	{
		game_save_group_t* pGroup = &g_GameSaveList.pGroups[i];
		char szPath[80];

		sprintf(szPath, "%s/icon.sys", pGroup->szName);

		int iSize;
		pGroup->fValid = !MemoryCard_GetFileSize(g_GameSaveList.iSlot, szPath, &iSize) && iSize == GAMESAVE_ICON_BYTES;
	}
}

/*
====================
GameSave_ReadEntries
====================
*/
int GameSave_ReadEntries( void )
{
	g_GameSaveList.iCount = 0;

	for (int i = 0; i < g_GameSaveList.iGroupCount; i++)
	{
		game_save_group_t* pGroup = &g_GameSaveList.pGroups[i];

		if (pGroup->fValid != 1)
			continue;

		char szPath[80], szName[32];
		sprintf(szPath, "%s/save*.sav", pGroup->szName);

		int iSearch;

		if (MemoryCard_FindFirst(g_GameSaveList.iSlot, szPath, &iSearch, szName))
			return 0;

		if (iSearch == -1)
			continue;

		int fFound;
		int fScanned = 0;

		do
		{
			if (!GameSave_GrowEntries(GAMESAVE_GROWTH))
				break;

			game_save_entry_t* pSave = &g_GameSaveList.pEntries[g_GameSaveList.iCount];
			sprintf(pSave->szPath, "%s/%s", pGroup->szName, szName);
			strcpy(pSave->szName, szName);
			pSave->fUsed = 1;

			int iSize, iFile;

			if (MemoryCard_GetFileSize(g_GameSaveList.iSlot, pSave->szPath, &iSize))
				break;

			pSave->iGroup = i;
			pSave->iSpace = MemoryCard_AllocatedFileBytes(iSize);

			if (MemoryCard_Open(g_GameSaveList.iSlot, pSave->szPath, 0, MEMORYCARD_READ, &iFile))
				break;

			int iRead;
			int iResult = MemoryCard_Read(iFile, &pSave->metadata, sizeof(pSave->metadata), &iRead);

			if (!iResult && iRead == sizeof(pSave->metadata))
			{
				GameSave_FormatLabel(&pSave->metadata, pSave->szLabel);
				pGroup->iCount++;
				g_GameSaveList.iCount++;
			}

			int iClose = MemoryCard_Close(iFile);

			if (iResult || iClose || iRead != sizeof(pSave->metadata))
				break;

			if (MemoryCard_FindNext(iSearch, &fFound, szName))
				break;

			if (!fFound)
				fScanned = 1;
		} while (fFound);

		MemoryCard_FindClose(iSearch);

		if (!fScanned)
			return 0;
	}

	return 1;
}

/*
=================
GameSave_ScanCard
=================
*/
int GameSave_ScanCard( void )
{
	int iState = 0;

	for (int iTry = 0; iTry < GAMESAVE_CARD_TRIES; iTry++)
	{
		MemoryCard_UpdateSlot(g_GameSaveList.iSlot);

		if (!MemoryCard_IsPS2Card(g_GameSaveList.iSlot))
			iState = 2;
		else if (MemoryCard_GetFormat(g_GameSaveList.iSlot) != MEMORYCARD_FORMATTED)
			iState = 1;
		else
		{
			g_GameSaveList.iFreeSpace = MemoryCard_FreeSpace(g_GameSaveList.iSlot);

			if (!GameSave_FindGroups())
				return 6;

			GameSave_CheckGroups();
			return GameSave_ReadEntries() ? 3 : 6;
		}
	}

	return iState;
}

/*
========================
GameSave_FindEmptyNumber
========================
*/
int GameSave_FindEmptyNumber( const game_save_group_t* pGroup )
{
	for (int i = 0; i < GAMESAVE_MAX_GROUP_SAVES; i++)
	{
		char szPath[80];

		sprintf(szPath, "%s/save%d.sav", pGroup->szName, i);

		int j;

		for (j = 0; j < g_GameSaveList.iCount; j++)
		{
			if (!strcasecmp(szPath, g_GameSaveList.pEntries[j].szPath))
				break;
		}

		if (j == g_GameSaveList.iCount)
			return i;
	}

	return GAMESAVE_MAX_GROUP_SAVES;
}

/*
=======================
GameSave_FindEmptyGroup
=======================
*/
int GameSave_FindEmptyGroup( void )
{
	int iLimit = powf(10, 8 - (int)strlen(g_szGameSaveName)) - 1;

	for (int i = 0; i < iLimit; i++)
	{
		char szName[40];

		sprintf(szName, "%s%s%d", g_szMemoryCardDirectory, g_szGameSaveName, i);

		int j;

		for (j = 0; j < g_GameSaveList.iGroupCount; j++)
		{
			if (!strcasecmp(szName, g_GameSaveList.pGroups[j].szName))
				break;
		}

		if (j == g_GameSaveList.iGroupCount)
			return i;
	}

	return iLimit;
}

/*
======================
GameSave_AddEmptyEntry
======================
*/
int GameSave_AddEmptyEntry( int iGroup, int iNumber )
{
	if (!GameSave_GrowEntries(1))
		return 0;

	game_save_entry_t* pSave = &g_GameSaveList.pEntries[g_GameSaveList.iCount++];
	sprintf(pSave->szName, "save%d.sav", iNumber);
	sprintf(pSave->szPath, "%s/%s", g_GameSaveList.pGroups[iGroup].szName, pSave->szName);
	pSave->iGroup = iGroup;
	pSave->iSpace = 0;
	pSave->fUsed = 0;
	pSave->metadata.iYear = 99999;
	pSave->metadata.iMonth = 99;
	pSave->metadata.iDay = 99;
	pSave->metadata.iHour = 99;
	pSave->metadata.iMinute = 99;
	pSave->metadata.iChapter = 0;
	strcpy(pSave->szLabel, g_szGameSaveUnusedData);
	return 1;
}

/*
========================
GameSave_AddEmptyEntries
========================
*/
void GameSave_AddEmptyEntries( void )
{
	int fRoom = 0;
	int iSize = MemFS_Size("TempMCSave.sav") + 80;

	for (int i = 0; i < g_GameSaveList.iGroupCount; i++)
	{
		game_save_group_t* pGroup = &g_GameSaveList.pGroups[i];

		if (pGroup->fValid != 1 || pGroup->iCount >= GAMESAVE_MAX_GROUP_SAVES)
			continue;

		fRoom = 1;
		g_pGUI->SetVariable("SpaceRequired", "400");

		if (MemoryCard_AllocatedFileBytes(iSize) < MemoryCard_FreeSpace(g_GameSaveList.iSlot))
			GameSave_AddEmptyEntry(i, GameSave_FindEmptyNumber(pGroup));
	}

	if (fRoom)
		return;

	int iSpace = MemoryCard_AllocatedFileBytes(iSize) + GameSave_MarkerSpace() + GAMESAVE_DIRECTORY_BYTES;

	for (int i = 0; i < g_GameSaveIconPak.numfiles; i++)
		iSpace += MemoryCard_AllocatedFileBytes(g_GameSaveIconPak.files[i].filelen);

	g_pGUI->SetVariable("SpaceRequired", "400");

	if (iSpace < MemoryCard_FreeSpace(g_GameSaveList.iSlot))
	{
		int iNumber = GameSave_FindEmptyGroup();
		char szName[40];

		sprintf(szName, "%s%s%d", g_szMemoryCardDirectory, g_szGameSaveName, iNumber);

		if (strlen(szName) >= sizeof(g_GameSaveList.pGroups->szName))
			return;

		if (!GameSave_GrowGroups(1))
			return;

		int iGroup = g_GameSaveList.iGroupCount++;
		game_save_group_t* pGroup = &g_GameSaveList.pGroups[iGroup];

		strcpy(pGroup->szName, szName);
		pGroup->iCount = 0;
		pGroup->fExists = 0;
		pGroup->iNumber = iNumber;
		GameSave_AddEmptyEntry(iGroup, 0);
	}
}

/*
=====================
GameSave_PublishCount
=====================
*/
void GameSave_PublishCount( void )
{
	if (g_GameSaveList.iCount > 1)
		qsort(g_GameSaveList.pEntries, g_GameSaveList.iCount, sizeof(*g_GameSaveList.pEntries), GameSave_CompareEntries);

	char szCount[16];
	sprintf(szCount, "%d", g_GameSaveList.iCount);
	g_pGUI->SetVariable("NumSaves", szCount);
}

/*
=================
GameSave_ScanSave
=================
*/
int GameSave_ScanSave( int iSlot )
{
	g_GameSaveList.iCount = 0;
	g_GameSaveList.iGroupCount = 0;
	g_GameSaveList.iFreeSpace = 0;
	g_GameSaveList.iSlot = iSlot == 1 ? 0 : 1;
	g_GameSaveList.iState = GameSave_ScanCard();
	if (g_GameSaveList.iState == 3)
	{
		GameSave_AddEmptyEntries();

		if (!g_GameSaveList.iCount)
			g_GameSaveList.iState = 5;

		GameSave_PublishCount();
	}

	return g_GameSaveList.iState;
}

/*
=================
GameSave_ScanLoad
=================
*/
int GameSave_ScanLoad( int iSlot )
{
	g_GameSaveList.iCount = 0;
	g_GameSaveList.iGroupCount = 0;
	g_GameSaveList.iSlot = iSlot == 1 ? 0 : 1;
	g_GameSaveList.iState = GameSave_ScanCard();
	if (g_GameSaveList.iState == 3)
	{
		GameSave_PublishCount();

		if (!g_GameSaveList.iCount)
			g_GameSaveList.iState = 4;
	}

	return g_GameSaveList.iState;
}

/*
============
GameSave_BCD
============
*/
int GameSave_BCD( unsigned char value )
{
	return (value >> 4) * 10 + (value & 15);
}

/*
====================
GameSave_SetMetadata
====================
*/
void GameSave_SetMetadata( game_save_metadata_t* pMetadata )
{
	sceCdCLOCK clock;

	if (sceCdReadClock(&clock) == 1)
	{
		configConvertToLocalTime(&clock);
		pMetadata->iYear = 2000 + GameSave_BCD(clock.year);
		pMetadata->iMonth = GameSave_BCD(clock.month);
		pMetadata->iDay = GameSave_BCD(clock.day);
		pMetadata->iHour = GameSave_BCD(clock.hour);
		pMetadata->iMinute = GameSave_BCD(clock.minute);
	}
	else
	{
		pMetadata->iYear = 0;
		pMetadata->iMonth = 0;
		pMetadata->iDay = 0;
		pMetadata->iHour = 0;
		pMetadata->iMinute = 0;
	}

	const char* pszMap = gGlobalVariables.pStringBase ? gGlobalVariables.pStringBase + gGlobalVariables.mapname : "";
	void* pData;
	int iLength;

	if (GamePak_FindFile("MapToChapter.txt", &pData, &iLength) == 1)
	{
		CGUIParser parser;

		parser.Open((const char*)pData, -1);
		const char* pszMapName = parser.GetToken();

		while (pszMapName)
		{
			if (!strcasecmp(pszMap, pszMapName))
			{
				const char* pszTitle = parser.GetToken();

				if (pszTitle)
					strcpy(pMetadata->szTitle, pszTitle);

				const char* pszChapter = parser.GetToken();

				if (pszChapter)
				{
					pMetadata->iChapter = atoi(pszChapter);

					if (pszTitle)
						return;
				}

				break;
			}

			parser.GetToken();
			parser.GetToken();
			pszMapName = parser.GetToken();
		}
	}

	strcpy(pMetadata->szTitle, pszMap);
}

/*
=====================
GameSave_SetIconTitle
=====================
*/
void GameSave_SetIconTitle( unsigned char* pIcon, int iNumber )
{
	unsigned char* pTitle = pIcon + GAMESAVE_ICON_TITLE_OFFSET;
	unsigned short* pBreak = (unsigned short*)(pIcon + 6);
	int iOffset = 0;

	while (iOffset < GAMESAVE_ICON_TITLE_BYTES && (pTitle[iOffset] || pTitle[iOffset + 1]))
		iOffset += 2;

	if (iOffset == GAMESAVE_ICON_TITLE_BYTES)
		iOffset = 0;

	if (iNumber > 0 && iOffset < GAMESAVE_ICON_TITLE_LIMIT)
	{
		char szNumber[32];

		sprintf(szNumber, "(%d)", iNumber);

		int iLength = strlen(szNumber) + iOffset / 2 + 1;
		int i = iOffset;

		if (iLength < (*pBreak == 32 ? 16 : 32))
		{
			pTitle[i++] = 0x81;
			pTitle[i++] = 0x40;
		}
		else if (*pBreak == 32)
			*pBreak = iOffset;

		for (const char* pNumber = szNumber; *pNumber && i < GAMESAVE_ICON_TITLE_LIMIT; pNumber++)
		{
			if (isdigit(*pNumber))
			{
				pTitle[i++] = 0x82;
				pTitle[i++] = *pNumber + 31;
			}
			else
			{
				pTitle[i++] = 0x81;
				pTitle[i++] = *pNumber == '(' ? 0x69 : 0x6a;
			}
		}

		pTitle[i] = 0;
		pTitle[i + 1] = 0;
	}
}

/*
====================
GameSave_CreateGroup
====================
*/
int GameSave_CreateGroup( int iSlot, game_save_group_t* pGroup )
{
	hlpak_t pak;

	HLPak_Init(&pak);
	pak.mode = HLPAK_HEAP;
	int fCreated = 0;

	if (HLPak_Load(&pak, "ICONS\\CGMESAVE.PAK;1") && !MemoryCard_MakeDirectory(iSlot, pGroup->szName))
	{
		void* pIcon = NULL;
		int iSize;

		HLPak_GetFile(&pak, "icon.sys", &pIcon, &iSize);

		if (pIcon && iSize == GAMESAVE_ICON_BYTES)
		{
			GameSave_SetIconTitle((unsigned char*)pIcon, pGroup->iNumber);
			pGroup->fExists = 1;

			fCreated = 1;

			for (int i = 0; i < pak.numfiles; i++)
			{
				char szPath[96];
				hlpakfile_t* pFile = &pak.files[i];

				sprintf(szPath, "%s/%s", pGroup->szName, pFile->name);

				if (!MemoryCard_WriteFile(iSlot, szPath, pFile->filelen, pak.data + pFile->filepos))
				{
					fCreated = 0;
					break;
				}
			}

			if (fCreated)
				fCreated = GameSave_WriteMarker(iSlot, pGroup->szName);
		}
	}

	HLPak_Close(&pak);
	return fCreated;
}

/*
==================
GameSave_WriteSave
==================
*/
int GameSave_WriteSave( int iSlot, const char* pszPath, const game_save_metadata_t* pMetadata )
{
	int iLength = MemFS_Size("TempMCSave.sav");
	MemFile* pFile = MemFS_Open("TempMCSave.sav", "r");

	if (!pFile)
		return 0;

	void* pData = MemFS_Buffer(pFile);
	MemFS_Close(pFile);

	int iFile;

	if (MemoryCard_Open(iSlot, pszPath, 1, MEMORYCARD_WRITE, &iFile))
		return 0;

	int iWritten;
	int fWritten = 0;

	if (!MemoryCard_Write(iFile, pMetadata, sizeof(*pMetadata), &iWritten) && iWritten == sizeof(*pMetadata))
		fWritten = !MemoryCard_Write(iFile, pData, iLength, &iWritten) && iWritten == iLength;

	MemoryCard_Close(iFile);
	return fWritten;
}

/*
===================
GameSave_CreateSave
===================
*/
int GameSave_CreateSave( int iSave )
{
	game_save_entry_t* pSave = &g_GameSaveList.pEntries[iSave];
	game_save_group_t* pGroup = &g_GameSaveList.pGroups[pSave->iGroup];
	int iSlot = g_GameSaveList.iSlot;

	g_fGameSaveCopiedTempSave = 1;
	GameSave_SetMetadata(&pSave->metadata);

	if (pSave->fUsed == 1)
	{
		if (MemoryCard_Delete(iSlot, pSave->szPath))
			return 0;

		pSave->fUsed = 0;
		pGroup->iCount--;
	}

	if (!pGroup->fExists && GameSave_CreateGroup(iSlot, pGroup) != 1)
		return 0;

	char szPath[80];
	sprintf(szPath, "%s/%s", pGroup->szName, "icon.sys");

	if (MemoryCard_Rename(iSlot, szPath, "corrupt.sys"))
		return 0;

	if (GameSave_WriteSave(iSlot, pSave->szPath, &pSave->metadata) != 1)
		return 0;

	sprintf(szPath, "%s/%s", pGroup->szName, "corrupt.sys");
	return MemoryCard_Rename(iSlot, szPath, "icon.sys") == MEMORYCARD_SUCCESS;
}

/*
=================
GameSave_LoadSave
=================
*/
int GameSave_LoadSave( int iSave )
{
	game_save_entry_t* pSave = &g_GameSaveList.pEntries[iSave];
	int iSize, iFile;

	if (MemoryCard_GetFileSize(g_GameSaveList.iSlot, pSave->szPath, &iSize))
		return 0;

	if (MemoryCard_Open(g_GameSaveList.iSlot, pSave->szPath, 0, MEMORYCARD_READ, &iFile))
		return 0;

	game_save_metadata_t metadata;
	int iRead;
	int fLoaded = 0;

	if (!MemoryCard_Read(iFile, &metadata, sizeof(metadata), &iRead) && iRead == sizeof(metadata))
	{
		char szPath[112];

		sprintf(szPath, "%s%s", GameSave_GetDirectory(), "LoadGame.sav");

		if (!MemFS_Exists(szPath))
			MemFS_Create(szPath, pSave->iSpace);

		MemFile* pFile = MemFS_Open(szPath, "wb");

		if (pFile)
		{
			fLoaded = MemFS_ReadFromCard(pFile, iFile, iSize - sizeof(metadata)) == 1;
			MemFS_Close(pFile);
		}
	}

	if (MemoryCard_Close(iFile))
		fLoaded = 0;

	return fLoaded;
}

/*
===================
GameSave_DeleteSave
===================
*/
int GameSave_DeleteSave( int iSave )
{
	game_save_entry_t* pSave = &g_GameSaveList.pEntries[iSave];
	game_save_group_t* pGroup = &g_GameSaveList.pGroups[pSave->iGroup];
	int iSlot = g_GameSaveList.iSlot;

	if (MemoryCard_Delete(iSlot, pSave->szPath))
		return 0;

	pGroup->iCount--;

	if (pGroup->iCount)
		return 1;

	for (int i = 0; i < g_GameSaveIconPak.numfiles; i++)
	{
		char szPath[96];

		sprintf(szPath, "%s/%s", pGroup->szName, g_GameSaveIconPak.files[i].name);

		if (MemoryCard_Delete(iSlot, szPath))
			return 0;
	}

	if (GameSave_DeleteMarker(iSlot, pGroup->szName) != 1)
		return 0;

	return MemoryCard_Delete(iSlot, pGroup->szName) == MEMORYCARD_SUCCESS;
}

/*
======================
GameSave_UpdateListing
======================
*/
void GameSave_UpdateListing( int iSelected, int iPosition )
{
	CGUIFloatVariable* pPositions = (CGUIFloatVariable*)g_pGUI->GetVariableManager()->GetVariable("NumSavePositions");
	int iPositions = (int)pPositions->GetValue();

	for (int i = 0; i < iPositions; i++)
	{
		char szName[112], szValue[16];

		sprintf(szName, "Save%dName", i + 1);

		int iSave = iSelected + i - (iPosition - 1);

		if (iSave < 0 || iSave >= g_GameSaveList.iCount)
			g_pGUI->SetVariable(szName, "");
		else
		{
			game_save_entry_t* pSave = &g_GameSaveList.pEntries[iSave];

			g_pGUI->SetVariable(szName, pSave->szLabel);

			if (i == iPosition - 1)
			{
				sprintf(szValue, "%d", pSave->metadata.iChapter);
				g_pGUI->SetVariable("ChapterNumber", szValue);
			}

			if (!pSave->fUsed)
			{
				sprintf(szValue, "%d", i + 1);
				g_pGUI->SetVariable("EmptySlot", szValue);
			}
		}
	}

	if (iPositions < g_GameSaveList.iCount)
	{
		g_pGUI->SetVariable("DrawUpArrow", iSelected + 1 == iPosition ? "0.0" : "1.0");
		g_pGUI->SetVariable("DrawDownArrow", iSelected + iPositions - iPosition == g_GameSaveList.iCount - 1 ? "0.0" : "1.0");
	}
	else
	{
		g_pGUI->SetVariable("DrawUpArrow", "0.0");
		g_pGUI->SetVariable("DrawDownArrow", "0.0");
	}
}

/*
====================
GameSave_InitIconPak
====================
*/
void GameSave_InitIconPak( void )
{
	if (!g_fGameSaveIconPak)
	{
		HLPak_Init(&g_GameSaveIconPak);
		HLPak_LoadIndex(&g_GameSaveIconPak, "ICONS\\UGMESAVE.PAK;1");
		g_fGameSaveIconPak = 1;
	}
	else
		HLPak_LoadIndex(&g_GameSaveIconPak, "ICONS\\UGMESAVE.PAK;1");
}

/*
====================
GameSave_WriteMarker
====================
*/
int GameSave_WriteMarker( int iSlot, const char* pszDirectory )
{
	char szPath[80];

	sprintf(szPath, "%s/%s", pszDirectory, pszDirectory);

	int iFile;

	if (MemoryCard_Open(iSlot, szPath, 1, MEMORYCARD_WRITE, &iFile))
		return 0;

	int iLength = strlen(g_szGameSaveMarker);
	int iWritten;
	int fWritten = !MemoryCard_Write(iFile, g_szGameSaveMarker, iLength, &iWritten) && iWritten == iLength;

	MemoryCard_Close(iFile);
	return fWritten;
}

/*
=====================
GameSave_DeleteMarker
=====================
*/
int GameSave_DeleteMarker( int iSlot, const char* pszDirectory )
{
	char szPath[80];

	sprintf(szPath, "%s/%s", pszDirectory, pszDirectory);
	return MemoryCard_Delete(iSlot, szPath) == MEMORYCARD_SUCCESS;
}

/*
====================
GameSave_CheckMarker
====================
*/
int GameSave_CheckMarker( int iSlot, const char* pszDirectory, int* pValid )
{
	char szPath[80];

	*pValid = 0;
	sprintf(szPath, "%s/%s", pszDirectory, pszDirectory);

	int iLength;
	int iResult = MemoryCard_GetFileSize(iSlot, szPath, &iLength);

	if (!iResult && iLength == (int)strlen(g_szGameSaveMarker))
		*pValid = 1;

	return iResult;
}

/*
====================
GameSave_MarkerSpace
====================
*/
int GameSave_MarkerSpace( void )
{
	return MemoryCard_AllocatedFileBytes(strlen(g_szGameSaveMarker));
}

/*
====================
GameSave_FormatLabel
====================
*/
void GameSave_FormatLabel( const game_save_metadata_t* pSave, char* pszLabel )
{
	char szTime[32];
	char szDate[32];

	switch (configGetTimeFormat())
	{
	case 0:
		sprintf(szTime, "%02d:%02d", pSave->iHour, pSave->iMinute);
		break;
	case 1:
		if (pSave->iHour >= 12)
			sprintf(szTime, "%2d:%02d pm", pSave->iHour == 12 ? 12 : pSave->iHour - 12, pSave->iMinute);
		else
			sprintf(szTime, "%2d:%02d am", pSave->iHour ? pSave->iHour : 12, pSave->iMinute);

		break;
	default:
		strcpy(szTime, "Unknown time");
		break;
	}

	switch (configGetDateFormat())
	{
	case 0:
		sprintf(szDate, "%d/%02d/%02d", pSave->iYear, pSave->iMonth, pSave->iDay);
		break;
	case 1:
		sprintf(szDate, "%02d/%02d/%d", pSave->iMonth, pSave->iDay, pSave->iYear);
		break;
	case 2:
		sprintf(szDate, "%02d/%02d/%d", pSave->iDay, pSave->iMonth, pSave->iYear);
		break;
	default:
		strcpy(szDate, "Unknown date");
		break;
	}

	sprintf(pszLabel, "%s %s - %s", szDate, szTime, pSave->szTitle);
}

/*
=====================
GameSave_CompareValue
=====================
*/
inline int GameSave_CompareValue( int iFirst, int iSecond )
{
	if (iFirst > iSecond)
		return 1;

	if (iFirst < iSecond)
		return -1;

	return 0;
}

/*
=======================
GameSave_CompareEntries
=======================
*/
int GameSave_CompareEntries( const void* pFirst, const void* pSecond )
{
	const game_save_metadata_t &first = ((const game_save_entry_t*)pFirst)->metadata;
	const game_save_metadata_t &second = ((const game_save_entry_t*)pSecond)->metadata;
	int iYear = GameSave_CompareValue(first.iYear, second.iYear);
	int iMonth = GameSave_CompareValue(first.iMonth, second.iMonth);
	int iDay = GameSave_CompareValue(first.iDay, second.iDay);
	int iHour = GameSave_CompareValue(first.iHour, second.iHour);
	int iMinute = GameSave_CompareValue(first.iMinute, second.iMinute);

	return -(iYear * 10000 + iMonth * 1000 + iDay * 100 + iHour * 10 + iMinute);
}

#include "MemoryCard.h"
#include "../engine/cvar.h"
#include <ctype.h>
#include <libmc.h>
#include <malloc.h>
#include <stdlib.h>
#include <string.h>
#include "Jade/Memory.h"

#define MEMORYCARD_SLOTS 2
#define MEMORYCARD_SEARCHES 5
#define MEMORYCARD_SEARCH_ENTRIES 10
#define MEMORYCARD_CLUSTER_SIZE 1024
#define MEMORYCARD_DIRECTORY_ALIGN 64
#define MEMORYCARD_OPEN_CREATE 0x200

typedef struct
{
	int fPresent;
	int iType;
	int iFormat;
	int iFreeClusters;
} memory_card_info_t;

typedef struct
{
	int fFree;
	char szPath[256];
	int iPort;
	int iSlot;
	sceMcTblGetDir* pEntries;
	int iCount;
	int iCurrent;
} memory_card_search_t;

memory_card_info_t* g_pMemoryCardInfo;
memory_card_search_t g_MemoryCardSearch[MEMORYCARD_SEARCHES];
sceMcTblGetDir g_MemoryCardFileInfo;
cvar_t memoryCardInSlot1 = { "memoryCardInSlot1", "0" };
cvar_t memoryCardInSlot2 = { "memoryCardInSlot2", "0" };
int g_fMemoryCardInitialized;
char g_szMemoryCardDirectory[16];

/*
===============
MemoryCard_Wait
===============
*/
inline int MemoryCard_Wait( void )
{
	int iCommand, iResult;

	mcSync(MC_WAIT, &iCommand, &iResult);
	return iResult;
}

/*
=====================
MemoryCard_PathResult
=====================
*/
inline int MemoryCard_PathResult( int iResult )
{
	if (iResult < -9)
		return MEMORYCARD_NO_CARD;

	if (iResult == -2)
		return MEMORYCARD_NOT_FORMATTED;

	if (iResult == -4)
		return MEMORYCARD_NOT_FOUND;

	if (!iResult)
		return MEMORYCARD_SUCCESS;

	return MEMORYCARD_ERROR;
}

/*
======================
MemoryCard_ConvertType
======================
*/
int MemoryCard_ConvertType( int iType )
{
	switch (iType)
	{
	case MC_TYPE_PS2:
		return MEMORYCARD_TYPE_PS2;
	case MC_TYPE_PSX:
		return MEMORYCARD_TYPE_PS1;
	case MC_TYPE_POCKET:
		return MEMORYCARD_TYPE_POCKET;
	default:
		return MEMORYCARD_TYPE_NONE;
	}
}

/*
========================
MemoryCard_ConvertFormat
========================
*/
int MemoryCard_ConvertFormat( int iFormat )
{
	return iFormat == MC_FORMATTED ? MEMORYCARD_FORMATTED : MEMORYCARD_UNFORMATTED;
}

/*
=====================
MemoryCard_UpdateSlot
=====================
*/
void MemoryCard_UpdateSlot( int iSlot )
{
	if (!g_fMemoryCardInitialized)
		return;

	int iType, iFreeClusters, iFormat;

	if (mcGetInfo(iSlot, 0, &iType, &iFreeClusters, &iFormat))
		return;

	int iResult = MemoryCard_Wait();
	memory_card_info_t* pInfo = &g_pMemoryCardInfo[iSlot];

	if (iResult < -9)
	{
		pInfo->fPresent = 0;
		pInfo->iType = MEMORYCARD_TYPE_NONE;
		pInfo->iFormat = MEMORYCARD_FORMAT_UNKNOWN;
		pInfo->iFreeClusters = 0;
	}
	else if (iResult == -2 || iResult == -1 || iResult == 0)
	{
		pInfo->fPresent = 1;
		pInfo->iType = MemoryCard_ConvertType(iType);
		pInfo->iFormat = MemoryCard_ConvertFormat(iFormat);
		pInfo->iFreeClusters = iFreeClusters;
	}
}

/*
=================
MemoryCard_Update
=================
*/
void MemoryCard_Update( void )
{
	MemoryCard_UpdateSlot(0);
	MemoryCard_UpdateSlot(1);
}

/*
======================
MemoryCard_CardChanged
======================
*/
int MemoryCard_CardChanged( int iSlot )
{
	if (!g_fMemoryCardInitialized)
		return 0;

	if (mcGetInfo(iSlot, 0, NULL, NULL, NULL))
		return 1;

	int iResult = MemoryCard_Wait();

	if (iResult < -9)
		return MemoryCard_HasCard(iSlot) != 0;

	return iResult != 0;
}

/*
==================
MemoryCard_HasCard
==================
*/
int MemoryCard_HasCard( int iSlot )
{
	return g_fMemoryCardInitialized && g_pMemoryCardInfo[iSlot].fPresent;
}

/*
==================
MemoryCard_GetType
==================
*/
int MemoryCard_GetType( int iSlot )
{
	return g_pMemoryCardInfo[iSlot].iType;
}

/*
====================
MemoryCard_GetFormat
====================
*/
int MemoryCard_GetFormat( int iSlot )
{
	return g_pMemoryCardInfo[iSlot].iFormat;
}

/*
====================
MemoryCard_FreeSpace
====================
*/
int MemoryCard_FreeSpace( int iSlot )
{
	return g_pMemoryCardInfo[iSlot].iFreeClusters * MEMORYCARD_CLUSTER_SIZE;
}

/*
========================
MemoryCard_AllocatedFileBytes
========================
*/
int MemoryCard_AllocatedFileBytes( int iLength )
{
	return ((iLength + MEMORYCARD_CLUSTER_SIZE - 1) / MEMORYCARD_CLUSTER_SIZE + 1) * MEMORYCARD_CLUSTER_SIZE;
}

/*
====================
MemoryCard_IsPS2Card
====================
*/
int MemoryCard_IsPS2Card( int iSlot )
{
	return MemoryCard_HasCard(iSlot) == 1 && MemoryCard_GetType(iSlot) == MEMORYCARD_TYPE_PS2;
}

/*
=================
MemoryCard_Format
=================
*/
int MemoryCard_Format( int iSlot )
{
	if (mcFormat(iSlot, 0))
		return MEMORYCARD_ERROR;

	int iResult = MemoryCard_Wait();

	if (iResult < 0)
		return MEMORYCARD_CANNOT_FORMAT;

	if (iResult)
		return MEMORYCARD_ERROR;

	g_pMemoryCardInfo[iSlot].iFormat = MEMORYCARD_FORMATTED;
	return MEMORYCARD_SUCCESS;
}

/*
===================
MemoryCard_Unformat
===================
*/
int MemoryCard_Unformat( int iSlot )
{
	if (mcUnformat(iSlot, 0))
		return MEMORYCARD_ERROR;

	int iResult = MemoryCard_Wait();

	if (iResult < 0)
		return MEMORYCARD_CANNOT_UNFORMAT;

	if (iResult)
		return MEMORYCARD_ERROR;

	g_pMemoryCardInfo[iSlot].iFormat = MEMORYCARD_UNFORMATTED;
	return MEMORYCARD_SUCCESS;
}

/*
===============
MemoryCard_Open
===============
*/
int MemoryCard_Open( int iSlot, const char* pszPath, int fCreate, int iAccess, int* pFile )
{
	int iFlags = 1;

	if (iAccess == MEMORYCARD_WRITE)
		iFlags = 2;
	else if (iAccess == MEMORYCARD_READWRITE)
		iFlags = 3;

	if (fCreate == 1)
		iFlags |= MEMORYCARD_OPEN_CREATE;

	if (mcOpen(iSlot, 0, pszPath, iFlags))
		return MEMORYCARD_ERROR;

	int iResult = MemoryCard_Wait();

	if (iResult >= 0)
	{
		*pFile = iResult;
		return MEMORYCARD_SUCCESS;
	}

	switch (iResult)
	{
	case -2: return MEMORYCARD_NOT_FORMATTED;
	case -3: return MEMORYCARD_NO_SPACE;
	case -4: return MEMORYCARD_DENIED;
	case -5: return MEMORYCARD_OPEN_DENIED;
	case -7: return MEMORYCARD_TOO_MANY_FILES;
	}

	return iResult < -9 ? MEMORYCARD_NO_CARD : MEMORYCARD_ERROR;
}

/*
================
MemoryCard_Close
================
*/
int MemoryCard_Close( int iFile )
{
	if (mcClose(iFile))
		return MEMORYCARD_ERROR;

	int iResult = MemoryCard_Wait();

	if (iResult == -4 || iResult == -5)
		return MEMORYCARD_CANNOT_CLOSE;

	if (!iResult)
		return MEMORYCARD_SUCCESS;

	if (iResult == -2)
		return MEMORYCARD_NOT_FORMATTED;

	return iResult < -9 ? MEMORYCARD_NO_CARD : MEMORYCARD_ERROR;
}

/*
=================
MemoryCard_Delete
=================
*/
int MemoryCard_Delete( int iSlot, const char* pszPath )
{
	if (mcDelete(iSlot, 0, pszPath))
		return MEMORYCARD_ERROR;

	int iResult = MemoryCard_Wait();

	switch (iResult)
	{
	case  0: return MEMORYCARD_SUCCESS;
	case -2: return MEMORYCARD_NOT_FORMATTED;
	case -4: return MEMORYCARD_DENIED;
	case -5: return MEMORYCARD_DIRECTORY_DENIED;
	case -6: return MEMORYCARD_DIRECTORY_NOT_EMPTY;
	}

	return iResult < -9 ? MEMORYCARD_NO_CARD : MEMORYCARD_ERROR;
}

/*
===============
MemoryCard_Read
===============
*/
int MemoryCard_Read( int iFile, void* pBuffer, int iLength, int* pRead )
{
	if (mcRead(iFile, pBuffer, iLength))
		return MEMORYCARD_ERROR;

	int iResult = MemoryCard_Wait();

	if (iResult >= 0)
	{
		*pRead = iResult;
		return MEMORYCARD_SUCCESS;
	}

	switch (iResult)
	{
	case -2: return MEMORYCARD_NOT_FORMATTED;
	case -4: return MEMORYCARD_IO_DENIED;
	case -5: return MEMORYCARD_INVALID_FILE;
	}

	return iResult < -9 ? MEMORYCARD_NO_CARD : MEMORYCARD_ERROR;
}

/*
================
MemoryCard_Write
================
*/
int MemoryCard_Write( int iFile, const void* pBuffer, int iLength, int* pWritten )
{
	if (mcWrite(iFile, pBuffer, iLength))
		return MEMORYCARD_ERROR;

	int iResult = MemoryCard_Wait();

	if (iResult >= 0)
	{
		*pWritten = iResult;
		return MEMORYCARD_SUCCESS;
	}

	switch (iResult)
	{
	case -1: return MEMORYCARD_CHANGED;
	case -2: return MEMORYCARD_NOT_FORMATTED;
	case -3: return MEMORYCARD_NO_SPACE;
	case -4: return MEMORYCARD_IO_DENIED;
	case -5: return MEMORYCARD_INVALID_FILE;
	case -8: return MEMORYCARD_CANNOT_REPLACE;
	}

	return iResult < -9 ? MEMORYCARD_NO_CARD : MEMORYCARD_ERROR;
}

/*
========================
MemoryCard_MakeDirectory
========================
*/
int MemoryCard_MakeDirectory( int iSlot, const char* pszPath )
{
	if (mcMkDir(iSlot, 0, pszPath))
		return MEMORYCARD_ERROR;

	int iResult = MemoryCard_Wait();

	if (iResult == -3)
		return MEMORYCARD_NO_SPACE;

	return MemoryCard_PathResult(iResult);
}

/*
=================
MemoryCard_Rename
=================
*/
int MemoryCard_Rename( int iSlot, const char* pszPath, const char* pszName )
{
	if (mcRename(iSlot, 0, pszPath, pszName))
		return MEMORYCARD_ERROR;

	int iResult = MemoryCard_Wait();

	if (iResult < -9)
		return MEMORYCARD_NO_CARD;

	if (iResult == -2)
		return MEMORYCARD_NOT_FORMATTED;

	if (iResult == -4)
		return MEMORYCARD_DENIED;

	return iResult == 0 ? MEMORYCARD_SUCCESS : MEMORYCARD_ERROR;
}

/*
====================
MemoryCard_FindFirst
====================
*/
int MemoryCard_FindFirst( int iSlot, const char* pszPath, int* pSearch, char* pszName )
{
	int iSearch;

	for (iSearch = 0; iSearch < MEMORYCARD_SEARCHES; iSearch++)
	{
		if (g_MemoryCardSearch[iSearch].fFree == 1)
			break;
	}

	if (iSearch == MEMORYCARD_SEARCHES)
		return MEMORYCARD_NO_SEARCH;

	memory_card_search_t* pEntry = &g_MemoryCardSearch[iSearch];

	if (mcGetDir(iSlot, 0, pszPath, 0, MEMORYCARD_SEARCH_ENTRIES, pEntry->pEntries))
		return MEMORYCARD_ERROR;

	int iResult = MemoryCard_Wait();

	if (iResult > 0)
	{
		pEntry->fFree = 0;
		pEntry->iPort = iSlot;
		pEntry->iSlot = 0;
		strcpy(pEntry->szPath, pszPath);
		pEntry->iCount = iResult;
		pEntry->iCurrent = 0;
		*pSearch = iSearch;
		strcpy(pszName, (const char*)pEntry->pEntries[0].EntryName);
		return MEMORYCARD_SUCCESS;
	}

	if (!iResult)
		*pSearch = -1;

	return MemoryCard_PathResult(iResult);
}

/*
===================
MemoryCard_FindNext
===================
*/
int MemoryCard_FindNext( int iSearch, int* pFound, char* pszName )
{
	memory_card_search_t* pEntry = &g_MemoryCardSearch[iSearch];

	*pFound = 0;
	pEntry->iCurrent++;

	if (pEntry->iCurrent >= pEntry->iCount)
	{
		if (pEntry->iCount != MEMORYCARD_SEARCH_ENTRIES)
			return MEMORYCARD_SUCCESS;

		if (mcGetDir(pEntry->iPort, pEntry->iSlot, pEntry->szPath, 1, MEMORYCARD_SEARCH_ENTRIES, pEntry->pEntries))
			return MEMORYCARD_ERROR;

		int iResult = MemoryCard_Wait();

		if (iResult <= 0)
			return MemoryCard_PathResult(iResult);

		pEntry->iCount = iResult;
		pEntry->iCurrent = 0;
	}

	strcpy(pszName, (const char*)pEntry->pEntries[pEntry->iCurrent].EntryName);
	*pFound = 1;
	return MEMORYCARD_SUCCESS;
}

/*
====================
MemoryCard_FindClose
====================
*/
void MemoryCard_FindClose( int iSearch )
{
	g_MemoryCardSearch[iSearch].fFree = 1;
}

/*
======================
MemoryCard_GetFileSize
======================
*/
int MemoryCard_GetFileSize( int iSlot, const char* pszPath, int* pLength )
{
	if (mcGetDir(iSlot, 0, pszPath, 0, 1, &g_MemoryCardFileInfo))
		return MEMORYCARD_ERROR;

	int iResult = MemoryCard_Wait();
	*pLength = iResult > 0 ? g_MemoryCardFileInfo.FileSizeByte : 0;
	return iResult > 0 ? MEMORYCARD_SUCCESS : MemoryCard_PathResult(iResult);
}

/*
=====================
MemoryCard_FileExists
=====================
*/
int MemoryCard_FileExists( int iSlot, const char* pszPath )
{
	int iLength;

	return MemoryCard_GetFileSize(iSlot, pszPath, &iLength) == MEMORYCARD_SUCCESS;
}

/*
===================
MemoryCard_ReadFile
===================
*/
int MemoryCard_ReadFile( int iSlot, const char* pszPath, int iLength, void* pBuffer )
{
	int iFile, iRead;

	if (MemoryCard_Open(iSlot, pszPath, 0, MEMORYCARD_READ, &iFile) || iFile == -1)
		return 0;

	int fRead = !MemoryCard_Read(iFile, pBuffer, iLength, &iRead) && iRead == iLength;

	if (MemoryCard_Close(iFile))
		fRead = 0;

	return fRead;
}

/*
====================
MemoryCard_WriteFile
====================
*/
int MemoryCard_WriteFile( int iSlot, const char* pszPath, int iLength, const void* pBuffer )
{
	int iFile, iWritten;

	if (MemoryCard_Open(iSlot, pszPath, 1, MEMORYCARD_WRITE, &iFile) || iFile == -1)
		return 0;

	int fWritten = !MemoryCard_Write(iFile, pBuffer, iLength, &iWritten) && iWritten == iLength;

	if (MemoryCard_Close(iFile))
		fWritten = 0;

	return fWritten;
}

/*
=======================
MemoryCard_SetDirectory
=======================
*/
void MemoryCard_SetDirectory( const char* pszExecutable )
{
	if (!pszExecutable)
		pszExecutable = "";

	char szExecutable[256];
	strncpy(szExecutable, pszExecutable, sizeof(szExecutable) - 1);
	szExecutable[sizeof(szExecutable) - 1] = 0;

	for (char* p = szExecutable; *p; p++)
		*p = tolower((unsigned char)*p);

	if (strstr(pszExecutable, ".elf"))
	{
		strcpy(g_szMemoryCardDirectory, "BASLUS-20066");
		return;
	}

	const char* pszPrefix = "BASLUS-";
	char* pszSerial = strstr(szExecutable, "slus");

	if (!pszSerial)
	{
		pszPrefix = "BESLES-";
		pszSerial = strstr(szExecutable, "sles");
	}

	if (!pszSerial)
	{
		pszPrefix = "BISLPS-";
		pszSerial = strstr(szExecutable, "slps");
	}

	if (!pszSerial || strlen(pszSerial) < 11)
	{
		strcpy(g_szMemoryCardDirectory, "BASLUS-20066");
		return;
	}

	strcpy(g_szMemoryCardDirectory, pszPrefix);
	strncat(g_szMemoryCardDirectory, pszSerial + 5, 3);
	strncat(g_szMemoryCardDirectory, pszSerial + 9, 2);
}

/*
===============
MemoryCard_Init
===============
*/
void MemoryCard_Init( const char* pszExecutable )
{
	g_fMemoryCardInitialized = 0;

	if (mcInit(MC_TYPE_MC) >= 0)
	{
		for (int i = 0; i < MEMORYCARD_SEARCHES; i++)
		{
			g_MemoryCardSearch[i].pEntries = (sceMcTblGetDir*)memalign(MEMORYCARD_DIRECTORY_ALIGN, MEMORYCARD_SEARCH_ENTRIES * sizeof(sceMcTblGetDir));
			g_MemoryCardSearch[i].fFree = g_MemoryCardSearch[i].pEntries != NULL;
		}

		g_pMemoryCardInfo = (memory_card_info_t*)calloc(MEMORYCARD_SLOTS, sizeof(memory_card_info_t));
		g_fMemoryCardInitialized = g_pMemoryCardInfo != NULL;
		MemoryCard_Update();
	}

	Cvar_RegisterVariable(&memoryCardInSlot1);
	Cvar_RegisterVariable(&memoryCardInSlot2);
	MemoryCard_SetDirectory(pszExecutable);
}

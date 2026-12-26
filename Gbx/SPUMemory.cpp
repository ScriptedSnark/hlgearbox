#include "SPUMemory.h"
#include <stdlib.h>
#include "Jade/Memory.h"

#define SPU_MEMORY_START	0x15040
#define SPU_MEMORY_SIZE		0x100000
#define SPU_MEMORY_ALIGNMENT	64

#define SPU_TRACK_VALID		0x01
#define SPU_TRACK_FREE		0x02

struct SPUMemoryTrack
{
	unsigned int iAddress;
	unsigned int iSize;
	SPUMemoryTrack* pNext;
	SPUMemoryTrack* pPrev;
	SPUMemoryTrack* pNextFree;
	SPUMemoryTrack* pPrevFree;
	unsigned char iFlags;
};

struct SPUMemoryBank
{
	unsigned int iPoolSize;

	unsigned long long iAllocated;
	SPUMemoryTrack* pFirst;
	unsigned int iStart;
	unsigned int iEnd;
	int iState;
};

int g_fSPUMemoryInitialized;
SPUMemoryTrack* gSPUMembankFreeList;
SPUMemoryBank gSPUMembank;

extern "C"
{
	void* FS_Open( const char* pszName, const char* pszMode );
	void FS_Close( void* pFile );
	int FS_FPrintf( void* pFile, const char* pszFormat, ... );
}

void SPUMemory_InsertFree( SPUMemoryTrack* pTrack );
void SPUMemory_RemoveFree( SPUMemoryTrack* pTrack );
void SPUMemory_Split( unsigned int iSize, SPUMemoryTrack* pTrack );
void SPUMemory_Merge( SPUMemoryTrack* pTrack );
SPUMemoryAddress SPUMemory_AllocBlock( unsigned int iSize );
void SPUMemory_FreeBlock( SPUMemoryAddress* pAddress );
int SPUMemory_IsAddressValid( SPUMemoryAddress* pAddress );
void SPUMemory_Report( const char* pszName );
void SPUMemory_Dump( void* pFile );
unsigned int SPUMemory_Align( unsigned int iSize );

/*
==============
SPUMemory_Init
==============
*/
void SPUMemory_Init( void )
{
	gSPUMembank.iPoolSize = SPU_MEMORY_SIZE;
	gSPUMembank.iState = 2;
	gSPUMembank.iAllocated = 0;

	SPUMemoryTrack* pTrack = (SPUMemoryTrack*)malloc(sizeof(SPUMemoryTrack));

	gSPUMembank.iState = 2;
	gSPUMembank.iStart = SPU_MEMORY_START;
	gSPUMembank.iEnd = gSPUMembank.iPoolSize + gSPUMembank.iStart;
	gSPUMembank.pFirst = pTrack;

	pTrack->iAddress = gSPUMembank.iStart;
	pTrack->iSize = gSPUMembank.iPoolSize;
	pTrack->pPrev = NULL;
	pTrack->pNext = NULL;
	pTrack->pNextFree = NULL;
	pTrack->pPrevFree = NULL;
	pTrack->iFlags = 0xff;
	SPUMemory_InsertFree(pTrack);

	g_fSPUMemoryInitialized = 1;
	gSPUMembank.iState = 1;
}

/*
===============
SPUMemory_Alloc
===============
*/
SPUMemoryAddress SPUMemory_Alloc( unsigned int iSize )
{
	SPUMemoryAddress address;

	iSize = SPUMemory_Align(iSize);
	if (iSize)
	{
		address = SPUMemory_AllocBlock(iSize);

		if (!SPUMemory_IsAddressValid(&address))
			SPUMemory_Report("SPUOutOfMemoryReport.txt");
	}
	else
	{
		address.iAddress = 0;
		address.pTrack = NULL;
	}

	return address;
}

/*
==============
SPUMemory_Free
==============
*/
void SPUMemory_Free( SPUMemoryAddress* pAddress )
{
	if (pAddress->iAddress && (pAddress->pTrack->iFlags & SPU_TRACK_VALID))
		SPUMemory_FreeBlock(pAddress);
}

/*
========================
SPUMemory_IsAddressValid
========================
*/
int SPUMemory_IsAddressValid( SPUMemoryAddress* pAddress )
{
	return pAddress->iAddress >= gSPUMembank.iStart && pAddress->iAddress < gSPUMembank.iEnd;
}

/*
================
SPUMemory_Report
================
*/
void SPUMemory_Report( const char* pszName )
{
	void* pFile = FS_Open(pszName, "w");

	SPUMemory_Dump(pFile);
	FS_Close(pFile);
}

/*
====================
SPUMemory_AllocBlock
====================
*/
SPUMemoryAddress SPUMemory_AllocBlock( unsigned int iSize )
{
	SPUMemoryTrack* pTrack = gSPUMembankFreeList;
	SPUMemoryAddress address;

	gSPUMembank.iState = 0;
	address.iAddress = 0;
	address.pTrack = NULL;

	for (; pTrack; pTrack = pTrack->pNextFree)
	{
		if (pTrack->iSize >= iSize)
		{
			SPUMemory_Split(iSize, pTrack);
			address.iAddress = pTrack->iAddress;
			address.pTrack = pTrack;
			gSPUMembank.iAllocated += pTrack->iSize;
			break;
		}
	}

	gSPUMembank.iState = 1;
	return address;
}

/*
===================
SPUMemory_FreeBlock
===================
*/
void SPUMemory_FreeBlock( SPUMemoryAddress* pAddress )
{
	gSPUMembank.iState = 0;
	SPUMemory_Merge(pAddress->pTrack);
	gSPUMembank.iState = 1;
}

/*
===============
SPUMemory_Split
===============
*/
void SPUMemory_Split( unsigned int iSize, SPUMemoryTrack* pTrack )
{
	if (iSize < pTrack->iSize)
	{
		SPUMemoryTrack* pTail = (SPUMemoryTrack*)malloc(sizeof(SPUMemoryTrack));

		pTail->iFlags = 0xff;
		pTail->iAddress = pTrack->iAddress + iSize;
		pTail->pPrev = pTrack;
		pTail->iSize = pTrack->iSize - iSize;
		pTail->pNext = pTrack->pNext;
		pTail->pNextFree = NULL;
		pTail->pPrevFree = NULL;
		SPUMemory_InsertFree(pTail);

		pTrack->pNext = pTail;

		if (pTail->pNext)
			pTail->pNext->pPrev = pTail;

		pTrack->iSize = iSize;
	}

	pTrack->iFlags = 0xfd;
	SPUMemory_RemoveFree(pTrack);
}

/*
===============
SPUMemory_Merge
===============
*/
void SPUMemory_Merge( SPUMemoryTrack* pTrack )
{
	gSPUMembank.iAllocated -= pTrack->iSize;

	if (pTrack->pPrev && (pTrack->pPrev->iFlags & SPU_TRACK_FREE))
	{
		SPUMemory_RemoveFree(pTrack->pPrev);
		pTrack->pPrev->pNext = pTrack->pNext;

		if (pTrack->pNext)
			pTrack->pNext->pPrev = pTrack->pPrev;

		pTrack->pPrev->iSize += pTrack->iSize;
		pTrack = pTrack->pPrev;
	}

	if (pTrack->pNext && (pTrack->pNext->iFlags & SPU_TRACK_FREE))
	{
		SPUMemory_RemoveFree(pTrack->pNext);
		pTrack->iSize += pTrack->pNext->iSize;

		if (pTrack->pNext->pNext)
			pTrack->pNext->pNext->pPrev = pTrack;

		pTrack->pNext = pTrack->pNext->pNext;
	}

	pTrack->iFlags |= SPU_TRACK_FREE;
	SPUMemory_InsertFree(pTrack);
}

/*
====================
SPUMemory_InsertFree
====================
*/
void SPUMemory_InsertFree( SPUMemoryTrack* pTrack )
{
	pTrack->pNextFree = gSPUMembankFreeList;

	if (gSPUMembankFreeList)
		gSPUMembankFreeList->pPrevFree = pTrack;

	gSPUMembankFreeList = pTrack;
}

/*
====================
SPUMemory_RemoveFree
====================
*/
void SPUMemory_RemoveFree( SPUMemoryTrack* pTrack )
{
	if (pTrack == gSPUMembankFreeList)
	{
		gSPUMembankFreeList = pTrack->pNextFree;
		pTrack->pPrevFree = NULL;
	}

	if (pTrack->pPrevFree)
		pTrack->pPrevFree->pNextFree = pTrack->pNextFree;

	if (pTrack->pNextFree)
		pTrack->pNextFree->pPrevFree = pTrack->pPrevFree;

	pTrack->pNextFree = NULL;
	pTrack->pPrevFree = NULL;
}

/*
==============
SPUMemory_Dump
==============
*/
void SPUMemory_Dump( void* pFile )
{
	int iAllocations = 0, iFreeBlocks = 0, iBlocks = 0;
	int iUsed = 0, iFree = 0, iTotal = 0;

	FS_FPrintf(pFile, "---------------------------------------------------------------------------\r\n");
	FS_FPrintf(pFile, "BANK:  PoolSize[%d]  Allocated memory[%d]  sizeof(struct SPUMemoryTrack)[%d]\r\n",
		gSPUMembank.iPoolSize, (int)gSPUMembank.iAllocated, (int)sizeof(SPUMemoryTrack));

	SPUMemoryTrack* pTrack;

	for (pTrack = gSPUMembank.pFirst; pTrack; pTrack = pTrack->pNext)
	{
		iBlocks++;

		if (pTrack->iFlags & SPU_TRACK_FREE)
		{
			FS_FPrintf(pFile, "  Free Memory:  Size[%7d]\r\n", pTrack->iSize);
			iTotal += pTrack->iSize;
		}
		else
		{
			FS_FPrintf(pFile, "  Memory leak:  Size[%7d]", pTrack->iSize);
			iAllocations++;
			iTotal += pTrack->iSize;
			FS_FPrintf(pFile, "\r\n");
			iUsed += pTrack->iSize;
		}

		if (pTrack->iFlags & SPU_TRACK_FREE)
			iFree += pTrack->iSize;
	}

	FS_FPrintf(pFile, "\r\n--Free Memory List (gSPUMembankFreeList)--\r\n");

	for (pTrack = gSPUMembankFreeList; pTrack; pTrack = pTrack->pNextFree)
	{
		FS_FPrintf(pFile, "  Free Memory:  Size[%7d] NextFree[%p]  LastFree[%p]]\r\n",
			pTrack->iSize, (void*)pTrack->pNextFree, (void*)pTrack->pPrevFree);
		iFreeBlocks++;
	}

	FS_FPrintf(pFile, "----Total for pool [%d] allocations, taking up [%d] bytes.  Unallocated[%d].\r\n", iAllocations, iUsed, iFree);
	FS_FPrintf(pFile, "----Cardinality of Free List[%d]  Cardinality of Membank[%d]\r\n", iFreeBlocks, iBlocks);
	FS_FPrintf(pFile, "------ACCOUNTED FOR[%d]\r\n\r\n", iTotal);
}

/*
===============
SPUMemory_Align
===============
*/
unsigned int SPUMemory_Align( unsigned int iSize )
{
	if (iSize)
	{
		if (iSize < SPU_MEMORY_ALIGNMENT)
			return SPU_MEMORY_ALIGNMENT;

		if (iSize & (SPU_MEMORY_ALIGNMENT - 1))
			iSize += SPU_MEMORY_ALIGNMENT - (iSize & (SPU_MEMORY_ALIGNMENT - 1));
	}

	return iSize;
}

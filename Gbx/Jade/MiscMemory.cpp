#include "Memory.h"
#include "Buffer.h"
#include "String.h"
#include "../Kernel.h"
#include <ctype.h>
#include <stdio.h>

#define MEMORY_ALIGNMENT		16
#define MEMORY_HINT_DEPTH		32
#define MEMORY_REPORT_DATA		256
#define MEMORY_TAG_SIZE			1008

#define MEMORY_TRACK_VALID		0x01
#define MEMORY_TRACK_FREE		0x02

struct MemoryTrack
{
	int iChecksum;
	int iSize;
	MemoryTrack* pNext;
	MemoryTrack* pPrev;
	MemoryTrack* pNextFree;
	MemoryTrack* pPrevFree;
	char iHint;
	short iTagSize;
	unsigned char iFlags;
} __attribute__((aligned(16)));

struct MemoryBank
{
	int iPoolSize;
	unsigned long long iAllocated;
	MemoryTrack* pFirst;
	void* pEnd;
	int iState;
};

int g_iMiscMemoryGuard = -1;
unsigned char g_fMiscMemoryInitialized;
MemoryTrack* gMiscMembankFreeListHead;
MemoryTrack* gMiscMembankFreeListTail;
int g_iMiscMemoryHints[MEMORY_HINT_DEPTH];
int g_iMiscMemoryHintDepth;
int g_fMiscMemoryCheck;
MemoryBank gMiscMembank;

void MiscMemory_Init( int size );
void MiscMemory_Verify( void );
void* MiscMemory_Alloc( int size );
void* MiscMemory_AllocSystem( int size );
void MiscMemory_InsertFree( MemoryTrack* pTrack );
void MiscMemory_RemoveFree( MemoryTrack* pTrack );
void MiscMemory_Free( void* buffer );
MemoryTrack* MiscMemory_Split( int size, MemoryTrack* pTrack );
void MiscMemory_Merge( MemoryTrack* pTrack );
void MiscMemory_ReportBank( void* pFile );
void MiscMemory_ReportRaw( void* pFile );
int MiscMemory_Checksum( MemoryTrack* pTrack );
int MiscMemory_Align( int size );
void MiscMemory_Print( const char* text );

/*
===================
Jade_InitMiscMemory
===================
*/
unsigned int Jade_InitMiscMemory( int size )
{
	if (!g_fMiscMemoryInitialized)
	{
		g_fMiscMemoryInitialized = 1;
		gMiscMembank.iState = 2;
		MiscMemory_Init(size);
		return MEMORY_OK;
	}

	if (gMiscMembank.iState == 3)
		return MEMORY_ERROR_INITIALIZED;

	return MEMORY_ERROR_STATE;
}

/*
=======================
Jade_ShutdownMiscMemory
=======================
*/
unsigned int Jade_ShutdownMiscMemory( void )
{
	if (!g_fMiscMemoryInitialized)
		return MEMORY_ERROR_UNAVAILABLE;

	g_fMiscMemoryInitialized = 0;
	gMiscMembank.iState = 2;
	Jade_Free(gMiscMembank.pFirst);
	gMiscMembank.pEnd = NULL;
	gMiscMembank.pFirst = NULL;
	return MEMORY_OK;
}

/*
===============
Jade_MiscMalloc
===============
*/
void* Jade_MiscMalloc( int size )
{
	void* buffer = NULL;

	if (g_fMiscMemoryCheck == 1)
		Jade_CheckMemory();

	size = MiscMemory_Align(size);

	if (size && g_fMiscMemoryInitialized && gMiscMembank.iState)
		buffer = MiscMemory_Alloc(size);

	if (g_fMiscMemoryCheck == 1)
		Jade_CheckMemory();

	return buffer;
}

/*
==================
Jade_MiscMallocTag
==================
*/
void* Jade_MiscMallocTag( int size, const char* tag )
{
	void* buffer = NULL;

	if (g_fMiscMemoryCheck == 1)
		Jade_CheckMemory();

	size = MiscMemory_Align(size);

	if (size && g_fMiscMemoryInitialized)
	{
		buffer = MiscMemory_Alloc(size);

		if (!Jade_IsMemoryValid(buffer))
			MiscMemory_Print("Damnit.. returning bad pntr");
	}

	if (g_fMiscMemoryCheck == 1)
		Jade_CheckMemory();

	return buffer;
}

/*
===================
Jade_MiscMallocFile
===================
*/
void* Jade_MiscMallocFile( int size, const char* file, int line )
{
	return Jade_Malloc(size);
}

/*
======================
MiscMemory_AlignBuffer
======================
*/
static void* MiscMemory_AlignBuffer( char* buffer, int align )
{
	char* aligned;

	if (!buffer)
		return NULL;

	aligned = buffer + align - (unsigned int)buffer % align;
	aligned[-1] = aligned - buffer;
	return aligned;
}

/*
======================
Jade_MiscAlignedMalloc
======================
*/
void* Jade_MiscAlignedMalloc( int size, int align )
{
	return MiscMemory_AlignBuffer((char*)Jade_MiscMalloc(size + align), align);
}

/*
=========================
Jade_MiscAlignedMallocTag
=========================
*/
void* Jade_MiscAlignedMallocTag( int size, int align, const char* tag )
{
	return MiscMemory_AlignBuffer((char*)Jade_MiscMallocTag(size + align, tag), align);
}

/*
==========================
Jade_MiscAlignedMallocFile
==========================
*/
void* Jade_MiscAlignedMallocFile( int size, int align, const char* file, int line )
{
	return MiscMemory_AlignBuffer((char*)Jade_MiscMallocFile(size + align, file, line), align);
}

/*
====================
Jade_MiscAlignedFree
====================
*/
void Jade_MiscAlignedFree( void* buffer )
{
	if (buffer)
		Jade_MiscFree((char*)buffer - ((unsigned char*)buffer)[-1]);
}

/*
===============
Jade_MiscCalloc
===============
*/
void* Jade_MiscCalloc( int count, int size )
{
	void* buffer = Jade_MiscMalloc(count * size);

	if (buffer)
		Jade_SetBuffer(buffer, 0, count * size);

	return buffer;
}

/*
==================
Jade_MiscCallocTag
==================
*/
void* Jade_MiscCallocTag( int count, int size, const char* tag )
{
	void* buffer = Jade_MiscMallocTag(count * size, tag);

	if (buffer)
		Jade_SetBuffer(buffer, 0, count * size);

	return buffer;
}

/*
===================
Jade_MiscCallocFile
===================
*/
void* Jade_MiscCallocFile( int count, int size, const char* file, int line )
{
	void* buffer = Jade_MiscMallocFile(count * size, file, line);

	if (buffer)
		Jade_SetBuffer(buffer, 0, count * size);

	return buffer;
}

/*
================
Jade_MiscRealloc
================
*/
void* Jade_MiscRealloc( void* buffer, int size )
{
	void* result = NULL;

	size = MiscMemory_Align(size);

	if (!buffer)
		return Jade_MiscMalloc(size);

	MemoryTrack* pOld = (MemoryTrack*)buffer - 1;

	if (pOld->iFlags & MEMORY_TRACK_VALID)
	{
		result = MiscMemory_Alloc(size + pOld->iTagSize);

		if (!result)
			return NULL;

		MemoryTrack* pNew = (MemoryTrack*)result - 1;

		pNew->iTagSize = pOld->iTagSize;
		pNew->iSize -= pNew->iTagSize;
		Jade_CopyBuffer((char*)result + pNew->iSize, (char*)buffer + pOld->iSize, pOld->iTagSize);
		Jade_CopyBuffer(result, buffer, pOld->iSize < pNew->iSize ? pOld->iSize : pNew->iSize);
		pNew->iChecksum = MiscMemory_Checksum(pNew);
	}

	Jade_MiscFree(buffer);
	return result;
}

/*
===================
Jade_MiscReallocTag
===================
*/
void* Jade_MiscReallocTag( void* buffer, int size, const char* tag )
{
	void* result = NULL;
	int length = 0;

	size = MiscMemory_Align(size);

	if (!buffer)
		return Jade_MiscMallocTag(size, tag);

	if (tag)
		length = strlen(tag);

	MemoryTrack* pOld = (MemoryTrack*)buffer - 1;

	if (pOld->iFlags & MEMORY_TRACK_VALID)
	{
		result = MiscMemory_Alloc(size + MiscMemory_Align(length));

		if (!result)
			return NULL;

		MemoryTrack* pNew = (MemoryTrack*)result - 1;

		pNew->iTagSize = length;
		pNew->iSize -= pNew->iTagSize;
		Jade_CopyBuffer((char*)result + pNew->iSize, tag, length);
		Jade_CopyBuffer(result, buffer, pOld->iSize < pNew->iSize ? pOld->iSize : pNew->iSize);
		pNew->iChecksum = MiscMemory_Checksum(pNew);
	}

	Jade_MiscFree(buffer);
	return result;
}

/*
====================
Jade_MiscReallocFile
====================
*/
void* Jade_MiscReallocFile( void* buffer, int size, const char* file, int line )
{
	char number[16];
	char tag[MEMORY_TAG_SIZE];
	int i = 0, start = 0;

	Jade_IntToString(line, number, 10);

	if (file)
	{
		for (; file[i]; i++)
		{
			tag[i - start] = file[i];

			if (file[i] == '\\' || file[i] == '/')
				start = i + 1;
		}
	}

	strcpy(tag + i - start, number);
	return Jade_MiscReallocTag(buffer, size, tag);
}

/*
=============
Jade_MiscFree
=============
*/
void Jade_MiscFree( void* buffer )
{
	if (!buffer)
		return;

	MemoryTrack* pTrack = (MemoryTrack*)buffer - 1;

	if (pTrack->iFlags & MEMORY_TRACK_VALID)
	{
		if (g_fMiscMemoryCheck == 1)
			Jade_CheckMemory();

		if (g_fMiscMemoryInitialized)
			MiscMemory_Free(buffer);
		else
			MiscMemory_Print("Attempted to free memory (which was created inside the membank) after the membank was shutdown");

		if (g_fMiscMemoryCheck == 1)
			Jade_CheckMemory();
	}
}

/*
===========================
Jade_GetAllocatedMiscMemory
===========================
*/
unsigned int Jade_GetAllocatedMiscMemory( int* allocated )
{
	if (!allocated)
		return MEMORY_ERROR_PARAMETER;

	if (!g_fMiscMemoryInitialized)
		return MEMORY_ERROR_UNAVAILABLE;

	*allocated = (int)gMiscMembank.iAllocated;
	return MEMORY_OK;
}

/*
======================
Jade_SetMiscMemoryHint
======================
*/
void Jade_SetMiscMemoryHint( int hint )
{
	g_iMiscMemoryHints[g_iMiscMemoryHintDepth] = hint;
}

/*
=======================
Jade_PushMiscMemoryHint
=======================
*/
void Jade_PushMiscMemoryHint( void )
{
	g_iMiscMemoryHints[g_iMiscMemoryHintDepth + 1] = g_iMiscMemoryHints[g_iMiscMemoryHintDepth];
	g_iMiscMemoryHintDepth++;
}

/*
======================
Jade_PopMiscMemoryHint
======================
*/
void Jade_PopMiscMemoryHint( void )
{
	g_iMiscMemoryHintDepth--;
}

/*
==========================
Jade_ToggleMiscMemoryCheck
==========================
*/
void Jade_ToggleMiscMemoryCheck( void )
{
	g_fMiscMemoryCheck ^= 1;
}

/*
=====================
Jade_ReportMiscMemory
=====================
*/
unsigned int Jade_ReportMiscMemory( const char* name )
{
	char rawName[256];
	void* pFile = FS_Open(name, "w");

	if (!pFile)
		return MEMORY_ERROR_PARAMETER;

	if (g_fMiscMemoryInitialized)
	{
		sprintf(rawName, "raw_%s", name);
		void* pRawFile = FS_Open(rawName, "w");

		MiscMemory_ReportBank(pFile);

		if (pRawFile)
		{
			MiscMemory_ReportRaw(pRawFile);
			FS_Close(pRawFile);
		}
	}

	FS_Close(pFile);
	return MEMORY_OK;
}

/*
======================
Jade_GetMiscMemorySize
======================
*/
unsigned int Jade_GetMiscMemorySize( void* buffer, int* size )
{
	if (!buffer)
	{
		*size = 0;
		return MEMORY_OK;
	}

	MemoryTrack* pTrack = (MemoryTrack*)buffer - 1;

	if (pTrack->iFlags & MEMORY_TRACK_VALID)
	{
		if (!g_fMiscMemoryInitialized)
		{
			MiscMemory_Print("attempted to determine the size of a membank pntr, while the membank was not available");
			return MEMORY_ERROR_UNAVAILABLE;
		}

		*size = pTrack->iSize;
	}
	else
		return MEMORY_ERROR_PARAMETER;

	return MEMORY_OK;
}

/*
======================
Jade_IsMiscMemoryValid
======================
*/
int Jade_IsMiscMemoryValid( void* buffer )
{
	if (buffer >= (void*)gMiscMembank.pFirst && buffer < (void*)gMiscMembank.pEnd)
	{
		MemoryTrack* pTrack = (MemoryTrack*)buffer - 1;

		return pTrack->iChecksum == MiscMemory_Checksum(pTrack);
	}

	return 0;
}

/*
===============
MiscMemory_Init
===============
*/
void MiscMemory_Init( int size )
{
	gMiscMembank.iPoolSize = size;
	gMiscMembank.iAllocated = 0;
	gMiscMembank.iState = 2;

	MemoryTrack* pTrack = (MemoryTrack*)MiscMemory_AllocSystem(size);

	gMiscMembank.pFirst = pTrack;
	gMiscMembank.pEnd = (char*)pTrack + size;

	pTrack->iFlags = 0xff;
	pTrack->pPrev = NULL;
	pTrack->pNext = NULL;
	pTrack->iTagSize = 0;
	pTrack->iSize = gMiscMembank.iPoolSize - sizeof(MemoryTrack);
	pTrack->pNextFree = NULL;
	pTrack->pPrevFree = NULL;

	gMiscMembankFreeListHead = NULL;
	gMiscMembankFreeListTail = NULL;
	MiscMemory_InsertFree(pTrack);
	pTrack->iChecksum = MiscMemory_Checksum(pTrack);
	gMiscMembank.iState = 1;
}

/*
=================
MiscMemory_Verify
=================
*/
void MiscMemory_Verify( void )
{
	MemoryTrack* pTrack;

	gMiscMembank.iState = 0;

	for (pTrack = gMiscMembank.pFirst; pTrack; pTrack = pTrack->pNext)
	{
		if (pTrack->iChecksum != MiscMemory_Checksum(pTrack))
			MiscMemory_Print("Membank Corrupt");
	}

	for (pTrack = gMiscMembankFreeListHead; pTrack; pTrack = pTrack->pNextFree)
	{
		if (pTrack->iChecksum != MiscMemory_Checksum(pTrack))
			MiscMemory_Print("Membank Corrupt");
	}

	gMiscMembank.iState = 1;
}

/*
================
MiscMemory_Alloc
================
*/
void* MiscMemory_Alloc( int size )
{
	MemoryTrack* pTrack;
	void* buffer = NULL;
	int hint = g_iMiscMemoryHints[g_iMiscMemoryHintDepth];

	gMiscMembank.iState = 0;

	if (hint == MEMORY_DONT_CARE || hint == MEMORY_SHORT_LIVED)
	{
		pTrack = gMiscMembankFreeListHead;

		while (pTrack && pTrack->iSize < size)
			pTrack = pTrack->pNextFree;
	}
	else
	{
		pTrack = gMiscMembankFreeListTail;

		while (pTrack && pTrack->iSize < size)
			pTrack = pTrack->pPrevFree;
	}

	if (pTrack)
	{
		pTrack = MiscMemory_Split(size, pTrack);
		pTrack->iChecksum = MiscMemory_Checksum(pTrack);
		buffer = pTrack + 1;
		gMiscMembank.iAllocated += pTrack->iSize;
		pTrack->iHint = g_iMiscMemoryHints[g_iMiscMemoryHintDepth];
	}

	gMiscMembank.iState = 1;

	return buffer;
}

/*
======================
MiscMemory_AllocSystem
======================
*/
void* MiscMemory_AllocSystem( int size )
{
	return Jade_Malloc(size);
}

/*
=====================
MiscMemory_InsertFree
=====================
*/
void MiscMemory_InsertFree( MemoryTrack* pTrack )
{
	MemoryTrack* pOther;

	for (pOther = pTrack->pPrev; pOther; pOther = pOther->pPrev)
	{
		if (pOther->iFlags & MEMORY_TRACK_FREE)
		{
			pTrack->pPrevFree = pOther;
			pOther->pNextFree = pTrack;
			break;
		}
	}

	if (!gMiscMembankFreeListHead || pTrack < gMiscMembankFreeListHead)
		gMiscMembankFreeListHead = pTrack;

	for (pOther = pTrack->pNext; pOther; pOther = pOther->pNext)
	{
		if (pOther->iFlags & MEMORY_TRACK_FREE)
		{
			pTrack->pNextFree = pOther;
			pOther->pPrevFree = pTrack;
			break;
		}
	}

	if (!gMiscMembankFreeListTail || pTrack > gMiscMembankFreeListTail)
		gMiscMembankFreeListTail = pTrack;
}

/*
=====================
MiscMemory_RemoveFree
=====================
*/
void MiscMemory_RemoveFree( MemoryTrack* pTrack )
{
	if (pTrack == gMiscMembankFreeListHead)
	{
		gMiscMembankFreeListHead = pTrack->pNextFree;

		if (gMiscMembankFreeListHead)
			gMiscMembankFreeListHead->pPrevFree = NULL;
	}

	if (pTrack == gMiscMembankFreeListTail)
	{
		gMiscMembankFreeListTail = pTrack->pPrevFree;

		if (gMiscMembankFreeListTail)
			gMiscMembankFreeListTail->pNextFree = NULL;
	}

	if (pTrack->pPrevFree)
		pTrack->pPrevFree->pNextFree = pTrack->pNextFree;

	if (pTrack->pNextFree)
		pTrack->pNextFree->pPrevFree = pTrack->pPrevFree;

	pTrack->pNextFree = NULL;
	pTrack->pPrevFree = NULL;
}

/*
===============
MiscMemory_Free
===============
*/
void MiscMemory_Free( void* buffer )
{
	MemoryTrack* pTrack = (MemoryTrack*)buffer - 1;

	gMiscMembank.iState = 0;
	MiscMemory_Merge(pTrack);
	pTrack->iChecksum = MiscMemory_Checksum(pTrack);
	gMiscMembank.iState = 1;
}

/*
================
MiscMemory_Split
================
*/
MemoryTrack* MiscMemory_Split( int size, MemoryTrack* pTrack )
{
	MemoryTrack* pUsed = pTrack;
	int hint;

	if (g_fMiscMemoryCheck == 1)
		Jade_CheckMemory();

	if (pTrack->iSize <= size + (int)sizeof(MemoryTrack))
	{
		pUsed->iFlags = (pUsed->iFlags | MEMORY_TRACK_VALID) & ~MEMORY_TRACK_FREE;
		MiscMemory_RemoveFree(pUsed);
		pUsed->iTagSize = 0;
		pUsed->iChecksum = MiscMemory_Checksum(pUsed);
		if (g_fMiscMemoryCheck == 1)
		Jade_CheckMemory();

		return pUsed;
	}

	hint = g_iMiscMemoryHints[g_iMiscMemoryHintDepth];

	if (hint == MEMORY_DONT_CARE || hint == MEMORY_SHORT_LIVED)
	{
		MemoryTrack* pRest = (MemoryTrack*)((char*)pTrack + size + sizeof(MemoryTrack));

		pRest->iTagSize = 0;
		pRest->iSize = pTrack->iSize - size - sizeof(MemoryTrack);
		pRest->pPrev = pTrack;
		pRest->pNext = pTrack->pNext;

		if (pRest->pNext)
			pRest->pNext->pPrev = pRest;

		pRest->pNextFree = NULL;
		pRest->pPrevFree = NULL;
		pRest->iFlags = 0xff;

		pUsed->iSize = size;
		pUsed->pNext = pRest;
		pUsed->iFlags = 0xfd;

		MiscMemory_RemoveFree(pUsed);
		MiscMemory_InsertFree(pRest);
		pUsed->iChecksum = MiscMemory_Checksum(pUsed);
		pRest->iChecksum = MiscMemory_Checksum(pRest);
	}
	else
	{
		pTrack->iSize -= size + sizeof(MemoryTrack);
		pTrack->iChecksum = MiscMemory_Checksum(pTrack);

		pUsed = (MemoryTrack*)((char*)pTrack + pTrack->iSize + sizeof(MemoryTrack));
		pUsed->iTagSize = 0;
		pUsed->pPrev = pTrack;
		pUsed->pNext = pTrack->pNext;

		if (pUsed->pNext)
			pUsed->pNext->pPrev = pUsed;

		pUsed->pNextFree = NULL;
		pUsed->pPrevFree = NULL;
		pTrack->pNext = pUsed;
		pUsed->iSize = size;
		pUsed->iFlags = 0xfd;
		pUsed->iChecksum = MiscMemory_Checksum(pUsed);
	}

	if (g_fMiscMemoryCheck == 1)
		Jade_CheckMemory();

	return pUsed;
}

/*
================
MiscMemory_Merge
================
*/
void MiscMemory_Merge( MemoryTrack* pTrack )
{
	if (g_fMiscMemoryCheck == 1)
		Jade_CheckMemory();

	if (pTrack->iChecksum != MiscMemory_Checksum(pTrack))
		MiscMemory_Print("Membank Corrupt");

	gMiscMembank.iAllocated -= pTrack->iSize + pTrack->iTagSize;

	if (pTrack->pPrev && (pTrack->pPrev->iFlags & MEMORY_TRACK_FREE))
	{
		MemoryTrack* pPrev = pTrack->pPrev;

		MiscMemory_RemoveFree(pPrev);
		pPrev->pNext = pTrack->pNext;

		if (pTrack->pNext)
			pTrack->pNext->pPrev = pPrev;

		pPrev->iSize += sizeof(MemoryTrack) + pTrack->iSize + pTrack->iTagSize;
		pTrack = pPrev;
	}

	if (pTrack->pNext && (pTrack->pNext->iFlags & MEMORY_TRACK_FREE))
	{
		MemoryTrack* pNext = pTrack->pNext;

		MiscMemory_RemoveFree(pNext);
		pTrack->iSize += sizeof(MemoryTrack) + pNext->iSize + pNext->iTagSize;

		if (pNext->pNext)
			pNext->pNext->pPrev = pTrack;

		pTrack->pNext = pNext->pNext;
	}

	pTrack->iFlags |= MEMORY_TRACK_FREE;
	pTrack->iChecksum = MiscMemory_Checksum(pTrack);
	MiscMemory_InsertFree(pTrack);
	pTrack->iSize += pTrack->iTagSize;
	pTrack->iTagSize = 0;
	pTrack->iChecksum = MiscMemory_Checksum(pTrack);
	if (g_fMiscMemoryCheck == 1)
		Jade_CheckMemory();
}

/*
=====================
MiscMemory_ReportBank
=====================
*/
void MiscMemory_ReportBank( void* pFile )
{
	char tag[MEMORY_TAG_SIZE];
	MemoryTrack* pTrack;
	const char* pszHint;
	int iAllocations = 0, iUsed = 0, iTagsSize = 0, iFreeTracks = 0;
	int iTracks = 0, iFree = 0, iTags = 0, iTotal = 0;
	int i, iTrackSize;

	FS_FPrintf(pFile, "---------------------------------------------------------------------------\r\n");
	FS_FPrintf(pFile, "BANK:  PoolSize[%d]  Allocated memory[%d]  sizeof(struct MemoryTrack)[%d]\r\n",
		gMiscMembank.iPoolSize, (int)gMiscMembank.iAllocated, sizeof(MemoryTrack));

	for (pTrack = gMiscMembank.pFirst; pTrack; pTrack = pTrack->pNext)
	{
		iTracks++;
		iTrackSize = pTrack->iSize + pTrack->iTagSize + sizeof(MemoryTrack);
		iTotal += iTrackSize;

		if (!(pTrack->iFlags & MEMORY_TRACK_FREE))
		{
			iAllocations++;

			if (pTrack->iTagSize > 0)
			{
				iTags++;
				Jade_CopyBuffer(tag, (char*)(pTrack + 1) + pTrack->iSize, pTrack->iTagSize);
				tag[pTrack->iTagSize] = 0;
				iTagsSize += pTrack->iTagSize;
			}
			else
				strcpy(tag, "UNDESCRIBED");

			if (pTrack->iHint == MEMORY_DONT_CARE)
				pszHint = "DONT_CARE";
			else if (pTrack->iHint == MEMORY_SHORT_LIVED)
				pszHint = "SHORT_LIVED";
			else
				pszHint = "LONG_LIVED";

			FS_FPrintf(pFile, "  Memory leak:  Size[%7d]  TagSize[%7d]  Tag[%25s]  TotalTrackSize[%7d]  Hint[%s]",
				pTrack->iSize, pTrack->iTagSize, tag, iTrackSize, pszHint);

			if (pTrack->iSize < MEMORY_REPORT_DATA)
			{
				FS_FPrintf(pFile, "  Data[");

				for (i = 0; i < pTrack->iSize - 1; i++)
				{
					char c = ((char*)(pTrack + 1))[i];

					if (!isgraph((unsigned char)c) && c != ' ')
						break;

					FS_FPrintf(pFile, "%c", c);
				}

				FS_FPrintf(pFile, "]");
			}

			FS_FPrintf(pFile, "\r\n");
			iUsed += pTrack->iSize;
		}
		else
		{
			FS_FPrintf(pFile, "  Free Memory:  Size[%7d]  TagSize[%7d]                                  TotalTrackSize[%7d]\r\n",
				pTrack->iSize, pTrack->iTagSize, iTrackSize);
			iFree += pTrack->iSize;
		}
	}

	FS_FPrintf(pFile, "\r\n--Free Memory List (gMembankFreeListHead)--\r\n");

	for (pTrack = gMiscMembankFreeListHead; pTrack; pTrack = pTrack->pNextFree)
	{
		FS_FPrintf(pFile, "  Free Memory:  Size[%7d]  TagSize[%7d]  This[%p]  NextFree[%p]  LastFree[%p]  TotalTrackSize[%7d]\r\n",
			pTrack->iSize, pTrack->iTagSize, pTrack, pTrack->pNextFree, pTrack->pPrevFree,
			pTrack->iSize + pTrack->iTagSize + sizeof(MemoryTrack));
		iFreeTracks++;
	}

	FS_FPrintf(pFile, "----Total for pool [%d] allocations, taking up [%d] bytes.  Unallocated[%d].  Tags [%d] took up [%d] bytes\r\n",
		iAllocations, iUsed, iFree, iTags, iTagsSize);
	FS_FPrintf(pFile, "----Cardinality of Free List[%d]  Cardinality of Membank[%d]\r\n", iFreeTracks, iTracks);
	FS_FPrintf(pFile, "------ACCOUNTED FOR[%d]\r\n\r\n", iTotal);
}

/*
====================
MiscMemory_ReportRaw
====================
*/
void MiscMemory_ReportRaw( void* pFile )
{
	char tag[MEMORY_TAG_SIZE];
	MemoryTrack* pTrack;

	for (pTrack = gMiscMembank.pFirst; pTrack; pTrack = pTrack->pNext)
	{
		int iTrackSize = pTrack->iSize + pTrack->iTagSize + sizeof(MemoryTrack);

		if (pTrack->iFlags & MEMORY_TRACK_FREE)
		{
			FS_FPrintf(pFile, "0\t%d\t\t%d\r\n", pTrack->iSize, iTrackSize);
			continue;
		}

		if (pTrack->iTagSize > 0)
		{
			Jade_CopyBuffer(tag, (char*)(pTrack + 1) + pTrack->iSize, pTrack->iTagSize);
			tag[pTrack->iTagSize] = 0;
		}
		else
			strcpy(tag, "UNDESCRIBED");

		FS_FPrintf(pFile, "1\t%d\t%s\t%d", pTrack->iSize, tag, iTrackSize);
		FS_FPrintf(pFile, "\r\n");
	}
}

/*
===================
MiscMemory_Checksum
===================
*/
int MiscMemory_Checksum( MemoryTrack* pTrack )
{
	int iSum = g_iMiscMemoryGuard - sizeof(MemoryTrack) - (int)pTrack;

	iSum -= pTrack->iFlags;
	iSum -= pTrack->iSize;

	if (pTrack->iTagSize > 0)
	{
		iSum -= pTrack->iTagSize;
		iSum -= ((char*)(pTrack + 1))[pTrack->iSize];
	}

	return iSum;
}

/*
================
MiscMemory_Align
================
*/
int MiscMemory_Align( int size )
{
	if (size <= 0)
		return size;

	if (size < MEMORY_ALIGNMENT)
		return MEMORY_ALIGNMENT;

	if (size & (MEMORY_ALIGNMENT - 1))
		size = size / MEMORY_ALIGNMENT * MEMORY_ALIGNMENT + MEMORY_ALIGNMENT;

	return size;
}

/*
================
MiscMemory_Print
================
*/
void MiscMemory_Print( const char* text )
{
}

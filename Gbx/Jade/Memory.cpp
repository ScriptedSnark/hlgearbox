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

struct SystemMemoryTrack
{
	int iSize;
	short iTagSize;
	SystemMemoryTrack* pNext;
	SystemMemoryTrack* pPrev;
	int iReserved[3];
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

int g_iMemoryGuard = -1;
unsigned char g_fMemoryInitialized;
void* g_pOutOfMemoryReport;
SystemMemoryTrack* gSysAllocListHead;
MemoryTrack* gMembankFreeListHead;
MemoryTrack* gMembankFreeListTail;
int gNumSysAllocs;
int g_iMemoryHints[MEMORY_HINT_DEPTH];
int g_iMemoryHintDepth;
int g_fMemoryCheck = 1;
MemoryBank gMembank;

unsigned int Memory_OutOfMemory( void );
void Memory_Init( int size );
void Memory_Verify( void );
void* Memory_Alloc( int size );
void* Memory_AllocSystem( int size );
void Memory_LinkFree( MemoryTrack* pTrack, MemoryTrack* pPrevFree, MemoryTrack* pNextFree );
void Memory_InsertFree( MemoryTrack* pTrack );
void Memory_RemoveFree( MemoryTrack* pTrack );
void Memory_Free( void* buffer );
void Memory_FreeSystem( void* buffer );
MemoryTrack* Memory_Split( int size, MemoryTrack* pTrack );
void Memory_Merge( MemoryTrack* pTrack );
int Memory_IsSystem( void* buffer );
void Memory_ReportSystem( void* pFile );
void Memory_ReportBank( void* pFile );
void Memory_ReportRaw( void* pFile );
int Memory_Checksum( MemoryTrack* pTrack );
int Memory_Align( int size );
void Memory_Print( const char* text );

/*
============
operator new
============
*/
void* operator new( size_t size )
{
	return Jade_Malloc(size);
}

/*
===============
operator delete
===============
*/
void operator delete( void* buffer ) noexcept
{
	Jade_Free(buffer);
}

/*
===============
Jade_InitMemory
===============
*/
unsigned int Jade_InitMemory( int size )
{
	if (!g_fMemoryInitialized)
	{
		g_fMemoryInitialized = 1;
		gMembank.iState = 2;
		Memory_Init(size);
		return MEMORY_OK;
	}

	if (gMembank.iState == 3)
		return MEMORY_ERROR_INITIALIZED;

	return MEMORY_ERROR_STATE;
}

/*
===================
Jade_ShutdownMemory
===================
*/
unsigned int Jade_ShutdownMemory( void )
{
	if (!g_fMemoryInitialized)
		return MEMORY_ERROR_UNAVAILABLE;

	g_fMemoryInitialized = 0;
	gMembank.iState = 2;
	Jade_Free(gMembank.pFirst);
	gMembank.pEnd = NULL;
	gMembank.pFirst = NULL;
	return MEMORY_OK;
}

/*
===========
Jade_Malloc
===========
*/
void* Jade_Malloc( int size )
{
	void* buffer = NULL;

	Jade_CheckMemory();
	size = Memory_Align(size);

	if (size && g_fMemoryInitialized && gMembank.iState)
	{
		buffer = Memory_Alloc(size);

		if (!Jade_IsMemoryValid(buffer))
			Memory_Print("Damnit.. returning bad pntr");
	}

	Jade_CheckMemory();
	return buffer;
}

/*
==============
Jade_MallocTag
==============
*/
void* Jade_MallocTag( int size, const char* tag )
{
	void* buffer = NULL;

	Jade_CheckMemory();
	size = Memory_Align(size);

	if (size && g_fMemoryInitialized)
	{
		buffer = Memory_Alloc(size);

		if (!Jade_IsMemoryValid(buffer))
			Memory_Print("Damnit.. returning bad pntr");
	}

	Jade_CheckMemory();
	return buffer;
}

/*
===============
Jade_MallocFile
===============
*/
void* Jade_MallocFile( int size, const char* file, int line )
{
	return Jade_Malloc(size);
}

/*
==================
Memory_AlignBuffer
==================
*/
static void* Memory_AlignBuffer( char* buffer, int align )
{
	char* aligned;

	if (!buffer)
		return NULL;

	aligned = buffer + align - (unsigned int)buffer % align;
	aligned[-1] = aligned - buffer;
	return aligned;
}

/*
==================
Jade_AlignedMalloc
==================
*/
void* Jade_AlignedMalloc( int size, int align )
{
	return Memory_AlignBuffer((char*)Jade_Malloc(size + align), align);
}

/*
=====================
Jade_AlignedMallocTag
=====================
*/
void* Jade_AlignedMallocTag( int size, int align, const char* tag )
{
	return Memory_AlignBuffer((char*)Jade_MallocTag(size + align, tag), align);
}

/*
======================
Jade_AlignedMallocFile
======================
*/
void* Jade_AlignedMallocFile( int size, int align, const char* file, int line )
{
	return Memory_AlignBuffer((char*)Jade_MallocFile(size + align, file, line), align);
}

/*
================
Jade_AlignedFree
================
*/
void Jade_AlignedFree( void* buffer )
{
	if (buffer)
		Jade_Free((char*)buffer - ((unsigned char*)buffer)[-1]);
}

/*
===========
Jade_Calloc
===========
*/
void* Jade_Calloc( int count, int size )
{
	void* buffer = Jade_Malloc(count * size);

	if (buffer)
		Jade_SetBuffer(buffer, 0, count * size);

	return buffer;
}

/*
==============
Jade_CallocTag
==============
*/
void* Jade_CallocTag( int count, int size, const char* tag )
{
	void* buffer = Jade_MallocTag(count * size, tag);

	if (buffer)
		Jade_SetBuffer(buffer, 0, count * size);

	return buffer;
}

/*
===============
Jade_CallocFile
===============
*/
void* Jade_CallocFile( int count, int size, const char* file, int line )
{
	void* buffer = Jade_MallocFile(count * size, file, line);

	if (buffer)
		Jade_SetBuffer(buffer, 0, count * size);

	return buffer;
}

/*
============
Jade_Realloc
============
*/
void* Jade_Realloc( void* buffer, int size )
{
	void* result = NULL;

	size = Memory_Align(size);

	if (!buffer)
		return Jade_Malloc(size);

	MemoryTrack* pOld = (MemoryTrack*)buffer - 1;

	if (pOld->iFlags & MEMORY_TRACK_VALID)
	{
		result = Memory_Alloc(size + pOld->iTagSize);

		if (!result)
			return NULL;

		MemoryTrack* pNew = (MemoryTrack*)result - 1;

		pNew->iTagSize = pOld->iTagSize;
		pNew->iSize -= pNew->iTagSize;
		Jade_CopyBuffer((char*)result + pNew->iSize, (char*)buffer + pOld->iSize, pOld->iTagSize);
		Jade_CopyBuffer(result, buffer, pOld->iSize < pNew->iSize ? pOld->iSize : pNew->iSize);
		pNew->iChecksum = Memory_Checksum(pNew);
	}

	Jade_Free(buffer);
	return result;
}

/*
===============
Jade_ReallocTag
===============
*/
void* Jade_ReallocTag( void* buffer, int size, const char* tag )
{
	void* result = NULL;
	int length = 0;

	size = Memory_Align(size);

	if (!buffer)
		return Jade_MallocTag(size, tag);

	if (tag)
		length = strlen(tag);

	MemoryTrack* pOld = (MemoryTrack*)buffer - 1;

	if (pOld->iFlags & MEMORY_TRACK_VALID)
	{
		result = Memory_Alloc(size + Memory_Align(length));

		if (!result)
			return NULL;

		MemoryTrack* pNew = (MemoryTrack*)result - 1;

		pNew->iTagSize = length;
		pNew->iSize -= pNew->iTagSize;
		Jade_CopyBuffer((char*)result + pNew->iSize, tag, length);
		Jade_CopyBuffer(result, buffer, pOld->iSize < pNew->iSize ? pOld->iSize : pNew->iSize);
		pNew->iChecksum = Memory_Checksum(pNew);
	}

	Jade_Free(buffer);
	return result;
}

/*
================
Jade_ReallocFile
================
*/
void* Jade_ReallocFile( void* buffer, int size, const char* file, int line )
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
	return Jade_ReallocTag(buffer, size, tag);
}

/*
=========
Jade_Free
=========
*/
void Jade_Free( void* buffer )
{
	if (!buffer)
		return;

	MemoryTrack* pTrack = (MemoryTrack*)buffer - 1;

	if (pTrack->iFlags & MEMORY_TRACK_VALID)
	{
		Jade_CheckMemory();

		if (g_fMemoryInitialized)
			Memory_Free(buffer);
		else
			Memory_Print("Attempted to free memory (which was created inside the membank) after the membank was shutdown");

		Jade_CheckMemory();
	}
	else
		Memory_FreeSystem(buffer);
}

/*
=======================
Jade_GetAllocatedMemory
=======================
*/
unsigned int Jade_GetAllocatedMemory( int* allocated )
{
	if (!allocated)
		return MEMORY_ERROR_PARAMETER;

	if (!g_fMemoryInitialized)
		return MEMORY_ERROR_UNAVAILABLE;

	*allocated = (int)gMembank.iAllocated;
	return MEMORY_OK;
}

/*
==================
Jade_SetMemoryHint
==================
*/
void Jade_SetMemoryHint( int hint )
{
	g_iMemoryHints[g_iMemoryHintDepth] = hint;
}

/*
===================
Jade_PushMemoryHint
===================
*/
void Jade_PushMemoryHint( void )
{
	g_iMemoryHints[g_iMemoryHintDepth + 1] = g_iMemoryHints[g_iMemoryHintDepth];
	g_iMemoryHintDepth++;
}

/*
==================
Jade_PopMemoryHint
==================
*/
void Jade_PopMemoryHint( void )
{
	g_iMemoryHintDepth--;
}

/*
================
Jade_CheckMemory
================
*/
void Jade_CheckMemory( void )
{
}

/*
===================
Jade_SetMemoryCheck
===================
*/
void Jade_SetMemoryCheck( int check )
{
	g_fMemoryCheck = check == 1;
}

/*
======================
Jade_ToggleMemoryCheck
======================
*/
void Jade_ToggleMemoryCheck( void )
{
	g_fMemoryCheck ^= 1;
}

/*
=================
Jade_ReportMemory
=================
*/
unsigned int Jade_ReportMemory( const char* name )
{
	char rawName[256];
	void* pFile = FS_Open(name, "w");

	if (!pFile)
		return MEMORY_ERROR_PARAMETER;

	if (g_fMemoryInitialized)
	{
		Memory_ReportBank(pFile);
		Memory_ReportSystem(pFile);
	}

	FS_Close(pFile);

	sprintf(rawName, "raw_%s", name);
	pFile = FS_Open(rawName, "w");

	if (!pFile)
		return MEMORY_ERROR_PARAMETER;

	if (g_fMemoryInitialized)
		Memory_ReportRaw(pFile);

	FS_Close(pFile);
	return MEMORY_OK;
}

/*
=======================
Jade_GetMemoryTrackSize
=======================
*/
int Jade_GetMemoryTrackSize( void )
{
	return sizeof(MemoryTrack);
}

/*
==========================
Jade_OpenOutOfMemoryReport
==========================
*/
unsigned int Jade_OpenOutOfMemoryReport( const char* name )
{
	if (!name)
		return MEMORY_ERROR_PARAMETER;

	if (!g_fMemoryInitialized)
		return MEMORY_ERROR_UNAVAILABLE;

	Jade_PushMemoryHint();
	Jade_SetMemoryHint(MEMORY_LONG_LIVED);
	g_pOutOfMemoryReport = FS_Open(name, "w");
	Jade_PopMemoryHint();
	return MEMORY_OK;
}

/*
==================
Jade_GetMemorySize
==================
*/
unsigned int Jade_GetMemorySize( void* buffer, int* size )
{
	if (!buffer)
	{
		*size = 0;
		return MEMORY_OK;
	}

	MemoryTrack* pTrack = (MemoryTrack*)buffer - 1;

	if (pTrack->iFlags & MEMORY_TRACK_VALID)
	{
		if (!g_fMemoryInitialized)
		{
			Memory_Print("attempted to determine the size of a membank pntr, while the membank was not available");
			return MEMORY_ERROR_UNAVAILABLE;
		}

		*size = pTrack->iSize;
	}
	else
		*size = ((SystemMemoryTrack*)pTrack)->iSize;

	return MEMORY_OK;
}

/*
==================
Jade_IsMemoryValid
==================
*/
int Jade_IsMemoryValid( void* buffer )
{
	if (buffer >= (void*)gMembank.pFirst && buffer < (void*)gMembank.pEnd)
	{
		MemoryTrack* pTrack = (MemoryTrack*)buffer - 1;

		return pTrack->iChecksum == Memory_Checksum(pTrack);
	}

	return Memory_IsSystem(buffer);
}

/*
==================
Memory_OutOfMemory
==================
*/
unsigned int Memory_OutOfMemory( void )
{
	if (!g_pOutOfMemoryReport)
		return MEMORY_ERROR_PARAMETER;

	if (g_fMemoryInitialized)
	{
		Memory_ReportBank(g_pOutOfMemoryReport);
		Memory_ReportRaw(g_pOutOfMemoryReport);
	}

	Memory_ReportSystem(g_pOutOfMemoryReport);
	FS_Close(g_pOutOfMemoryReport);
	g_pOutOfMemoryReport = NULL;
	return MEMORY_OK;
}

/*
===========
Memory_Init
===========
*/
void Memory_Init( int size )
{
	Jade_InitSystemMemory();

	gMembank.iPoolSize = size;
	gMembank.iAllocated = 0;
	gMembank.iState = 2;

	MemoryTrack* pTrack = (MemoryTrack*)Memory_AllocSystem(size);

	gMembank.pFirst = pTrack;
	gMembank.pEnd = (char*)pTrack + size;

	pTrack->iFlags = 0xff;
	pTrack->pPrev = NULL;
	pTrack->pNext = NULL;
	pTrack->iTagSize = 0;
	pTrack->iSize = gMembank.iPoolSize - sizeof(MemoryTrack);
	pTrack->pNextFree = NULL;
	pTrack->pPrevFree = NULL;

	gMembankFreeListHead = NULL;
	gMembankFreeListTail = NULL;
	Memory_InsertFree(pTrack);
	pTrack->iChecksum = Memory_Checksum(pTrack);
	gMembank.iState = 1;
}

/*
=============
Memory_Verify
=============
*/
void Memory_Verify( void )
{
	MemoryTrack* pTrack;

	gMembank.iState = 0;

	for (pTrack = gMembank.pFirst; pTrack; pTrack = pTrack->pNext)
	{
		if (pTrack->iChecksum != Memory_Checksum(pTrack))
			Memory_Print("Membank Corrupt");
	}

	for (pTrack = gMembankFreeListHead; pTrack; pTrack = pTrack->pNextFree)
	{
		if (pTrack->iChecksum != Memory_Checksum(pTrack))
			Memory_Print("Membank Corrupt");
	}

	gMembank.iState = 1;
}

/*
============
Memory_Alloc
============
*/
void* Memory_Alloc( int size )
{
	MemoryTrack* pTrack;
	void* buffer = NULL;
	int hint = g_iMemoryHints[g_iMemoryHintDepth];

	gMembank.iState = 0;

	if (hint == MEMORY_DONT_CARE || hint == MEMORY_SHORT_LIVED)
	{
		pTrack = gMembankFreeListHead;

		while (pTrack && pTrack->iSize < size)
			pTrack = pTrack->pNextFree;
	}
	else
	{
		pTrack = gMembankFreeListTail;

		while (pTrack && pTrack->iSize < size)
			pTrack = pTrack->pPrevFree;
	}

	if (pTrack)
	{
		pTrack = Memory_Split(size, pTrack);
		pTrack->iChecksum = Memory_Checksum(pTrack);
		buffer = pTrack + 1;
		gMembank.iAllocated += pTrack->iSize;
		pTrack->iHint = g_iMemoryHints[g_iMemoryHintDepth];
	}

	gMembank.iState = 1;

	if (!buffer)
		Memory_OutOfMemory();

	return buffer;
}

/*
==================
Memory_AllocSystem
==================
*/
void* Memory_AllocSystem( int size )
{
	SystemMemoryTrack* pTrack = (SystemMemoryTrack*)Jade_SystemMalloc(size + sizeof(SystemMemoryTrack));

	pTrack->iSize = size;
	pTrack->iFlags = 0xfc;
	pTrack->iTagSize = 0;
	pTrack->pPrev = NULL;
	pTrack->pNext = gSysAllocListHead;

	if (gSysAllocListHead)
		gSysAllocListHead->pPrev = pTrack;

	gSysAllocListHead = pTrack;
	gNumSysAllocs++;
	return pTrack + 1;
}

/*
===============
Memory_LinkFree
===============
*/
void Memory_LinkFree( MemoryTrack* pTrack, MemoryTrack* pPrevFree, MemoryTrack* pNextFree )
{
	if (pPrevFree)
	{
		pTrack->pPrevFree = pPrevFree;
		pPrevFree->pNextFree = pTrack;
	}

	if (!gMembankFreeListHead || pTrack < gMembankFreeListHead)
		gMembankFreeListHead = pTrack;

	if (pNextFree)
	{
		pTrack->pNextFree = pNextFree;
		pNextFree->pPrevFree = pTrack;
	}

	if (!gMembankFreeListTail || pTrack > gMembankFreeListTail)
		gMembankFreeListTail = pTrack;
}

/*
=================
Memory_InsertFree
=================
*/
void Memory_InsertFree( MemoryTrack* pTrack )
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

	if (!gMembankFreeListHead || pTrack < gMembankFreeListHead)
		gMembankFreeListHead = pTrack;

	for (pOther = pTrack->pNext; pOther; pOther = pOther->pNext)
	{
		if (pOther->iFlags & MEMORY_TRACK_FREE)
		{
			pTrack->pNextFree = pOther;
			pOther->pPrevFree = pTrack;
			break;
		}
	}

	if (!gMembankFreeListTail || pTrack > gMembankFreeListTail)
		gMembankFreeListTail = pTrack;
}

/*
=================
Memory_RemoveFree
=================
*/
void Memory_RemoveFree( MemoryTrack* pTrack )
{
	if (pTrack == gMembankFreeListHead)
	{
		gMembankFreeListHead = pTrack->pNextFree;

		if (gMembankFreeListHead)
			gMembankFreeListHead->pPrevFree = NULL;
	}

	if (pTrack == gMembankFreeListTail)
	{
		gMembankFreeListTail = pTrack->pPrevFree;

		if (gMembankFreeListTail)
			gMembankFreeListTail->pNextFree = NULL;
	}

	if (pTrack->pPrevFree)
		pTrack->pPrevFree->pNextFree = pTrack->pNextFree;

	if (pTrack->pNextFree)
		pTrack->pNextFree->pPrevFree = pTrack->pPrevFree;

	pTrack->pNextFree = NULL;
	pTrack->pPrevFree = NULL;
}

/*
===========
Memory_Free
===========
*/
void Memory_Free( void* buffer )
{
	MemoryTrack* pTrack = (MemoryTrack*)buffer - 1;

	gMembank.iState = 0;
	Memory_Merge(pTrack);
	pTrack->iChecksum = Memory_Checksum(pTrack);
	gMembank.iState = 1;
}

/*
=================
Memory_FreeSystem
=================
*/
void Memory_FreeSystem( void* buffer )
{
	SystemMemoryTrack* pTrack = (SystemMemoryTrack*)buffer - 1;

	if (pTrack == gSysAllocListHead)
		gSysAllocListHead = pTrack->pNext;

	if (pTrack->pPrev)
		pTrack->pPrev->pNext = pTrack->pNext;

	if (pTrack->pNext)
		pTrack->pNext->pPrev = pTrack->pPrev;

	Jade_SystemFree(pTrack);
	gNumSysAllocs--;
}

/*
============
Memory_Split
============
*/
MemoryTrack* Memory_Split( int size, MemoryTrack* pTrack )
{
	MemoryTrack* pUsed = pTrack;
	int hint;

	Jade_CheckMemory();
	if (pTrack->iSize <= size + (int)sizeof(MemoryTrack))
	{
		pUsed->iFlags = (pUsed->iFlags | MEMORY_TRACK_VALID) & ~MEMORY_TRACK_FREE;
		Memory_RemoveFree(pUsed);
		pUsed->iTagSize = 0;
		pUsed->iChecksum = Memory_Checksum(pUsed);
		Jade_CheckMemory();
		return pUsed;
	}

	hint = g_iMemoryHints[g_iMemoryHintDepth];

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

		MemoryTrack* pPrevFree = pUsed->pPrevFree;
		MemoryTrack* pNextFree = pUsed->pNextFree;

		Memory_RemoveFree(pUsed);
		Memory_LinkFree(pRest, pPrevFree, pNextFree);
		pUsed->iChecksum = Memory_Checksum(pUsed);
		pRest->iChecksum = Memory_Checksum(pRest);
	}
	else
	{
		pTrack->iSize -= size + sizeof(MemoryTrack);
		pTrack->iChecksum = Memory_Checksum(pTrack);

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
		pUsed->iChecksum = Memory_Checksum(pUsed);
	}

	Jade_CheckMemory();
	return pUsed;
}

/*
============
Memory_Merge
============
*/
void Memory_Merge( MemoryTrack* pTrack )
{
	Jade_CheckMemory();
	if (pTrack->iChecksum != Memory_Checksum(pTrack))
		Memory_Print("Membank Corrupt");

	gMembank.iAllocated -= pTrack->iSize + pTrack->iTagSize;

	if (pTrack->pPrev && (pTrack->pPrev->iFlags & MEMORY_TRACK_FREE))
	{
		MemoryTrack* pPrev = pTrack->pPrev;

		Memory_RemoveFree(pPrev);
		pPrev->pNext = pTrack->pNext;

		if (pTrack->pNext)
			pTrack->pNext->pPrev = pPrev;

		pPrev->iSize += sizeof(MemoryTrack) + pTrack->iSize + pTrack->iTagSize;
		pTrack = pPrev;
	}

	if (pTrack->pNext && (pTrack->pNext->iFlags & MEMORY_TRACK_FREE))
	{
		MemoryTrack* pNext = pTrack->pNext;

		Memory_RemoveFree(pNext);
		pTrack->iSize += sizeof(MemoryTrack) + pNext->iSize + pNext->iTagSize;

		if (pNext->pNext)
			pNext->pNext->pPrev = pTrack;

		pTrack->pNext = pNext->pNext;
	}

	pTrack->iFlags |= MEMORY_TRACK_FREE;
	pTrack->iChecksum = Memory_Checksum(pTrack);
	Memory_InsertFree(pTrack);
	pTrack->iSize += pTrack->iTagSize;
	pTrack->iTagSize = 0;
	pTrack->iChecksum = Memory_Checksum(pTrack);
	Jade_CheckMemory();
}

/*
===============
Memory_IsSystem
===============
*/
int Memory_IsSystem( void* buffer )
{
	SystemMemoryTrack* pTrack;

	for (pTrack = gSysAllocListHead; pTrack; pTrack = pTrack->pNext)
	{
		if (buffer == pTrack + 1)
			return 1;
	}

	return 0;
}

/*
===================
Memory_ReportSystem
===================
*/
void Memory_ReportSystem( void* pFile )
{
	char tag[MEMORY_TAG_SIZE];
	SystemMemoryTrack* pTrack;
	int iTotal = 0;

	FS_FPrintf(pFile, "---------------------------------------------------------------------------\r\n");
	FS_FPrintf(pFile, "SYSTEM:  gNumSysAllocs[%d]  sizeof(struct SystemMemoryTrack)[%d]\r\n", gNumSysAllocs, sizeof(SystemMemoryTrack));

	for (pTrack = gSysAllocListHead; pTrack; pTrack = pTrack->pNext)
	{
		int iTrackSize = pTrack->iSize + pTrack->iTagSize + sizeof(SystemMemoryTrack);

		if (pTrack->iTagSize > 0)
		{
			Jade_CopyBuffer(tag, (char*)(pTrack + 1) + pTrack->iSize, pTrack->iTagSize);
			tag[pTrack->iTagSize] = 0;
			FS_FPrintf(pFile, "System Level Memory leak:  Size[%7d]  Tag[%s]  TotalTrackSize[%7d]\r\n", pTrack->iSize, tag, iTrackSize);
		}
		else
			FS_FPrintf(pFile, "System Level Memory leak:  Size[%7d]  Undescribed  TotalTrackSize[%7d]\r\n", pTrack->iSize, iTrackSize);

		iTotal += iTrackSize;
	}

	FS_FPrintf(pFile, "------ACCOUNTED FOR[%d]\r\n\r\n", iTotal);
}

/*
=================
Memory_ReportBank
=================
*/
void Memory_ReportBank( void* pFile )
{
	char tag[MEMORY_TAG_SIZE];
	MemoryTrack* pTrack;
	const char* pszHint;
	int iAllocations = 0, iUsed = 0, iTagsSize = 0, iFreeTracks = 0;
	int iTracks = 0, iFree = 0, iTags = 0, iTotal = 0;
	int i, iTrackSize;

	FS_FPrintf(pFile, "---------------------------------------------------------------------------\r\n");
	FS_FPrintf(pFile, "BANK:  PoolSize[%d]  Allocated memory[%d]  sizeof(struct MemoryTrack)[%d]\r\n",
		gMembank.iPoolSize, (int)gMembank.iAllocated, sizeof(MemoryTrack));

	for (pTrack = gMembank.pFirst; pTrack; pTrack = pTrack->pNext)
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

	for (pTrack = gMembankFreeListHead; pTrack; pTrack = pTrack->pNextFree)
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
================
Memory_ReportRaw
================
*/
void Memory_ReportRaw( void* pFile )
{
	char tag[MEMORY_TAG_SIZE];
	MemoryTrack* pTrack;

	for (pTrack = gMembank.pFirst; pTrack; pTrack = pTrack->pNext)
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
===============
Memory_Checksum
===============
*/
int Memory_Checksum( MemoryTrack* pTrack )
{
	int iSum = g_iMemoryGuard - sizeof(MemoryTrack) - (int)pTrack;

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
============
Memory_Align
============
*/
int Memory_Align( int size )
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
============
Memory_Print
============
*/
void Memory_Print( const char* text )
{
}

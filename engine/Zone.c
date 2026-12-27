// zone.c

#include "cmd.h"
#include "common.h"
#include "console.h"
#include "cvar.h"
#include "sys.h"
#include "zone.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "../Gbx/Jade/Memory.h"

#define	DYNAMIC_SIZE	0x20000

#define	ZONEID	0x1d4a11
#define MINFRAGMENT	64

typedef struct memblock_s
{
	int		size;           // including the header and possibly tiny fragments
	int     tag;            // a tag of 0 is a free block
	int     id;        		// should be ZONEID
	struct memblock_s* next, * prev;
	int		pad;			// pad to 64 bit boundary
} memblock_t;

typedef struct
{
	int		size;		// total bytes malloced, including header
	memblock_t	blocklist;		// start / end cap for linked list
	memblock_t* rover;
} memzone_t;

void Cache_FreeLow( int new_low_hunk );
void Cache_FreeHigh( int new_high_hunk );
char* CommatizeNumber( int num, char* pout );

void* FS_Open( const char* path, const char* mode );
void FS_Close( void* file );
int FS_FPrintf( void* file, const char* fmt, ... );

cvar_t	mem_dbgfile = { "mem_dbgfile", ".\\mem.txt" };


/*
==============================================================================

						ZONE MEMORY ALLOCATION

There is never any space between memblocks, and there will never be two
contiguous free memblocks.

The rover can be left pointing at a non-empty block

The zone calls are pretty much only used for small strings and structures,
all big things are allocated on the hunk.
==============================================================================
*/

memzone_t* mainzone;

void Z_ClearZone( memzone_t* zone, int size );


/*
========================
Z_ClearZone
========================
*/
void Z_ClearZone( memzone_t* zone, int size )
{
	memblock_t* block;

// set the entire zone to one free block

	zone->blocklist.next = zone->blocklist.prev = block =
		(memblock_t*)((byte*)zone + sizeof(memzone_t));
	zone->blocklist.tag = 1;	// in use block
	zone->blocklist.id = 0;
	zone->blocklist.size = 0;
	zone->rover = block;

	block->prev = block->next = &zone->blocklist;
	block->tag = 0;			// free block
	block->id = ZONEID;
	block->size = size - sizeof(memzone_t);
}


/*
========================
Z_Free
========================
*/
void Z_Free( void* ptr )
{
	memblock_t* block, * other;

	if (!ptr)
	{
		Sys_Error("Z_Free: NULL pointer");
		return;
	}

	block = (memblock_t*)((byte*)ptr - sizeof(memblock_t));
	if (block->id != ZONEID)
	{
		Sys_Error("Z_Free: freed a pointer without ZONEID");
		return;
	}
	if (block->tag == 0)
	{
		Sys_Error("Z_Free: freed a freed pointer");
		return;
	}

	block->tag = 0;		// mark as free

	other = block->prev;
	if (!other->tag)
	{	// merge with previous free block
		other->size += block->size;
		other->next = block->next;
		other->next->prev = other;
		if (block == mainzone->rover)
			mainzone->rover = other;
		block = other;
	}

	other = block->next;
	if (!other->tag)
	{	// merge the next free block onto the end
		block->size += other->size;
		block->next = other->next;
		block->next->prev = block;
		if (other == mainzone->rover)
			mainzone->rover = block;
	}
}


/*
========================
Z_Malloc
========================
*/
void* Z_Malloc( int size )
{
	void* buf;

	Z_CheckHeap();	// DEBUG
	buf = Z_TagMalloc(size, 1);
	if (!buf)
	{
		Sys_Error("Z_Malloc: failed on allocation of %i bytes", size);
		return NULL;
	}
	Q_memset(buf, 0, size);

	return buf;
}

/*
============
Z_TagMalloc
============
*/
void* Z_TagMalloc( int size, int tag )
{
	int		extra;
	memblock_t* start, * rover, * newmem, * base;

	if (!tag)
	{
		Sys_Error("Z_TagMalloc: tried to use a 0 tag");
		return NULL;
	}

//
// scan through the block list looking for the first free block
// of sufficient size
//
	size += sizeof(memblock_t);	// account for size of block header
	size += 4;					// space for memory trash tester
	size = (size + 7) & ~7;		// align to 8-byte boundary

	base = rover = mainzone->rover;
	start = base->prev;

	do
	{
		if (rover == start)	// scaned all the way around the list
			return NULL;
		if (rover->tag)
			base = rover = rover->next;
		else
			rover = rover->next;
	} while (base->tag || base->size < size);

//
// found a block big enough
//
	extra = base->size - size;
	if (extra > MINFRAGMENT)
	{	// there will be a free fragment after the allocated block
		newmem = (memblock_t*)((byte*)base + size);
		newmem->size = extra;
		newmem->tag = 0;			// free block
		newmem->prev = base;
		newmem->id = ZONEID;
		newmem->next = base->next;
		newmem->next->prev = newmem;
		base->next = newmem;
		base->size = size;
	}

	base->tag = tag;				// no longer a free block

	mainzone->rover = base->next;	// next allocation will start looking here

	base->id = ZONEID;

// marker for memory trash testing
	*(int*)((byte*)base + base->size - 4) = ZONEID;

	return (void*)((byte*)base + sizeof(memblock_t));
}


/*
========================
Z_Print
========================
*/
void Z_Print( memzone_t* zone )
{
	memblock_t* block;

	Con_Printf("zone size: %i  location: %p\n", mainzone->size, mainzone);

	for (block = zone->blocklist.next; ; block = block->next)
	{
		Con_Printf("block:%p    size:%7i    tag:%3i\n",
			block, block->size, block->tag);

		if (block->next == &zone->blocklist)
			break;			// all blocks have been hit
		if ((byte*)block + block->size != (byte*)block->next)
			Con_Printf("ERROR: block size does not touch the next block\n");
		if (block->next->prev != block)
			Con_Printf("ERROR: next block doesn't have proper back link\n");
		if (!block->tag && !block->next->tag)
			Con_Printf("ERROR: two consecutive free blocks\n");
	}
}

/*
========================
Z_CheckHeap
========================
*/
void Z_CheckHeap( void )
{
	memblock_t* block;

	for (block = mainzone->blocklist.next; ; block = block->next)
	{
		if (block->next == &mainzone->blocklist)
			break;			// all blocks have been hit
		if ((byte*)block + block->size != (byte*)block->next)
		{
			Sys_Error("Z_CheckHeap: block size does not touch the next block\n");
			return;
		}
		if (block->next->prev != block)
		{
			Sys_Error("Z_CheckHeap: next block doesn't have proper back link\n");
			return;
		}
		if (!block->tag && !block->next->tag)
		{
			Sys_Error("Z_CheckHeap: two consecutive free blocks\n");
			return;
		}
	}
}

//============================================================================

#define	HUNK_SENTINAL	0x1df001ed

#define HUNK_NAME_LEN 56

typedef struct
{
	int		sentinal;
	int		size;		// including sizeof(hunk_t), -1 = not allocated
	char	name[HUNK_NAME_LEN];
} hunk_t;

#define HUNK_SLOPPY_SIZE 4096

byte* hunk_base;
int		hunk_size;

int		hunk_low_used;
int		hunk_high_used;

int		hunk_tempactive;
int		hunk_tempmark;

int		hunk_sloppy_remaining;
byte* hunk_sloppy;

/*
==============
Hunk_Check

Run consistancy and sentinal trahing checks
==============
*/
void Hunk_Check( void )
{
	hunk_t* h;

	for (h = (hunk_t*)hunk_base; (byte*)h != hunk_base + hunk_low_used;)
	{
		if (h->sentinal != HUNK_SENTINAL)
		{
			Sys_Error("Hunk_Check: trahsed sentinal");
			return;
		}
		if (h->size < 16 || h->size + (byte*)h - hunk_base > hunk_size)
		{
			Sys_Error("Hunk_Check: bad size");
			return;
		}
		h = (hunk_t*)((byte*)h + h->size);
	}
}

/*
==============
Hunk_Print

If "all" is specified, every single allocation is printed.
Otherwise, allocations with the same name will be totaled up before printing.
==============
*/
void Hunk_Print( int all )
{
	hunk_t* h, * next, * endlow, * starthigh, * endhigh;
	int		count, sum;
	int		totalblocks;
	char	name[HUNK_NAME_LEN + 1];
	void* file;
	char commabuf[50];

	name[HUNK_NAME_LEN] = 0;

	file = FS_Open("HunkReport.txt", "w");
	if (!file)
		return;

	count = 0;
	sum = 0;
	totalblocks = 0;

	h = (hunk_t*)hunk_base;
	endlow = (hunk_t*)(hunk_base + hunk_low_used);
	starthigh = (hunk_t*)(hunk_base + hunk_size - hunk_high_used);
	endhigh = (hunk_t*)(hunk_base + hunk_size);

	FS_FPrintf(file, "          :%16.16s total hunk size\r\n", CommatizeNumber(hunk_size, commabuf));
	FS_FPrintf(file, "-------------------------\r\n");

	while (1)
	{
	//
	// skip to the high hunk if done with low hunk
	//
		if (h == endlow)
		{
			FS_FPrintf(file, "-------------------------\r\n");
			FS_FPrintf(file, "          :%16.16s REMAINING\r\n", CommatizeNumber(hunk_size - hunk_low_used - hunk_high_used, commabuf));
			FS_FPrintf(file, "-------------------------\r\n");
			h = starthigh;
		}

	//
	// if totally done, break
	//
		if (h == endhigh)
			break;

	//
	// run consistancy checks
	//
		if (h->sentinal != HUNK_SENTINAL)
			Sys_Error("Hunk_Check: trahsed sentinal");
		if (h->size < 16 || h->size + (byte*)h - hunk_base > hunk_size)
			Sys_Error("Hunk_Check: bad size");

		next = (hunk_t*)((byte*)h + h->size);
		count++;
		totalblocks++;
		sum += h->size;

	//
	// print the single block
	//
		memcpy(name, h->name, HUNK_NAME_LEN);
		if (all)
			FS_FPrintf(file, "%8p :%16.16s %16s\r\n", h, CommatizeNumber(h->size, commabuf), name);

	//
	// print the total
	//
		if (next == endlow || next == endhigh ||
			strncmp(h->name, next->name, HUNK_NAME_LEN))
		{
			if (!all)
				FS_FPrintf(file, "          :%16.16s %16s (TOTAL) (NumAllocs: %d)\r\n", CommatizeNumber(sum, commabuf), name, count);
			count = 0;
			sum = 0;
		}

		h = next;
	}

	FS_FPrintf(file, "-------------------------\r\n");
	FS_FPrintf(file, "%8i total blocks\r\n", totalblocks);

	FS_Close(file);
}

/*
===================
Hunk_AllocName
===================
*/
void* Hunk_AllocName( int size, const char* name )
{
	hunk_t* h;

#ifdef PARANOID
	Hunk_Check();
#endif

	if (size < 0)
	{
		Sys_Error("Hunk_Alloc: bad size: %i", size);
		return NULL;
	}

	size = sizeof(hunk_t) + ((size + 63) & ~63);

	if (hunk_size - hunk_low_used - hunk_high_used < size)
	{
		Sys_Error("Hunk_Alloc: failed on %i bytes", size);
		return NULL;
	}

	h = (hunk_t*)(hunk_base + hunk_low_used);
	hunk_low_used += size;

	Cache_FreeLow(hunk_low_used);

	memset(h, 0, size);

	h->size = size;
	h->sentinal = HUNK_SENTINAL;
	Q_strncpy(h->name, name, sizeof(h->name));
	h->name[sizeof(h->name) - 1] = 0;

	return (void*)(h + 1);
}

/*
===================
Hunk_Alloc
===================
*/
void* Hunk_Alloc( int size )
{
	return Hunk_AllocName(size, "unknown");
}

void Hunk_ClearSloppy( void );

/*
============
Hunk_LowMark
============
*/
int	Hunk_LowMark( void )
{
	Hunk_ClearSloppy();

	return hunk_low_used;
}

/*
==================
Hunk_FreeToLowMark
==================
*/
void Hunk_FreeToLowMark( int mark )
{
	if (mark < 0 || mark > hunk_low_used)
	{
		Sys_Error("Hunk_FreeToLowMark: bad mark %i", mark);
		return;
	}
	Hunk_ClearSloppy();
	hunk_low_used = mark;
}

/*
=============
Hunk_HighMark
=============
*/
int	Hunk_HighMark( void )
{
	if (hunk_tempactive)
	{
		hunk_tempactive = FALSE;
		Hunk_FreeToHighMark(hunk_tempmark);
	}

	return hunk_high_used;
}

/*
===================
Hunk_FreeToHighMark
===================
*/
void Hunk_FreeToHighMark( int mark )
{
	if (hunk_tempactive)
	{
		hunk_tempactive = FALSE;
		Hunk_FreeToHighMark(hunk_tempmark);
	}
	if (mark < 0 || mark > hunk_high_used)
	{
		Sys_Error("Hunk_FreeToHighMark: bad mark %i", mark);
		return;
	}
	hunk_high_used = mark;
}


/*
===================
Hunk_HighAllocName
===================
*/
void* Hunk_HighAllocName( int size, const char* name )
{
	hunk_t* h;

	if (size < 0)
	{
		Sys_Error("Hunk_HighAllocName: bad size: %i", size);
		return NULL;
	}

	if (hunk_tempactive)
	{
		Hunk_FreeToHighMark(hunk_tempmark);
		hunk_tempactive = FALSE;
	}

#ifdef PARANOID
	Hunk_Check();
#endif

	size = sizeof(hunk_t) + ((size + 63) & ~63);

	if (hunk_size - hunk_low_used - hunk_high_used < size)
	{
		Con_Printf("Hunk_HighAlloc: failed on %i bytes\r\n", size);
		return NULL;
	}

	hunk_high_used += size;
	Cache_FreeHigh(hunk_high_used);

	h = (hunk_t*)(hunk_base + hunk_size - hunk_high_used);

	memset(h, 0, size);
	h->size = size;
	h->sentinal = HUNK_SENTINAL;
	Q_strncpy(h->name, name, sizeof(h->name));
	h->name[sizeof(h->name) - 1] = 0;

	return (void*)(h + 1);
}


/*
=================
Hunk_TempAlloc

Return space from the top of the hunk
=================
*/
void* Hunk_TempAlloc( int size )
{
	void* buf;

	size = (size + 63) & ~63;

	if (hunk_tempactive)
	{
		Hunk_FreeToHighMark(hunk_tempmark);
		hunk_tempactive = FALSE;
	}

	hunk_tempmark = Hunk_HighMark();

	buf = Hunk_HighAllocName(size, "temp");

	hunk_tempactive = TRUE;

	return buf;
}

/*
===================
Hunk_AllocSloppy
===================
*/
void* Hunk_AllocSloppy( int size )
{
	byte* buf;

	if (size < 0)
	{
		Sys_Error("Hunk_Alloc: bad size: %i", size);
		return NULL;
	}

	if (!hunk_sloppy || size > hunk_sloppy_remaining)
	{
		hunk_sloppy_remaining = HUNK_SLOPPY_SIZE;
		if (size > hunk_sloppy_remaining)
			hunk_sloppy_remaining = size;

		hunk_sloppy = Hunk_AllocName(hunk_sloppy_remaining, "sloppy");
		if (!hunk_sloppy)
			return NULL;
	}

	buf = hunk_sloppy;
	hunk_sloppy += size;
	hunk_sloppy_remaining -= size;

	return buf;
}

/*
===================
Hunk_ClearSloppy
===================
*/
void Hunk_ClearSloppy( void )
{
	hunk_sloppy = NULL;
	hunk_sloppy_remaining = 0;
}

/*
===============================================================================

CACHE MEMORY

===============================================================================
*/

#define CACHE_MAX_NAME 36
typedef struct cache_system_s
{
	int						size;		// including this header
	cache_user_t* user;
	char					name[CACHE_MAX_NAME];
	struct cache_system_s* prev, * next;
	struct cache_system_s* lru_prev, * lru_next;	// for LRU flushing
	cache_callback_t		callback;
} cache_system_t;

cache_system_t* Cache_TryAlloc( int size, int nobottom );

cache_system_t cache_head;

cache_callback_t cache_alloc_callback;
int		cache_moving;

/*
===========
Cache_Move
===========
*/
void Cache_Move( cache_system_t* c )
{
	cache_system_t* newmem;

	cache_moving = TRUE;

	// we are clearing up space at the bottom, so only allocate it late
	newmem = Cache_TryAlloc(c->size, TRUE);
	if (newmem)
	{
		//Con_Printf("cache_move ok\n");

		if (c->callback)
			c->callback(c->user, 0);

		Q_memcpy(newmem + 1, c + 1, c->size - sizeof(cache_system_t));
		newmem->user = c->user;
		Q_memcpy(newmem->name, c->name, sizeof(newmem->name));
		Cache_Free(c->user);
		newmem->callback = c->callback;
		c->callback = NULL;
		newmem->user->data = (void*)(newmem + 1);

		if (newmem->callback)
			newmem->callback(newmem->user, 1);	// moved
	}
	else
	{
		//Con_Printf("cache_move failed\n");

		Cache_Free(c->user);		// tough luck...
	}

	cache_moving = FALSE;
}

/*
============
Cache_FreeLow

Throw things out until the hunk can be expanded to the given point
============
*/
void Cache_FreeLow( int new_low_hunk )
{
	cache_system_t* c;

	while (1)
	{
		c = cache_head.next;
		if (c == &cache_head)
			return;		// nothing in cache at all
		if ((byte*)c >= hunk_base + new_low_hunk)
			return;		// there is space to grow the hunk
		Cache_Move(c);	// reclaim the space
	}
}

/*
============
Cache_FreeHigh

Throw things out until the hunk can be expanded to the given point
============
*/
void Cache_FreeHigh( int new_high_hunk )
{
	cache_system_t* c, * prev;

	prev = NULL;
	while (1)
	{
		c = cache_head.prev;
		if (c == &cache_head)
			return;		// nothing in cache at all
		if ((byte*)c + c->size <= hunk_base + hunk_size - new_high_hunk)
			return;		// there is space to grow the hunk
		if (c == prev)
			Cache_Free(c->user);	// didn't move out of the way
		else
		{
			Cache_Move(c);	// try to move it
			prev = c;
		}
	}
}

/*
===============
Cache_UnlinkLRU
===============
*/
void Cache_UnlinkLRU( cache_system_t* cs )
{
	if (!cs->lru_next || !cs->lru_prev)
	{
		Sys_Error("Cache_UnlinkLRU: NULL link");
		return;
	}

	cs->lru_next->lru_prev = cs->lru_prev;
	cs->lru_prev->lru_next = cs->lru_next;

	cs->lru_prev = cs->lru_next = NULL;
}

/*
=============
Cache_MakeLRU
=============
*/
void Cache_MakeLRU( cache_system_t* cs )
{
	if (cs->lru_next || cs->lru_prev)
	{
		Sys_Error("Cache_MakeLRU: active link");
		return;
	}

	cache_head.lru_next->lru_prev = cs;
	cs->lru_next = cache_head.lru_next;
	cs->lru_prev = &cache_head;
	cache_head.lru_next = cs;
}

/*
============
Cache_TryAlloc

Looks for a free block of memory between the high and low hunk marks
Size should already include the header and padding
============
*/
cache_system_t* Cache_TryAlloc( int size, int nobottom )
{
	cache_system_t* cs, * newmem;

// is the cache completely empty?

	if (!nobottom && cache_head.prev == &cache_head)
	{
		if (hunk_size - hunk_high_used - hunk_low_used < size)
		{
			Sys_Error("Cache_TryAlloc: %i is greater then free hunk", size);
			return NULL;
		}

		newmem = (cache_system_t*)(hunk_base + hunk_low_used);
		memset(newmem, 0, sizeof(*newmem));
		newmem->size = size;

		cache_head.prev = cache_head.next = newmem;
		newmem->prev = newmem->next = &cache_head;

		Cache_MakeLRU(newmem);
		return newmem;
	}

// search from the bottom up for space

	newmem = (cache_system_t*)(hunk_base + hunk_low_used);
	cs = cache_head.next;

	do
	{
		if (!nobottom || cs != cache_head.next)
		{
			if ((byte*)cs - (byte*)newmem >= size)
			{	// found space
				memset(newmem, 0, sizeof(*newmem));
				newmem->size = size;

				newmem->next = cs;
				newmem->prev = cs->prev;
				cs->prev->next = newmem;
				cs->prev = newmem;

				Cache_MakeLRU(newmem);

				return newmem;
			}
		}

	// continue looking
		newmem = (cache_system_t*)((byte*)cs + cs->size);
		cs = cs->next;

	} while (cs != &cache_head);

// try to allocate one at the very end
	if (hunk_base + hunk_size - hunk_high_used - (byte*)newmem >= size)
	{
		memset(newmem, 0, sizeof(*newmem));
		newmem->size = size;

		newmem->next = &cache_head;
		newmem->prev = cache_head.prev;
		cache_head.prev->next = newmem;
		cache_head.prev = newmem;

		Cache_MakeLRU(newmem);

		return newmem;
	}

	return NULL;		// couldn't allocate
}

/*
============
Cache_Flush

Throw everything out, so new data will be demand cached
============
*/
void Cache_Flush( void )
{
	while (cache_head.next && cache_head.next != &cache_head)
		Cache_Free(cache_head.next->user);	// reclaim the space
}


/*
============
CacheSystemCompare

Used with qsort()
============
*/
static int CacheSystemCompare( const void* ppcs1, const void* ppcs2 )
{
	cache_system_t* pcs1 = *(cache_system_t**)ppcs1;
	cache_system_t* pcs2 = *(cache_system_t**)ppcs2;

	return strcasecmp(pcs1->name, pcs2->name);
}

/*
============
Cache_Print

============
*/
void Cache_Print( void )
{
	cache_system_t* cd;
	cache_system_t* sortarray[512];
	int i = 0, j = 0;
	void* file;
	char commabuf[50];

	file = FS_Open("HLCache Report.txt", "w");
	if (!file)
		return;

	memset(sortarray, 0, sizeof(sortarray));

	FS_FPrintf(file, "\r\nCACHE:\r\n");

	for (cd = cache_head.next; cd != &cache_head; cd = cd->next)
	{
		sortarray[i++] = cd;
	}

	//Sort the array alphabetically
	qsort(sortarray, i, sizeof(cache_system_t*), CacheSystemCompare);

	for (j = 0; j < i; j++)
		FS_FPrintf(file, "%16.16s : %-16s\r\n", CommatizeNumber(sortarray[j]->size, commabuf), sortarray[j]->name);

	FS_Close(file);
}

/*
============
ComparePath1

compares the first directory of two paths...
(so  "foo/bar" will match "foo/fred"
============
*/
int ComparePath1( const char* path1, const char* path2 )
{
	while (*path1 != '/' && *path1 != '\\' && *path1)
	{
		if (*path1 != *path2)
			return 0;
		else
		{
			path1++;
			path2++;
		}
	}
	return 1;
}

/*
============
CommatizeNumber

takes a number, and creates a string of that with commas in the
appropriate places.
============
*/
char* CommatizeNumber( int num, char* pout )
{
	//this is probably more complex than it needs to be.
	int len = 0;
	int i;
	char outbuf[50];
	memset(outbuf, 0, sizeof(outbuf));
	while (num)
	{
		char tempbuf[50];
		int temp = num % 1000;

		num = num / 1000;
		strcpy(tempbuf, outbuf);

		sprintf(outbuf, ",%03i%s", temp, tempbuf);
	}

	len = strlen(outbuf);

	for (i = 0; i < len; i++)				//find first significant digit
	{
		if (outbuf[i] != '0' && outbuf[i] != ',')
			break;
	}

	if (i == len)
		strcpy(pout, "0");
	else
		strcpy(pout, &outbuf[i]);	//copy from i to get rid of the first comma and leading zeros

	return pout;
}

/*
============
Cache_Report

============
*/
void Cache_Report( void )
{
	Con_DPrintf("%4.1f megabyte data cache\r\n", (hunk_size - hunk_high_used - hunk_low_used) / (float)(1024 * 1024));
}

/*
=============
Cache_Compact
=============
*/
void Cache_Compact( void )
{
}

/*
============
Cache_Init

============
*/
void Cache_Init( void )
{
	cache_head.next = cache_head.prev = &cache_head;
	cache_head.lru_next = cache_head.lru_prev = &cache_head;

	cache_moving = FALSE;
}

/*
==============
Cache_Free

Frees the memory and removes it from the LRU list
==============
*/
void Cache_Free( cache_user_t* c )
{
	cache_system_t* cs;

	if (!c->data)
	{
		Sys_Error("Cache_Free: not allocated");
		return;
	}

	cs = ((cache_system_t*)c->data) - 1;

	if (!cache_moving && cs->callback)
	{
		cs->callback(c, 2);
		cs->callback = NULL;
	}

	cs->prev->next = cs->next;
	cs->next->prev = cs->prev;
	cs->next = cs->prev = NULL;

	c->data = NULL;

	Cache_UnlinkLRU(cs);
}

/*
===============
Cache_TotalUsed
===============
*/
int Cache_TotalUsed( void )
{
	cache_system_t* cd;
	int Total = 0;

	for (cd = cache_head.next; cd && cd != &cache_head; cd = cd->next)
		Total += cd->size;

	return Total;
}


/*
==============
Cache_Check
==============
*/
void* Cache_Check( cache_user_t* c )
{
	cache_system_t* cs;

	if (!c->data)
		return NULL;

	cs = ((cache_system_t*)c->data) - 1;

// move to head of LRU
	Cache_UnlinkLRU(cs);
	Cache_MakeLRU(cs);

	return c->data;
}


/*
==============
Cache_Alloc
==============
*/
void* Cache_Alloc( cache_user_t* c, int size, const char* name )
{
	cache_system_t* cs;

	if (c->data)
	{
		Sys_Error("Cache_Alloc: already allocated");
		return NULL;
	}

	if (size <= 0)
	{
		Sys_Error("Cache_Alloc: size %i", size);
		return NULL;
	}

	size = (size + sizeof(cache_system_t) + 15) & ~15;

// find memory for it
	while (1)
	{
		cs = Cache_TryAlloc(size, FALSE);
		if (cs)
		{
			strncpy(cs->name, name, sizeof(cs->name) - 1);
			c->data = cs + 1;
			cs->user = c;
			cs->callback = cache_alloc_callback;
			break;
		}

	// free the least recently used entry
		// assume if it's a locked entry that we've run out.
		if (cache_head.lru_prev == &cache_head)
		{
			Sys_Error("Cache_Alloc: out of memory");
			return NULL;	// not enough memory at all
		}
		Cache_Free(cache_head.lru_prev->user);
	}

	return Cache_Check(c);
}

//============================================================================


/*
============
Hunk_Report_f
============
*/
void Hunk_Report_f( void )
{
	typedef struct hunktotal_s
	{
		char	name[HUNK_NAME_LEN + 1];
		int		size;
		struct hunktotal_s* next;
	} hunktotal_t;

	hunktotal_t* totals = NULL, * total;
	hunk_t* h, * endlow, * starthigh, * endhigh;
	char	buf[50];
	void* file;

	h = (hunk_t*)hunk_base;
	endlow = (hunk_t*)(hunk_base + hunk_low_used);
	starthigh = (hunk_t*)(hunk_base + hunk_size - hunk_high_used);
	endhigh = (hunk_t*)(hunk_base + hunk_size);

	file = FS_Open(mem_dbgfile.string, "w");
	if (!file)
		return;

	FS_FPrintf(file, "\r\n\r\nHunk:\r\n\r\n");

	if (h == endlow)
		h = starthigh;

	while (h != endhigh)
	{
		for (total = totals; total; total = total->next)
		{
			if (!strncmp(total->name, h->name, HUNK_NAME_LEN))
				break;
		}

		if (total)
		{
			total->size += h->size;
		}
		else
		{
			total = (hunktotal_t*)malloc(sizeof(hunktotal_t));
			if (!total)
				break;
			strncpy(total->name, h->name, HUNK_NAME_LEN);
			total->name[HUNK_NAME_LEN] = 0;
			total->size = h->size;
			total->next = totals;
			totals = total;
		}

		h = (hunk_t*)((byte*)h + h->size);
		if (h == endlow)
			h = starthigh;
	}

	while (totals)
	{
		total = totals;
		FS_FPrintf(file, "%16.16s : %16s \r\n", CommatizeNumber(total->size, buf), total->name);
		totals = total->next;
		free(total);
	}

	FS_Close(file);
}

void Cache_Print_Sounds_And_Totals( void );
void Cache_Print_Models_And_Totals( void );

/*
============
Cache_Report_f

============
*/
void Cache_Report_f( void )
{
	Con_Printf("\n\nCache:\n\n");
	Cache_Print();
	Cache_Print_Sounds_And_Totals();
	Cache_Print_Models_And_Totals();
	Cache_Report();
}

/*
============
Zone_Report_f

============
*/
void Zone_Report_f( void )
{
	Con_Printf("\n\nZone:\n\n");
	Z_Print(mainzone);
}

/*
============
Memory_Summary

============
*/
void Memory_Summary( void )
{
	char	buf[50];
	int		used;
	void* file;

	file = FS_Open("MemSummary.txt", "w");
	used = Cache_TotalUsed();
	if (!file)
		return;

	FS_FPrintf(file, "MEMORY SUMMARY:\r\n------------------------------------\r\n");
	FS_FPrintf(file, "\tTotal memory available:    %s\r\n", CommatizeNumber(hunk_size, buf));
	FS_FPrintf(file, "\tTotal used in low hunk:    %s\r\n", CommatizeNumber(hunk_low_used, buf));
	FS_FPrintf(file, "\tTotal used in high hunk:   %s\r\n", CommatizeNumber(hunk_high_used, buf));
	FS_FPrintf(file, "\tTotal cache space:         %s\r\n", CommatizeNumber(hunk_size - hunk_low_used - hunk_high_used, buf));
	FS_FPrintf(file, "\tTotal cache used:          %s\r\n", CommatizeNumber(used, buf));
	FS_FPrintf(file, "\tTotal memory available:    %s\r\n", CommatizeNumber(hunk_size - hunk_low_used - hunk_high_used - used, buf));
	FS_FPrintf(file, "------------------------------------\r\n\r\n");
	FS_Close(file);
}

/*
============
Hunk_Print_f

============
*/
void Hunk_Print_f( void )
{
	Hunk_Print(FALSE);
}

/*
============
Hunk_PrintAll_f

============
*/
void Hunk_PrintAll_f( void )
{
	Hunk_Print(TRUE);
}

/*
============
Memory_Report_f

============
*/
void Memory_Report_f( void )
{
	void* file;

	Jade_ReportMemory("Membank Report.txt");
	Jade_ReportMiscMemory("Misc Membank Report.txt");
	Memory_Summary();

	file = FS_Open(mem_dbgfile.string, "w");
	if (!file)
		return;

	FS_FPrintf(file, "DETAILS:\r\n------------------------------------\r\n");
	FS_Close(file);

	Hunk_Print(FALSE);
	Hunk_Report_f();
	Cache_Report_f();
}

/*
========================
Memory_Init
========================
*/
void Memory_Init( void* buf, int size )
{
	int p;
	int zonesize = DYNAMIC_SIZE;

	hunk_base = (byte*)buf;
	hunk_size = size;
	hunk_low_used = 0;
	hunk_high_used = 0;
	hunk_tempactive = FALSE;
	Hunk_ClearSloppy();

	Cache_Init();
	p = COM_CheckParm("-zone");
	if (p)
	{
		if (p < com_argc - 1)
			zonesize = Q_atoi(com_argv[p + 1]) * 1024;
		else
		{
			Sys_Error("Memory_Init: you must specify a size in KB after -zone");
			return;
		}
	}
	mainzone = Hunk_AllocName(zonesize, "zone");
	if (!mainzone)
		return;
	Z_ClearZone(mainzone, zonesize);

	Cmd_AddCommand("flush", Cache_Flush);
	Cmd_AddCommand("memhunk", Hunk_Report_f);
	Cmd_AddCommand("memcache", Cache_Report_f);
	Cmd_AddCommand("memzone", Zone_Report_f);
	Cmd_AddCommand("memprint", Hunk_Print_f);
	Cmd_AddCommand("memprintall", Hunk_PrintAll_f);
	Cmd_AddCommand("memall", Memory_Report_f);
	Cmd_AddCommand("memsound", Cache_Print_Sounds_And_Totals);
	Cmd_AddCommand("memmodels", Cache_Print_Models_And_Totals);

	Cvar_RegisterVariable(&mem_dbgfile);
}

/*
============
Cache_Print_Models_And_Totals

============
*/
void Cache_Print_Models_And_Totals( void )
{
	char	buf[50];
	cache_system_t* cd;
	cache_system_t* sortarray[512];
	int		i = 0, j;
	int		totalbytes = 0;
	void* file;

	file = FS_Open("ModelCache.txt", "w");
	if (!file)
		return;

	memset(sortarray, 0, sizeof(sortarray));

	// pack names into the array.
	for (cd = cache_head.next; cd != &cache_head; cd = cd->next)
	{
		if (strstr(cd->name, ".dol"))
			sortarray[i++] = cd;
	}

	qsort(sortarray, i, sizeof(cache_system_t*), CacheSystemCompare);

	FS_FPrintf(file, "\r\nCACHED MODELS:\r\n");

	// now process the sorted list.
	for (j = 0; j < i; j++)
	{
		FS_FPrintf(file, "\t%16.16s : %s\r\n", CommatizeNumber(sortarray[j]->size, buf), sortarray[j]->name);
		totalbytes += sortarray[j]->size;
	}

	FS_FPrintf(file, "Total bytes in cache used by models:  %s\r\n", CommatizeNumber(totalbytes, buf));
	FS_Close(file);
}

/*
============
Cache_Print_Sounds_And_Totals

Prints out which sounds are in the cache, how much space they take, and the
directories that they're in.
============
*/
void Cache_Print_Sounds_And_Totals( void )
{
	char	buf[50];
	cache_system_t* cd;
	cache_system_t* sortarray[512];
	int		i = 0, j;
	int		totalsndbytes = 0;
	int		subtot = 0;
	void* file;

	file = FS_Open("SoundCache.txt", "w");
	if (!file)
		return;

	memset(sortarray, 0, sizeof(sortarray));

	// pack names into the array
	for (cd = cache_head.next; cd != &cache_head; cd = cd->next)
	{
		if (strstr(cd->name, ".wav"))
			sortarray[i++] = cd;
	}

	qsort(sortarray, i, sizeof(cache_system_t*), CacheSystemCompare);

	FS_FPrintf(file, "\r\nCACHED SOUNDS:\r\n");

	// now process the sorted list.  (totals by directory)
	for (j = 0; j < i; j++)
	{
		FS_FPrintf(file, "\t%16.16s : %s\r\n", CommatizeNumber(sortarray[j]->size, buf), sortarray[j]->name);
		totalsndbytes += sortarray[j]->size;

		if (j + 1 == i || ComparePath1(sortarray[j]->name, sortarray[j + 1]->name) == 0)
		{
			FS_FPrintf(file, "\tTotal Bytes used: %s\r\n", CommatizeNumber(totalsndbytes - subtot, buf));
			subtot = totalsndbytes;
		}
	}

	FS_FPrintf(file, "Total bytes in cache used by sound:  %s\r\n", CommatizeNumber(totalsndbytes, buf));
	FS_Close(file);
}

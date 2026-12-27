#include <ctype.h>
#include <limits.h>
#include <malloc.h>
#include <stdlib.h>
#include <string.h>
#include "HLPak.h"
#include "StreamZip.h"
#include "common.h"
#include "../engine/console.h"
#include "Jade/Memory.h"

/*
============
HLPak_Init
============
*/
void HLPak_Init( hlpak_t* pak )
{
	pak->mode = 0;
	pak->numfiles = 0;
	pak->files = NULL;
	pak->sector = 0;
	pak->sectors = 0;
	pak->length = 0;
	pak->data = NULL;
}

/*
==================
HLPak_SetDirectory
==================
*/
int HLPak_SetDirectory( hlpak_t* pak )
{
	unsigned int offset, size;
	int i;
	hlpakfile_t* files;

	if (!pak->data || pak->length < 12 || (size_t)pak->data % 4)
		return 0;

	offset = CD_ReadWord(pak->data + 4);
	size = CD_ReadWord(pak->data + 8);

	if (offset > (unsigned int)pak->length || size > (unsigned int)pak->length - offset
		|| offset % 4 || size % sizeof(*files))
		return 0;

	files = (hlpakfile_t*)(pak->data + offset);

	for (i = 0; i < (int)(size / sizeof(*files)); i++)
	{
		if (!memchr(files[i].name, 0, sizeof(files[i].name))
			|| files[i].filepos < 0 || files[i].filepos > pak->length
			|| files[i].filelen < 0 || files[i].filelen > pak->length - files[i].filepos)
			return 0;
	}

	pak->files = files;
	pak->numfiles = size / sizeof(*files);
	return 1;
}

/*
============
HLPak_Load
============
*/
int HLPak_Load( hlpak_t* pak, const char* name )
{
	int length;
	unsigned char* data;

	if (pak->mode < HLPAK_HEAP || pak->mode > HLPAK_FIXED
		|| !CD_FindFile(name, &length, &pak->sector, &pak->sectors))
		return 0;

	if (pak->mode == HLPAK_FIXED)
	{
		unsigned char header[CD_SECTOR_SIZE] __attribute__((aligned(64)));

		if (!pak->data || pak->length < 12 || !CD_TryReadSectors(pak->sector, 1, header)
			|| CD_ReadWord(header) > (unsigned int)pak->length)
			return 0;
	}

	data = (unsigned char*)StreamZip_LoadSectors(pak->sector, pak->sectors,
		pak->mode - HLPAK_HEAP, length, &pak->length, pak->mode == HLPAK_FIXED ? pak->data : NULL);
	if (!data)
		return 0;

	pak->data = data;

	if (HLPak_SetDirectory(pak))
		return 1;

	HLPak_Close(pak);
	return 0;
}

/*
============
HLPak_Attach
============
*/
int HLPak_Attach( hlpak_t* pak, void* data, int length )
{
	pak->length = length;
	pak->mode = HLPAK_FIXED;
	pak->data = (unsigned char*)data;
	return HLPak_SetDirectory(pak);
}

/*
===============
HLPak_LoadIndex
===============
*/
int HLPak_LoadIndex( hlpak_t* pak, const char* name )
{
	unsigned char header[CD_SECTOR_SIZE] __attribute__((aligned(64)));
	unsigned int offset, size;
	int sector, sectors, i;
	hlpakfile_t* files;

	HLPak_FreeIndex(pak);
	pak->numfiles = 0;

	if (!CD_FindFile(name, &pak->length, &pak->sector, &pak->sectors)
		|| pak->length < 12 || !CD_TryReadSectors(pak->sector, 1, header))
		return 0;

	offset = CD_ReadWord(header + 4);
	size = CD_ReadWord(header + 8);

	if (offset > (unsigned int)pak->length || size > (unsigned int)pak->length - offset
		|| size % sizeof(*files))
		return 0;
	if (!size)
		return 1;

	sector = offset / CD_SECTOR_SIZE;
	sectors = CD_ByteSectors(size);
	if (sectors > INT_MAX / CD_SECTOR_SIZE || sector > pak->sectors || sectors > pak->sectors - sector)
		return 0;

	files = (hlpakfile_t*)memalign(64, sectors * CD_SECTOR_SIZE);
	if (!files)
		return 0;

	if (!CD_TryReadSectors(pak->sector + sector, sectors, files))
	{
		Jade_AlignedFree(files);
		return 0;
	}

	for (i = 0; i < (int)(size / sizeof(*files)); i++)
	{
		if (!memchr(files[i].name, 0, sizeof(files[i].name)))
		{
			Jade_AlignedFree(files);
			return 0;
		}
	}

	pak->files = files;
	pak->numfiles = size / sizeof(*files);
	return 1;
}

/*
============
HLPak_Close
============
*/
void HLPak_Close( hlpak_t* pak )
{
	if (pak->mode == HLPAK_HEAP)
	{
		Jade_AlignedFree(pak->data);
		pak->data = NULL;
	}
}

/*
===============
HLPak_FreeIndex
===============
*/
void HLPak_FreeIndex( hlpak_t* pak )
{
	Jade_AlignedFree(pak->files);
	pak->files = NULL;
}

/*
=============
HLPak_GetFile
=============
*/
void HLPak_GetFile( const hlpak_t* pak, const char* name, void** data, int* length )
{
	int index;

	if (!pak->data)
		return;

	index = HLPak_FindFile(pak, name);
	if (index < 0)
		return;

	*data = pak->data + pak->files[index].filepos;
	*length = pak->files[index].filelen;
}

/*
==============
HLPak_FindFile
==============
*/
int HLPak_FindFile( const hlpak_t* pak, const char* name )
{
	int i;

	if (!pak->files || (pak->mode == HLPAK_HEAP && !pak->data))
		return -1;

	for (i = 0; i < pak->numfiles; i++)
	{
		if (HLPak_NameMatches(name, pak->files[i].name))
			return i;
	}

	return -1;
}

/*
=================
HLPak_NameMatches
=================
*/
int HLPak_NameMatches( const char* name, const char* entry )
{
	while (*name && *entry)
	{
		if (!(*name == '/' && *entry == '\\') && tolower((unsigned char)*name) != tolower((unsigned char)*entry))
			return 0;

		name++;
		entry++;
	}

	return *name == *entry;
}

/*
===============
HLPak_ListFiles
===============
*/
void HLPak_ListFiles( hlpak_t* pak )
{
	int i;

	for (i = 0; i < pak->numfiles; i++)
	{
#if 0
		Con_Printf("%s: %d bytes at %d\n", pak->files[i].name, pak->files[i].filelen, pak->files[i].filepos);
#endif
	}
}

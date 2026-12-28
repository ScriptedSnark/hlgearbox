// HlCdFileIO.c

#include "common.h"
#include "console.h"
#include "HlFileIO.h"
#include "sys.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include "../Gbx/Jade/Memory.h"

int     com_filesize;

/*
===========
COM_FindPackedFile

Finds the file in the search path.
===========
*/
int COM_FindPackedFile( const char* path, int* length, int* sector, int* sectors )
{
	searchpath_t* search;
	pack_t* pak;
	int				i;

	*length = *sector = *sectors = 0;

	if (!path)
		return FALSE;

	//
	// search through the path, one element at a time
	//
	for (search = com_searchpaths; search; search = search->next)
	{
	// is the element a pak file?
		if (!search->pack)
			continue;

	// look through all the pak file elements
		pak = search->pack;
		for (i = 0; i < pak->numfiles; i++)
		{
			if (!COM_PackFileNameCompare(path, pak->files[i].name))
			{	// found it!
				*length = pak->files[i].filelen;
				*sector = pak->sector + pak->files[i].filepos / CD_SECTOR_SIZE;
				*sectors = CD_ByteSectors(pak->files[i].filelen);
				return TRUE;
			}
		}
	}

	return FALSE;
}

/*
===========
COM_FindDiscFile
===========
*/
int COM_FindDiscFile( const char* path, int* length, int* sector, int* sectors )
{
	char    name[112], discname[112];
	int             i, len;

	len = strlen(path);
	if (len > sizeof(name) - sizeof(";1"))
		return FALSE;

	for (i = 0; i < len; i++)
	{
		name[i] = path[i];
		if (name[i] >= 'a' && name[i] <= 'z')
			name[i] -= 'a' - 'A';
		if (name[i] == '/')
			name[i] = '\\';
	}
	strcpy(name + len, ";1");

	if (CD_FindFile(name, length, sector, sectors))
		return TRUE;

	if (len > sizeof(discname) - sizeof("VALVE\\;1"))
		return FALSE;

	strcpy(discname, "VALVE\\");
	strcat(discname, name);

	return CD_FindFile(discname, length, sector, sectors);
}

/*
============
COM_LoadFile

Filename are reletive to the quake directory.
Allways appends a 0 byte.
============
*/
byte* COM_LoadFile( const char* path, int usehunk, int* pLength )
{
	byte* buf;
	char    base[112];
	int             len, size;
	int             sector, sectors;
	int             found;

	buf = NULL;     // quiet compiler warning

	if (pLength)
		*pLength = 0;

	found = FALSE;
	if (path)
	{
		found = COM_FindDiscFile(path, &len, &sector, &sectors);
		if (!found)
			found = COM_FindPackedFile(path, &len, &sector, &sectors);
	}

	if (!found)
	{
		com_filesize = -1;
		cache_alloc_callback = NULL;
		return NULL;
	}

	com_filesize = len;

#if HLGBX_FIXES
	if (len < 0 || sector < 0 || sectors < 0 || sectors > INT_MAX / CD_SECTOR_SIZE
		|| len > sectors * CD_SECTOR_SIZE)
	{
		cache_alloc_callback = NULL;
		Sys_Error("COM_LoadFile: invalid sector range for %s", path);
		return NULL;
	}
#endif

	size = sectors * CD_SECTOR_SIZE;
	if (size == len)
		size++;

	if (usehunk == 1)
	{
	// extract the filename base name for hunk tag
		base[0] = 0;
		if (strlen(path) < sizeof(base))
			COM_FileBase(path, base);
		buf = Hunk_AllocName(size, base);
	}
	else if (usehunk == 2)
		buf = Hunk_TempAlloc(size);
	else if (usehunk == 0)
		buf = Z_Malloc(size);
	else if (usehunk == 3)
		buf = Cache_Alloc(loadcache, size, path);
	else if (usehunk == 4)
	{
		if (!loadbuf || size > loadsize)
			buf = Hunk_TempAlloc(size);
		else
			buf = loadbuf;
	}
	else if (usehunk == 5)
		buf = malloc(size);
	else
	{
		cache_alloc_callback = NULL;
		Sys_Error("COM_LoadFile: bad usehunk");
		return NULL;
	}

	cache_alloc_callback = NULL;

	if (!buf)
	{
		Sys_Error("COM_LoadFile: not enough space for %s", path);
		return NULL;
	}

	if (sectors)
		CD_ReadSectors(sector, sectors, buf);

	buf[len] = 0;

	if (pLength)
		*pLength = len;

	return buf;
}

/*
=================
COM_LoadPackFile

Takes an explicit (not game tree related) path to a pak file.

Loads the header and directory, adding the files at the beginning
of the list so they override previous pack files.
=================
*/
pack_t* COM_LoadPackFile( const char* packfile )
{
	byte    header[CD_SECTOR_SIZE] __attribute__((aligned(64)));
	unsigned int    dirofs, dirlen;
	unsigned int    filepos, filelen;
	int                             length, sector, sectors;
	int                             dirsector, dirsectors;
	int                             i;
	dpackfile_t* newfiles;
	int                             numpackfiles;
	pack_t* pack;

	if (!packfile || !packfile[0] || strlen(packfile) >= MAX_OSPATH)
		return NULL;

	if (!CD_FindFile(packfile, &length, &sector, &sectors))
	{
//		Con_Printf("Couldn't open %s\n", packfile);
		return NULL;
	}

	if (length < 12 || sectors < 1 || sector < 0 || sector > INT_MAX - sectors)
		return NULL;

	if (!CD_TryReadSectors(sector, 1, header))
		return NULL;

	dirofs = CD_ReadWord(header + 4);
	dirlen = CD_ReadWord(header + 8);
	if (dirofs > (unsigned int)length || dirlen > (unsigned int)length - dirofs
		|| dirlen % sizeof(dpackfile_t))
		return NULL;

	dirsector = dirofs / CD_SECTOR_SIZE;
	dirsectors = CD_ByteSectors(dirlen);
	if (dirsector > sectors || dirsectors > sectors - dirsector
		|| dirsectors > INT_MAX / CD_SECTOR_SIZE || (dirsectors && !dirsector))
		return NULL;

	numpackfiles = dirlen / sizeof(dpackfile_t);

	newfiles = NULL;
	if (dirsectors)
	{
		Jade_PushMemoryHint();
		Jade_SetMemoryHint(MEMORY_LONG_LIVED);
		newfiles = (dpackfile_t*)malloc(dirsectors * CD_SECTOR_SIZE);
		Jade_PopMemoryHint();

		if (!newfiles)
			return NULL;

		if (!CD_TryReadSectors(sector + dirsector, dirsectors, newfiles))
		{
			free(newfiles);
			return NULL;
		}
	}

// parse the directory
	for (i = 0; i < numpackfiles; i++)
	{
		filepos = CD_ReadWord((byte*)&newfiles[i].filepos);
		filelen = CD_ReadWord((byte*)&newfiles[i].filelen);

		if (!newfiles[i].name[0] || !memchr(newfiles[i].name, 0, sizeof(newfiles[i].name))
			|| filepos > (unsigned int)length || filelen > (unsigned int)length - filepos
			|| filepos / CD_SECTOR_SIZE > (unsigned int)sectors
			|| CD_ByteSectors(filelen) > sectors - (int)(filepos / CD_SECTOR_SIZE))
		{
			free(newfiles);
			return NULL;
		}

		newfiles[i].filepos = filepos;
		newfiles[i].filelen = filelen;
	}

	Jade_PushMemoryHint();
	Jade_SetMemoryHint(MEMORY_LONG_LIVED);
	pack = (pack_t*)malloc(sizeof(pack_t));
	Jade_PopMemoryHint();

	if (!pack)
	{
		free(newfiles);
		return NULL;
	}

	strcpy(pack->filename, packfile);
	pack->numfiles = numpackfiles;
	pack->files = newfiles;
	pack->sector = sector;

	Con_Printf("Added packfile %s (%i files)\n", packfile, numpackfiles);
	return pack;
}

/*
===========
COM_PackedFileSize

===========
*/
int COM_PackedFileSize( const char* path )
{
	int             length, sector, sectors;

	if (COM_FindPackedFile(path, &length, &sector, &sectors))
		return length;

	return -1;
}

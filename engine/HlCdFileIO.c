#include "common.h"
#include "console.h"
#include "host.h"
#include "info.h"
#include "sys.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*
=============================================================================

QUAKE FILESYSTEM

=============================================================================
*/

int     com_filesize;


//
// on disk
//
typedef struct dpackfile_s
{
	char    name[56];
	int             filepos, filelen;
} dpackfile_t;

//
// in memory
//

typedef struct
{
	char    filename[MAX_OSPATH];
	int             numfiles;
	dpackfile_t* files;
	int             sector;
} pack_t;

char    com_cachedir[MAX_OSPATH];
char    com_gamedir[MAX_OSPATH];

typedef struct searchpath_s
{
	char    filename[MAX_OSPATH];
	char    gamedir[MAX_OSPATH];
	pack_t* pack;          // only one of filename / pack will be used
	int             base;
	struct searchpath_s* next;
} searchpath_t;

searchpath_t* com_searchpaths;

quakeparms_t host_parms;

/*
============
COM_Path_f

============
*/
void COM_Path_f( void )
{
	searchpath_t* s;

	Con_Printf("Current search path:\n");
	for (s = com_searchpaths; s; s = s->next)
	{
		if (s->base)
			Con_Printf("(d) ");

		if (s->pack)
		{
			Con_Printf("%s (%i files)\n", s->pack->filename, s->pack->numfiles);
		}
		else
			Con_Printf("%s\n", s->filename);
	}
}

/*
============
COM_FixSlashes

Changes all '\' characters into '/' characters, in place.
============
*/
void COM_FixSlashes( char* pname )
{
	while (*pname)
	{
		if (*pname == '\\')
			*pname = '/';
		pname++;
	}
}

/*
===========
COM_PackFileNameCompare
===========
*/
int COM_PackFileNameCompare( const char* path, const char* name )
{
	int             c1, c2;

	do
	{
		c1 = *path++;
		c2 = *name++;

		if (c1 >= 'A' && c1 <= 'Z')
			c1 += 'a' - 'A';
		if (c2 >= 'A' && c2 <= 'Z')
			c2 += 'a' - 'A';
		if (c1 == '\\')
			c1 = '/';
		if (c2 == '\\')
			c2 = '/';

		if (c1 != c2)
			return -1;              // strings not equal
	} while (c1);

	return 0;               // strings are equal
}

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
cache_user_t* loadcache;
byte* loadbuf;
int             loadsize;
/*
============
COM_LoadFile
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

	if (len < 0 || sector < 0 || sectors < 0 || sectors > INT_MAX / CD_SECTOR_SIZE
		|| len > sectors * CD_SECTOR_SIZE)
	{
		cache_alloc_callback = NULL;
		Sys_Error("COM_LoadFile: invalid sector range for %s", path);
		return NULL;
	}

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
============
COM_FreeFile

============
*/
void COM_FreeFile( void* buffer )
{
	if (buffer)
		free(buffer);
}

/*
============
COM_LoadHunkFile

============
*/
byte* COM_LoadHunkFile( const char* path )
{
	return COM_LoadFile(path, 1, NULL);
}

/*
============
COM_LoadTempFile

============
*/
byte* COM_LoadTempFile( const char* path, int* pLength )
{
	return COM_LoadFile(path, 2, pLength);
}

/*
============
COM_LoadCacheFile

============
*/
byte* COM_LoadCacheFile( const char* path, cache_user_t* cu, cache_callback_t callback )
{
	loadcache = cu;
	cache_alloc_callback = callback;
	return COM_LoadFile(path, 3, NULL);
}

/*
=================
COM_LoadStackFile

uses temp hunk if larger than bufsize
=================
*/
byte* COM_LoadStackFile( const char* path, void* buffer, int bufsize )
{
	loadbuf = buffer;
	loadsize = bufsize;
	return COM_LoadFile(path, 4, NULL);
}

/*
============
COM_LoadFileForMe

============
*/
byte* COM_LoadFileForMe( const char* path, int* pLength )
{
	return COM_LoadFile(path, 5, pLength);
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
		newfiles = (dpackfile_t*)malloc(dirsectors * CD_SECTOR_SIZE);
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

	pack = (pack_t*)malloc(sizeof(pack_t));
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
================
COM_FreeSearchPath

================
*/
void COM_FreeSearchPath( searchpath_t* search )
{
	if (search->pack)
	{
		free(search->pack->files);
		free(search->pack);
	}

	free(search);
}

/*
================
COM_ShutdownFilesystem

================
*/
void COM_ShutdownFilesystem( void )
{
	searchpath_t* search;

	while (com_searchpaths)
	{
		search = com_searchpaths;
		com_searchpaths = search->next;
		COM_FreeSearchPath(search);
	}
}

/*
================
COM_AddSearchPath
================
*/
void COM_AddSearchPath( const char* path, const char* gamedir, int base, pack_t* pack )
{
	searchpath_t* search;

	search = (searchpath_t*)calloc(1, sizeof(searchpath_t));
	if (!search)
	{
		if (pack)
		{
			free(pack->files);
			free(pack);
		}
		Sys_Error("COM_AddSearchPath: out of memory");
		return;
	}

	if (path)
		strcpy(search->filename, path);
	if (gamedir)
		strcpy(search->gamedir, gamedir);
	search->pack = pack;
	search->base = base;
	search->next = com_searchpaths;
	com_searchpaths = search;
}

/*
================
COM_SetActiveGameDirectory

================
*/
int COM_SetActiveGameDirectory( const char* basedir, const char* gamedir )
{
	char    path[MAX_OSPATH];
	int             len;

	if (!basedir)
		basedir = "";
	if (!gamedir || !gamedir[0])
		return FALSE;

	len = snprintf(path, sizeof(path), "%s/%s", basedir, gamedir);
	if (len < 0 || len >= (int)sizeof(path))
		return FALSE;

	Info_SetValueForStarKey(Info_Serverinfo(), "*gamedir", gamedir, MAX_SERVERINFO_STRING);
	strcpy(com_gamedir, path);

	return TRUE;
}

/*
================
COM_MountGameDirectory

Sets com_gamedir, adds the directory to the head of the path,
then loads and adds pak1.pak pak2.pak ...
================
*/
void COM_MountGameDirectory( int base, const char* gamedir )
{
	pack_t* pak;
	char                    pakfile[MAX_OSPATH];
	int             len;

//
// add any pak files in the format pak0.pak pak1.pak, ...
//
	len = snprintf(pakfile, sizeof(pakfile), "%s\\PAK0.PAK;1", gamedir);
	if (len >= 0 && len < (int)sizeof(pakfile))
	{
		pak = COM_LoadPackFile(pakfile);
		if (pak)
			COM_AddSearchPath(NULL, gamedir, base, pak);
	}

//
// add the directory to the search path
//
	COM_AddSearchPath(com_gamedir, gamedir, base, NULL);
}

/*
================
COM_AddGameDirectory

Sets com_gamedir, adds the directory to the head of the path
================
*/
void COM_AddGameDirectory( int base, const char* basedir, const char* gamedir )
{
	if (COM_SetActiveGameDirectory(basedir, gamedir))
		COM_MountGameDirectory(base, gamedir);
}

/*
================
COM_RemoveGameDirectories
================
*/
void COM_RemoveGameDirectories( void )
{
	searchpath_t** link;
	searchpath_t* search;

	link = &com_searchpaths;
	while ((search = *link) != NULL)
	{
		if (search->base)
		{
			link = &search->next;
		}
		else
		{
			*link = search->next;
			COM_FreeSearchPath(search);
		}
	}
}

/*
================
COM_SetGameDirectory

================
*/
void COM_SetGameDirectory( const char* dir )
{
	if (!COM_SetActiveGameDirectory(host_parms.basedir, dir))
		return;

	COM_RemoveGameDirectories();
	COM_MountGameDirectory(0, dir);
}

/*
================
COM_ResetGameDirectory

================
*/
void COM_ResetGameDirectory( void )
{
	COM_RemoveGameDirectories();
	COM_SetActiveGameDirectory(host_parms.basedir, "VALVE");
}

/*
================
COM_InitFilesystem
================
*/
void COM_InitFilesystem( void )
{
	int             i, j;
	char    basedir[MAX_OSPATH];
	const char* dir;
	pack_t* pak;

//
// -basedir <path>
// Overrides the system supplied base directory (under GAMENAME)
//
	i = COM_CheckParm("-basedir");
	if (i && i < com_argc - 1)
		dir = com_argv[i + 1];
	else
		dir = host_parms.basedir;

	if (!dir)
		dir = "";

	j = strlen(dir);
	if (j >= sizeof(basedir))
	{
		Sys_Error("COM_InitFilesystem: base directory path is too long");
		return;
	}
	strcpy(basedir, dir);

	if (j > 0)
	{
		if ((basedir[j - 1] == '\\') || (basedir[j - 1] == '/'))
			basedir[j - 1] = 0;
	}

//
// -cachedir <path>
// Overrides the system supplied cache directory (NULL or /qcache)
// -cachedir - will disable caching.
//
	i = COM_CheckParm("-cachedir");
	if (i && i < com_argc - 1)
	{
		dir = com_argv[i + 1];
		if (dir[0] == '-')
			dir = "";
	}
	else
		dir = host_parms.cachedir;

	if (!dir)
		dir = "";

	if (strlen(dir) >= sizeof(com_cachedir))
	{
		Sys_Error("COM_InitFilesystem: cache directory path is too long");
		return;
	}
	strcpy(com_cachedir, dir);

//
// start up with GAMENAME by default (id1)
//
	COM_ShutdownFilesystem();
	COM_AddGameDirectory(1, basedir, "VALVE");

//
// -game <gamedir>
// Adds basedir/gamedir as an override game
//
	i = COM_CheckParm("-game");
	if (i && i < com_argc - 1)
		COM_AddGameDirectory(0, basedir, com_argv[i + 1]);

//
// -path <dir or packfile> [<dir or packfile>] ...
// Fully specifies the exact serach path, overriding the generated one
//
	i = COM_CheckParm("-path");
	if (i)
	{
		COM_ShutdownFilesystem();
		while (++i < com_argc)
		{
			if (!com_argv[i] || com_argv[i][0] == '+' || com_argv[i][0] == '-')
				break;

			if (strlen(com_argv[i]) >= MAX_OSPATH)
			{
				Sys_Error("COM_InitFilesystem: search path is too long");
				return;
			}

			if (!strcmp(COM_FileExtension(com_argv[i]), "pak"))
			{
				pak = COM_LoadPackFile(com_argv[i]);
				if (!pak)
				{
					Sys_Error("Couldn't load packfile: %s", com_argv[i]);
					return;
				}
				COM_AddSearchPath(NULL, NULL, 0, pak);
			}
			else
				COM_AddSearchPath(com_argv[i], NULL, 0, NULL);
		}
	}
}

/*
================
COM_ListMaps

Lists all maps matching the substring
If the substring is empty, or "*", then lists all maps
================
*/
void COM_ListMaps( const char* pszSubString )
{
	int		i;
	int		nSubStringLen;
	char* name;
	searchpath_t* search;
	pack_t* pak;

	// Get substring length so we can filter the maps
	nSubStringLen = 0;
	if (pszSubString && pszSubString[0])
		nSubStringLen = strlen(pszSubString);

	// Search through all search paths
	for (search = com_searchpaths; search; search = search->next)
	{
		Con_Printf("\nDir:  %s\n", search->gamedir);
		Con_Printf("-------------\n");

		pak = search->pack;
		if (!pak)
			continue;

		// Search for maps in pak
		for (i = 0; i < pak->numfiles; i++)
		{
			name = pak->files[i].name;

			if (Q_strncasecmp("maps/", name, 4))
				continue;

			if (Q_strcasecmp(COM_FileExtension(name), "bs2"))
				continue;

			name += sizeof("maps/") - 1;  // Skip "maps/"

			if (nSubStringLen && Q_strncasecmp(name, pszSubString, nSubStringLen))
				continue;

			Con_Printf("(pak) %s\n", name);
		}
	}
}

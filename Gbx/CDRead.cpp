#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <kernel.h>
#include <libcdvd.h>
#include <sifcmd.h>
#include "CDRead.h"
#include "CDSound.h"
#include "Kernel.h"
#include "StreamZip.h"
#include "cmd.h"
#include "common.h"
#include "sys.h"
#include "Jade/Memory.h"

#define CD_VOLUME_SECTOR 16
#define CD_MAX_DIRECTORY_DEPTH 8
#define GBXCD_SERVICE 2249
#define GBXCD_RPC_INIT 0
#define GBXCD_RPC_MEMORY_REPORT 1
#define GBXCD_RPC_READ 300
#define GBXCD_RPC_PLAY_MUSIC 400
#define GBXCD_RPC_STOP_MUSIC 401
#define GBXCD_RPC_PAUSE_MUSIC 402
#define GBXCD_RPC_RESUME_MUSIC 403
#define GBXCD_RPC_PAUSE 600
#define GBXCD_RPC_RESUME 601
#define GBXCD_CMD_READ_DONE 5
#define GBXCD_COMMAND_COUNT 16

enum
{
	CD_SWAP_IDLE,
	CD_SWAP_STOP,
	CD_SWAP_STOPPING,
	CD_SWAP_EJECT,
	CD_SWAP_OPENING,
	CD_SWAP_CHECK_DISC,
	CD_SWAP_COMPLETE
};

typedef struct
{
	char name[16];
	int sector;
	int sectors;
	int length;
} cdfile_t;

typedef struct cddirectory_s
{
	char name[12];
	int sector;
	int sectors;
	int numfiles;
	cdfile_t* files;
	int numdirs;
	struct cddirectory_s* dirs;
} cddirectory_t;

typedef struct
{
	int sector;
	int sectors;
	void* buffer;
	int pad;
} cdread_t;

typedef struct
{
	signed char track;
	unsigned char repeat;
	short reserved;
	int sector;
	int sectors;
	int length;
} cdmusic_t;

unsigned char cd_sector[CD_SECTOR_SIZE] __attribute__((aligned(64)));
cddirectory_t cd_root;
cddirectory_t* cd_directory;
int cd_initialized;
int cd_volume_sectors;
int cd_using_rpc;
int cd_read_sema;
int cd_swap_state;

SifRpcClientData_t g_CDClient __attribute__((aligned(64)));
cdmusic_t cd_music __attribute__((aligned(64)));
SifCmdHandlerData_t cd_cmd_handlers[GBXCD_COMMAND_COUNT];
cdread_t cd_read __attribute__((aligned(64)));

/*
============
CD_UsingRPC
============
*/
int CD_UsingRPC( void )
{
	return cd_using_rpc;
}

/*
============
CD_PauseRPC
============
*/
void CD_PauseRPC( void )
{
	if (cd_using_rpc)
	{
		while (SifCheckStatRpc(&g_CDClient))
			;

		SifCallRpc(&g_CDClient, GBXCD_RPC_PAUSE, 0, NULL, 0, NULL, 0, NULL, NULL);

		while (SifCheckStatRpc(&g_CDClient))
			;
	}
}

/*
============
CD_ResumeRPC
============
*/
void CD_ResumeRPC( void )
{
	if (cd_using_rpc)
	{
		while (SifCheckStatRpc(&g_CDClient))
			;

		SifCallRpc(&g_CDClient, GBXCD_RPC_RESUME, 0, NULL, 0, NULL, 0, NULL, NULL);

		while (SifCheckStatRpc(&g_CDClient))
			;
	}
}

/*
============
CD_PlayTrack
============
*/
void CD_PlayTrack( int track, int repeat )
{
	char path[256];

	if (track < 2)
		return;

	sprintf(path, "MUSIC\\TRACK%d.VAG;1", track);

	if (CD_FindFile(path, &cd_music.length, &cd_music.sector, &cd_music.sectors) != 1)
		return;

	cd_music.repeat = repeat;
	cd_music.track = track;

	while (SifCheckStatRpc(&g_CDClient))
		;

	SifCallRpc(&g_CDClient, GBXCD_RPC_PLAY_MUSIC, 0, &cd_music, sizeof(cd_music), NULL, 0, NULL, NULL);
}

/*
============
CD_PlayMusic
============
*/
void CD_PlayMusic( const char* name, int repeat )
{
	char path[256];

	snprintf(path, sizeof(path), "MUSIC\\%s.VAG;1", name);

	if (CD_FindFile(path, &cd_music.length, &cd_music.sector, &cd_music.sectors) != 1)
		return;

	cd_music.repeat = repeat;
	cd_music.track = -1;

	while (SifCheckStatRpc(&g_CDClient))
		;

	SifCallRpc(&g_CDClient, GBXCD_RPC_PLAY_MUSIC, 0, &cd_music, sizeof(cd_music), NULL, 0, NULL, NULL);
}

/*
============
CD_StopMusic
============
*/
void CD_StopMusic( void )
{
	while (SifCheckStatRpc(&g_CDClient))
		;

	SifCallRpc(&g_CDClient, GBXCD_RPC_STOP_MUSIC, 0, NULL, 0, NULL, 0, NULL, NULL);
}

/*
=============
CD_PauseMusic
=============
*/
void CD_PauseMusic( void )
{
	while (SifCheckStatRpc(&g_CDClient))
		;

	SifCallRpc(&g_CDClient, GBXCD_RPC_PAUSE_MUSIC, 0, NULL, 0, NULL, 0, NULL, NULL);
}

/*
==============
CD_ResumeMusic
==============
*/
void CD_ResumeMusic( void )
{
	while (SifCheckStatRpc(&g_CDClient))
		;

	SifCallRpc(&g_CDClient, GBXCD_RPC_RESUME_MUSIC, 0, NULL, 0, NULL, 0, NULL, NULL);
}

/*
============
CD_Command_f
============
*/
void CD_Command_f( void )
{
	const char* command;

	if (Cmd_Argc() < 2)
		return;

	command = Cmd_Argv(1);

	if (!strcasecmp(command, "off"))
		CD_StopMusic();
	if (!strcasecmp(command, "play"))
		CD_PlayTrack(atoi(Cmd_Argv(2)), 0);
	if (!strcasecmp(command, "loop"))
		CD_PlayTrack(atoi(Cmd_Argv(2)), 1);
	if (!strcasecmp(command, "playfile"))
		CD_PlayMusic(Cmd_Argv(2), 0);
	if (!strcasecmp(command, "loopfile"))
		CD_PlayMusic(Cmd_Argv(2), 1);
	if (!strcasecmp(command, "stop"))
		CD_StopMusic();
	if (!strcasecmp(command, "pause"))
		CD_StopMusic();
	if (!strcasecmp(command, "gbxpause"))
		CD_PauseMusic();
	if (!strcasecmp(command, "resume"))
		CD_ResumeMusic();
}

/*
====================
CD_IOPMemoryReport_f
====================
*/
void CD_IOPMemoryReport_f( void )
{
	while (SifCheckStatRpc(&g_CDClient))
		;

	SifCallRpc(&g_CDClient, GBXCD_RPC_MEMORY_REPORT, 0, NULL, 0, NULL, 0, NULL, NULL);

	while (SifCheckStatRpc(&g_CDClient))
		;
}

/*
===============
CD_InitCommands
===============
*/
void CD_InitCommands( void )
{
	Cmd_AddCommand("cd", CD_Command_f);
}

/*
===============
CD_ReadComplete
===============
*/
void CD_ReadComplete( void* packet, void* arg )
{
	iSignalSema(cd_read_sema);
}

/*
============
CD_InitRPC
============
*/
int CD_InitRPC( void )
{
	ee_sema_t sema = { 0, 1, 0, 0, 0, 0 };

	if (cd_using_rpc)
		return CD_Init();

	SifSetCmdBuffer(cd_cmd_handlers, GBXCD_COMMAND_COUNT);

	if (!CD_InitSoundRPC())
		return 0;

	do
	{
		if (SifBindRpc(&g_CDClient, GBXCD_SERVICE, 0) < 0)
			return 0;

		if (!g_CDClient.server)
			nopdelay();
	} while (!g_CDClient.server);

	if (SifCallRpc(&g_CDClient, GBXCD_RPC_INIT, 0, NULL, 0, NULL, 0, NULL, NULL) < 0)
		return 0;

	FlushCache(WRITEBACK_DCACHE);
	cd_read_sema = CreateSema(&sema);
	if (cd_read_sema < 0)
		return 0;

	SifAddCmdHandler(GBXCD_CMD_READ_DONE, CD_ReadComplete, NULL);
	cd_using_rpc = 1;

	if (CD_Init())
	{
		StreamZip_Init();
		return 1;
	}

	cd_using_rpc = 0;
	SifRemoveCmdHandler(GBXCD_CMD_READ_DONE);
	DeleteSema(cd_read_sema);
	return 0;
}

/*
=================
CD_TryReadSectors
=================
*/
int CD_TryReadSectors( int sector, int sectors, void* buffer )
{
	sceCdRMode mode = { 0, SCECdSpinNom, SCECdSecS2048, 0 };

	if (!sectors)
		return 1;

	if (sector < 0 || sectors < 0 || sectors > INT_MAX / CD_SECTOR_SIZE
		|| sector > INT_MAX - sectors || !buffer)
		return 0;

	if (cd_using_rpc)
	{
		unsigned char* end = (unsigned char*)buffer + sectors * CD_SECTOR_SIZE - 1;

		cd_read.sector = sector;
		cd_read.sectors = sectors;
		cd_read.buffer = buffer;

		while (SifCheckStatRpc(&g_CDClient))
			;

		SyncDCache(buffer, end);

		if (SifCallRpc(&g_CDClient, GBXCD_RPC_READ, SIF_RPC_M_NOWAIT, &cd_read, sizeof(cd_read), NULL, 0, NULL, NULL) < 0)
			return 0;

		if (WaitSema(cd_read_sema) < 0)
			return 0;

		InvalidDCache(buffer, end);
		return 1;
	}

	if (!sceCdRead(sector, sectors, buffer, &mode))
		return 0;

	if (sceCdSync(0))
		return 0;

	return sceCdGetError() == SCECdErNO;
}

/*
==============
CD_ReadSectors
==============
*/
void CD_ReadSectors( int sector, int sectors, void* buffer )
{
#if HLGBX_FIXES
	if (sectors && ((!cd_using_rpc && !cd_initialized && !CD_Init()) || !CD_TryReadSectors(sector, sectors, buffer)))
		Sys_Error("CD_ReadSectors: failed reading %i sectors at %i", sectors, sector);
#else
	if (sectors)
	{
		if (!cd_using_rpc && !cd_initialized)
			CD_Init();

		CD_TryReadSectors(sector, sectors, buffer);
	}
#endif
}

/*
============
CD_ReadWord
============
*/
unsigned int CD_ReadWord( const unsigned char* p )
{
	return p[0] | (p[1] << 8) | (p[2] << 16) | ((unsigned int)p[3] << 24);
}

/*
============
CD_ReadShort
============
*/
short CD_ReadShort( const unsigned char* p, int offset )
{
	return p[offset] + (p[offset + 1] << 8);
}

/*
==============
CD_ByteSectors
==============
*/
int CD_ByteSectors( int length )
{
	return length / CD_SECTOR_SIZE + (length % CD_SECTOR_SIZE != 0);
}

/*
===================
CD_DirectorySectors
===================
*/
int CD_DirectorySectors( int length )
{
	if (Sys_GetDiscMode() == SCECdMmodeDvd)
		return CD_ByteSectors(length);

	return length / CD_SECTOR_SIZE;
}

/*
================
CD_FreeDirectory
================
*/
void CD_FreeDirectory( cddirectory_t* dir )
{
	int i;

	if (dir->dirs)
		for (i = 0; i < dir->numdirs; i++)
			CD_FreeDirectory(&dir->dirs[i]);

	free(dir->dirs);
	free(dir->files);
	memset(dir, 0, sizeof(*dir));
}

/*
================
CD_ScanDirectory
================
*/
int CD_ScanDirectory( cddirectory_t* dir, int fill )
{
	int i, offset, recordsize, namelen, isdir, sectors, numfiles, numdirs;
	unsigned int sector, length;
	const unsigned char* record, *name;
	cdfile_t* file;
	cddirectory_t* child;

	numfiles = numdirs = 0;

	for (i = 0; i < dir->sectors; i++)
	{
		if (!CD_TryReadSectors(dir->sector + i, 1, cd_sector))
			return 0;

		for (offset = 0; offset < CD_SECTOR_SIZE; offset += recordsize)
		{
			record = cd_sector + offset;
			recordsize = record[0];
			if (!recordsize)
				break;

			if (recordsize < 34 || recordsize > CD_SECTOR_SIZE - offset)
				return 0;

			namelen = record[32];
			name = record + 33;

			if (!namelen || namelen > recordsize - 33)
				return 0;

			if (namelen == 1 && name[0] < 2)
				continue;

			isdir = (record[25] & 2) != 0;

			if (namelen >= (isdir ? (int)sizeof(dir->name) : (int)sizeof(file->name)))
				continue;

			sector = CD_ReadWord(record + 2);
			length = CD_ReadWord(record + 10);
			if (length > INT_MAX || sector > (unsigned int)cd_volume_sectors)
				return 0;

			sectors = isdir ? CD_DirectorySectors(length) : CD_ByteSectors(length);
			if (sectors > cd_volume_sectors - (int)sector)
				return 0;

			if (isdir)
			{
				if (fill)
				{
					if (numdirs >= dir->numdirs)
						return 0;

					child = &dir->dirs[numdirs];
					memcpy(child->name, name, namelen);
					child->sector = sector;
					child->sectors = sectors;
				}

				numdirs++;
			}
			else
			{
				if (fill)
				{
					if (numfiles >= dir->numfiles)
						return 0;

					file = &dir->files[numfiles];
					memcpy(file->name, name, namelen);
					file->sector = sector;
					file->sectors = sectors;
					file->length = length;
				}

				numfiles++;
			}
		}
	}

	if (fill)
		return numfiles == dir->numfiles && numdirs == dir->numdirs;

	dir->numfiles = numfiles;
	dir->numdirs = numdirs;
	return 1;
}

/*
=================
CD_BuildDirectory
=================
*/
int CD_BuildDirectory( cddirectory_t* dir, int depth )
{
	int i;

	if (depth > CD_MAX_DIRECTORY_DEPTH || !CD_ScanDirectory(dir, 0))
		return 0;

	Jade_PushMemoryHint();
	Jade_SetMemoryHint(MEMORY_SHORT_LIVED);

	if (dir->numfiles)
		dir->files = (cdfile_t*)calloc(dir->numfiles, sizeof(*dir->files));

	if (dir->numdirs)
		dir->dirs = (cddirectory_t*)calloc(dir->numdirs, sizeof(*dir->dirs));

	Jade_PopMemoryHint();

	if ((dir->numfiles && !dir->files) || (dir->numdirs && !dir->dirs))
		return 0;

	if (!CD_ScanDirectory(dir, 1))
		return 0;

	for (i = 0; i < dir->numdirs; i++)
		if (!CD_BuildDirectory(&dir->dirs[i], depth + 1))
			return 0;

	return 1;
}

/*
============
CD_Init
============
*/
int CD_Init( void )
{
	int type;
	unsigned int volume, sector, length;

	CD_FreeDirectory(&cd_root);
	cd_directory = &cd_root;
	cd_volume_sectors = 0;

	if (!cd_using_rpc)
	{
		if (!cd_initialized)
		{
			if (!sceCdInit(SCECdINIT))
				return 0;

			cd_initialized = 1;
		}

		type = sceCdGetDiskType();
		if (type != SCECdPS2CD && type != SCECdPS2CDDA && type != SCECdPS2DVD)
			return 0;

		Sys_SetDiscMode(type == SCECdPS2DVD);

		if (!sceCdMmode(Sys_GetDiscMode()))
			return 0;
	}

	if (!CD_TryReadSectors(CD_VOLUME_SECTOR, 1, cd_sector))
		return 0;

	if (cd_sector[0] != 1 || memcmp(cd_sector + 1, "CD001", 5) || cd_sector[6] != 1
		|| cd_sector[128] != 0 || cd_sector[129] != CD_SECTOR_SIZE / 256
		|| cd_sector[156] < 34 || !(cd_sector[181] & 2))
		return 0;
	volume = CD_ReadWord(cd_sector + 80);
	sector = CD_ReadWord(cd_sector + 158);
	length = CD_ReadWord(cd_sector + 166);

	if (volume <= CD_VOLUME_SECTOR || volume > INT_MAX || sector >= volume || length > INT_MAX)
		return 0;

	cd_root.sector = sector;
	cd_root.sectors = CD_DirectorySectors(length);
	if (!cd_root.sectors || (unsigned int)cd_root.sectors > volume - sector)
		return 0;

	cd_volume_sectors = volume;
	strcpy(cd_root.name, "\\");

	if (CD_BuildDirectory(&cd_root, 1))
		return 1;

	CD_FreeDirectory(&cd_root);
	cd_volume_sectors = 0;
	return 0;
}

/*
================
CD_FindDirectory
================
*/
cddirectory_t* CD_FindDirectory( cddirectory_t* dir, const char* name, int length )
{
	int i;

	for (i = 0; i < dir->numdirs; i++)
		if (!strncasecmp(dir->dirs[i].name, name, length))
			return &dir->dirs[i];

	return NULL;
}

/*
======================
CD_FindSectorDirectory
======================
*/
cddirectory_t* CD_FindSectorDirectory( cddirectory_t* dir, int sector )
{
	int i;

	for (i = 0; i < dir->numdirs; i++)
		if (dir->dirs[i].sector == sector)
			return &dir->dirs[i];

	return NULL;
}

/*
=================
CD_FindSectorTree
=================
*/
cddirectory_t* CD_FindSectorTree( cddirectory_t* dir, int sector )
{
	cddirectory_t* found;
	int i;

	if (dir->sector == sector)
		return dir;

	found = CD_FindSectorDirectory(dir, sector);
	if (found)
		return found;

	for (i = 0; i < dir->numdirs; i++)
	{
		found = CD_FindSectorTree(&dir->dirs[i], sector);
		if (found)
			return found;
	}

	return NULL;
}

/*
===============
CD_SetDirectory
===============
*/
int CD_SetDirectory( const char* path )
{
	cddirectory_t* dir = &cd_root;
	const char* end;

	if (!path || (!cd_volume_sectors && !CD_Init()))
		return 0;

	if (strcmp(path, cd_root.name))
	{
		while (*path)
		{
			end = strchr(path, '\\');
			if (!end)
				end = path + strlen(path) - 1;

			dir = CD_FindDirectory(dir, path, end - path);
			if (!dir)
				return 0;

			path = end + 1;
		}
	}

	cd_directory = dir;
	return 1;
}

/*
=====================
CD_SetSectorDirectory
=====================
*/
void CD_SetSectorDirectory( int sector )
{
	cddirectory_t* dir = CD_FindSectorTree(&cd_root, sector);

	if (dir)
		cd_directory = dir;
}

/*
============
CD_FindFile
============
*/
int CD_FindFile( const char* path, int* length, int* sector, int* sectors )
{
	cddirectory_t* dir;
	const char* end;
	size_t lengthleft;
	int i;

	*length = *sector = *sectors = 0;

	if (!path || (!cd_volume_sectors && !CD_Init()))
		return 0;

	dir = cd_directory;

	while ((end = strchr(path, '\\')) != NULL)
	{
		dir = CD_FindDirectory(dir, path, end - path);
		if (!dir)
			return 0;

		path = end + 1;
	}

	lengthleft = strlen(path);

	for (i = 0; i < dir->numfiles; i++)
	{
		if (strncasecmp(dir->files[i].name, path, lengthleft))
			continue;

		*length = dir->files[i].length;
		*sector = dir->files[i].sector;
		*sectors = dir->files[i].sectors;
		return 1;
	}

	return 0;
}

/*
============
CD_LoadFile
============
*/
int CD_LoadFile( const char* path, void** buffer )
{
	int length, sector, sectors;

	*buffer = NULL;

	if (CD_FindFile(path, &length, &sector, &sectors) == 1)
	{
		*buffer = memalign(64, sectors * CD_SECTOR_SIZE);
		CD_TryReadSectors(sector, sectors, *buffer);
	}

	return length;
}

/*
================
CD_FindAddonFile
================
*/
cdfile_t* CD_FindAddonFile( cddirectory_t* dir )
{
	int i;
	cdfile_t* file;

	for (i = 0; i < dir->numfiles; i++)
	{
		file = &dir->files[i];

		if (strcasecmp(file->name, "HLADDON.GBX;1"))
			continue;

		if (CD_TryReadSectors(file->sector, 1, cd_sector) && !memcmp(cd_sector, "SDJ\r\n", 5))
			return file;
	}

	for (i = 0; i < dir->numdirs; i++)
	{
		file = CD_FindAddonFile(&dir->dirs[i]);
		if (file)
			return file;
	}

	return NULL;
}

/*
============
CD_FindAddon
============
*/
int CD_FindAddon( int* length, int* sector, int* sectors )
{
	cdfile_t* file;

	*length = *sector = *sectors = 0;

	if (!cd_volume_sectors && !CD_Init())
		return 0;

	file = CD_FindAddonFile(&cd_root);
	if (!file)
		return 0;

	*length = file->length;
	*sector = file->sector;
	*sectors = file->sectors;
	return 1;
}

/*
============
CD_BeginSwap
============
*/
int CD_BeginSwap( void )
{
	cd_swap_state = CD_SWAP_STOP;
	return 1;
}

/*
============
CD_EndSwap
============
*/
void CD_EndSwap( void )
{
	cd_swap_state = CD_SWAP_IDLE;
}

/*
============
CD_PollSwap
============
*/
int CD_PollSwap( void )
{
	int status, type, mode;
	uint64_t end;

	switch (cd_swap_state)
	{
	case CD_SWAP_STOP:
		status = sceCdStatus();
		if (status == SCECdStatShellOpen)
		{
			cd_swap_state = CD_SWAP_CHECK_DISC;
			return CD_SWAP_TRAY_OPEN;
		}

		if (sceCdStop())
			cd_swap_state = CD_SWAP_STOPPING;
		else if (status == SCECdStatStop)
			cd_swap_state = CD_SWAP_EJECT;

		return CD_SWAP_BUSY;

	case CD_SWAP_STOPPING:
		if (!sceCdSync(1))
			cd_swap_state = CD_SWAP_EJECT;

		return CD_SWAP_BUSY;

	case CD_SWAP_EJECT:
		cd_swap_state = sceCdTrayReq(SCECdTrayOpen, NULL) ? CD_SWAP_OPENING : CD_SWAP_STOP;
		return CD_SWAP_BUSY;

	case CD_SWAP_OPENING:
		status = sceCdStatus();
		if (status == SCECdStatShellOpen)
		{
			end = Sys_Milliseconds() + 33;

			while (Sys_Milliseconds() < end)
				;

			cd_swap_state = CD_SWAP_CHECK_DISC;
			return CD_SWAP_TRAY_OPEN;
		}

		if (status != SCECdStatStop)
			cd_swap_state = CD_SWAP_STOP;

		return CD_SWAP_BUSY;

	case CD_SWAP_CHECK_DISC:
		if (sceCdDiskReady(1) != SCECdComplete)
			return sceCdStatus() == SCECdStatShellOpen ? CD_SWAP_TRAY_OPEN : CD_SWAP_WAIT_DISC;

		type = sceCdGetDiskType();
		if (type != SCECdPS2CD && type != SCECdPS2DVD)
		{
			cd_swap_state = CD_SWAP_EJECT;
			return CD_SWAP_WRONG_DISC;
		}

		mode = type == SCECdPS2DVD ? SCECdMmodeDvd : SCECdMmodeCd;
		if (mode != Sys_GetDiscMode())
		{
			Sys_SetDiscMode(type == SCECdPS2DVD);
			mode = Sys_GetDiscMode();
			sceCdInit(SCECdINIT);
			sceCdMmode(mode);
		}

		cd_swap_state = CD_SWAP_COMPLETE;
		return CD_SWAP_READY;

	case CD_SWAP_COMPLETE:
		return CD_SWAP_READY;

	default:
		cd_swap_state = CD_SWAP_IDLE;
		return CD_SWAP_INACTIVE;
	}
}

/*
============
CD_SwapDisc
============
*/
void CD_SwapDisc( void )
{
	CD_BeginSwap();

	while (CD_PollSwap() != CD_SWAP_READY)
		;

	CD_EndSwap();
}

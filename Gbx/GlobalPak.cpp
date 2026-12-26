#include <limits.h>
#include <malloc.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include "CDRead.h"
#include "ExtraPrecache.h"
#include "GameSave.h"
#include "HLPak.h"
#include "StreamZip.h"
#include "cmd.h"
#include "common.h"
#include "console.h"
#include "host.h"
#include "model.h"
#include "Jade/Memory.h"

#define GLOBAL_PAK_PATH "PAKS\\GLOBAL.PAK;1"

#if HLGBX_PS2SDK_OSS
#define RESTORE_PAK_PATH GLOBAL_PAK_PATH
#else
#define RESTORE_PAK_PATH "PAKS\\GRESTORE.PAK;1"
#endif

enum
{
	GAMEPAK_UNLOADED = 1,
	GAMEPAK_LOADED,
	GAMEPAK_REGISTERED
};

extern "C"
{
	void S_InitSentences( void );
	void TextMessageInit( void );
	void S_AddGlobalSound( const char* name, void* data );
	void S_AddGameSound( const char* name, void* data );
	void S_ClearGameSounds( void );
	void S_InitGameSounds( void );
	void S_InitLevelSounds( void );
}

void HUD_ResetWeaponResources( void );

hlpak_t globalpak;
int globalpak_borrowed;
hlpak_t gamepak;
int gamepak_hunkmark;
hlpak_t systempak;

char gamepak_loaded[8];
char gamepak_directory[8];
int globalpak_initialized;
int gamepak_state;
int systempak_initialized;

/*
==============
GlobalPak_Init
==============
*/
int GlobalPak_Init( void )
{
	unsigned char header[CD_SECTOR_SIZE] __attribute__((aligned(64)));
	unsigned int expanded;
	int length, sector, sectors;

	if (!CD_FindFile(GLOBAL_PAK_PATH, &length, &sector, &sectors)
		|| length < 4 || !CD_TryReadSectors(sector, 1, header))
		return 0;
	expanded = CD_ReadWord(header);
	if (expanded < 12 || expanded > INT_MAX)
		return 0;

	HLPak_Init(&globalpak);
	globalpak.mode = HLPAK_FIXED;
	Jade_PushMemoryHint();
	Jade_SetMemoryHint(MEMORY_LONG_LIVED);
	globalpak.data = (unsigned char*)memalign(64, expanded);
	Jade_PopMemoryHint();
	if (!globalpak.data)
		return 0;

	globalpak.length = expanded;
	globalpak_initialized = 1;
	globalpak_borrowed = 0;
	return 1;
}

/*
==============
GlobalPak_Load
==============
*/
int GlobalPak_Load( void )
{
	return HLPak_Load(&globalpak, GLOBAL_PAK_PATH);
}

/*
==================
GlobalPak_Precache
==================
*/
void GlobalPak_Precache( void )
{
	int i;
	const char* name;
	const char* path;
	void* data;

	for (i = 0; i < globalpak.numfiles; i++)
	{
		name = globalpak.files[i].name;
		data = globalpak.data + globalpak.files[i].filepos;

		path = strstr(name, "models/");
		if (path)
			Mod_AddGlobalModel(path, data);

		path = strstr(name, "sprites/");
		if (path && !strstr(name, ".txt"))
			Mod_AddGlobalModel(path, data);

		path = strstr(name, "sound/");
		if (path)
			S_AddGlobalSound(path + sizeof("sound/") - 1, data);
	}

	Mod_InitGame();
	S_InitGameSounds();
}

/*
==================
GlobalPak_FindFile
==================
*/
int GlobalPak_FindFile( const char* name, void** data, int* length )
{
	int i;

	if (!globalpak.data)
		return 0;

	for (i = 0; i < globalpak.numfiles; i++)
	{
		if (HLPak_NameMatches(globalpak.files[i].name, name))
		{
			*data = globalpak.data + globalpak.files[i].filepos;
			*length = globalpak.files[i].filelen;
			return 1;
		}
	}

	return 0;
}

/*
================
GlobalPak_Borrow
================
*/
void* GlobalPak_Borrow( void )
{
	globalpak_borrowed = 1;
	return globalpak.data;
}

/*
=================
GlobalPak_Restore
=================
*/
int GlobalPak_Restore( void )
{
	unsigned char header[CD_SECTOR_SIZE] __attribute__((aligned(64)));
	int length, sector, sectors;
	void* data;

	if (!globalpak.data || !CD_FindFile(RESTORE_PAK_PATH, &length, &sector, &sectors)
		|| length < 4 || !CD_TryReadSectors(sector, 1, header)
		|| CD_ReadWord(header) > (unsigned int)globalpak.length)
		return 0;
	data = StreamZip_LoadSectors(sector, sectors, STREAMZIP_FIXED, length, &length, globalpak.data);
	globalpak_borrowed = 0;

#if HLGBX_PS2SDK_OSS
	if (data)
		Mod_ReloadGlobalModels();
#endif

	return data != NULL;
}

/*
============
GamePak_Init
============
*/
void GamePak_Init( void )
{
	gamepak_loaded[0] = 0;

	strcpy(gamepak_directory, "valve");

	HLPak_Init(&gamepak);
	Hunk_AllocName(0, "-GAME_PAK-");
	gamepak_hunkmark = Hunk_LowMark();
	gamepak_state = GAMEPAK_UNLOADED;
}

/*
====================
GamePak_SetDirectory
====================
*/
int GamePak_SetDirectory( const char* name )
{
	if (strlen(name) >= sizeof(gamepak_directory))
		return 0;

	strcpy(gamepak_directory, name);
	return 1;
}

void GamePak_Precache( void );
void GamePak_ClearAssets( void );

/*
==============
GamePak_Update
==============
*/
void GamePak_Update( void )
{
	if (!strcasecmp(gamepak_loaded, gamepak_directory))
		return;

	CD_ResumeRPC();
	R_ClearPlayerModels();
	COM_ResetGameDirectory();

	if (strcasecmp(gamepak_directory, "VALVE"))
		COM_SetGameDirectory(gamepak_directory);

	HUD_ResetWeaponResources();
	S_InitSentences();
	TextMessageInit();

	GamePak_Release();

	if (!GamePak_Load(gamepak_directory))
	{
		gamepak_loaded[0] = 0;
		return;
	}

	GamePak_Precache();
	ExtraPrecache_Init();
	GameSave_InitIconPak();

	strcpy(gamepak_loaded, gamepak_directory);
}

/*
=================
GamePak_SetGame_f
=================
*/
void GamePak_SetGame_f( void )
{
	if (Cmd_Argc() == 2)
		GamePak_SetDirectory(Cmd_Argv(1));
	else
		Con_Printf("Loaded game: [%s], Current game [%s]\n", gamepak_loaded, gamepak_directory);
}

/*
==================
GamePak_SyncGame_f
==================
*/
void GamePak_SyncGame_f( void )
{
	GamePak_Update();
}

/*
====================
GamePak_InitCommands
====================
*/
void GamePak_InitCommands( void )
{
	Cmd_AddCommand("setgame", GamePak_SetGame_f);
	Cmd_AddCommand("syncgame", GamePak_SyncGame_f);
}

/*
============
GamePak_Load
============
*/
int GamePak_Load( const char* name )
{
	char path[112];
	char* p;
	int length;

	length = snprintf(path, sizeof(path), "%s\\%s.PAK;1", name, name);

	if (length < 0 || length >= (int)sizeof(path))
		return 0;

	for (p = path; *p; p++)
	{
		if (*p >= 'a' && *p <= 'z')
			*p -= 'a' - 'A';

		if (*p == '/')
			*p = '\\';
	}

	gamepak.mode = HLPAK_HUNK;

	if (!HLPak_Load(&gamepak, path))
	{
		Hunk_FreeToLowMark(gamepak_hunkmark);
		HLPak_Init(&gamepak);
		return 0;
	}

	Host_SetHunkLevel();
	gamepak_state = GAMEPAK_LOADED;
	return 1;
}

/*
===============
GamePak_Release
===============
*/
void GamePak_Release( void )
{
	if (gamepak_state == GAMEPAK_REGISTERED)
		GamePak_ClearAssets();

	if (gamepak_state == GAMEPAK_LOADED || gamepak_state == GAMEPAK_REGISTERED)
	{
		Hunk_FreeToLowMark(gamepak_hunkmark);
		HLPak_Init(&gamepak);
	}

	gamepak_state = GAMEPAK_UNLOADED;
}

/*
================
GamePak_FindFile
================
*/
int GamePak_FindFile( const char* name, void** data, int* length )
{
	int i;

	if (!gamepak.data)
		return 0;

	for (i = 0; i < gamepak.numfiles; i++)
	{
		if (HLPak_NameMatches(gamepak.files[i].name, name))
		{
			*data = gamepak.data + gamepak.files[i].filepos;
			*length = gamepak.files[i].filelen;
			return 1;
		}
	}

	return 0;
}

/*
================
GamePak_Precache
================
*/
void GamePak_Precache( void )
{
	int i;
	const char* name;
	const char* path;
	void* data;

	for (i = 0; i < gamepak.numfiles; i++)
	{
		name = gamepak.files[i].name;
		data = gamepak.data + gamepak.files[i].filepos;

		path = strstr(name, "models/");
		if (path)
			Mod_AddGameModel(path, data);

		path = strstr(name, "sprites/");
		if (path && !strstr(name, ".txt"))
			Mod_AddGameModel(path, data);

		path = strstr(name, "sound/");
		if (path)
			S_AddGameSound(path + sizeof("sound/") - 1, data);
	}

	Mod_InitLevel();
	S_InitLevelSounds();
	gamepak_state = GAMEPAK_REGISTERED;
}

/*
===================
GamePak_ClearAssets
===================
*/
void GamePak_ClearAssets( void )
{
	Mod_ClearGameModels();
	S_ClearGameSounds();
}

/*
==============
SystemPak_Init
==============
*/
int SystemPak_Init( void )
{
	HLPak_Init(&systempak);
	systempak.mode = HLPAK_HEAP;

	if (!HLPak_Load(&systempak, "PAKS\\SYSTEM.PAK;1"))
		return 0;

	systempak_initialized = 1;
	return 1;
}

/*
=================
SystemPak_GetFile
=================
*/
void SystemPak_GetFile( const char* name, void** data, int* length )
{
	HLPak_GetFile(&systempak, name, data, length);
}

#ifndef HLPAK_H
#define HLPAK_H

typedef struct
{
	char name[56];
	int filepos;
	int filelen;
} hlpakfile_t;

typedef struct
{
	int numfiles;
	hlpakfile_t* files;
	int sector;
	int sectors;
	int length;
	unsigned char* data;
	int mode;
} hlpak_t;

enum
{
	HLPAK_HEAP = 1,
	HLPAK_HUNK,
	HLPAK_FIXED
};

#ifdef __cplusplus
extern "C" {
#endif

extern hlpak_t globalpak;

void HLPak_Init( hlpak_t* pak );
int HLPak_Load( hlpak_t* pak, const char* name );
int HLPak_Attach( hlpak_t* pak, void* data, int length );
int HLPak_LoadIndex( hlpak_t* pak, const char* name );
void HLPak_Close( hlpak_t* pak );
void HLPak_FreeIndex( hlpak_t* pak );
void HLPak_GetFile( const hlpak_t* pak, const char* name, void** data, int* length );
int HLPak_FindFile( const hlpak_t* pak, const char* name );
int HLPak_NameMatches( const char* name, const char* entry );

#ifdef __cplusplus
}
#endif

int GlobalPak_Init( void );
int GlobalPak_Load( void );
#ifdef __cplusplus
extern "C" {
#endif
void GlobalPak_Precache( void );
int GlobalPak_FindFile( const char* name, void** data, int* length );
#ifdef __cplusplus
}
#endif
void* GlobalPak_Borrow( void );
int GlobalPak_Restore( void );

void GamePak_Init( void );
void GamePak_Update( void );
#ifdef __cplusplus
extern "C"
#endif
void GamePak_InitCommands( void );
int GamePak_SetDirectory( const char* name );
int GamePak_Load( const char* name );
void GamePak_Release( void );
int GamePak_FindFile( const char* name, void** data, int* length );

int SystemPak_Init( void );
void SystemPak_GetFile( const char* name, void** data, int* length );

#endif

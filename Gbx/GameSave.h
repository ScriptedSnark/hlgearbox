#ifndef GAMESAVE_H
#define GAMESAVE_H

#ifdef __cplusplus
class CGUI;
#endif

typedef struct
{
	int iYear;
	signed char iMonth;
	signed char iDay;
	signed char iHour;
	signed char iMinute;
	int iChapter;
	char szTitle[80];
} game_save_metadata_t;

typedef struct
{
	int fUsed;
	int iSpace;
	int iGroup;
	char szName[32];
	char szPath[68];
	game_save_metadata_t metadata;
	char szLabel[80];
} game_save_entry_t;

#ifdef __cplusplus
extern "C" {
#endif

const char* GameSave_GetDirectory( void );
void Host_SavegameComment( char* pszComment );
int Host_SaveGame( const char* pszName, const char* pszComment );

#ifdef __cplusplus
}
#endif

void GameSave_InitIconPak( void );
int GameSave_WriteMarker( int iSlot, const char* pszDirectory );
int GameSave_DeleteMarker( int iSlot, const char* pszDirectory );
int GameSave_CheckMarker( int iSlot, const char* pszDirectory, int* pValid );
int GameSave_MarkerSpace( void );
void GameSave_FormatLabel( const game_save_metadata_t* pSave, char* pszLabel );
int GameSave_CompareEntries( const void* pFirst, const void* pSecond );
void GameSave_Initialize( void );
void GameSave_Shutdown( void );
void GameSave_SetGameName( const char* pszName );
void GameSave_SaveToMemFS( void );
void GameSave_DeleteMemFSSave( void );
int GameSave_ScanSave( int iSlot );
int GameSave_ScanLoad( int iSlot );
void GameSave_UpdateCardAvailability( void );
void GameSave_UpdateListing( int iSelected, int iPosition );
int GameSave_VerifySpace( int iSave );
int GameSave_CreateSave( int iSave );
int GameSave_LoadSave( int iSave );
int GameSave_DeleteSave( int iSave );
int GameSave_FormatCard( int iSlot );
int GameSave_IsOverwrite( int iSave );
int GameSave_RunCheck( int iState );
int GameSave_VerifyCardPresence( void );

#endif

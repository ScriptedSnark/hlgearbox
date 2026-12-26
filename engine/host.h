// host.h
#ifndef HOST_H
#define HOST_H

#include "cvardef.h"

#define DLL_ACTIVE 1
#define DLL_PAUSED 2
#define DLL_CLOSE 3
#define ENG_NORMAL (1 << 0)
#define ENG_NOLOADCONSOLE (1 << 2)
#define ENG_ESCAPEEXITS (1 << 4)
#define STATE_DORMANT 0
#define DLL_TRANS 4
#define STATE_ENDTRAINING 1
#define STATE_ENDLOGO 2
#define STATE_ENDDEMO 3
#define STATE_ENDDECAY 6
#define STATE_ENDDEATHMATCH 7

struct sizebuf_s;

typedef struct
{
	char* basedir;
	char* cachedir;
	int argc;
	char** argv;
	void* membase;
	int memsize;
} quakeparms_t;

#ifdef __cplusplus
extern "C" {
#endif

extern quakeparms_t host_parms;
extern int host_numclients;
extern int host_initialized;
extern int host_hunklevel;
extern int isDedicated;
extern int gfUseLANAuthentication;
extern int giActive, giSubState, giStateInfo;
extern int host_framecount;
extern int scr_skipupdate;
extern float host_frametime;
extern float host_time;
extern float realtime;
extern float oldrealtime;
extern unsigned short* host_basepal;
extern cvar_t fps_single, host_framerate, host_speeds, allowGame;
extern cvar_t rcon_password, developer, skill, deathmatch, coop, pausable;
extern int g_fPlayerFreeze;
int Host_FilterTime( float time );
int Host_Init( quakeparms_t* parms );
void ExecuteProfileSettings( const char* pszProfileName );
void Host_Shutdown( void );
void Host_SetHunkLevel( void );
int Host_Frame( float time, int iState, int* stateInfo );
void Host_GetHostInfo( float* fps, int* nActive, int* nSpectators, int* nMaxPlayers, char* pszMap );
void Host_PostFrameRate( float frameTime );
void Host_EndGame( const char* message, ... );
void Host_Error( const char* error, ... );
void Host_ServerFrame( void );
void Host_ShutdownServer( int crash );
void Host_ClearMemory( int bQuiet );
void Host_CheckAuthentication( void );
int COM_EntsForPlayerSlots( int nPlayers );
void Host_DeallocateDynamicData( void );
void Host_ReallocateDynamicData( void );
void Host_FindMaxClients( void );
void Host_InitLocal( void );
void Host_Connect_f( void );
void Host_Reconnect_f( void );
void Host_Pause_f( void );
void Host_Quit_f( void );
void Host_ClearSaveDirectory( void );
void Host_SoundFade_f( void );
void MaxPlayers_f( void );
void NumClients_f( void );
void Host_InitCommands( void );
void Host_ClearGameState( void );
void Host_EndSection( const char* pszSection );
void Host_Map( const char* mapstring, const char* mapName, int loadGame );
int Host_Load( const char* pName );
char* Host_FindRecentSave( char* pNameBuf );
void Host_SavegameComment( char* pszComment );
int Host_SaveGame( const char* pszSaveName, const char* pszSaveComment );
int SaveGame( const char* pszSlot, const char* pszComment );
int LoadGame( const char* pName );
int Host_SaveLevelState( const char* pszMap );
void CL_RestoreDecals( const char* fileName );
int LoadGamestate( const char* level, int createPlayers );
void LoadAdjacentEntities( const char* pOldLevel, const char* pLandmarkName );
void Host_WriteRestore( struct sizebuf_s* message );
int Sys_InitializeGameDLL( void );
int PF_IsMapValid_I( char* name );

#ifdef __cplusplus
}
#endif

#endif // HOST_H

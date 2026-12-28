// sys.h -- non-portable functions
#ifndef SYS_H
#define SYS_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct exefuncs_s;

int Sys_GetProcessorSpeed( void );

//
// memory protection
//
void Sys_PageIn( void* ptr, int size );
void Sys_MakeCodeWriteable( unsigned long startaddr, unsigned long length );

//
// system IO
//
void Sys_SetFPCW( void );
void Sys_PushFPCW_SetHigh( void );
void Sys_PopFPCW( void );
void MaskExceptions( void );
void Sys_TruncateFPU( void );

void Sys_Init( void );

// an error will cause the entire program to exit
void Sys_Error( const char* error, ... );

void Sys_Warning( const char* fmt, ... );

// send text to the console
void Sys_Printf( const char* fmt, ... );

void Sys_Quit( void );

float Sys_FloatTime( void );
void Sys_InitFloatTime( void );
uint64_t Sys_Milliseconds( void );

// called to yield for a little bit so as
// not to hog cpu when paused or debugging
void Sys_Sleep( void );

// Perform Key_Event () callbacks until the input que is empty
void Sys_SendKeyEvents( void );

int GetEngineState( void );
void GameSetSubState( int iSubState );
void GameSetState( int iState );
void GameSetBackground( int bNewSetting );
int GameInit( char* lpCmdLine, unsigned char* pMem, int iSize, struct exefuncs_s* pef, char* profile, int bIsDedicated );
void ForceReloadProfile( char* pszName );
void WriteConfiguration( void );
void SetStartupMode( int bMode );
void SetMessagePumpDisableMode( int bMode );
void SetPauseState( int bPause );
int GetPauseState( void );
void Keyboard_ReturnToGame( void );

int Sys_InitializeGameDLL( void );

int LoadEntityDLLs( const char* szBaseDir );
// Loads Server DLL
void LoadThisDll( const char* szDllFilename );
// Releases all entity dlls
void ReleaseEntityDlls( void );

#ifdef __cplusplus
}
#endif

#endif // SYS_H

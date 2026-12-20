// hud_handlers.h
#ifndef HUD_HANDLERS_H
#define HUD_HANDLERS_H

#include "usermsg.h"

#ifdef __cplusplus
extern "C" {
#endif

// command handlers
int hudAddCommand( char* cmd_name, void (*function)( void ) );
int hudHookUserMsg( const char* szMsgName, pfnUserMsgHook pfn, int localClient );
int hudServerCmd( const char* pszCmdString, int localClient );
int hudClientCmd( const char* pszCmdString );

#ifdef CDLL_INT_H
int GetScreenInfo( SCREENINFO* pscrinfo );

// cvar handlers
int hudRegisterVariable( char* szName, char* szValue, int flags );
float hudGetCvarFloat( char* szName );
char* hudGetCvarString( char* szName );

// player info handler
void hudGetPlayerInfo( int ent_num, hud_player_info_t* pinfo, int localClient );

// sound handlers
void hudPlaySoundByName( const char* szSound, float volume, int localClient );
void hudPlaySoundByNameSecondary( const char* szSound, float volume, int localClient );
void hudPlaySoundByIndex( int iSound, float volume, int localClient );

void hudDrawConsoleStringLen( const char* string, int* length, int* height );
void hudConsolePrint( const char* string );
void hudCenterPrint( const char* string, int localClient );
#endif

#ifdef __cplusplus
}
#endif

#endif // HUD_HANDLERS_H

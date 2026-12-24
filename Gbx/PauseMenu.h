#ifndef GBX_PAUSEMENU_H
#define GBX_PAUSEMENU_H

extern char g_szPauseMenuPack[56];
extern char g_szPauseMenuDefinition[56];
extern char g_szPauseMenuScreen[56];

void PauseMenu_SetPack( const char* pack );
void PauseMenu_SetDefinition( const char* definition );
void PauseMenu_SetScreen( const char* screen );
void PauseMenu_Set( const char* pack, const char* definition, const char* screen );

#ifdef __cplusplus
extern "C" {
#endif

void PauseMenu_Init( void );
void PauseMenu_Open( int localClient );
void PauseMenu_Close( void );
void PauseMenu_Draw( void );
void PauseMenu_CheckInput( void );
void PauseMenu_ResetNotices( void );

#ifdef __cplusplus
}
#endif

#endif

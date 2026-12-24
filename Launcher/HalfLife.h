#ifndef HALFLIFE_H
#define HALFLIFE_H

#include "../engine/vid.h"
#include <stdint.h>

class CGUI;

enum
{
	FRONTEND_INPUT_MODE = 1,
	FRONTEND_PAD1_ONLY,
	FRONTEND_PAD2_ONLY,
	GAME_INPUT_MODE
};

extern CGUI* g_pGUI;
extern char g_szFrontendPack[56];
extern char g_szFrontendDefinition[56];
extern char g_szFrontendScreen[56];

void HalfLife_SetFrontend( const char* pack, const char* definition, const char* screen );
void HalfLife_SetFrontendPack( const char* pack );
void HalfLife_SetFrontendDefinition( const char* definition );
void HalfLife_SetFrontendScreen( const char* screen );
int HalfLife_HasFrontendScreen( void );
void HalfLife_GetVideoMode( viddef_t* mode );
extern "C" int HalfLife_GetBuildNumber( void );
int HalfLife_RunFrontend( void );
uint64_t HalfLife_LastInput( void );
void HalfLife_SetInputMode( int mode );
void HalfLife_UpdateInput( int mode );
void HalfLife_PushInputMode( void );
void HalfLife_PopInputMode( void );
void HalfLife_SetInputGUI( CGUI* pGUI );
void HalfLife_PushInputGUI( void );
void HalfLife_PopInputGUI( void );

#endif

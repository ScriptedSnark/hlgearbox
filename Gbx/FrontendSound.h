#ifndef FRONTENDSOUND_H
#define FRONTENDSOUND_H

#include "../engine/sound.h"

#ifdef __cplusplus
extern "C" {
#endif

int FrontendSound_Init( void );
void FrontendSound_Load( void );
void FrontendSound_Play( const char* pszName, float left, float right );
void FrontendSound_SetEffectVolume( float volume );
void FrontendSound_SetBGMVolume( float volume );
int FrontendSound_SetInputVolume( unsigned short volume );
int FrontendSound_StartInput( void* buffer, int size );
unsigned int FrontendSound_InputPosition( void );

#ifdef __cplusplus
}
#endif

#endif

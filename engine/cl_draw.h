// cl_draw.h
#ifndef CL_DRAW_H
#define CL_DRAW_H

#include "model.h"
#include "usermsg.h"

struct rect_s;

#ifdef __cplusplus
extern "C" {
#endif

extern int ghCrosshair[MAX_LOCAL_CLIENTS];
extern int gSpriteMipMap;
extern msprite_t* gpSprite;

// Sprites
void SPR_Init( int localClient );
void SPR_Shutdown( void );

void SetCrosshair( int hspr, struct rect_s rc, int r, int g, int b, int localClient );
void DrawCrosshair( int x, int y, int localClient );

int SPR_Load( const char* pTextureName );
int SPR_Frames( int hSprite );
int SPR_Width( int hSprite, int frame );
int SPR_Height( int hSprite, int frame );
void SPR_Set( int hSprite, int r, int g, int b );
void SPR_Draw( int frame, int x, int y, const struct rect_s* prc );
void SPR_DrawHoles( int frame, int x, int y, const struct rect_s* prc );
void SPR_DrawAdditive( int frame, int x, int y, const struct rect_s* prcSubRect );

// Scissor test
void SPR_EnableScissor( int x, int y, int width, int height );
void SPR_DisableScissor( void );

#ifdef __cplusplus
}
#endif

#endif // CL_DRAW_H

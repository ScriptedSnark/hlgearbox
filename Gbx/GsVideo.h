#ifndef GBX_GSVIDEO_H
#define GBX_GSVIDEO_H

#include <stdint.h>

typedef struct
{
	uint64_t pmode;
	uint64_t smode2;
	uint64_t dispfb2;
	uint64_t display2;
	uint64_t bgcolor;
	uint64_t dispfb1;
	uint64_t display1;
	uint64_t reserved;
} gsDisplayEnvironment_t;

typedef struct
{
	gsDisplayEnvironment_t display[2];
	uint64_t draw[2][44];
	short frameWidth;
	short height;
	short format;
	short frameBase[2];
	short depthFormat;
	short depthBase;
} __attribute__((aligned(16))) gsVideoEnvironment_t;

typedef struct
{
	int x, y;
	int width, height;
} gsViewport_t;

#ifdef __cplusplus
extern "C" {
#endif

extern int g_iGsVideoWidth, g_iGsVideoHeight;
extern int g_iGsViewCenterX, g_iGsViewCenterY;
extern gsViewport_t g_GsViewports[8];
extern gsVideoEnvironment_t g_GsVideoEnvironment;
extern gsVideoEnvironment_t* g_pGsVideoEnvironment;
extern int g_fGsVideoInitialized;
extern short g_iGsFrameBases[2];

void GS_SetCrtMode( int pal );
void GS_SelectVideoMode( int pal );
void GS_BuildVideoEnvironment( gsVideoEnvironment_t* env, short width, short height,
	short format, short depthTest, short depthFormat, short depthEnable, int pal );
void GS_ApplyDisplayEnvironment( gsVideoEnvironment_t* env, int buffer, int enable );
void GS_SubmitDrawEnvironment( gsVideoEnvironment_t* env, int buffer, int clear );
void GS_DisableClearWrites( gsVideoEnvironment_t* env );
void GS_SetVideoMode( int pal );

#ifdef __cplusplus
}
#endif

#endif

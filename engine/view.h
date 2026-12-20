// view.h
#ifndef VIEW_H
#define VIEW_H

#include "cvardef.h"
#include "usermsg.h"

typedef struct
{
	float pitchvel;
	int nodrift;
	float driftmove;
	float laststop;
} pitchdrift_t;

#ifdef __cplusplus
extern "C" {
#endif

extern pitchdrift_t cl_pitchdrift[MAX_LOCAL_CLIENTS];
extern int noclip_anglehack;
extern int onground[MAX_LOCAL_CLIENTS];
extern cvar_t v_centermove;
extern cvar_t v_centerspeed;
extern float view_idlescale;

extern cvar_t v_texgamma;		// source gamma of textures
extern cvar_t v_lambert;
extern cvar_t v_direct;

extern unsigned char texgammatable[256];
extern int lineargammatable[1024];
extern int screengammatable[1024];

extern cvar_t chase_active;

extern float v_blend[4];		// rgba 0.0 - 1.0

void V_Init( void );
void V_StartPitchDrift( int localClient );
void V_StopPitchDrift( int localClient );
void V_DriftPitch( int localClient );
float V_CalcBob( int localClient );
float V_CalcRoll( const float* angles, const float* velocity, float rollangle, float rollspeed );
int V_CheckGamma( void );
void V_CalcBlend( void );
void V_UpdatePalette( void );
void V_CalcRefdef( int localClient );
void V_CalcIntermissionRefdef( int localClient );
void V_RenderView( int localClient );

void Chase_Init( void );
void Chase_Reset( void );
void Chase_Update( void );

#ifdef __cplusplus
}
#endif

#endif // VIEW_H

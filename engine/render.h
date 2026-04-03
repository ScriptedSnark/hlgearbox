#ifndef RENDER_H
#define RENDER_H

#include "cvardef.h"

typedef struct vrect_s
{
	int x, y, width, height;
	struct vrect_s *pnext;
} vrect_t;

typedef struct
{
	vrect_t vrect;
	vrect_t aliasvrect;
	int vrectright, vrectbottom;
	int aliasvrectright, aliasvrectbottom;
	float vrectrightedge;
	float fvrectx, fvrecty;
	float fvrectx_adj, fvrecty_adj;
	int vrect_x_adj_shift20, vrectright_adj_shift20;
	float fvrectright_adj, fvrectbottom_adj;
	float fvrectright, fvrectbottom;
	float horizontalFieldOfView;
	float xOrigin, yOrigin;
	float vieworg[3];
	float viewangles[3];
	struct
	{
		unsigned char r, g, b;
	} ambientlight;
} refdef_t;

#ifdef __cplusplus
extern "C" {
#endif

extern refdef_t r_refdef;
extern cvar_t r_norefresh;
extern cvar_t gl_widescreen;
extern cvar_t gl_spriteblend;
extern cvar_t gl_flipmatrix;
extern cvar_t crosshair;
extern int r_widescreen;
extern int r_framecount;
extern float r_origin[3], vpn[3], vright[3], vup[3];
extern int d_lightstylevalue[256];
extern int glwidth, glheight;
extern int c_misc_starts, c_misc_verts;

void R_Init( void );
void R_SetupFrame( int localClient );
void R_SetupGL( int localClient );
void R_RenderView( int localClient );
void R_AnimateLight( void );
void R_PolyBlend( int localClient );
int ScreenTransform( const float *point, float *screen );

#ifdef __cplusplus
}
#endif

#endif

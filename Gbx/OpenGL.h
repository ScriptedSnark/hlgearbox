#ifndef GBX_OPENGL_H
#define GBX_OPENGL_H

#include <GL/gl.h>
#include <stdint.h>

enum
{
	VU1_DRAW = 0,
	VU1_DRAWWORLD,
	VU1_DRAWBATCH,
	VU1_DRAWFOG,
	VU1_DRAWCULLED
};

enum
{
	GL_ARRAYS_FLOAT4 = 0,
	GL_ARRAYS_PACKED,
	GL_ARRAYS_PACKED_COLOR,
	GL_ARRAYS_WHITE
};

#define GS_PRIM_TRIANGLE_STRIP	4
#define GS_PRIM_TRIANGLE_FAN	5

#define MAX_GL_VERTS			74

#define GL_UNCACHED( p )		((uintptr_t)(p) | 0x30000000)

typedef unsigned int glquad_t __attribute__((mode(TI), may_alias));

typedef struct
{
	float	positions[2][MAX_GL_VERTS][4];
	float	colors[2][MAX_GL_VERTS][4];
	float	texcoords[2][MAX_GL_VERTS][4];
	float*	position;
	float*	color;
	float*	texcoord;
	int		buffer;
	int		numverts;
} __attribute__((aligned(64))) glbatch_t;

#ifdef __cplusplus
extern "C" {
#endif

extern int		gl_clientarrays;
extern const void* gl_vertexpointer;
extern const void* gl_colorpointer;
extern const void* gl_texcoordpointer;
extern int		gl_numverts;
extern int		gl_primitive;				// GS_PRIM_
extern float	gl_color[4];
extern float	gl_texcoord[4];
extern float	gl_loddistance;
extern float	gl_texturescale;

void GL_InitDriver( void );
void GL_BeginFrame( void );
void GL_EndFrame( void );
void GL_SetProgram( int program );
void GL_UploadCurrentTexture( void );

void GL_DrawArrays( int format );
int GL_BatchHasRoom( void );
void GL_BatchArrays( int format );
void GL_FlushBatch( void );

void GL_AddToBatch( glbatch_t* batch, int numverts, int primitive, int format );
void GL_DrawBatch( glbatch_t* batch );

/*
===============
GL_BatchVertex
===============
*/
static inline void GL_BatchVertex( glbatch_t* batch, float s, float t, const float* color, float alpha, const float* position )
{
	batch->texcoord[0] = s;
	batch->texcoord[1] = t;
	batch->texcoord[2] = 1;
	batch->texcoord[3] = 0;
	batch->texcoord += 4;

	batch->color[0] = color[0];
	batch->color[1] = color[1];
	batch->color[2] = color[2];
	batch->color[3] = alpha;
	batch->color += 4;

	batch->position[0] = position[0];
	batch->position[1] = position[1];
	batch->position[2] = position[2];
	batch->position[3] = 1;
	batch->position += 4;
}

#ifdef __cplusplus
}
#endif

#endif

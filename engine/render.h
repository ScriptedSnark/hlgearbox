// render.h -- public interface to refresh functions
#ifndef RENDER_H
#define RENDER_H

#include "cvardef.h"
#include "model.h"
#include "usermsg.h"

//=============================================================================

typedef struct vrect_s
{
	int x, y, width, height;
	struct vrect_s* pnext;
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

#define MAX_LIGHTMAPS		64
#define TEXTURE_RANDOM_SIZE	20
#define BACKFACE_EPSILON	0.01f

#define SURF_DONTWARP		0x100
#define SURF_VERTEXLIT		0x400

struct cl_entity_s;
struct dlight_s;

typedef struct glpoly_s glpoly_t;

typedef struct efrag_s
{
	struct mleaf_s* leaf;
	struct efrag_s* leafnext;
	struct cl_entity_s* entity;
	struct efrag_s* entnext;
} efrag_t;

#define NODE_VISFRAME(node, localClient)	(((short*)&(node)->visframe)[localClient])

#define SURF_TEXTURECHAIN(surf)				(*(msurface_t**)&(surf)->drawdata)

#ifdef __cplusplus
extern "C" {
#endif

extern refdef_t r_refdef;

extern float r_blend; // Global blending factor for the current entity

//
// refresh
//
extern float r_origin[3], vpn[3], vright[3], vup[3];
extern float modelorg[3], r_entorigin[3];

extern struct cl_entity_s r_worldentity;
extern struct cl_entity_s* currententity;

extern short r_visframecount[MAX_LOCAL_CLIENTS];
extern int r_framecount;
extern mplane_t frustum[4];
extern int mirror;
extern int mirrortexturenum;
extern int skytexturenum;
extern int particletexture;
extern int texture_extension_number;
extern int r_widescreen;
extern int r_fogging;
extern mleaf_t* r_viewleaf[MAX_LOCAL_CLIENTS];
extern mleaf_t* r_oldviewleaf[MAX_LOCAL_CLIENTS];
extern int d_lightstylevalue[256];	// 8.8 fraction of base light value
extern float r_xfrustum, r_yfrustum;
extern float gldepthmin, gldepthmax;

extern int glwidth, glheight;
extern int c_glpoly_starts, c_glpoly_verts;
extern int c_lightmap_starts, c_lightmap_verts;
extern int c_masked_starts, c_masked_verts;
extern int c_water_starts, c_water_verts;
extern int c_decal_starts, c_decal_verts;
extern int c_misc_starts, c_misc_verts;
extern int c_particle_starts, c_particle_verts;
extern int c_model_starts, c_model_verts, c_model_tris;
extern int r_drawingviewmodel;

extern cvar_t r_norefresh;
extern cvar_t r_drawentities;
extern cvar_t r_drawviewmodel;
extern cvar_t r_speeds;
extern cvar_t r_fullbright;
extern cvar_t r_shadows;
extern cvar_t r_glowshellfreq;
extern cvar_t r_wateralpha;
extern cvar_t r_dynamic;
extern cvar_t r_novis;
extern cvar_t gl_flashblend;
extern cvar_t gl_wateramp;
extern cvar_t gl_spriteblend;
extern cvar_t gl_alphamin;
extern cvar_t gl_overbright;
extern cvar_t gl_monolights;
extern cvar_t gl_flipmatrix;
extern cvar_t gl_widescreen;
extern cvar_t gl_vsync;
extern cvar_t gl_nearfog;
extern cvar_t gl_farfog;
extern cvar_t gl_smoothmodels;
extern cvar_t gl_affinemodels;
extern cvar_t gl_lod;
extern cvar_t gl_lod_zoom;
extern cvar_t cl_zoom_factor;
extern cvar_t cl_skyname;
extern cvar_t crosshair;

void R_Init( void );
void R_NewMap( int localClient );
void R_RenderView( int localClient );		// must set r_refdef first
void R_RenderScene( int localClient );
void R_SetupFrame( int localClient );
void R_SetupGL( int localClient );
void R_DrawViewModel( int localClient );
void R_PreDrawViewModel( int localClient );
void R_PolyBlend( int localClient );
float CalcFov( float fov_x, float width, float height );
int ScreenTransform( const float* point, float* screen );

int R_CullBox( const float* mins, const float* maxs );
void R_RotateForEntity( struct cl_entity_s* e );
void R_DrawSpriteModel( struct cl_entity_s* e, int localClient );

// R_EFRAG.C
void R_ClearEfrags( int localClient );
void R_AddEfrags( struct cl_entity_s* ent, int localClient );
void R_StoreEfrags( efrag_t** ppefrag, int localClient );

// GL_WARP.C
extern float turbsin[256], turbsin2[256], turbwarp[256];

void R_InitTurb( void );
void D_SetFadeColor( int r, int g, int b, int fog );
void R_LoadSkys( void );			// called at level load
void R_DrawSkyChain( msurface_t* s );
void R_ClearSkyBox( void );
void R_DrawSkyBox( void );

// R_PART.C
void R_InitParticles( void );
void R_ClearParticles( int localClient );

// GL_RLIGHT.C
extern int r_dlightframecount;
extern int r_dlightchanged;
extern int r_dlightactive;

void R_AnimateLight( void );
void R_RenderDlights( void );
void D_FlushCaches( void );
void R_AdvanceSurfaceFrame( void );
void R_MarkLights( struct dlight_s* light, int bit, mnode_t* node );
void R_PushDlights( void );
#ifdef CONST_H
colorVec R_LightVec( const float* start, const float* end );
colorVec R_LightPoint( const float* p );
#endif

// GL_RSURF.C
extern glpoly_t* lightmap_polys[MAX_LIGHTMAPS];
extern int lightgammatable[1024];
extern cvar_t v_lightgamma;

void R_DrawBrushModel( struct cl_entity_s* e, int localClient );
void R_DrawWorld( int localClient );
void R_MarkLeaves( int localClient );
void GL_ClearLightmapBlocks( void );
void GL_AllocSurfaceLightmap( struct msurface_s* surf );
void GL_AllocLightmaps( void );
int GL_SurfaceDisplayListSize( int numverts );
void GL_AllocSurfaceDisplayLists( int size );
void GL_BuildLightmaps( int localClient );
int GL_PolyVertex( int numverts, int vertex );

#ifdef __cplusplus
}
#endif

#endif // RENDER_H

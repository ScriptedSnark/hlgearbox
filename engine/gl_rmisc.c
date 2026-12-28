// r_misc.c

#if HLGBX_PS2GL
#include <kernel.h>
#endif
#include <GL/gl.h>
#include <string.h>

typedef float vec3_t[3];
#include "const.h"
#include "client.h"
#include "cmd.h"
#include "console.h"
#include "cvar.h"
#include "decal.h"
#include "gl_tex.h"
#include "render.h"
#include "r_part.h"
#include "shake.h"
#include "sys.h"
#include "vid.h"

#define SURFACE_COLOR_VERTICES	74

cvar_t	r_norefresh = { "r_norefresh", "0" };
cvar_t	r_drawentities = { "r_drawentities", "1" };
cvar_t	r_drawviewmodel = { "r_drawviewmodel", "1" };
cvar_t	r_speeds = { "r_speeds", "0" };
cvar_t	r_drawadaptive = { "r_drawadaptive", "0" };
cvar_t	d_spriteskip = { "d_spriteskip", "0" };
cvar_t	r_fullbright = { "r_fullbright", "1" };
cvar_t	r_decals = { "r_decals", "300" };
cvar_t	mp_decals = { "mp_decals", "300", FCVAR_ARCHIVE };
cvar_t	r_mirroralpha = { "r_mirroralpha", "1" };
cvar_t	r_wateralpha = { "r_wateralpha", "1" };
cvar_t	r_dynamic = { "r_dynamic", "1" };
cvar_t	r_novis = { "r_novis", "0" };
cvar_t	r_wadtextures = { "r_wadtextures", "0" };
cvar_t	r_shadows = { "r_shadows", "0" };
cvar_t	r_mmx = { "r_mmx", "0" };
cvar_t	r_traceglow = { "r_traceglow", "0" };
cvar_t	r_glowshellfreq = { "r_glowshellfreq", "2.2" };
cvar_t	r_drawwater = { "r_drawwater", "1" };

cvar_t	gl_clear = { "gl_clear", "0" };
cvar_t	gl_smoothmodels = { "gl_smoothmodels", "1" };
cvar_t	gl_affinemodels = { "gl_affinemodels", "0" };
cvar_t	gl_flashblend = { "gl_flashblend", "0" };
cvar_t	gl_playermip = { "gl_playermip", "0" };
cvar_t	gl_nocolors = { "gl_nocolors", "0" };
cvar_t	gl_keeptjunctions = { "gl_keeptjunctions", "1" };
cvar_t	gl_reporttjunctions = { "gl_reporttjunctions", "0" };
cvar_t	gl_wateramp = { "gl_wateramp", "0.3" };
cvar_t	gl_polyoffset = { "gl_polyoffset", "5" };
cvar_t	gl_lightholes = { "gl_lightholes", "1" };
cvar_t	gl_zmax = { "gl_zmax", "4096" };
cvar_t	gl_alphamin = { "gl_alphamin", "0.25" };
cvar_t	gl_overdraw = { "gl_overdraw", "0" };
cvar_t	gl_overbright = { "gl_overbright", "1" };
cvar_t	gl_envmapsize = { "gl_envmapsize", "256" };
cvar_t	gl_flipmatrix = { "gl_flipmatrix", "0" };
cvar_t	gl_monolights = { "gl_monolights", "0" };
cvar_t	gl_widescreen = { "gl_widescreen", "0", FCVAR_SYSTEM };
cvar_t	gl_noflip = { "gl_noflip", "0" };
cvar_t	gl_depthrange = { "gl_depthrange", "1.1" };
cvar_t	gl_lod = { "gl_lod", "175" };
cvar_t	gl_lod_zoom = { "gl_lod_zoom", "1250" };
cvar_t	gl_simplelod = { "gl_simplelod", "0" };
cvar_t	gl_nearfog = { "gl_nearfog", "400" };
cvar_t	gl_farfog = { "gl_farfog", "1600" };

cvar_t	cl_zoom_factor = { "cl_zoom_factor", "0.2" };

extern cvar_t	cl_skycolor_r, cl_skycolor_g, cl_skycolor_b;
extern cvar_t	cl_skyvec_x, cl_skyvec_y, cl_skyvec_z;
extern cvar_t	cl_gaitestimation;


void R_TimeRefresh_f( void );

extern int RandomLong( long lLow, long lHigh );

float	r_savedDecals = -1;

int		rtable[TEXTURE_RANDOM_SIZE][TEXTURE_RANDOM_SIZE];

float	r_defaultcolors[SURFACE_COLOR_VERTICES][4];
float	(*r_surfacecolors)[4];
int		r_surfaceframecount;
int		r_surfaceinitialized;

struct
{
	int				texture, primitive, numverts, batches;
	unsigned int	positions, texcoords, colors;
} r_studiobatch;

byte	dottexture[8][8] =
{
	{0,1,1,0,0,0,0,0},
	{1,1,1,1,0,0,0,0},
	{1,1,1,1,0,0,0,0},
	{0,1,1,0,0,0,0,0},
	{0,0,0,0,0,0,0,0},
	{0,0,0,0,0,0,0,0},
	{0,0,0,0,0,0,0,0},
	{0,0,0,0,0,0,0,0},
};

/*
===============
GL_Dump_f
===============
*/
void GL_Dump_f( void )
{
	if (gl_vendor)
		Con_Printf("GL Vendor: %s\n", gl_vendor);

	if (gl_renderer)
		Con_Printf("GL Renderer: %s\n", gl_renderer);

	if (gl_version)
		Con_Printf("GL Version: %s\n", gl_version);

	if (gl_extensions)
		Con_Printf("GL Extensions: %s\n", gl_extensions);
}

/*
=====================
R_InitParticleTexture
=====================
*/
void R_InitParticleTexture( void )
{
	int		x, y;
#if HLGBX_PS2GL
	GLuint	texture;
#endif

	static byte	data[8][8][4] __attribute__((aligned(64)));

	//
	// particle texture
	//
#if HLGBX_PS2GL
	glGenTextures(1, &texture);
	particletexture = texture;
#else
	particletexture = texture_extension_number++;
#endif
	GL_Bind(particletexture);

	for (x = 0; x < 8; x++)
	{
		for (y = 0; y < 8; y++)
		{
			data[y][x][0] = 255;
			data[y][x][1] = 255;
			data[y][x][2] = 255;
			data[y][x][3] = dottexture[x][y] * 255;
		}
	}
#if HLGBX_PS2GL
	FlushCache(WRITEBACK_DCACHE);
#endif
	glTexImage2D(GL_TEXTURE_2D, 0, 4, 8, 8, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);

	glTexEnvf(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);

	glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
}

/*
====================
R_Init

Initialize the renderer
====================
*/
void R_Init( void )
{
	Cmd_AddCommand("timerefresh", R_TimeRefresh_f);
	Cmd_AddCommand("pointfile", R_ReadPointFile_f);
	Cmd_AddCommand("gl_dump", GL_Dump_f);

	Cvar_RegisterVariable(&r_norefresh);
	Cvar_RegisterVariable(&r_fullbright);
	Cvar_RegisterVariable(&r_decals);
	Cvar_RegisterVariable(&mp_decals);
	Cvar_SetValue("r_decals", 1024);
	Cvar_RegisterVariable(&r_drawentities);
	Cvar_RegisterVariable(&r_drawviewmodel);
	Cvar_RegisterVariable(&r_mirroralpha);
	Cvar_RegisterVariable(&r_wateralpha);
	Cvar_RegisterVariable(&r_dynamic);
	Cvar_RegisterVariable(&r_novis);
	Cvar_RegisterVariable(&r_speeds);
	Cvar_RegisterVariable(&r_drawadaptive);
	Cvar_RegisterVariable(&d_spriteskip);
	Cvar_RegisterVariable(&r_wadtextures);
	Cvar_RegisterVariable(&r_shadows);
	Cvar_RegisterVariable(&r_mmx);
	Cvar_RegisterVariable(&r_traceglow);
	Cvar_RegisterVariable(&r_glowshellfreq);
	Cvar_RegisterVariable(&r_drawwater);

	Cvar_RegisterVariable(&gl_clear);
	Cvar_RegisterVariable(&gl_smoothmodels);
	Cvar_RegisterVariable(&gl_affinemodels);
	Cvar_RegisterVariable(&gl_playermip);
	Cvar_RegisterVariable(&gl_nocolors);
	Cvar_RegisterVariable(&gl_spriteblend);
	Cvar_RegisterVariable(&gl_polyoffset);
	Cvar_RegisterVariable(&gl_lightholes);
	Cvar_RegisterVariable(&gl_keeptjunctions);
	Cvar_RegisterVariable(&gl_reporttjunctions);
	Cvar_RegisterVariable(&gl_wateramp);
	Cvar_RegisterVariable(&gl_overbright);
	Cvar_RegisterVariable(&gl_zmax);
	Cvar_RegisterVariable(&gl_alphamin);
	Cvar_RegisterVariable(&gl_flipmatrix);
	Cvar_RegisterVariable(&gl_monolights);
	Cvar_RegisterVariable(&gl_widescreen);
	Cvar_RegisterVariable(&gl_vsync);
	Cvar_RegisterVariable(&gl_noflip);
	Cvar_RegisterVariable(&gl_depthrange);
	Cvar_RegisterVariable(&gl_lod);
	Cvar_RegisterVariable(&gl_lod_zoom);
	Cvar_RegisterVariable(&gl_simplelod);
	Cvar_RegisterVariable(&gl_nearfog);
	Cvar_RegisterVariable(&gl_farfog);

	Cvar_RegisterVariable(&cl_zoom_factor);

	Cvar_RegisterVariable(&cl_skycolor_r);
	Cvar_RegisterVariable(&cl_skycolor_g);
	Cvar_RegisterVariable(&cl_skycolor_b);
	Cvar_RegisterVariable(&cl_skyvec_x);
	Cvar_RegisterVariable(&cl_skyvec_y);
	Cvar_RegisterVariable(&cl_skyvec_z);
	Cvar_RegisterVariable(&cl_gaitestimation);

	Cvar_RegisterVariable(&cl_skyname);

	R_InitTurb();
	R_InitParticles();
	R_InitParticleTexture();
}

/*
=====================
R_TranslatePlayerSkin
=====================
*/
void R_TranslatePlayerSkin( int playernum )
{
}

/*
===============
R_ResetSurfaceState
===============
*/
void R_ResetSurfaceState( void )
{
	int		i, j;

	for (i = 0; i < TEXTURE_RANDOM_SIZE; i++)
	{
		for (j = 0; j < TEXTURE_RANDOM_SIZE; j++)
			rtable[i][j] = RandomLong(0, 0x7fff);
	}

	r_surfacecolors = r_defaultcolors;
	for (i = 0; i < SURFACE_COLOR_VERTICES; i++)
	{
		for (j = 0; j < 4; j++)
			r_defaultcolors[i][j] = 1;
	}

	r_surfaceframecount = 0;
	r_surfaceinitialized = 1;
}

/*
=====================
R_AdvanceSurfaceFrame
=====================
*/
void R_AdvanceSurfaceFrame( void )
{
	if (r_surfaceinitialized == 1)
		r_surfaceframecount++;
}

/*
===============
R_ResetStudioBatch
===============
*/
void R_ResetStudioBatch( void )
{
	memset(&r_studiobatch, 0, sizeof(r_studiobatch));
	r_studiobatch.texture = -1;
	r_studiobatch.primitive = -1;
}

/*
===============
R_NewMap
===============
*/
void R_NewMap( int localClient )
{
	int		i;
	model_t* world;

	world = cl[localClient].worldmodel;

	for (i = 0; i < 256; i++)
		d_lightstylevalue[i] = 264;		// normal light value

	R_ResetSurfaceState();
	R_ResetStudioBatch();

	memset(&r_worldentity, 0, sizeof(r_worldentity));
	r_worldentity.model = world;

// clear out efrags in case the level hasn't been reloaded
// FIXME: is this one short?
	for (i = 0; i < world->numleafs; i++)
		world->leafs[i].efrags = NULL;

	r_viewleaf[localClient] = NULL;
	r_oldviewleaf[localClient] = NULL;
	R_ClearParticles(localClient);

	R_DecalInit();
	V_InitLevel(localClient);

	if (localClient == 0)
		GL_BuildLightmaps(localClient);

	// identify sky texture
	skytexturenum = -1;
	mirrortexturenum = -1;
	for (i = 0; i < world->numtextures; i++)
	{
		if (!strncmp(world->textures[i].name, "sky", 3))
			skytexturenum = i;
		if (!strncmp(world->textures[i].name, "window02_1", 10))
			mirrortexturenum = i;
		world->textures[i].texturechain = NULL;
	}

	if (localClient == 0)
		R_LoadSkys();

	if (r_savedDecals < 0)
		r_savedDecals = r_decals.value;
	if (!strcmp(world->name, "maps/ht12fubar.bs2"))
		r_decals.value = 20;
	else
		r_decals.value = r_savedDecals;

	((cl_entity_t*)cl_entities[localClient])->scale = gl_wateramp.value;

	// Unload textures from the previous map
	GL_UnloadTextures();
}

/*
====================
R_TimeRefresh_f

For program optimization
====================
*/
void R_TimeRefresh_f( void )
{
	int			i;
	float		start, stop, time;

	start = Sys_FloatTime();
	for (i = 0; i < 128; i++)
	{
		r_refdef.viewangles[1] = i / 128.0f * 360.0f;
		R_RenderView(0);
	}

	stop = Sys_FloatTime();
	time = stop - start;
	Con_Printf("%f seconds (%f fps)\n", time, 128 / time);

	GL_EndRendering();
}

/*
=============
D_FlushCaches
=============
*/
void D_FlushCaches( void )
{
}

// gl_vidnt.c -- NT GL vid component

#include "cmd.h"
#include "common.h"
#include "console.h"
#include "cvar.h"
#include "gl_tex.h"
#include "qgl.h"
#include "render.h"
#include "vid.h"
#include "../Gbx/GsVideo.h"

#if HLGBX_PS2GL
#include <GL/ps2gl.h>
#if HLGBX_PS2SDK_OSS
#include <ee_regs.h>
#endif
#include <graph.h>
#include <gs_psm.h>
#else
#include "../Gbx/OpenGL.h"
#endif
#include <string.h>

#if HLGBX_PS2GL
#define PS2GL_VERTEX_BUFFER_SIZE	8192
#endif

viddef_t	vid;				// global video state

int			window_center_x, window_center_y;
wndrect_t	window_rect;

int			g_iDisplayWidth, g_iDisplayHeight;

const char* gl_vendor;
const char* gl_renderer;
const char* gl_version;
const char* gl_extensions;

int			gl_mtexable = FALSE;
int			TEXTURE0_SGIS = 0x835E;
int			TEXTURE1_SGIS = 0x835F;

extern int	oldtarget;

extern void	(*VID_Update)( struct vrect_s* rects );
extern void	(*VID_GetVID)( struct viddef_s* pvid );
extern char* (*VID_GetExtModeDescription)( int mode );

cvar_t		vid_mode = { "vid_mode", "0" };
cvar_t		vid_wait = { "vid_wait", "0" };
cvar_t		gl_ztrick = { "gl_ztrick", "0" };
cvar_t		gl_vsync = { "gl_vsync", "1", FCVAR_ARCHIVE, 1 };

int			vid_initialized;
int			gl_rendering;

int			vid_pending_mode = -1;

#if HLGBX_PS2GL
int			vid_drawbuffer;
int			vid_frame_pages;

pgl_area_handle_t	vid_front, vid_back, vid_depth;
#endif

#if HLGBX_PS2GL
/*
=================
GL_AllocBuffer
=================
*/
pgl_area_handle_t GL_AllocBuffer( int width, int height, int format, int page, int pages )
{
	pgl_slot_handle_t slot;
	pgl_area_handle_t area;

	slot = pglAddGsMemSlot(page, pages, format);
	pglLockGsMemSlot(slot);

	area = pglCreateGsMemArea(width, height, format);
	pglBindGsMemAreaToSlot(area, slot);
	return area;
}

/*
=================
GL_InitTextureSlots
=================
*/
void GL_InitTextureSlots( int page )
{
	int sizes[] = { 2, 1, 1, 2, 2, 2, 2, 8, 8, 32, 32, 64, 64 };
	int limit = GRAPH_VRAM_MAX_WORDS / GRAPH_ALIGN_PAGE;
	unsigned int i;

	for (i = 0; i < sizeof(sizes) / sizeof(sizes[0]) && sizes[i] <= limit - page; i++)
	{
		pglAddGsMemSlot(page, sizes[i], i ? GS_PSM_32 : GS_PSM_8);
		page += sizes[i];
	}
	if (page < limit)
		pglAddGsMemSlot(page, limit - page, GS_PSM_32);
}
#endif

/*
=================
GL_UpdateVidDef
=================
*/
void GL_UpdateVidDef( void )
{
	vid.width = vid.conwidth = g_iDisplayWidth;
	vid.height = vid.conheight = g_iDisplayHeight;
	vid.numpages = 2;
	vid.recalc_refdef = 1;
}

/*
=================
GL_ConfigureVideoBuffers
=================
*/
void GL_ConfigureVideoBuffers( int pal )
{
#if HLGBX_PS2GL
	int width, height, depthPages;

	graph_disable_output();
	GS_SelectVideoMode(pal);
	GS_SetCrtMode(pal);
	width = g_iGsVideoWidth;
	height = g_iGsVideoHeight;

	GS_BuildVideoEnvironment(&g_GsVideoEnvironment, width, height, GS_PSM_32, 2, GS_PSMZ_16S, 1, pal);
	vid_frame_pages = g_GsVideoEnvironment.frameBase[1];
	depthPages = (width / 64) * (height / 64);

	vid_front = GL_AllocBuffer(width, height, GS_PSM_32, 0, vid_frame_pages);
	vid_back = GL_AllocBuffer(width, height, GS_PSM_32, vid_frame_pages, vid_frame_pages);
	vid_depth = GL_AllocBuffer(width, height, GS_PSMZ_16, 2 * vid_frame_pages, depthPages);

	GL_InitTextureSlots(2 * vid_frame_pages + depthPages);

	pglSetDrawBuffers(PGL_NONINTERLACED, vid_front, vid_back, vid_depth);
	pglSetDisplayBuffers(PGL_NONINTERLACED, vid_front, 0);
	graph_disable_output();
	vid_drawbuffer = 0;
#else
	if (vid_initialized || pal)
		GS_SetVideoMode(pal);
#endif

	g_iDisplayWidth = glwidth = g_iGsVideoWidth;
	g_iDisplayHeight = glheight = g_iGsVideoHeight;
	GL_UpdateVidDef();
}

/*
=================
CheckTextureExtensions
=================
*/
void CheckTextureExtensions( void )
{
	int			texture_ext = FALSE;

	if (strstr(gl_extensions, "GL_EXT_paletted_texture"))
	{
		qglColorTableEXT = qwglGetProcAddress("glColorTableEXT");
		Con_Printf("Found paletted texture extension.\n");
	}
	else
	{
		qglColorTableEXT = NULL;
	}

	if (strstr(gl_extensions, "GL_EXT_texture_object "))
		texture_ext = TRUE;

	if (!texture_ext || COM_CheckParm("-gl11"))
	{
		return;
	}
}

/*
=================
CheckMultiTextureExtensions
=================
*/
void CheckMultiTextureExtensions( void )
{
	if (strstr(gl_extensions, "GL_ARB_multitexture "))
	{
		Con_Printf("ARB Multitexture extensions found.\n");
		qglMultiTexCoord2fARB = qwglGetProcAddress("glMultiTexCoord2fARB");
		qglActiveTextureARB = qwglGetProcAddress("glActiveTextureARB");
		TEXTURE0_SGIS = GL_TEXTURE0_ARB;
		TEXTURE1_SGIS = GL_TEXTURE1_ARB;
		oldtarget = TEXTURE0_SGIS;
		gl_mtexable = TRUE;
		GL_SelectTexture(TEXTURE0_SGIS);
	}
	else
	{
		Con_Printf("NO Multitexture extensions found.\n");
	}
}

/*
=================
GL_Init
=================
*/
void GL_Init( void )
{
	gl_vendor = (const char*)glGetString(GL_VENDOR);
	Con_DPrintf("GL_VENDOR: %s\n", gl_vendor);
	gl_renderer = (const char*)glGetString(GL_RENDERER);
	Con_DPrintf("GL_RENDERER: %s\n", gl_renderer);

	gl_version = (const char*)glGetString(GL_VERSION);
	Con_DPrintf("GL_VERSION: %s\n", gl_version);
	gl_extensions = (const char*)glGetString(GL_EXTENSIONS);
	Con_DPrintf("GL_EXTENSIONS: %s\n", gl_extensions);

	CheckTextureExtensions();
	CheckMultiTextureExtensions();

	glClearColor(0, 0, 0, 0);
	glEnable(GL_TEXTURE_2D);

	glEnable(GL_ALPHA_TEST);

	glAlphaFunc(GL_NOTEQUAL, 0);

	glShadeModel(GL_FLAT);

#if HLGBX_PS2GL
	glCullFace(GL_FRONT);
#endif

	glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
	glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);

	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

	glTexEnvf(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_REPLACE);
}

/*
=================
GL_InitVideo
=================
*/
int GL_InitVideo( int pal )
{
	if (vid_initialized)
		return 1;

#if HLGBX_PS2GL
	if (pglHasLibraryBeenInitted() && pglHasGsMemBeenInitted())
		return 0;

	if (!pglHasLibraryBeenInitted())
	{
#if HLGBX_PS2SDK_OSS
		WR_EE_GIF_CTRL(1);
#endif
		if (!pglInit(PS2GL_VERTEX_BUFFER_SIZE, 1000))
			return 0;
	}
#else
	GL_InitDriver();
#endif

	GL_ConfigureVideoBuffers(pal);
#if HLGBX_PS2GL
	pglSetHalfRangeTextureRGB(1);
#endif

	vid_initialized = 1;
	return 1;
}

/*
=================
GL_SetDisplayMode
=================
*/
void GL_SetDisplayMode( int pal )
{
	if (!vid_initialized)
	{
		GL_InitVideo(pal);
		return;
	}

	if (gl_rendering)
	{
		vid_pending_mode = pal != 0;
		return;
	}

#if HLGBX_PS2GL
	pglUnbindGsMemArea(vid_front);
	pglUnbindGsMemArea(vid_back);
	pglUnbindGsMemArea(vid_depth);

	pglDestroyGsMemArea(vid_front);
	pglDestroyGsMemArea(vid_back);
	pglDestroyGsMemArea(vid_depth);

	pglRemoveAllGsMemSlots();
#endif
	GL_ConfigureVideoBuffers(pal);
	GL_Bind(0);
}

/*
=================
GL_BeginRendering

=================
*/
int GL_BeginRendering( int* x, int* y, int* width, int* height )
{
	if (!vid_initialized || gl_rendering)
		return 0;

	*x = *y = 0;
	*width = vid.width;
	*height = vid.height;

	gl_rendering = 1;

#if HLGBX_PS2GL
	pglBeginGeometry();
	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
#else
	GL_BeginFrame();
#endif
	return 1;
}

/*
=================
GL_EndRendering

=================
*/
void GL_EndRendering( void )
{
	if (!gl_rendering)
		return;

#if HLGBX_PS2GL
	pglEndGeometry();
	pglSwapBuffers();
	pglRenderGeometry();
	pglFinishRenderingGeometry(PGL_DONT_FORCE_IMMEDIATE_STOP);

	if (gl_vsync.value)
		pglWaitForVSync();
	GS_ApplyDisplayEnvironment(&g_GsVideoEnvironment, vid_drawbuffer, 1);
	vid_drawbuffer ^= 1;
#else
	GL_EndFrame();
#endif

	VID_Update(NULL);

	gl_rendering = 0;

	if (vid_pending_mode >= 0)
	{
		int pal = vid_pending_mode;

		vid_pending_mode = -1;
		GL_SetDisplayMode(pal);
	}
}

/*
=================
VID_DescribeMode_f
=================
*/
void VID_DescribeMode_f( void )
{
	int			modenum;

	modenum = Q_atoi(Cmd_Argv(1));

	Con_Printf("%s\n", VID_GetExtModeDescription(modenum));
}

/*
===================
VID_Init
===================
*/
int VID_Init( const unsigned short* palette )
{
	if (!GL_InitVideo(0))
		return 0;

	Cvar_RegisterVariable(&vid_mode);
	Cvar_RegisterVariable(&vid_wait);
	Cvar_RegisterVariable(&gl_ztrick);

	Cmd_AddCommand("vid_describemode", VID_DescribeMode_f);

	VID_GetVID(&vid);
	GL_UpdateVidDef();

	return 1;
}

/*
===================
VID_UpdateWindowVars
===================
*/
void VID_UpdateWindowVars( wndrect_t* prc, int x, int y )
{
	window_rect = *prc;
	window_center_x = x;
	window_center_y = y;
}

/*
===================
VID_UpdateVID
===================
*/
void VID_UpdateVID( viddef_t* pvid )
{
	vid = *pvid;
}

/*
================
VID_AllocBuffers
================
*/
int VID_AllocBuffers( void )
{
	return 1;
}

/*
===================
VID_TakeSnapshot
===================
*/
void VID_TakeSnapshot( const char* pFilename )
{
}

/*
====================
VID_TakeSnapshotRect
====================
*/
void VID_TakeSnapshotRect( const char* pFilename, int x, int y, int w, int h )
{
}

/*
===================
VID_WriteBuffer
===================
*/
void VID_WriteBuffer( const char* pFilename )
{
}

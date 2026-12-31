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

#include "../Gbx/OpenGL.h"
#include <string.h>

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
	if (vid_initialized || pal)
		GS_SetVideoMode(pal);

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

	GL_InitDriver();

	GL_ConfigureVideoBuffers(pal);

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

	GL_BeginFrame();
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

	GL_EndFrame();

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

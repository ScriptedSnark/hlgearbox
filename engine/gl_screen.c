// screen.c -- master for refresh, status bar, console, chat, notify, etc

typedef float vec3_t[3];
#include "const.h"
#include "Progs.h"
#include "client.h"
#include "cl_draw.h"
#include "cmd.h"
#include "console.h"
#include "cvar.h"
#include "gl_draw.h"
#include "gl_tex.h"
#include "host.h"
#include "keys.h"
#include "mathlib.h"
#include "pr_cmds.h"
#include "render.h"
#include "screen.h"
#include "server.h"
#include "sound.h"
#include "ui.h"
#include "vid.h"
#include "view.h"
#include "../Gbx/PauseMenu.h"

#include <GL/gl.h>
#include <string.h>

/*

background clear
rendering
turtle/net/ram icons
sbar
centerprint / slow centerprint
notify lines
intermission / finale overlay
loading plaque
console
menu

required background clears
required update regions


syncronous draw mode or async
One off screen buffer, with updates either copied or xblited
Need to double buffer?


async draw will require the refresh area to be cleared, because it will be
xblited, but sync draw can just ignore it.

sync
draw

CenterPrint ()
SlowPrint ()
Screen_Update ();
Con_Printf ();

net
turn off messages option

the refresh is allways rendered, unless the console is full screen


console is:
	notify lines
	half
	full


*/


// In other C files.
void ClientDLL_HudRedraw( int intermission, int localClient, int drawMask );

// only the refresh window will be updated unless these variables are flagged
int			scr_copytop;
int			scr_copyeverything;

float		scr_con_current;
float		scr_conlines;		// lines of console to display

cvar_t		scr_viewsize = { "viewsize", "120", FCVAR_CONFIG };
cvar_t		scr_showpause = { "showpause", "1" };
cvar_t		scr_conspeed = { "scr_conspeed", "60000" };
cvar_t		scr_centertime = { "scr_centertime", "2" };
cvar_t		scr_printspeed = { "scr_printspeed", "8" };
cvar_t		scr_showram = { "showram", "0" };
cvar_t		scr_transparentui = { "scr_transparentui", "1", FCVAR_ARCHIVE };
cvar_t		scr_downloading = { "scr_downloading", "-1.0" };
cvar_t		scr_connectmsg = { "scr_connectmsg", "0" };
cvar_t		scr_connectmsg1 = { "scr_connectmsg1", "0" };
cvar_t		scr_connectmsg2 = { "scr_connectmsg2", "0" };

int			scr_initialized;		// ready to draw

int			clearconsole;
int			clearnotify;

int			sb_lines;

vrect_t		scr_vrect;

int			scr_disabled_for_loading;

int			scr_drawloading;
float		scr_disabled_time;

const char* scr_notifystring;
int			scr_drawdialog;

int			giHudLevel = 1;

int			giGeigerRange = -1;
float		gflGeigerDelay = -1;

extern sfx_t* cl_sfx_geiger1;
extern sfx_t* cl_sfx_geiger2;
extern sfx_t* cl_sfx_geiger3;
extern sfx_t* cl_sfx_geiger4;
extern sfx_t* cl_sfx_geiger5;
extern sfx_t* cl_sfx_geiger6;

/*
===============================================================================

CENTER PRINTING

===============================================================================
*/

char            scr_centerstring[MAX_LOCAL_CLIENTS][1024];
float           scr_centertime_start[MAX_LOCAL_CLIENTS];   // for slow victory printing
float           scr_centertime_off[MAX_LOCAL_CLIENTS];
int             scr_center_lines[MAX_LOCAL_CLIENTS];
int             scr_erase_lines[MAX_LOCAL_CLIENTS];
int             scr_erase_center[MAX_LOCAL_CLIENTS];

void GL_SetHudViewport( int x, int y, int width, int height );

/*
=================
GL_SetClientHudViewport
=================
*/
void GL_SetClientHudViewport( int localClient, int x, int y )
{
	if (host_numclients < 2)
	{
		GL_SetHudViewport(0, 0, glwidth, glheight);
		return;
	}

	if (r_widescreen)
	{
		x += localClient * (glwidth / 2);
		y += glheight / 4;
	}
	else
	{
		x += glwidth / 4;
		y += localClient * (glheight / 2);
	}

	GL_SetHudViewport(x, y, glwidth / 2, glheight / 2);
}

/*
=================
GL_DrawHudDivider
=================
*/
void GL_DrawHudDivider( void )
{
	glDisable(GL_TEXTURE_2D);
	glColor3f(0, 0, 0);

	glBegin(GL_POLYGON);
	glVertex2f(254, 0);
	glVertex2f(258, 0);
	glVertex2f(258, 448);
	glVertex2f(254, 448);
	glEnd();

	glEnable(GL_TEXTURE_2D);
}

/*
=================
GL_FinishHud

=================
*/
void GL_FinishHud( void )
{
	glMatrixMode(GL_PROJECTION);
	glPopMatrix();

	glMatrixMode(GL_MODELVIEW);
	glPopMatrix();

	glEnable(GL_DEPTH_TEST);
	glEnable(GL_BLEND);
}

/*
=================
GL_BeginHud

=================
*/
void GL_BeginHud( void )
{
	// set to projection matrix
	glMatrixMode(GL_PROJECTION);
	glPushMatrix();

	glMatrixMode(GL_MODELVIEW);
	glPushMatrix();
	glLoadIdentity();

	glDisable(GL_DEPTH_TEST);
	glDisable(GL_CULL_FACE);
	glDisable(GL_BLEND);
	glEnable(GL_ALPHA_TEST);

	glColor4f(1, 1, 1, 1);
}

/*
=================
SCR_CenterPrint

Called for important messages that should stay in the center of the screen
for a few moments
=================
*/
void SCR_CenterPrint( const char* str, int localClient )
{
	strncpy(scr_centerstring[localClient], str, sizeof(scr_centerstring[localClient]) - 1);
	scr_centerstring[localClient][sizeof(scr_centerstring[localClient]) - 1] = 0;
	scr_centertime_off[localClient] = scr_centertime.value;
	scr_centertime_start[localClient] = cl[localClient].time;

// count the number of lines for centering
	scr_center_lines[localClient] = 1;
	while (*str)
	{
		if (*str == '\n')
			scr_center_lines[localClient]++;
		str++;
	}
}


/*
=================
SCR_DrawCenterString
=================
*/
void SCR_DrawCenterString( int localClient )
{
	char* start;
	int		l;
	int		j;
	int		x, y;
	int		remaining;

// the finale prints the characters one at a time
	if (cl[localClient].intermission)
		remaining = scr_printspeed.value * (cl[localClient].time - scr_centertime_start[localClient]);
	else
		remaining = 9999;

	scr_erase_center[localClient] = 0;
	start = scr_centerstring[localClient];

	if (scr_center_lines[localClient] <= 4)
		y = glheight * 0.35f;
	else
		y = 48;

	do
	{
	// scan the width of the line
		for (l = 0; l < 40; l++)
			if (start[l] == '\n' || !start[l])
				break;
		x = (glwidth - l * 8) / 2;
		for (j = 0; j < l; j++, x += 8)
		{
			Draw_Character(x, y, (signed char)start[j]);
			if (!remaining--)
				return;
		}

		y += 12;

		while (*start && *start != '\n')
			start++;

		if (!*start)
			break;
		start++;		// skip the \n
	} while (*start);
}

/*
=================
SCR_CheckDrawCenterString
=================
*/
void SCR_CheckDrawCenterString( int localClient )
{
	scr_copytop = 1;
	if (scr_center_lines[localClient] > scr_erase_lines[localClient])
		scr_erase_lines[localClient] = scr_center_lines[localClient];

	scr_centertime_off[localClient] -= host_frametime;

	if (scr_centertime_off[localClient] <= 0 && !cl[localClient].intermission)
		return;
	if (key_dest != key_game)
		return;

	SCR_DrawCenterString(localClient);
}

//=============================================================================

/*
=================
SCR_CalcRefdef

Must be called whenever vid changes
Internal use only
=================
*/
void SCR_CalcRefdef( int localClient )
{
	float           size;
	int             h;

	vid.recalc_refdef = 0;

	scr_viewsize.value = 120.0f;

// bound field of view
	if (scr_fov_value[localClient] < 10.0f)
		scr_fov_value[localClient] = 10.0f;
	if (scr_fov_value[localClient] > 170.0f)
		scr_fov_value[localClient] = 170.0f;

	size = scr_viewsize.value;

	if (size >= 120)
		sb_lines = 0;		// no status bar at all
	else if (size >= 110)
		sb_lines = 24;		// no inventory
	else
		sb_lines = 48;

	if (size > 100)
		size = 100;

// intermission is always full screen
	if (cl[localClient].intermission)
	{
		size = 100;
		sb_lines = 0;
	}
	size *= 0.01f;

	h = glheight - sb_lines;

	r_refdef.vrect.width = (int)(glwidth * size + 0.5f);
	if (r_refdef.vrect.width < 96)
	{
		size = 96.0f / r_refdef.vrect.width;
		r_refdef.vrect.width = 96;		// min for icons
	}

	r_refdef.vrect.height = (int)(glheight * size + 0.5f);
	if (r_refdef.vrect.height > h)
		r_refdef.vrect.height = h;

	r_refdef.vrect.x = (int)((glwidth - r_refdef.vrect.width) * 0.5f);
	r_refdef.vrect.y = (int)((h - r_refdef.vrect.height) * 0.5f);

	scr_vrect = r_refdef.vrect;
}

//============================================================================

/*
=================
SCR_SizeUp_f
=================
*/
void SCR_SizeUp_f( void )
{
	HudSizeUp();
	vid.recalc_refdef = 1;
}

/*
=================
SCR_SizeDown_f
=================
*/
void SCR_SizeDown_f( void )
{
	HudSizeDown();
	vid.recalc_refdef = 1;
}

/*
==================
SCR_Init
==================
*/
void SCR_Init( void )
{
	if (scr_initialized)
		return;

	Cvar_RegisterVariable(&scr_viewsize);
	Cvar_RegisterVariable(&scr_showpause);
	Cvar_RegisterVariable(&scr_conspeed);
	Cvar_RegisterVariable(&scr_centertime);
	Cvar_RegisterVariable(&scr_printspeed);
	Cvar_RegisterVariable(&scr_showram);
	Cvar_RegisterVariable(&scr_transparentui);
	Cvar_RegisterVariable(&scr_connectmsg);
	Cvar_RegisterVariable(&scr_connectmsg1);
	Cvar_RegisterVariable(&scr_connectmsg2);

	Cmd_AddCommand("sizeup", SCR_SizeUp_f);
	Cmd_AddCommand("sizedown", SCR_SizeDown_f);

	scr_initialized = 1;
}

//=============================================================================

/*
=================
Draw_CenterPic
=================
*/
void Draw_CenterPic( glpic_t* pPic )
{
	Draw_Pic(glwidth / 2 - pPic->width / 2, glheight / 2 - pPic->height / 2, pPic);
}

/*
=============
SCR_DrawPause
=============
*/
void SCR_DrawPause( void )
{
}

/*
==============
SCR_DrawLoading
==============
*/
void SCR_DrawLoading( void )
{
	if (!scr_drawloading)
		return;

	Draw_Loading();
}

//=============================================================================

/*
=================
GL_SetHudViewport

=================
*/
void GL_SetHudViewport( int x, int y, int width, int height )
{
#if HLGBX_PS2GL
	glViewport(x, glheight - (y + height), width, height);
#else
	glViewport(x, y, width, height);
#endif

	glMatrixMode(GL_PROJECTION);
	glLoadIdentity();
	glOrtho(0, glwidth, glheight, 0, -99999, 99999);

	glMatrixMode(GL_MODELVIEW);
}

/*
===============
HudSizeUp
===============
*/
void HudSizeUp( void )
{
	if (scr_viewsize.value < 120)
		Cvar_SetValue("viewsize", scr_viewsize.value + 10);
}

/*
===============
HudSizeDown
===============
*/
void HudSizeDown( void )
{
	if (scr_viewsize.value > 30)
		Cvar_SetValue("viewsize", scr_viewsize.value - 10);
}

/*
============
Sbar_Geiger
============
*/
void Sbar_Geiger( void )
{
	int pct;
	float flvol;
	sfx_t* rgsfx[3] = { NULL };
	int i;

	if (cl[0].time < gflGeigerDelay)
		return;

	gflGeigerDelay = cl[0].time + 0.1f;

	if (giGeigerRange < 1000 && giGeigerRange > 0)
	{
		// piecewise linear is better than continuous formula for this
		if (giGeigerRange > 800)
		{
			pct = 0;			//Con_Printf("range > 800\n");
			flvol = 0;
			i = 0;
		}
		else if (giGeigerRange > 600)
		{
			pct = 2;
			flvol = 0.4f;		//Con_Printf("range > 600\n");
			rgsfx[0] = cl_sfx_geiger1;
			rgsfx[1] = cl_sfx_geiger1;
			i = 2;
		}
		else if (giGeigerRange > 500)
		{
			pct = 4;
			flvol = 0.5f;		//Con_Printf("range > 500\n");
			rgsfx[0] = cl_sfx_geiger1;
			rgsfx[1] = cl_sfx_geiger2;
			i = 2;
		}
		else if (giGeigerRange > 400)
		{
			pct = 8;
			flvol = 0.6f;		//Con_Printf("range > 400\n");
			rgsfx[0] = cl_sfx_geiger1;
			rgsfx[1] = cl_sfx_geiger2;
			rgsfx[2] = cl_sfx_geiger3;
			i = 3;
		}
		else if (giGeigerRange > 300)
		{
			pct = 8;
			flvol = 0.7f;		//Con_Printf("range > 300\n");
			rgsfx[0] = cl_sfx_geiger2;
			rgsfx[1] = cl_sfx_geiger3;
			rgsfx[2] = cl_sfx_geiger4;
			i = 3;
		}
		else if (giGeigerRange > 200)
		{
			pct = 28;
			flvol = 0.78f;		//Con_Printf("range > 200\n");
			rgsfx[0] = cl_sfx_geiger2;
			rgsfx[1] = cl_sfx_geiger3;
			rgsfx[2] = cl_sfx_geiger4;
			i = 3;
		}
		else if (giGeigerRange > 150)
		{
			pct = 40;
			flvol = 0.80f;		//Con_Printf("range > 150\n");
			rgsfx[0] = cl_sfx_geiger3;
			rgsfx[1] = cl_sfx_geiger4;
			rgsfx[2] = cl_sfx_geiger5;
			i = 3;
		}
		else if (giGeigerRange > 100)
		{
			pct = 60;
			flvol = 0.85f;		//Con_Printf("range > 100\n");
			rgsfx[0] = cl_sfx_geiger3;
			rgsfx[1] = cl_sfx_geiger4;
			rgsfx[2] = cl_sfx_geiger5;
			i = 3;
		}
		else if (giGeigerRange > 75)
		{
			pct = 80;
			flvol = 0.9f;		//Con_Printf("range > 75\n");
			//gflGeigerDelay = cl[0].time + GEIGERDELAY * 0.75;
			rgsfx[0] = cl_sfx_geiger4;
			rgsfx[1] = cl_sfx_geiger5;
			rgsfx[2] = cl_sfx_geiger6;
			i = 3;
		}
		else if (giGeigerRange > 50)
		{
			pct = 90;
			flvol = 0.95f;		//Con_Printf("range > 50\n");
			rgsfx[0] = cl_sfx_geiger5;
			rgsfx[1] = cl_sfx_geiger6;
			i = 2;
		}
		else
		{
			pct = 95;
			flvol = 1;		//Con_Printf("range < 50\n");
			rgsfx[0] = cl_sfx_geiger5;
			rgsfx[1] = cl_sfx_geiger6;
			i = 2;
		}

		flvol = flvol * RandomFloat(0, 0.5f) + 0.25f;

		if (RandomLong(0, 127) < pct || RandomLong(0, 127) < pct)
		{
			S_StartDynamicSound(-1, CHAN_AUTO, rgsfx[RandomLong(0, i - 1)], r_origin, flvol, 1.0f, 0, PITCH_NORM, 0);
		}
	}
}

/*
===============
Sbar_Draw
===============
*/
void Sbar_Draw( int localClient )
{
	float x, y;
	float angles[3];
	float forward[3];
	float point[3], screen[3];

	if (giHudLevel == 0)
		return;

	if (scr_con_current == glheight)
		return; // console is full screen

	scr_copyeverything = 1;

	if (crosshair.value)
	{
		x = scr_vrect.x + (scr_vrect.width / 2);
		y = scr_vrect.y + (scr_vrect.height / 2);

		VectorAdd(r_refdef.viewangles, cl[localClient].crosshairangle, angles);
		AngleVectors(angles, forward, NULL, NULL);
		VectorAdd(r_origin, forward, point);
		ScreenTransform(point, screen);
		DrawCrosshair((int)(x + (screen[0] * (scr_vrect.width * 0.5f) + 0.5f)),
			(int)(y + (screen[1] * (scr_vrect.height * 0.5f) + 0.5f)), localClient);
	}

	if (host_numclients < 2)
	{
		ClientDLL_HudRedraw(0, localClient, 7);
		return;
	}

	if (r_widescreen)
	{
		ClientDLL_HudRedraw(0, localClient, 32);

		GL_SetClientHudViewport(localClient, 0, -glheight / 4);
		ClientDLL_HudRedraw(0, localClient, 8);

		GL_SetClientHudViewport(localClient, 0, glheight / 4);
		ClientDLL_HudRedraw(0, localClient, 16);
	}
	else
	{
		ClientDLL_HudRedraw(0, localClient, 4);

		GL_SetClientHudViewport(localClient, -glwidth / 4, 0);
		ClientDLL_HudRedraw(0, localClient, 1);

		GL_SetClientHudViewport(localClient, glwidth / 4, 0);
		ClientDLL_HudRedraw(0, localClient, 2);
	}

	if (localClient == 1)
	{
		GL_SetHudViewport(0, 0, glwidth, glheight);
		ClientDLL_HudRedraw(0, 0, 64);

		if (r_widescreen)
			GL_DrawHudDivider();

		GL_SetClientHudViewport(localClient, 0, 0);
	}
}

//=============================================================================


/*
==================
SCR_SetUpToDrawConsole
==================
*/
void SCR_SetUpToDrawConsole( int localClient )
{
	Con_CheckResize();

	if (scr_drawloading)
		return;		// never a console with loading plaque

// decide on the height of the console
	con_forcedup = !cl[localClient].worldmodel || cls[localClient].signon != SIGNONS;

	if (con_forcedup)
	{
		scr_conlines = glheight;		// full screen
		scr_con_current = glheight;
	}
	else if (key_dest == key_console)
		scr_conlines = glheight / 2;	// half screen
	else
		scr_conlines = 0;				// none visible

	if (scr_conlines < scr_con_current)
	{
		scr_con_current -= scr_conspeed.value * host_frametime;
		if (scr_conlines > scr_con_current)
			scr_con_current = scr_conlines;

	}
	else if (scr_conlines > scr_con_current)
	{
		scr_con_current += scr_conspeed.value * host_frametime;
		if (scr_conlines < scr_con_current)
			scr_con_current = scr_conlines;
	}

	if (clearconsole++ < vid.numpages)
	{
	}
	else if (clearnotify++ < vid.numpages)
	{
	}
	else
		con_notifylines = 0;
}

/*
==================
SCR_DrawConsole
==================
*/
void SCR_DrawConsole( void )
{
	if (scr_con_current)
	{
		scr_copyeverything = 1;
		Con_DrawConsole(scr_con_current, TRUE);
		clearconsole = 0;
	}
	else
	{
		if (key_dest == key_game || key_dest == key_message)
			Con_DrawNotify();	// only draw notify in game
	}
}

//=============================================================================


/*
===============
SCR_BeginLoadingPlaque

================
*/
void SCR_BeginLoadingPlaque( int localClient )
{
	S_StopAllSounds(TRUE, localClient);

	if (cls[localClient].state != ca_connected && cls[localClient].state != ca_uninitialized && cls[localClient].state != ca_active)
		return;
	if (cls[localClient].signon != SIGNONS)
		return;
// redraw with no console and the loading plaque
	Con_ClearNotify();
	scr_centertime_off[localClient] = 0;
	scr_con_current = 0;

	scr_drawloading = 1;
	SCR_UpdateScreen();
	SCR_UpdateScreen();

	scr_disabled_for_loading = 1;
	scr_disabled_time = realtime;
}

/*
===============
SCR_EndLoadingPlaque

================
*/
void SCR_EndLoadingPlaque( void )
{
	scr_disabled_for_loading = 0;
	scr_drawloading = 0;
	Con_ClearNotify();
}

//=============================================================================

/*
====================
SCR_DrawNotifyString
====================
*/
void SCR_DrawNotifyString( void )
{
	const char* start;
	int		l;
	int		j;
	int		x, y;

	start = scr_notifystring;

	y = glheight * 0.35f;

	do
	{
	// scan the width of the line
		for (l = 0; l < 40; l++)
			if (start[l] == '\n' || !start[l])
				break;
		x = (glwidth - l * 8) / 2;
		for (j = 0; j < l; j++, x += 8)
			Draw_Character(x, y, (signed char)start[j]);

		y += 8;

		while (*start && *start != '\n')
			start++;

		if (!*start)
			break;
		start++;		// skip the \n
	} while (1);
}

//=============================================================================

/*
===============
SCR_BringDownConsole

Brings the console down and fades the palettes back to normal
================
*/
void SCR_BringDownConsole( void )
{
	int		i;

	scr_centertime_off[0] = 0;

	for (i = 0; i < 20 && scr_conlines != scr_con_current; i++)
		SCR_UpdateScreen();
}

/*
=============
SCR_TileClear
=============
*/
void SCR_TileClear( void )
{
}

void SCR_DrawScreen( int localClient );

/*
==================
SCR_UpdateScreen

This is called every frame, and can also be called explicitly to flush
text to the screen.

WARNING: be very careful calling this from elsewhere, because the refresh
needs almost the entire 256k of stack space!
==================
*/
void SCR_UpdateScreen( void )
{
	int		i;
	int		x, y;

	if (key_dest == key_frontend)
		return;

	// Always force the Gamma Table to be rebuilt. Otherwise,
	// we'll load textures with an all white gamma lookup table.
	V_CheckGamma();

	R_AdvanceSurfaceFrame();

	if (scr_skipupdate)
		return;

	scr_copytop = 0;
	scr_copyeverything = 0;

	if (scr_disabled_for_loading)
	{
		if (realtime - scr_disabled_time > 60)
		{
			scr_disabled_for_loading = 0;
			Con_Printf("load failed.\n");
		}
		else
			return;
	}

	if (cls[0].state == ca_dedicated)
		return;				// stdout only

	if (!scr_initialized || !con_initialized)
		return;				// not initialized yet

	V_UpdatePalette();

	if (!GL_BeginRendering(&x, &y, &glwidth, &glheight))
		return;

	c_masked_starts = 0;
	c_masked_verts = 0;
	c_lightmap_starts = 0;
	c_lightmap_verts = 0;
	c_water_starts = 0;
	c_water_verts = 0;
	c_decal_starts = 0;
	c_decal_verts = 0;
	c_glpoly_starts = 0;
	c_glpoly_verts = 0;
	c_model_starts = 0;
	c_model_verts = 0;
	c_model_tris = 0;
	c_particle_starts = 0;
	c_particle_verts = 0;
	c_misc_starts = 0;
	c_misc_verts = 0;

	for (i = 0; i < host_numclients && i < MAX_LOCAL_CLIENTS; i++)
		SCR_DrawScreen(i);

	GL_BeginHud();
	GL_SetHudViewport(0, 0, glwidth, glheight);

	if (sv.paused)
		PauseMenu_Draw();

	SCR_DrawConsole();

	GL_FinishHud();

	GL_EndRendering();
}

void SCR_DrawDownloadInfo( void );
void SCR_DrawDownloadProgress( void );
void SCR_ConnectMsg( void );

/*
==================
SCR_DrawScreen
==================
*/
void SCR_DrawScreen( int localClient )
{
	//
	// determine size of refresh window
	//
	if (vid.recalc_refdef)
		SCR_CalcRefdef(localClient);

	if (key_dest == key_frontend && !scr_transparentui.value)
		return;

//
// do 3D refresh drawing, and then update the screen
//
	SCR_SetUpToDrawConsole(localClient);

	// Draw world, etc.
	V_RenderView(localClient);

	GL_BeginHud();
	GL_SetClientHudViewport(localClient, 0, 0);

	if (scr_drawdialog)
	{
		Sbar_Draw(localClient);
		Draw_FadeScreen();
		SCR_DrawNotifyString();
		scr_copyeverything = 1;
	}
	else if (scr_drawloading)
	{
		SCR_DrawLoading();
		Sbar_Draw(localClient);
	}
	else if (cl[localClient].intermission == 1 && key_dest == key_game)
	{
		if (localClient == 1)
		{
			GL_BeginHud();
			GL_SetHudViewport(0, 0, glwidth, glheight);

			ClientDLL_HudRedraw(1, 1, 128);

			GL_FinishHud();
			GL_SetClientHudViewport(localClient, 0, 0);
		}
	}
	else if (cl[localClient].intermission == 2 && key_dest == key_game)
	{
		SCR_CheckDrawCenterString(localClient);
	}
	else
	{
		GL_Bind(0);

		if ((float)glheight > scr_con_current)
			Sbar_Draw(localClient);

		SCR_CheckDrawCenterString(localClient);
	}

	SCR_DrawDownloadInfo();
	SCR_ConnectMsg();
	SCR_DrawDownloadProgress();

	GL_FinishHud();

	UI_Draw();
}

//=============================================================================

/*
==============
D_FillRect
==============
*/
void D_FillRect( vrect_t* r, byte* color )
{
	glDisable(GL_TEXTURE_2D);
	glEnable(GL_BLEND);
	glTexEnvf(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE);
	glColor4f(color[0] / 255.0f, color[1] / 255.0f, color[2] / 255.0f, 1);
	glDisable(GL_DEPTH_TEST);

	glBegin(GL_QUADS);
	c_misc_starts++;
	c_misc_verts += 4;
	glVertex2f(r->x, r->y);
	glVertex2f(r->x + r->width, r->y);
	glVertex2f(r->x + r->width, r->y + r->height);
	glVertex2f(r->x, r->y + r->height);
	glEnd();

	glEnable(GL_DEPTH_TEST);
	glColor3f(1, 1, 1);
	glEnable(GL_TEXTURE_2D);
	glDisable(GL_BLEND);
}

/*
==============
SCR_ConnectMsg
==============
*/
void SCR_ConnectMsg( void )
{
	vrect_t	rcFill;
	byte	color[3];
	int		x, y;
	int		w, h;

	if (scr_connectmsg.string[0] == '0')
		return;

	w = 250;
	if (scr_vrect.width <= 250)
		w = scr_vrect.width - 2;
	h = 10;
	if (scr_vrect.height <= 10)
		h = scr_vrect.height - 2;

	x = scr_vrect.x + (scr_vrect.width - w) / 2 + 1;
	y = scr_vrect.height - 5 * h - h / 2;

	rcFill.x = x - 5;
	rcFill.y = y - h / 2;
	rcFill.width = w + 10;
	rcFill.height = 4 * h;

	color[0] = 0;
	color[1] = 0;
	color[2] = 0;
	D_FillRect(&rcFill, color);

	Draw_String(x, y, scr_connectmsg.string);

	if (scr_connectmsg1.string[0] != '0')
	{
		y += h;
		Draw_String(x, y, scr_connectmsg1.string);
	}

	if (scr_connectmsg2.string[0] != '0')
	{
		y += h;
		Draw_String(x, y, scr_connectmsg2.string);
	}
}

/*
====================
SCR_DrawDownloadText
====================
*/
void SCR_DrawDownloadText( void )
{
}

/*
====================
SCR_DrawDownloadInfo
====================
*/
void SCR_DrawDownloadInfo( void )
{
}

/*
========================
SCR_DrawDownloadProgress
========================
*/
void SCR_DrawDownloadProgress( void )
{
}

//=============================================================================

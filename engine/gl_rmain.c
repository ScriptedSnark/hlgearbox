// r_main.c

#if HLGBX_PS2SDK_OSS
#include <GL/ps2gl.h>
#else
#include <GL/gl.h>
#endif
#include <math.h>
#include <string.h>

typedef float vec3_t[3];
#include "const.h"
#include "Progs.h"
#include "client.h"
#include "cl_input.h"
#include "view.h"
#include "cl_tent.h"
#include "cvar.h"
#include "gl_tex.h"
#include "host.h"
#include "mathlib.h"
#include "render.h"
#include "r_part.h"
#include "r_studio.h"
#include "r_trans.h"
#include "shake.h"
#include "sound.h"
#include "sys.h"
#include "vid.h"

#define PLANE_ANYZ			5

#define RENDERFX_CLIENT0	21
#define RENDERFX_CLIENT1	22

cl_entity_t	r_worldentity;

vec3_t		modelorg, r_entorigin;
cl_entity_t* currententity;

int			r_framecount;

mplane_t	frustum[4];

int			c_glpoly_starts, c_glpoly_verts;
int			c_lightmap_starts, c_lightmap_verts;
int			c_masked_starts, c_masked_verts;
int			c_water_starts, c_water_verts;
int			c_decal_starts, c_decal_verts;
int			c_misc_starts, c_misc_verts;
int			c_particle_starts, c_particle_verts;
int			c_model_starts, c_model_verts, c_model_tris;

int			r_drawingviewmodel;

int			particletexture;	// little dot for particles

int			mirrortexturenum;	// quake texturenum, not gltexturenum
int			mirror;

int			r_widescreen;
int			r_fogging;

float		r_blend = 1.0f;		// Global blending factor for the current entity

float		gldepthmin, gldepthmax;

int			glwidth = 512;
int			glheight = 448;

//
// view origin
//
vec3_t	vup;
vec3_t	vpn;
vec3_t	vright;
vec3_t	r_origin;

float	r_world_matrix[16];
float	gProjectionMatrix[16];
float	gWorldToScreen[16];

float	gl_loddistance;

float	r_xfrustum, r_yfrustum;

//
// screen size info
//
refdef_t	r_refdef;

mleaf_t*	r_viewleaf[MAX_LOCAL_CLIENTS], * r_oldviewleaf[MAX_LOCAL_CLIENTS];

int			d_lightstylevalue[256];	// 8.8 fraction of base light value

extern colorVec gWaterColor;

extern cvar_t joypitchsensitivity[MAX_LOCAL_CLIENTS];
extern cvar_t joyyawsensitivity[MAX_LOCAL_CLIENTS];

extern float padYawScale[MAX_LOCAL_CLIENTS];
extern float padPitchScale[MAX_LOCAL_CLIENTS];

void R_SpeedsPrintf( int x, int y, const char* fmt, ... );


/*-----------------------------------------------------------------*/

#define DEG2RAD( a ) ( a * (float)M_PI ) / 180.0F

/*
===================
ProjectPointOnPlane
===================
*/
void ProjectPointOnPlane( vec_t* dst, const vec_t* p, const vec_t* normal )
{
	float d;
	vec3_t n;
	float inv_denom;

	inv_denom = 1.0F / DotProduct(normal, normal);

	d = DotProduct(normal, p) * inv_denom;

	n[0] = normal[0] * inv_denom;
	n[1] = normal[1] * inv_denom;
	n[2] = normal[2] * inv_denom;

	dst[0] = p[0] - d * n[0];
	dst[1] = p[1] - d * n[1];
	dst[2] = p[2] - d * n[2];
}

/*
** assumes "src" is normalized
*/
void PerpendicularVector( vec_t* dst, const vec_t* src )
{
	int pos;
	int i;
	float minelem = 1.0F;
	vec3_t tempvec;

	/*
	** find the smallest magnitude axially aligned vector
	*/
	for (pos = 0, i = 0; i < 3; i++)
	{
		if (fabsf(src[i]) < minelem)
		{
			pos = i;
			minelem = fabsf(src[i]);
		}
	}
	tempvec[0] = tempvec[1] = tempvec[2] = 0.0F;
	tempvec[pos] = 1.0F;

	/*
	** project the point onto the plane defined by src
	*/
	ProjectPointOnPlane(dst, tempvec, src);

	/*
	** normalize the result
	*/
	VectorNormalize(dst);
}

/*
================
R_ConcatRotations
================
*/
void R_ConcatRotations( float in1[3][3], float in2[3][3], float out[3][3] )
{
	int		i;

	for (i = 0; i < 3; i++)
	{
		out[i][0] = in1[i][0] * in2[0][0] + in1[i][1] * in2[1][0] + in1[i][2] * in2[2][0];
		out[i][1] = in1[i][0] * in2[0][1] + in1[i][1] * in2[1][1] + in1[i][2] * in2[2][1];
		out[i][2] = in1[i][0] * in2[0][2] + in1[i][1] * in2[1][2] + in1[i][2] * in2[2][2];
	}
}

/*
=======================
RotatePointAroundVector
=======================
*/
void RotatePointAroundVector( vec_t* dst, const vec_t* dir, const vec_t* point, float degrees )
{
	float	m[3][3];
	float	im[3][3];
	float	zrot[3][3];
	float	tmpmat[3][3];
	float	rot[3][3];
	int	i;
	vec3_t vr, vup, vf;

	vf[0] = dir[0];
	vf[1] = dir[1];
	vf[2] = dir[2];

	PerpendicularVector(vr, dir);
	CrossProduct(vr, vf, vup);

	m[0][0] = vr[0];
	m[1][0] = vr[1];
	m[2][0] = vr[2];

	m[0][1] = vup[0];
	m[1][1] = vup[1];
	m[2][1] = vup[2];

	m[0][2] = vf[0];
	m[1][2] = vf[1];
	m[2][2] = vf[2];

	memcpy(im, m, sizeof(im));

	im[0][1] = m[1][0];
	im[0][2] = m[2][0];
	im[1][0] = m[0][1];
	im[1][2] = m[2][1];
	im[2][0] = m[0][2];
	im[2][1] = m[1][2];

	memset(zrot, 0, sizeof(zrot));
	zrot[0][0] = zrot[1][1] = zrot[2][2] = 1.0F;

	zrot[0][0] = cosf(DEG2RAD(degrees));
	zrot[0][1] = sinf(DEG2RAD(degrees));
	zrot[1][0] = -sinf(DEG2RAD(degrees));
	zrot[1][1] = cosf(DEG2RAD(degrees));

	R_ConcatRotations(m, zrot, tmpmat);
	R_ConcatRotations(tmpmat, im, rot);

	for (i = 0; i < 3; i++)
	{
		dst[i] = rot[i][0] * point[0] + rot[i][1] * point[1] + rot[i][2] * point[2];
	}
}

/*
=================
R_CullBox

Returns true if the box is completely outside the frustom
=================
*/
int R_CullBox( const vec_t* mins, const vec_t* maxs )
{
	int		i;

	for (i = 0; i < 4; i++)
		if (BoxOnPlaneSide(mins, maxs, &frustum[i]) == 2)
			return TRUE;
	return FALSE;
}

/*
=================
R_RotateForEntity
=================
*/
void R_RotateForEntity( cl_entity_t* e )
{
	int		i;
	vec3_t	angles;
	vec3_t	modelpos;

	VectorCopy(e->origin, modelpos);
	VectorCopy(e->angles, angles);

	if (e->movetype != MOVETYPE_NONE)
	{
		float f = 0.0f;
		float d;

		if (e->animtime + 0.2f > cl[0].time && e->animtime != e->prevanimtime)
			f = (cl[0].time - e->animtime) / (e->animtime - e->prevanimtime);

		for (i = 0; i < 3; i++)
		{
			d = e->prevorigin[i] - e->origin[i];
			modelpos[i] -= d * f;
		}

		if (f > 0.0f && f < 1.5f)
		{
			f = 1.0f - f;

			for (i = 0; i < 3; i++)
			{
				d = e->prevangles[i] - e->angles[i];
				if (d > 180.0f)
					d -= 360.0f;
				else if (d < -180.0f)
					d += 360.0f;

				angles[i] += d * f;
			}
		}
	}

	glTranslatef(modelpos[0], modelpos[1], modelpos[2]);

	glRotatef(angles[1], 0, 0, 1);
	glRotatef(angles[0], 0, 1, 0);

	//ZOID: fixed z angle
	glRotatef(angles[2], 1, 0, 0);
}

/*
=============================================================

  SPRITE MODELS

=============================================================
*/

/*
=================
R_DrawSpriteModel

=================
*/
void R_DrawSpriteModel( cl_entity_t* e, int localClient )
{
	vec3_t	point, forward, right, up;
	mspriteframedesc_t* frame;
	float			scale;
	msprite_t* psprite;
	colorVec		color;
	float			width, height;

	psprite = (msprite_t*)e->model->cache.data;
	if (!psprite)
		return;

	if (e->renderfx == RENDERFX_CLIENT0 && localClient != 0)
		return;
	if (e->renderfx == RENDERFX_CLIENT1 && localClient == 0)
		return;

	// don't even bother culling, because it's just a single
	// polygon without a surface cache
	frame = R_GetSpriteFrame(psprite, e->frame);
	if (e->scale > 0)
		scale = e->scale;
	else
		scale = 1;

	if (e->rendermode == kRenderNormal)
		r_blend = 1;

	R_SpriteColor(&color, e, (int)(r_blend * 255.0f));

	if (gl_spriteblend.value || e->rendermode != kRenderNormal)
	{
		switch (e->rendermode)
		{
		case kRenderTransColor:
			glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
			glTexEnvf(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
			glColor4f(color.r / 255.0f, color.g / 255.0f, color.b / 255.0f, r_blend);
			break;
		case kRenderTransAdd:
			glTexEnvf(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
			glBlendFunc(GL_ONE, GL_ONE);
			glColor4f(color.r / 255.0f, color.g / 255.0f, color.b / 255.0f, 1);
			glDepthMask(GL_FALSE);
			break;
		case kRenderGlow:
			glTexEnvf(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
			glBlendFunc(GL_ONE, GL_ONE);
			glColor4f(color.r / 255.0f, color.g / 255.0f, color.b / 255.0f, 1);
			glDisable(GL_DEPTH_TEST);
			glDepthMask(GL_FALSE);
			break;
		case kRenderTransAlpha:
			glTexEnvf(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
			glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
			glColor4f(color.r / 255.0f, color.g / 255.0f, color.b / 255.0f, r_blend);
			glDepthMask(GL_FALSE);
			break;
		default:
			glTexEnvf(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
			glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
			glColor4f(color.r / 255.0f, color.g / 255.0f, color.b / 255.0f, r_blend);
			break;
		}
		glEnable(GL_BLEND);
	}
	else
	{
		glTexEnvf(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
		glColor4f(color.r / 255.0f, color.g / 255.0f, color.b / 255.0f, 1);
		glDisable(GL_BLEND);
	}

	// Get orthonormal bases
	R_GetSpriteAxes(e, psprite->type, forward, right, up);

	if (e->renderfx == RENDERFX_CLIENT0 || e->renderfx == RENDERFX_CLIENT1)
	{
		width = scale;
		height = scale;
	}
	else
	{
		width = (frame->frame->width >> 1) * scale;
		height = (frame->frame->height >> 1) * scale;
	}

	GL_Bind(frame->texture);

	glEnable(GL_ALPHA_TEST);
	glBegin(GL_QUADS);
	c_misc_starts++;
	c_misc_verts += 4;

	glTexCoord2f(0, 1);
	VectorMA(r_entorigin, -height, up, point);
	VectorMA(point, -width, right, point);
	glVertex3fv(point);

	glTexCoord2f(0, 0);
	VectorMA(r_entorigin, height, up, point);
	VectorMA(point, -width, right, point);
	glVertex3fv(point);

	glTexCoord2f(1, 0);
	VectorMA(r_entorigin, height, up, point);
	VectorMA(point, width, right, point);
	glVertex3fv(point);

	glTexCoord2f(1, 1);
	VectorMA(r_entorigin, -height, up, point);
	VectorMA(point, width, right, point);
	glVertex3fv(point);

	glEnd();

	glDisable(GL_ALPHA_TEST);

	glDepthMask(GL_TRUE);

	if (gl_spriteblend.value || e->rendermode != kRenderNormal)
	{
		glTexEnvf(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
		glDisable(GL_BLEND);
		glEnable(GL_DEPTH_TEST);
	}
}

//==================================================================================

/*
=============
R_DrawEntitiesOnList
=============
*/
void R_DrawEntitiesOnList( int localClient )
{
	int		i, j;

	if (!r_drawentities.value)
		return;

	// draw sprites seperately, because of alpha blending
	for (i = 0; i < cl_numvisedicts[localClient]; i++)
	{
		currententity = &cl_visedicts[localClient][i];

		if (currententity->rendermode != kRenderNormal)
		{
			AddTEntity(currententity, localClient);
			continue;
		}

		switch (currententity->model->type)
		{
		case mod_brush:
			R_DrawBrushModel(currententity, localClient);
			break;

		default:
			break;
		}
	}

	for (i = 0; i < cl_numvisedicts[localClient]; i++)
	{
		currententity = &cl_visedicts[localClient][i];

		if (currententity->rendermode != kRenderNormal || currententity->model->type != mod_studio)
			continue;

		if (currententity->index > 0 && currententity->index <= cl[localClient].maxclients)
		{
			R_StudioDrawPlayer(STUDIO_RENDER | STUDIO_EVENTS,
				&cl[localClient].frames[cl[localClient].parsecount & cl_update_mask[localClient]].playerstate[currententity->index - 1], localClient);
		}
		else if (currententity->movetype == MOVETYPE_FOLLOW)
		{
			for (j = 0; j < cl_numvisedicts[localClient]; j++)
			{
				if (cl_visedicts[localClient][j].index == currententity->aiment)
				{
					currententity = &cl_visedicts[localClient][j];

					if (currententity->index > 0 && currententity->index <= cl[localClient].maxclients)
					{
						R_StudioDrawPlayer(0,
							&cl[localClient].frames[cl[localClient].parsecount & cl_update_mask[localClient]].playerstate[currententity->index - 1], localClient);
					}
					else
					{
						R_StudioDrawModel(0, localClient, TRUE);
					}

					currententity = &cl_visedicts[localClient][i];
					R_StudioDrawModel(STUDIO_RENDER | STUDIO_EVENTS, localClient, TRUE);
					break;
				}
			}
		}
		else
		{
			R_StudioDrawModel(STUDIO_RENDER | STUDIO_EVENTS, localClient, TRUE);
		}
	}

	r_blend = 1.0f;

	for (i = 0; i < cl_numvisedicts[localClient]; i++)
	{
		currententity = &cl_visedicts[localClient][i];

		if (currententity->rendermode != kRenderNormal)
			continue;

		switch (currententity->model->type)
		{
		case mod_sprite:
			if (currententity->body)
			{
				float* pAttachment;

				pAttachment = R_GetAttachmentPoint(currententity->skin, currententity->body, localClient);
				VectorCopy(pAttachment, r_entorigin);
			}
			else
			{
				VectorCopy(currententity->origin, r_entorigin);
			}

			R_DrawSpriteModel(currententity, localClient);
			break;

		default:
			break;
		}
	}
}

/*
=============
R_DrawViewModel
=============
*/
void R_DrawViewModel( int localClient )
{
	colorVec	c;
	float		oldShadows;
	int			previous;
	client_state_t* pcl;

	pcl = &cl[localClient];
	currententity = &pcl->viewent;

	// Don't draw if we are in a third person mode
	if (!r_drawviewmodel.value || cam_thirdperson || chase_active.value || !r_drawentities.value)
	{
		c = R_LightPoint(currententity->origin);
		pcl->light_level = (c.r + c.g + c.b) / 3;
		return;
	}

	if (pcl->stats[STAT_HEALTH] <= 0 || !currententity->model || pcl->viewentity > pcl->maxclients || pcl->spectator)
	{
		c = R_LightPoint(currententity->origin);
		pcl->light_level = (c.r + c.g + c.b) / 3;
		return;
	}

	r_drawingviewmodel = TRUE;

#if !HLGBX_PS2SDK_OSS
	glDepthRange(gldepthmin, gldepthmin + (gldepthmax - gldepthmin) * 0.3f);
#endif

	switch (currententity->model->type)
	{
	case mod_studio:
		if (pcl->weaponstarttime == 0.0f)
			pcl->weaponstarttime = pcl->time;

		currententity->sequence = pcl->weaponsequence;
		currententity->frame = 0.0f;
		currententity->framerate = 1.0f;
		currententity->animtime = pcl->weaponstarttime;

		currententity->colormap = pcl->players[pcl->playernum].topcolor
			| (pcl->players[pcl->playernum].bottomcolor << 8);

		pcl->light_level = 128;

		oldShadows = r_shadows.value;
		r_shadows.value = 0.0f;

		previous = GL_SetFrontendTextureRGB(1);
		R_StudioDrawModel(STUDIO_RENDER, localClient, FALSE);
		GL_SetFrontendTextureRGB(previous);

		r_shadows.value = oldShadows;
		break;

	default:
		break;
	}

#if !HLGBX_PS2SDK_OSS
	glDepthRange(gldepthmin, gldepthmax);
#endif

	r_drawingviewmodel = FALSE;
}

/*
=============
R_PreDrawViewModel
=============
*/
void R_PreDrawViewModel( int localClient )
{
	client_state_t* pcl;

	pcl = &cl[localClient];
	currententity = &pcl->viewent;

	// Don't draw if we are in a third person mode
	if (!r_drawviewmodel.value || cam_thirdperson || chase_active.value || !r_drawentities.value)
		return;

	if (pcl->stats[STAT_HEALTH] <= 0 || !currententity->model || pcl->viewentity > pcl->maxclients || pcl->spectator)
		return;

	r_drawingviewmodel = TRUE;

	switch (currententity->model->type)
	{
	case mod_studio:
		if (pcl->weaponstarttime == 0.0f)
			pcl->weaponstarttime = pcl->time;

		currententity->sequence = pcl->weaponsequence;
		currententity->frame = 0.0f;
		currententity->framerate = 1.0f;
		currententity->animtime = pcl->weaponstarttime;

		R_StudioDrawModel(STUDIO_EVENTS, localClient, TRUE);
		break;

	default:
		break;
	}

	r_drawingviewmodel = FALSE;
}

/*
============
R_PolyBlend
============
*/
void R_PolyBlend( int localClient )
{
	int r, g, b;
	int alpha, base;
	int x, y, w, h;
	screenfade_t* sf;

	alpha = V_FadeAlpha(localClient);
	if (!alpha)
		return;

	sf = &cl_screenfade[localClient];

	glDisable(GL_ALPHA_TEST);
	glEnable(GL_BLEND);
	glDisable(GL_DEPTH_TEST);
	glDisable(GL_TEXTURE_2D);
	GL_Bind(0);

	r = sf->fader;
	g = sf->fadeg;
	b = sf->fadeb;
	if (sf->fadeFlags & FFADE_MODULATE)
	{
		glBlendFunc(GL_SRC_ALPHA, GL_ONE);
		base = 255 * (255 - alpha);
		r = (r * alpha + base) >> 8;
		g = (g * alpha + base) >> 8;
		b = (b * alpha + base) >> 8;
		alpha = 255;
	}
	else
	{
		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	}

	x = 0;
	y = 0;
	w = glwidth;
	h = glheight;
	if (host_numclients >= 2)
	{
		if (r_widescreen)
		{
			w /= 2;
			x = localClient * w;
		}
		else
		{
			h /= 2;
			y = localClient * h;
		}
	}

	glMatrixMode(GL_PROJECTION);
	glPushMatrix();
	glLoadIdentity();
	glOrtho(0, glwidth, glheight, 0, -99999, 99999);
	glMatrixMode(GL_MODELVIEW);
	glPushMatrix();
	glLoadIdentity();

	glColor4f(r / 255.0f, g / 255.0f, b / 255.0f, alpha / 255.0f);

	glBegin(GL_QUADS);
	c_misc_starts++;
	c_misc_verts += 4;

	glVertex2f(x, y);
	glVertex2f(x, y + h);
	glVertex2f(x + w, y + h);
	glVertex2f(x + w, y);
	glEnd();

	glDisable(GL_BLEND);
	glEnable(GL_TEXTURE_2D);
	glEnable(GL_ALPHA_TEST);
	glMatrixMode(GL_PROJECTION);
	glPopMatrix();
	glMatrixMode(GL_MODELVIEW);
	glPopMatrix();
}

/*
================
SignbitsForPlane
================
*/
int SignbitsForPlane( mplane_t* out )
{
	int bits, j;

	// for fast box on planeside test

	bits = 0;
	for (j = 0; j < 3; j++)
	{
		if (out->normal[j] < 0)
			bits |= 1 << j;
	}
	return bits;
}


/*
============
R_SetFrustum
============
*/
void R_SetFrustum( int localClient )
{
	int		i;
	float	fovx, fovy;

	fovx = scr_fov_value[localClient];

	if (host_numclients >= 2)
	{
		if (r_widescreen)
			fovy = CalcFov(fovx, 8, 9);
		else
			fovy = CalcFov(fovx, 4, 1.5f);
	}
	else if (r_widescreen)
		fovy = CalcFov(fovx, 16, 9);
	else
		fovy = CalcFov(fovx, 4, 3);

	// rotate VPN right by FOV_X/2 degrees
	RotatePointAroundVector(frustum[0].normal, vup, vpn, -(90 - fovx / 2));
	// rotate VPN left by FOV_X/2 degrees
	RotatePointAroundVector(frustum[1].normal, vup, vpn, 90 - fovx / 2);
	// rotate VPN up by FOV_X/2 degrees
	RotatePointAroundVector(frustum[2].normal, vright, vpn, 90 - fovy / 2);
	// rotate VPN down by FOV_X/2 degrees
	RotatePointAroundVector(frustum[3].normal, vright, vpn, -(90 - fovy / 2));

	for (i = 0; i < 4; i++)
	{
		frustum[i].type = PLANE_ANYZ;
		frustum[i].dist = DotProduct(r_origin, frustum[i].normal);
		frustum[i].signbits = SignbitsForPlane(&frustum[i]);
	}
}


/*
===============
R_SetupFrame
===============
*/
void R_SetupFrame( int localClient )
{
	r_widescreen = gl_widescreen.value != 0.0f;

// don't allow cheats in multiplayer
	if (cl[localClient].maxclients > 1)
	{
		if (r_fullbright.value)
			Cvar_Set("r_fullbright", "1");
		if (Cvar_VariableValue("snd_show"))
			Cvar_Set("snd_show", "0");
		if (chase_active.value)
			Cvar_Set("chase_active", "0");
	}

	R_AnimateLight();

	r_framecount++;

// build the transformation matrix for the given view angles
	VectorCopy(r_refdef.vieworg, r_origin);

	AngleVectors(r_refdef.viewangles, vpn, vright, vup);

// current viewleaf
	r_oldviewleaf[localClient] = r_viewleaf[localClient];
	r_viewleaf[localClient] = Mod_PointInLeaf(r_origin, cl[localClient].worldmodel);

#if !HLGBX_PS2SDK_OSS
	if (cl[localClient].waterlevel > 2)
	{
		float fogColor[4];

		// Calculate fog color
		fogColor[0] = gWaterColor.r / 255.0f;
		fogColor[1] = gWaterColor.g / 255.0f;
		fogColor[2] = gWaterColor.b / 255.0f;
		fogColor[3] = 1.0f;

		glFogi(GL_FOG_MODE, GL_LINEAR);
		glFogfv(GL_FOG_COLOR, fogColor);
		glFogf(GL_FOG_START, gl_nearfog.value);
		glFogf(GL_FOG_END, gl_farfog.value - 4 * (int)gWaterColor.a);
		glEnable(GL_FOG);
		r_fogging = 1;
	}
	else
	{
		r_fogging = 0;
		glDisable(GL_FOG);
	}
#endif

	V_CalcBlend();
}


/*
================
MYgluPerspective
================
*/
void MYgluPerspective( float fovy, float aspect,
	float zNear, float zFar )
{
	float xmin, xmax, ymin, ymax;

	ymax = zNear * tanf(fovy * (float)M_PI / 360.0f);
	ymin = -ymax;

	xmin = ymin * aspect;
	xmax = ymax * aspect;

	r_xfrustum = xmax / zNear;
	r_yfrustum = ymax / zNear;

	glFrustum(xmin, xmax, ymin, ymax, zNear, zFar);
}


/*
====================
CalcFov
====================
*/
float CalcFov( float fov_x, float width, float height )
{
	float	a;
	float	x;

	if (fov_x < 1 || fov_x > 179)
		fov_x = 90;	// error, set to 90

	x = width / tanf(fov_x / 360 * (float)M_PI);

	a = atanf(height / x);

	a = a * 360 / (float)M_PI;

	return a;
}

/*
=============
R_SetupGL
=============
*/
void R_SetupGL( int localClient )
{
	float	screenaspect;
	float	yfov;
	int		i, j, k;

	//
	// set up viewpoint
	//
	glMatrixMode(GL_PROJECTION);
	glLoadIdentity();

	if (scr_fov_value[localClient] < 85)
	{
		padPitchScale[localClient] = joypitchsensitivity[localClient].value * cl_zoom_factor.value;
		padYawScale[localClient] = joyyawsensitivity[localClient].value * cl_zoom_factor.value;
		gl_loddistance = gl_lod_zoom.value;
	}
	else
	{
		padPitchScale[localClient] = joypitchsensitivity[localClient].value;
		padYawScale[localClient] = joyyawsensitivity[localClient].value;
		gl_loddistance = gl_lod.value;
	}

	// Calculate the FOV value
	if (host_numclients >= 2)
	{
		if (r_widescreen)
		{
			screenaspect = 8.0f / 9.0f;
			yfov = CalcFov(scr_fov_value[localClient], 8, 9);
		}
		else
		{
			screenaspect = 4.0f / 1.5f;
			yfov = CalcFov(scr_fov_value[localClient], 4, 1.5f);
		}
	}
	else if (r_widescreen)
	{
		screenaspect = 16.0f / 9.0f;
		yfov = CalcFov(scr_fov_value[localClient], 16, 9);
	}
	else
	{
		screenaspect = 4.0f / 3.0f;
		yfov = CalcFov(scr_fov_value[localClient], 4, 3);
	}
	MYgluPerspective(yfov, screenaspect, 4.0f, movevars.zmax);

	glGetFloatv(GL_PROJECTION_MATRIX, gProjectionMatrix);

	if (host_numclients >= 2)
	{
		glLoadIdentity();
		if (r_widescreen)
		{
			glTranslatef(localClient - 0.5f, 0, 0);
			glScalef(0.5f, 1, 1);
		}
		else
		{
			glTranslatef(0, 0.5f - localClient, 0);
			glScalef(1, 0.5f, 1);
		}
		glMultMatrixf(gProjectionMatrix);
	}

	glMatrixMode(GL_MODELVIEW);
	glLoadIdentity();

	glRotatef(-90, 1, 0, 0);	    // put Z going up
	glRotatef(90, 0, 0, 1);	    // put Z going up
	glRotatef(-r_refdef.viewangles[2], 1, 0, 0);
	glRotatef(-r_refdef.viewangles[0], 0, 1, 0);
	glRotatef(-r_refdef.viewangles[1], 0, 0, 1);
	glTranslatef(-r_refdef.vieworg[0], -r_refdef.vieworg[1], -r_refdef.vieworg[2]);

	glGetFloatv(GL_MODELVIEW_MATRIX, r_world_matrix);

	//
	// set drawing parms
	//
	glDisable(GL_BLEND);
	glDisable(GL_ALPHA_TEST);
	glEnable(GL_DEPTH_TEST);

	//
	// Transform world-to-screen translation matrices
	//

	if (gl_flipmatrix.value)
	{
		// inverted matrix
		for (i = 0; i < 4; i++)
		{
			for (j = 0; j < 4; j++)
			{
				gWorldToScreen[i * 4 + j] = 0;
				for (k = 0; k < 4; k++)
				{
					gWorldToScreen[i * 4 + j] += r_world_matrix[k * 4 + i] * gProjectionMatrix[j * 4 + k];
				}
			}
		}
	}
	else
	{
		for (i = 0; i < 4; i++)
		{
			for (j = 0; j < 4; j++)
			{
				gWorldToScreen[i * 4 + j] = 0;
				for (k = 0; k < 4; k++)
				{
					gWorldToScreen[i * 4 + j] += r_world_matrix[i * 4 + k] * gProjectionMatrix[k * 4 + j];
				}
			}
		}
	}
}

/*
===============
ScreenTransform
===============
*/
int ScreenTransform( const vec_t* point, vec_t* screen )
{
	float w;

	screen[0] = gWorldToScreen[0] * point[0] + gWorldToScreen[4] * point[1] + gWorldToScreen[8] * point[2] + gWorldToScreen[12];
	screen[1] = gWorldToScreen[1] * point[0] + gWorldToScreen[5] * point[1] + gWorldToScreen[9] * point[2] + gWorldToScreen[13];
	w = gWorldToScreen[3] * point[0] + gWorldToScreen[7] * point[1] + gWorldToScreen[11] * point[2] + gWorldToScreen[15];

	if (w != 0.0f)
	{
		w = 1.0f / w;
		screen[0] *= w;
		screen[1] *= w;
	}

	return w <= 0.0f;
}

/*
================
R_RenderScene

r_refdef must be set before the first call
================
*/
void R_RenderScene( int localClient )
{
	int previous;

	R_SetupFrame(localClient);

	S_StoreListener(r_origin, vpn, vright, vup, localClient);

	R_SetFrustum(localClient);

	R_SetupGL(localClient);

	R_MarkLeaves(localClient);	// done here so we know if we're in water

	previous = GL_SetFrontendTextureRGB(1);

	R_DrawWorld(localClient);		// adds static entities to the list

	S_ExtraUpdate(localClient);	// don't let sound get messed up if going slow

	numTransObjs[localClient] = 0;
	R_DrawEntitiesOnList(localClient);

	R_DrawTEntitiesOnList(localClient);

#if !HLGBX_PS2SDK_OSS
	glDisable(GL_FOG);
#endif

	R_DrawTStudioOnList(localClient);

	S_ExtraUpdate(localClient);	// don't let sound get messed up if going slow

	R_DrawParticles(localClient);

	GL_SetFrontendTextureRGB(previous);
}


/*
=============
R_Clear
=============
*/
void R_Clear( void )
{
	gldepthmin = 0;
	gldepthmax = 1;
	glDepthFunc(GL_LEQUAL);

#if !HLGBX_PS2SDK_OSS
	glDepthRange(gldepthmin, gldepthmax);
#endif
}

/*
================
R_RenderView

r_refdef must be set before the first call
================
*/
void R_RenderView( int localClient )
{
	if (r_norefresh.value)
		return;

	if (!r_worldentity.model || !cl[localClient].worldmodel)
	{
		Sys_Error("R_RenderView: NULL worldmodel");
		return;
	}

	mirror = FALSE;

#if HLGBX_PS2SDK_OSS
	pglEnable(PGL_CLIPPING);
#endif

	R_Clear();

	R_PreDrawViewModel(localClient);

	R_RenderScene(localClient);

	R_DrawViewModel(localClient);

#if HLGBX_PS2SDK_OSS
	pglDisable(PGL_CLIPPING);
#endif

	R_PolyBlend(localClient);

	S_ExtraUpdate(localClient);

	if (r_speeds.value)
	{
		R_SpeedsPrintf(0, 0, "       starts    verts\n");
		R_SpeedsPrintf(0, 2, "glply: (%5d)  (%5d)\n", c_glpoly_starts, c_glpoly_verts);
		R_SpeedsPrintf(0, 4, "lmap : (%5d)  (%5d)\n", c_lightmap_starts, c_lightmap_verts);
		R_SpeedsPrintf(0, 6, "maskd: (%5d)  (%5d)\n", c_masked_starts, c_masked_verts);
		R_SpeedsPrintf(0, 8, "water: (%5d)  (%5d)\n", c_water_starts, c_water_verts);
		R_SpeedsPrintf(0, 10, "decal: (%5d)  (%5d)\n", c_decal_starts, c_decal_verts);
		R_SpeedsPrintf(0, 12, "misc : (%5d)  (%5d)\n", c_misc_starts, c_misc_verts);
		R_SpeedsPrintf(0, 14, "parts: (%5d)  (%5d)\n", c_particle_starts, c_particle_verts);
		R_SpeedsPrintf(0, 16, "model: (%5d)  (%5d)  (%d tris)\n", c_model_starts, c_model_verts, c_model_tris);
		R_SpeedsPrintf(0, 18, "total: (%5d)  (%5d)\n",
			c_glpoly_starts + c_lightmap_starts + c_masked_starts + c_water_starts + c_decal_starts
				+ c_misc_starts + c_particle_starts + c_model_starts,
			c_glpoly_verts + c_lightmap_verts + c_masked_verts + c_water_verts + c_decal_verts
				+ c_misc_verts + c_particle_verts + c_model_verts);
	}
}

/*
================
R_SpeedsPrintf
================
*/
void R_SpeedsPrintf( int x, int y, const char* fmt, ... )
{
}

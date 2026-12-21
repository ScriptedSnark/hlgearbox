// r_triangle.c

typedef float vec3_t[3];
#include "const.h"
#include "common.h"
#include "model.h"
#include "gl_tex.h"
#include "r_triangle.h"
#include <GL/gl.h>

float gGlR, gGlG, gGlB, gGlW;

/*
==============
tri_GL_Color4f
==============
*/
void tri_GL_Color4f( float x, float y, float z, float w )
{
	glColor4f(x * w, y * w, z * w, 1);
	gGlR = x;
	gGlG = y;
	gGlB = z;
	gGlW = w;
}

/*
===============
tri_GL_Color4ub
===============
*/
void tri_GL_Color4ub( byte r, byte g, byte b, byte a )
{
	gGlR = r / 255.0f;
	gGlG = g / 255.0f;
	gGlB = b / 255.0f;
	gGlW = a / 255.0f;
	glColor4f(gGlR, gGlG, gGlB, 1);
}

/*
=================
tri_GL_Brightness
=================
*/
void tri_GL_Brightness( float x )
{
	glColor4f(gGlR * gGlW * x, gGlG * gGlW * x, gGlB * gGlW * x, 1);
}

/*
=================
tri_GL_RenderMode

Set the rendering mode
=================
*/
void tri_GL_RenderMode( int mode )
{
	switch (mode)
	{
	case kRenderNormal:
		glDisable(GL_BLEND);
		glDepthMask(GL_TRUE);
		glShadeModel(GL_FLAT);
		break;
	case kRenderTransColor:
	case kRenderTransTexture:
		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
		glEnable(GL_BLEND);
		glShadeModel(GL_SMOOTH);
		break;
	case kRenderTransAdd:
		glBlendFunc(GL_ONE, GL_ONE);
		glEnable(GL_BLEND);
		glDepthMask(GL_FALSE);
		glShadeModel(GL_SMOOTH);
		break;
	default:
		break;
	}
}

/*
===============
tri_GL_CullFace
===============
*/
void tri_GL_CullFace( TRICULLSTYLE style )
{
}

/*
=======================
R_TriangleSpriteTexture
=======================
*/
int R_TriangleSpriteTexture( model_t* pSpriteModel, int frame )
{
	mspriteframedesc_t* pSpriteFrame;

	pSpriteFrame = R_GetSpriteFrame((msprite_t*)pSpriteModel->cache.data, frame);
	if (!pSpriteFrame)
		return FALSE;

	GL_Bind(pSpriteFrame->texture);
	return TRUE;
}

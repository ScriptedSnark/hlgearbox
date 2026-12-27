// r_triangle.h
#if !defined( R_TRIANGLE_H )
#define R_TRIANGLE_H

typedef enum
{
	TRI_FRONT = 0,
	TRI_NONE = 1,
} TRICULLSTYLE;

#define TRI_TRIANGLES		GL_TRIANGLES
#define TRI_TRIANGLE_FAN	GL_TRIANGLE_FAN
#define TRI_QUADS			GL_QUADS
#define TRI_POLYGON			GL_POLYGON
#define TRI_LINES			GL_LINES
#define TRI_TRIANGLE_STRIP	GL_TRIANGLE_STRIP
#define TRI_QUAD_STRIP		GL_QUAD_STRIP

#ifdef __cplusplus
extern "C" {
#endif

extern float gGlR, gGlG, gGlB, gGlW;

// GL
void tri_GL_Color4f( float x, float y, float z, float w );
void tri_GL_Color4ub( byte r, byte g, byte b, byte a );
void tri_GL_Brightness( float x );
void tri_GL_RenderMode( int mode );
void tri_GL_CullFace( TRICULLSTYLE style );

int R_TriangleSpriteTexture( model_t* pSpriteModel, int frame );

#ifdef __cplusplus
}
#endif

#define tri_Begin(mode)				glBegin(mode)
#define tri_Color4f(x, y, z, w)		tri_GL_Color4f(x, y, z, w)
#define tri_Color4ub(r, g, b, a)	tri_GL_Color4ub(r, g, b, a)
#define tri_TexCoord2f(u, v)		glTexCoord2f(u, v)
#define tri_Vertex3f(x, y, z)		glVertex3f(x, y, z)
#define tri_Vertex3fv(v)			glVertex3fv(v)
#define tri_Brightness(brightness)	tri_GL_Brightness(brightness)
#define tri_RenderMode(mode)		tri_GL_RenderMode(mode)
#define tri_CullFace(style)			tri_GL_CullFace(style)
#define tri_End()					glEnd()

#endif // R_TRIANGLE_H

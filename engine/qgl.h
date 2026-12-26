// qgl.h
#ifndef QGL_H
#define QGL_H

#define GL_TEXTURE0_ARB		0x84C0
#define GL_TEXTURE1_ARB		0x84C1

#ifdef __cplusplus
extern "C" {
#endif

extern void (*qglActiveTextureARB)( unsigned int texture );
extern void (*qglColorTableEXT)( unsigned int target, unsigned int internalFormat, int width, unsigned int format, unsigned int type, const void* table );
extern void (*qglMultiTexCoord2fARB)( unsigned int texture, float s, float t );

extern int gl_mtexable;
extern int TEXTURE0_SGIS;
extern int TEXTURE1_SGIS;

void* qwglGetProcAddress( const char* name );

void GL_SelectTexture( int target );
void GL_DisableMultitexture( void );
void GL_EnableMultitexture( void );

#ifdef __cplusplus
}
#endif

#endif // QGL_H

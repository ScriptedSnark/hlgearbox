#ifndef GBX_GL_H
#define GBX_GL_H

#ifdef __cplusplus
extern "C" {
#endif

typedef unsigned int	GLenum;
typedef unsigned char	GLboolean;
typedef unsigned int	GLbitfield;
typedef void			GLvoid;
typedef signed char		GLbyte;
typedef short			GLshort;
typedef int				GLint;
typedef unsigned char	GLubyte;
typedef unsigned short	GLushort;
typedef unsigned int	GLuint;
typedef int				GLsizei;
typedef float			GLfloat;
typedef float			GLclampf;

#define GL_FALSE                               0
#define GL_TRUE                                1

#define GL_COLOR_BUFFER_BIT                    0x4000
#define GL_DEPTH_BUFFER_BIT                    0x0100

#define GL_LINES                               1
#define GL_LINE_LOOP                           2
#define GL_TRIANGLES                           4
#define GL_TRIANGLE_STRIP                      5
#define GL_TRIANGLE_FAN                        6
#define GL_QUADS                               7
#define GL_QUAD_STRIP                          8
#define GL_POLYGON                             9

#define GL_NEVER                               0x0200
#define GL_LESS                                0x0201
#define GL_EQUAL                               0x0202
#define GL_LEQUAL                              0x0203
#define GL_GREATER                             0x0204
#define GL_NOTEQUAL                            0x0205
#define GL_GEQUAL                              0x0206
#define GL_ALWAYS                              0x0207

#define GL_ZERO                                0
#define GL_ONE                                 1
#define GL_SRC_COLOR                           0x0300
#define GL_ONE_MINUS_SRC_COLOR                 0x0301
#define GL_SRC_ALPHA                           0x0302
#define GL_ONE_MINUS_SRC_ALPHA                 0x0303
#define GL_DST_COLOR                           0x0306

#define GL_FRONT                               0x0404

#define GL_CULL_FACE                           0x0B44
#define GL_FOG                                 0x0B60
#define GL_DEPTH_TEST                          0x0B71
#define GL_ALPHA_TEST                          0x0BC0
#define GL_BLEND                               0x0BE2
#define GL_SCISSOR_TEST                        0x0C11
#define GL_TEXTURE_2D                          0x0DE1
#define GL_POLYGON_OFFSET_FILL                 0x8037

#define GL_FOG_MODE                            0x0B65
#define GL_FOG_START                           0x0B63
#define GL_FOG_END                             0x0B64
#define GL_FOG_COLOR                           0x0B66

#define GL_MODELVIEW_MATRIX                    0x0BA6
#define GL_PROJECTION_MATRIX                   0x0BA7
#define GL_MODELVIEW                           0x1700
#define GL_PROJECTION                          0x1701

#define GL_PERSPECTIVE_CORRECTION_HINT         0x0C50
#define GL_CLIP_VOLUME_CLIPPING_HINT_EXT       0x80F0
#define GL_FASTEST                             0x1101
#define GL_NICEST                              0x1102

#define GL_BYTE                                0x1400
#define GL_UNSIGNED_BYTE                       0x1401
#define GL_FLOAT                               0x1406

#define GL_COLOR_INDEX                         0x1900
#define GL_ALPHA                               0x1906
#define GL_RGB                                 0x1907
#define GL_RGBA                                0x1908
#define GL_LUMINANCE                           0x1909
#define GL_INTENSITY                           0x8049
#define GL_RGBA4                               0x8056

#define GL_FLAT                                0x1D00
#define GL_SMOOTH                              0x1D01
#define GL_MODULATE                            0x2100
#define GL_REPLACE                             0x1E01
#define GL_TEXTURE_ENV                         0x2300
#define GL_TEXTURE_ENV_MODE                    0x2200

#define GL_VENDOR                              0x1F00
#define GL_RENDERER                            0x1F01
#define GL_VERSION                             0x1F02
#define GL_EXTENSIONS                          0x1F03

#define GL_NEAREST                             0x2600
#define GL_LINEAR                              0x2601
#define GL_NEAREST_MIPMAP_NEAREST              0x2702
#define GL_LINEAR_MIPMAP_NEAREST               0x2704
#define GL_NEAREST_MIPMAP_LINEAR               0x2703
#define GL_LINEAR_MIPMAP_LINEAR                0x2705

#define GL_TEXTURE_MAG_FILTER                  0x2800
#define GL_TEXTURE_MIN_FILTER                  0x2801
#define GL_TEXTURE_WRAP_S                      0x2802
#define GL_TEXTURE_WRAP_T                      0x2803
#define GL_CLAMP                               0x2900
#define GL_REPEAT                              0x2901

#define GL_VERTEX_ARRAY                        0x8074
#define GL_COLOR_ARRAY                         0x8076
#define GL_TEXTURE_COORD_ARRAY                 0x8078

#define GL_PS2_RGBA                            0x8801
#define GL_PS2_SEPARATE_RGB                    0x2804

void glEnable( GLenum cap );
void glDisable( GLenum cap );
void glHint( GLenum target, GLenum mode );
const GLubyte* glGetString( GLenum name );
void glGetFloatv( GLenum pname, GLfloat* params );

void glMatrixMode( GLenum mode );
void glPushMatrix( void );
void glPopMatrix( void );
void glLoadIdentity( void );
void glTranslatef( GLfloat x, GLfloat y, GLfloat z );
void glRotatef( GLfloat angle, GLfloat x, GLfloat y, GLfloat z );
void glFrustum( GLfloat left, GLfloat right, GLfloat bottom, GLfloat top, GLfloat zNear, GLfloat zFar );
void glOrtho( GLfloat left, GLfloat right, GLfloat bottom, GLfloat top, GLfloat zNear, GLfloat zFar );
void glViewport( GLint x, GLint y, GLsizei width, GLsizei height );
void glDepthRange( GLclampf zNear, GLclampf zFar );
void glPolygonOffset( GLfloat factor, GLfloat units );

void glDepthMask( GLboolean flag );
void glDepthFunc( GLenum func );
void glAlphaFunc( GLenum func, GLclampf ref );
void glBlendFunc( GLenum sfactor, GLenum dfactor );
void glShadeModel( GLenum mode );
void glFogf( GLenum pname, GLfloat param );
void glFogColor3ub( GLubyte red, GLubyte green, GLubyte blue );
void glClearColor( GLclampf red, GLclampf green, GLclampf blue, GLclampf alpha );
void glClear( GLbitfield mask );

void glEnableClientState( GLenum array );
void glDisableClientState( GLenum array );
void glVertexPointer( GLint size, GLenum type, GLsizei stride, const GLvoid* pointer );
void glColorPointer( GLint size, GLenum type, GLsizei stride, const GLvoid* pointer );
void glTexCoordPointer( GLint size, GLenum type, GLsizei stride, const GLvoid* pointer );

void glBegin( GLenum mode );
void glEnd( void );
void glTexCoord2f( GLfloat s, GLfloat t );
void glColor3f( GLfloat red, GLfloat green, GLfloat blue );
void glColor4f( GLfloat red, GLfloat green, GLfloat blue, GLfloat alpha );
void glColor4ub( GLubyte red, GLubyte green, GLubyte blue, GLubyte alpha );
void glColor4ubv( const GLubyte* v );
void glVertex2f( GLfloat x, GLfloat y );
void glVertex3f( GLfloat x, GLfloat y, GLfloat z );
void glVertex3fv( const GLfloat* v );

void glGenTextures( GLsizei n, GLuint* textures );
void glDeleteTextures( GLsizei n, const GLuint* textures );
void glBindTexture( GLenum target, GLuint texture );
void glColorTable( GLenum target, GLenum internalFormat, GLsizei width, GLenum format, GLenum type, const GLvoid* table );
void glTexImage2D( GLenum target, GLint level, GLint internalFormat, GLsizei width, GLsizei height, GLint border,
	GLenum format, GLenum type, const GLvoid* pixels );
void glTexSubImage2D( GLenum target, GLint level, GLint xoffset, GLint yoffset, GLsizei width, GLsizei height,
	GLenum format, GLenum type, const GLvoid* pixels );
void glTexEnvf( GLenum target, GLenum pname, GLfloat param );
void glTexParameterf( GLenum target, GLenum pname, GLfloat param );

#ifdef __cplusplus
}
#endif

#endif

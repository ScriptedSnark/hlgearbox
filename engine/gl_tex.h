// gl_tex.h
#ifndef GL_TEX_H
#define GL_TEX_H

#define GLT_STUDIO		3
#define GLT_WORLD		4
#define GLT_SPRITE		5

#ifdef __cplusplus
extern "C" {
#endif

void GL_Bind( int texnum );

int GL_LoadTexture( char* identifier, int textureType, int width, int height, unsigned char* data, unsigned char* pPal, int mipmap );
void GL_UploadTexture( int texnum, int width, int height, const unsigned char* data, const unsigned char* pPal, const unsigned char* mipdata, int mipmap );
void GL_UnloadTexture( const char* identifier );
void GL_FreeTexture( int texnum );
void GL_UnloadTextures( void );

#ifdef __cplusplus
}
#endif

#endif // GL_TEX_H

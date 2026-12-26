#ifndef GBX_TEXTURE_H
#define GBX_TEXTURE_H

#include <stdint.h>

#define MAX_PS2_TEXTURES 1273
#define INTENSITY_TEXTURE (MAX_PS2_TEXTURES - 1)
#define MAX_TEXTURE_MIPMAPS 6

enum
{
	TEXTURE_PSMCT32 = 0,
	TEXTURE_PSMT8 = 19
};

typedef struct
{
	int inuse;
	int separateRGB;
	unsigned int name;
	int format;
	int width, height;
	int logWidth, logHeight;
	int bufferWidth;
	int size;
	int minFilter, magFilter;
	int mipmaps;
	int lodScale, lodBias;
	int mipWidth[MAX_TEXTURE_MIPMAPS];
	int mipHeight[MAX_TEXTURE_MIPMAPS];
	int mipBufferWidth[MAX_TEXTURE_MIPMAPS];
	int vram;
	int clut;
	int rgbVRAM[3];
	int mipVRAM[MAX_TEXTURE_MIPMAPS];
	unsigned char* pixels;
	unsigned char* palette;
	unsigned char* rgb[3];
	unsigned char* mipPixels[MAX_TEXTURE_MIPMAPS];
} ps2texture_t;

extern ps2texture_t* g_pCurrentTexture;
extern ps2texture_t* g_pTextures;
extern int g_fTexturePAL;
extern int g_iGsContext;

extern short g_iGsFrameBase, g_iGsFrameFormat, g_iGsFrameWidth;
extern short g_iGsDepthBase, g_iGsDepthFormat;
extern int g_iGsAlphaTest, g_iGsAlphaFunc, g_iGsAlphaRef;
extern int g_iGsDepthMask, g_iGsDepthFunc;
extern int g_iGsBlendA, g_iGsBlendB, g_iGsBlendC, g_iGsBlendD, g_iGsBlendFix;
extern unsigned int g_iGsFogColor, g_iGsFrameMask;
extern int g_iGsWrapS, g_iGsWrapT;
extern int g_iTextureEnv;

void Texture_Init( void );
void Texture_InitIntensityPalette( void );
uint64_t* Texture_EmitState( ps2texture_t* texture, uint64_t* packet );
uint64_t* Texture_EmitChannel( ps2texture_t* texture, uint64_t* packet, int channel );
void Texture_UploadRGB( ps2texture_t* texture );
void Texture_UploadImage( ps2texture_t* texture );
void Texture_UploadCurrent( void );
uint64_t* Texture_PrepareDraw( uint64_t* packet );
void Texture_Shutdown( void );
void Texture_Bind( unsigned int target, unsigned int name );
void Texture_ColorTable( unsigned int target, unsigned int internalFormat, int width,
	unsigned int format, unsigned int type, unsigned char* palette );
void Texture_Image2D( unsigned int target, int level, int internalFormat, int width, int height,
	int border, unsigned int format, unsigned int type, unsigned char* pixels );
void Texture_SubImage2D( unsigned int target, int level, int x, int y, int width, int height,
	unsigned int format, unsigned int type, unsigned char* pixels );
void Texture_Parameterf( unsigned int target, unsigned int parameter, float value );
void Texture_Envf( unsigned int target, unsigned int parameter, float value );
void Texture_GenTextures( int count, unsigned int* names );
void Texture_DeleteTextures( int count, const unsigned int* names );
void Texture_ClearVRAM( void );
void Texture_Unload( ps2texture_t* texture );

int Texture_PowerOfTwo( int value );
int Texture_Log2( int value );
void Texture_AllocBlocks( ps2texture_t* texture, int* address, int width, int height, int format );
int Texture_AllocPages( int count );
int Texture_AllocImagePages( int width, int height, int format );
uint64_t* Texture_BuildUpload( uint64_t* packet, int address, int bufferWidth, int format,
	int width, int height, const unsigned char* pixels );

void Texture_Size( ps2texture_t* texture, int width, int height );
void Texture_SetIndexed( ps2texture_t* texture, unsigned char* pixels );
void Texture_SetRGBA( ps2texture_t* texture, unsigned char* pixels );
void Texture_SetPS2RGBA( ps2texture_t* texture, unsigned char* pixels );
void Texture_SetMipmap( ps2texture_t* texture, int level, int width, int height, unsigned char* pixels );
void Texture_UpdateImage( ps2texture_t* texture, unsigned char* pixels );
void Texture_SetPalette( ps2texture_t* texture, unsigned char* palette );
void Texture_ConvertRGB( ps2texture_t* texture );
void Texture_SplitRGB( const unsigned char* src, unsigned char* red,
	unsigned char* green, unsigned char* blue, int count );

#endif

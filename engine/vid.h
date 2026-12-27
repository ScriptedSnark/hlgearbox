// vid.h -- video driver defs
#ifndef VID_H
#define VID_H

typedef struct viddef_s
{
	unsigned char* buffer;			// invisible buffer
	unsigned char* colormap;		// 256 * VID_GRADES size
	unsigned short* colormap16;		// 256 * VID_GRADES size
	int fullbright;					// index of first fullbright color
	int bits;
	int is15bit;
	unsigned int rowbytes;			// may be > width if displayed in a window
	unsigned int width;
	unsigned int height;
	float aspect;					// width / height -- < 0 is taller than wide
	int numpages;
	int recalc_refdef;				// if true, recalc vid-based stuff
	unsigned char* conbuffer;
	int conrowbytes;
	unsigned int conwidth;
	unsigned int conheight;
	unsigned int maxwarpwidth;
	unsigned int maxwarpheight;
	unsigned char* direct;			// direct drawing to framebuffer, if not
	int vidtype;
} viddef_t;

#ifdef __cplusplus
extern "C" {
#endif

extern viddef_t vid;				// global video state

extern const char* gl_vendor;
extern const char* gl_renderer;
extern const char* gl_version;
extern const char* gl_extensions;

typedef struct wndrect_s
{
	int left;
	int top;
	int right;
	int bottom;
} wndrect_t;

void VID_UpdateWindowVars( wndrect_t* prc, int x, int y );
void VID_UpdateVID( viddef_t* pvid );

int VID_Init( const unsigned short* palette );
int GL_InitVideo( int pal );
void GL_Init( void );
void GL_SetDisplayMode( int pal );
int GL_BeginRendering( int* x, int* y, int* width, int* height );
void GL_EndRendering( void );
void VID_TakeSnapshot( const char* pFilename );
void VID_TakeSnapshotRect( const char* pFilename, int x, int y, int w, int h );
void VID_WriteBuffer( const char* pFilename );

#ifdef __cplusplus
}
#endif

#endif // VID_H

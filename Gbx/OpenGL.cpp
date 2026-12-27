#include "OpenGL.h"
#include "GsVideo.h"
#include "Texture.h"
#include "cvar.h"
#include <kernel.h>
#include <math.h>
#include <string.h>
#include <timer.h>

#define CPU_CLOCK		294912000.0f
#define FPS_FRAMES		6

#define VIF1_FBRST	(*(volatile unsigned int*)0x10003c10)
#define VIF1_ERR	(*(volatile unsigned int*)0x10003c20)
#define VIF1_FIFO	(*(volatile glquad_t*)0x10005000)
#define GIF_CTRL	(*(volatile unsigned int*)0x10003000)

#define VIF1_DMA_CHCR (*(volatile unsigned int*)0x10009000)
#define VIF1_DMA_MADR (*(volatile unsigned int*)0x10009010)
#define VIF1_DMA_QWC (*(volatile unsigned int*)0x10009020)
#define VIF1_DMA_TADR (*(volatile unsigned int*)0x10009030)
#define GIF_DMA_CHCR (*(volatile unsigned int*)0x1000a000)
#define GIF_DMA_MADR (*(volatile unsigned int*)0x1000a010)
#define GIF_DMA_QWC (*(volatile unsigned int*)0x1000a020)
#define GIF_DMA_TADR (*(volatile unsigned int*)0x1000a030)
#define DMA_CTRL (*(volatile unsigned int*)0x1000e000)
#define DMA_STAT (*(volatile unsigned int*)0x1000e010)
#define DMA_PCR (*(volatile unsigned int*)0x1000e020)

#define SCRATCHPAD		0x70000000
#define DMA_SCRATCHPAD	0x80000000

// DMA
#define DMA_CNT( count )			(0x8000000010000000ULL | (count))
#define DMA_END( count )			(0x8000000070000000ULL | (count))
#define DMA_REF( address, count )	((uint64_t)(uintptr_t)(address) << 32 | 0x30000000 | (count))

// VIF
#define VIF_CODES( first, second )	((uint64_t)(unsigned int)(second) << 32 | (unsigned int)(first))
#define VIF_NOP					0
#define VIF_STCYCL( write, cycle )	(0x01000000 | (write) << 8 | (cycle))
#define VIF_FLUSH				0x11000000
#define VIF_MSCAL( address )	(0x14000000 | (address))
#define VIF_MSCNT				0x17000000
#define VIF_STMASK				0x20000000
#define VIF_STROW				0x30000000
#define VIF_STCOL				0x31000000
#define VIF_UNPACK( format, count, address )	((format) << 24 | (count) << 16 | (address))

#define UNPACK_S32				0x60
#define UNPACK_V2_32			0x64
#define UNPACK_V4_32			0x6c
#define UNPACK_V2_32_MASKED		0x74
#define UNPACK_V3_32_MASKED		0x78
#define UNPACK_V4_32_MASKED		0x7c
#define UNPACK_TOP				0x8000

#define MASK_TEXCOORD_WHITE		0xffff5550
#define MASK_TEXCOORD_LIGHTMAP	0xffffaa50
#define MASK_POSITION_FAN		0xffff5540
#define MASK_POSITION_LIGHTMAP	0xffffff40

// see vu1/draw.vsm
#define VU_LIGHTMAP_STATE		0x54
#define VU_LIGHTMAP_TAG			0x59
#define VU_TAG					0xde
#define VU_FOG					0xdf
#define VU_MATRICES				0xf1
#define VU_CLIP_TAG				0x1bd
#define VU_EMPTY_TAG			0x1fe
#define VU_KIND					0x1ff

#define KIND_LIGHTMAP			8
#define KIND_BATCH				32
#define KIND_BATCH_CULLED		48

#define GIF_REGS				0x412
#define GIF_EOP					0x8000

#define GS_REG_PRIM				0x00
#define GS_REG_RGBAQ			0x01
#define GS_REG_XYZ2				0x05
#define GS_REG_TEST_1			0x47
#define GS_PRIM_SPRITE			6

#define INTC_VBLANK_START		2
#define MATRIX_STACK_DEPTH		4
#define VERTEX_BUFFER_SIZE		80

typedef float matrix_t[16];

typedef struct
{
	float	colors[VERTEX_BUFFER_SIZE][4];
	float	texcoords[VERTEX_BUFFER_SIZE][4];
	float	positions[VERTEX_BUFFER_SIZE][4];
} vertexbuffer_t;

extern "C" void VU1_Draw( void );
extern "C" void VU1_DrawWorld( void );
extern "C" void VU1_DrawBatch( void );
extern "C" void VU1_DrawFog( void );
extern "C" void VU1_DrawCulled( void );

extern "C" cvar_t gl_vsync, gl_noflip, gl_simplelod;

int		g_iClearBuffer;
int		g_iProgram;

const char* gl_vendorname = "Gearbox Software";
const char* gl_renderername = "Sony PlayStation2(R)";
const char* gl_versionname = "1.2";
const char* gl_extensionnames = "GL_EXT_paletted_texture ";

float	gl_color[4] __attribute__((aligned(16)));
float	gl_texcoord[4] __attribute__((aligned(16)));

short	g_iGsFrameBase, g_iGsFrameFormat, g_iGsFrameWidth;
short	g_iGsDepthBase, g_iGsDepthFormat;

int		g_iShadeModel;
int		g_fBlend;
int		g_iGsAlphaTest, g_iGsAlphaFunc, g_iGsAlphaRef;
int		g_iDepthMask, g_iDepthFunc, g_fDepthTest;
int		g_iGsDepthMask, g_iGsDepthFunc;
int		g_iGsBlendA, g_iGsBlendB, g_iGsBlendC, g_iGsBlendD, g_iGsBlendFix;
int		g_fPolygonOffset;
int		g_fFog;
unsigned int g_iGsFogColor;
int		g_iGsWrapS, g_iGsWrapT;
unsigned int g_iGsFrameMask;
float	g_flFogStart, g_flFogEnd;
int		g_fTexture;
int		g_iTextureEnv;
int		g_iGsContext;
int		g_iMatrixMode;
float	gl_texturescale;

vertexbuffer_t g_VertexBuffers[2] __attribute__((aligned(64)));
float*	g_pNextColor;
float*	g_pNextTexCoord;
float*	g_pNextPosition;

int		gl_clientarrays;
const void* gl_vertexpointer;
const void* gl_colorpointer;
const void* gl_texcoordpointer;
int		gl_numverts;
int		g_fCullFace;
int		gl_primitive;
int		g_iVertexBuffer;

int		g_fMatrixChanged;
matrix_t g_ViewportMatrix __attribute__((aligned(64)));
matrix_t g_OffsetMatrix __attribute__((aligned(64)));
float*	g_pProjection;
float*	g_pModelview;
matrix_t g_ProjectionStack[MATRIX_STACK_DEPTH] __attribute__((aligned(64)));
matrix_t g_ModelviewStack[MATRIX_STACK_DEPTH] __attribute__((aligned(64)));

short	g_ClearColor[4];
int		g_iFrameCount;
int		g_fTexturePAL;
int		g_iDisplayBuffer;
int		g_iFrameSema;
int		g_iVBlankHandler;
int		g_fWaitForFlip;
int		g_fFlipPending;
int		g_fNoFlip;
int		g_iPacketBuffer;
int		g_fNewBatch = 1;
int		g_iBatchSize;
int		g_iClipHint;
int		g_fInFrame;
int		g_iBatchVertex;
int		g_iBatchTag;

uint64_t* g_pBatch;
uint64_t* g_pBatchStart;
const void* g_pDrawColors;
const void* g_pDrawTexCoords;
const void* g_pDrawPositions;

void GL_InitDisplay( void );
void GL_ResetFrame( void );
void GL_WaitForFlip( void );
void GL_StopDrawing( void );
void GL_Flip( void );
void GL_InitVUMemory( void );
int GL_VBlank( int cause );
uint64_t* GL_ClearBuffer( void );
void GL_Printf( int x, int y, const char* fmt, ... );
uint64_t* GL_PacketBuffer( void );
uint64_t* GL_BuildMatrices( uint64_t* packet );
void GL_BuildDraw( uint64_t* packet, int format );
uint64_t* GL_BuildBatch( uint64_t* packet, int format );
void GL_BuildBatchEnd( uint64_t* packet );

/*
===============
Matrix_Identity
===============
*/
static inline void Matrix_Identity( float* m )
{
	__asm__ __volatile__(
		"vsub.xyzw	$vf4, $vf0, $vf0\n"
		"vadd.w		$vf4, $vf4, $vf0\n"
		"vmr32.xyzw	$vf5, $vf4\n"
		"vmr32.xyzw	$vf6, $vf5\n"
		"vmr32.xyzw	$vf7, $vf6\n"
		"sqc2		$vf4, 48(%0)\n"
		"sqc2		$vf5, 32(%0)\n"
		"sqc2		$vf6, 16(%0)\n"
		"sqc2		$vf7, 0(%0)\n"
		: : "r" (m) : "memory");
}

/*
===============
Matrix_Multiply
===============
*/
static inline void Matrix_Multiply( float* m, const float* b )
{
	__asm__ __volatile__(
		"lqc2			$vf4, 0(%0)\n"
		"lqc2			$vf5, 16(%0)\n"
		"lqc2			$vf6, 32(%0)\n"
		"lqc2			$vf7, 48(%0)\n"
		"lqc2			$vf8, 0(%1)\n"
		"lqc2			$vf9, 16(%1)\n"
		"lqc2			$vf10, 32(%1)\n"
		"lqc2			$vf11, 48(%1)\n"
		"vmulax.xyzw	$ACC, $vf4, $vf8x\n"
		"vmadday.xyzw	$ACC, $vf5, $vf8y\n"
		"vmaddaz.xyzw	$ACC, $vf6, $vf8z\n"
		"vmaddw.xyzw	$vf12, $vf7, $vf8w\n"
		"vmulax.xyzw	$ACC, $vf4, $vf9x\n"
		"vmadday.xyzw	$ACC, $vf5, $vf9y\n"
		"vmaddaz.xyzw	$ACC, $vf6, $vf9z\n"
		"vmaddw.xyzw	$vf13, $vf7, $vf9w\n"
		"vmulax.xyzw	$ACC, $vf4, $vf10x\n"
		"vmadday.xyzw	$ACC, $vf5, $vf10y\n"
		"vmaddaz.xyzw	$ACC, $vf6, $vf10z\n"
		"vmaddw.xyzw	$vf14, $vf7, $vf10w\n"
		"vmulax.xyzw	$ACC, $vf4, $vf11x\n"
		"vmadday.xyzw	$ACC, $vf5, $vf11y\n"
		"vmaddaz.xyzw	$ACC, $vf6, $vf11z\n"
		"vmaddw.xyzw	$vf15, $vf7, $vf11w\n"
		"sqc2			$vf12, 0(%0)\n"
		"sqc2			$vf13, 16(%0)\n"
		"sqc2			$vf14, 32(%0)\n"
		"sqc2			$vf15, 48(%0)\n"
		: : "r" (m), "r" (b) : "memory");
}

/*
===============
VectorNormalizeFast
===============
*/
static inline void VectorNormalizeFast( float* v )
{
	__asm__ __volatile__(
		"lqc2		$vf4, 0(%0)\n"
		"vmul.xyz	$vf5, $vf4, $vf4\n"
		"vaddy.x	$vf5, $vf5, $vf5y\n"
		"vaddz.x	$vf5, $vf5, $vf5z\n"
		"vsqrt		$Q, $vf5x\n"
		"vwaitq\n"
		"vaddq.x	$vf5, $vf0, $Q\n"
		"vdiv		$Q, $vf0w, $vf5x\n"
		"vsub.xyzw	$vf6, $vf0, $vf0\n"
		"vwaitq\n"
		"vmulq.xyz	$vf6, $vf4, $Q\n"
		"sqc2		$vf6, 0(%0)\n"
		: : "r" (v) : "memory");
}

/*
===============
CopyQuad
===============
*/
static inline void CopyQuad( void* out, const void* in )
{
	*(glquad_t*)out = *(const glquad_t*)in;
}

/*
===============
CopyMatrix
===============
*/
static inline void CopyMatrix( void* out, const float* in )
{
	glquad_t* quad = (glquad_t*)out;
	const glquad_t* m = (const glquad_t*)in;

	quad[0] = m[0];
	quad[1] = m[1];
	quad[2] = m[2];
	quad[3] = m[3];
}

/*
===============
GL_EnableDmaWait
===============
*/
void GL_EnableDmaWait( void )
{
	DMA_PCR |= 6;
}

/*
===============
GL_WaitForDma
===============
*/
void GL_WaitForDma( void )
{
	__asm__ __volatile__(
		".set	push\n"
		".set	noreorder\n"
		"sync.l\n"
		"sync.p\n"
		"1:\n"
		"nop\n"
		"nop\n"
		"nop\n"
		"nop\n"
		"bc0f	1b\n"
		"nop\n"
		".set	pop\n");
}

/*
===============
GL_SendPacket
===============
*/
static inline void GL_SendPacket( uintptr_t address )
{
	__asm__ __volatile__("sync.l" : : : "memory");

	DMA_STAT = 2;
	VIF1_DMA_QWC = 0;
	VIF1_DMA_MADR = 0;
	VIF1_DMA_TADR = address;
	VIF1_DMA_CHCR = 0x145;

	__asm__ __volatile__("sync.l" : : : "memory");
}

/*
===============
GL_InitDriver
===============
*/
void GL_InitDriver( void )
{
	int i;

	g_fMatrixChanged = 1;

	g_iShadeModel = 1;
	g_fBlend = 0;
	g_iGsAlphaTest = 0;
	g_iGsAlphaFunc = 1;
	g_iGsAlphaRef = 0;
	g_iDepthMask = 1;
	g_iDepthFunc = 2;
	g_fDepthTest = 1;
	g_iGsDepthMask = 0;
	g_iGsDepthFunc = 0;
	g_iGsBlendA = 0;
	g_iGsBlendB = 1;
	g_iGsBlendC = 0;
	g_iGsBlendD = 1;
	g_iGsBlendFix = 0;
	g_fPolygonOffset = 0;
	g_fFog = 0;
	g_iGsWrapS = 0;
	g_iGsWrapT = 0;
	g_iGsFrameMask = 0;
	g_fTexture = 0;
	g_iTextureEnv = 0;
	g_iGsContext = 0;
	g_iMatrixMode = GL_MODELVIEW;
	gl_texturescale = 0;
	g_fCullFace = 0;

	gl_clientarrays = 0;
	gl_vertexpointer = NULL;
	gl_colorpointer = NULL;
	gl_texcoordpointer = NULL;
	g_iVertexBuffer = 0;

	for (i = 0; i < MATRIX_STACK_DEPTH; i++)
	{
		Matrix_Identity(g_ProjectionStack[i]);
		Matrix_Identity(g_ModelviewStack[i]);
	}
	Matrix_Identity(g_OffsetMatrix);
	Matrix_Identity(g_ViewportMatrix);

	g_pProjection = g_ProjectionStack[0];
	g_pModelview = g_ModelviewStack[0];

	GL_EnableDmaWait();
	GL_InitDisplay();
	GL_ResetFrame();
}

/*
===============
GL_BeginFrame
===============
*/
void GL_BeginFrame( void )
{
	GL_WaitForFlip();
}

/*
===============
GL_EndFrame
===============
*/
void GL_EndFrame( void )
{
	static unsigned int	times[FPS_FRAMES];
	static uint64_t		total;
	static int			frame;
	static unsigned int	last;
	unsigned int		current, delta;

	g_iFrameCount++;

	current = cpu_ticks();

	if (last < current)
		delta = current - last;
	else
		delta = current - 1 - last;

	last = current;

	if (CPU_CLOCK / delta > 3.0f)
	{
		total -= times[frame];
		times[frame] = delta;
		total += delta;

		frame++;
		if (frame >= FPS_FRAMES)
			frame = 0;
	}

	GL_Printf(0, 0, "FPS %.0f", CPU_CLOCK / (float)(total / FPS_FRAMES));

	GL_StopDrawing();
	GL_Flip();
}

/*
===============
GL_UploadCurrentTexture
===============
*/
void GL_UploadCurrentTexture( void )
{
	Texture_UploadCurrent();
}

/*
===============
GL_SetProgram
===============
*/
void GL_SetProgram( int program )
{
	void (*code)( void ) = NULL;

	if (program == g_iProgram)
		return;

	g_fMatrixChanged = 1;
	g_iProgram = program;

	switch (program)
	{
	case VU1_DRAW:
		code = VU1_Draw;
		break;
	case VU1_DRAWWORLD:
		code = VU1_DrawWorld;
		break;
	case VU1_DRAWBATCH:
		code = VU1_DrawBatch;
		break;
	case VU1_DRAWFOG:
		code = VU1_DrawFog;
		break;
	case VU1_DRAWCULLED:
		code = VU1_DrawCulled;
		break;
	}

	GL_WaitForDma();
	GL_SendPacket((uintptr_t)code & 0x0fffffff);
}

/*
===============
glGetString
===============
*/
const GLubyte* glGetString( GLenum name )
{
	switch (name)
	{
	case GL_VENDOR:
		return (const GLubyte*)gl_vendorname;
	case GL_RENDERER:
		return (const GLubyte*)gl_renderername;
	case GL_VERSION:
		return (const GLubyte*)gl_versionname;
	case GL_EXTENSIONS:
		return (const GLubyte*)gl_extensionnames;
	default:
		return NULL;
	}
}

/*
===============
glGetFloatv
===============
*/
void glGetFloatv( GLenum pname, GLfloat* params )
{
	const float* m;
	int i;

	switch (pname)
	{
	case GL_MODELVIEW_MATRIX:
		m = g_pModelview;
		break;
	case GL_PROJECTION_MATRIX:
		m = g_pProjection;
		break;
	default:
		return;
	}

	for (i = 0; i < 16; i++)
		params[i] = m[i];

	if (pname == GL_PROJECTION_MATRIX)
		params[5] = -params[5];
}

/*
===============
glHint
===============
*/
void glHint( GLenum target, GLenum mode )
{
	if (target == GL_CLIP_VOLUME_CLIPPING_HINT_EXT)
		g_iClipHint = mode;
}

/*
===============
glMatrixMode
===============
*/
void glMatrixMode( GLenum mode )
{
	g_iMatrixMode = mode;
}

/*
===============
glPushMatrix
===============
*/
void glPushMatrix( void )
{
	if (g_iMatrixMode == GL_MODELVIEW)
	{
		CopyMatrix(g_pModelview + 16, g_pModelview);
		g_pModelview += 16;
	}
	else if (g_iMatrixMode == GL_PROJECTION)
	{
		CopyMatrix(g_pProjection + 16, g_pProjection);
		g_pProjection += 16;
	}

	g_fMatrixChanged = 1;
}

/*
===============
glPopMatrix
===============
*/
void glPopMatrix( void )
{
	if (g_iMatrixMode == GL_MODELVIEW)
		g_pModelview -= 16;
	else if (g_iMatrixMode == GL_PROJECTION)
		g_pProjection -= 16;

	g_fMatrixChanged = 1;
}

/*
===============
glTranslatef
===============
*/
void glTranslatef( GLfloat x, GLfloat y, GLfloat z )
{
	matrix_t m __attribute__((aligned(16)));

	Matrix_Identity(m);
	m[12] = x;
	m[13] = y;
	m[14] = z;

	Matrix_Multiply(g_pModelview, m);
	g_fMatrixChanged = 1;
}

/*
===============
glRotatef
===============
*/
void glRotatef( GLfloat angle, GLfloat x, GLfloat y, GLfloat z )
{
	matrix_t m __attribute__((aligned(16)));
	float axis[4] __attribute__((aligned(16)));
	float s, c;

	axis[0] = x;
	axis[1] = y;
	axis[2] = z;
	axis[3] = 0;
	VectorNormalizeFast(axis);

	angle *= 3.14159265f / 180;
	c = cosf(angle);
	s = sinf(angle);

	Matrix_Identity(m);
	m[0] = axis[0] * axis[0] * (1 - c) + c;
	m[1] = axis[0] * axis[1] * (1 - c) + axis[2] * s;
	m[2] = axis[0] * axis[2] * (1 - c) - axis[1] * s;
	m[4] = axis[0] * axis[1] * (1 - c) - axis[2] * s;
	m[5] = axis[1] * axis[1] * (1 - c) + c;
	m[6] = axis[1] * axis[2] * (1 - c) + axis[0] * s;
	m[8] = axis[0] * axis[2] * (1 - c) + axis[1] * s;
	m[9] = axis[1] * axis[2] * (1 - c) - axis[0] * s;
	m[10] = axis[2] * axis[2] * (1 - c) + c;

	Matrix_Multiply(g_pModelview, m);
	g_fMatrixChanged = 1;
}

/*
===============
glLoadIdentity
===============
*/
void glLoadIdentity( void )
{
	if (g_iMatrixMode == GL_MODELVIEW)
		Matrix_Identity(g_pModelview);
	else if (g_iMatrixMode == GL_PROJECTION)
		Matrix_Identity(g_pProjection);

	g_fMatrixChanged = 1;
}

/*
===============
glFrustum
===============
*/
void glFrustum( GLfloat left, GLfloat right, GLfloat bottom, GLfloat top, GLfloat zNear, GLfloat zFar )
{
	matrix_t m __attribute__((aligned(16)));

	Matrix_Identity(m);
	m[0] = 2 * zNear / (right - left);
	m[5] = -(2 * zNear / (top - bottom));
	m[10] = -(zFar + zNear) / (zFar - zNear);
	m[11] = -1;
	m[14] = -2 * zNear * zFar / (zFar - zNear);
	m[15] = 0;

	Matrix_Multiply(g_pProjection, m);
	g_fMatrixChanged = 1;
}

/*
===============
glOrtho
===============
*/
void glOrtho( GLfloat left, GLfloat right, GLfloat bottom, GLfloat top, GLfloat zNear, GLfloat zFar )
{
	matrix_t m __attribute__((aligned(16)));

	Matrix_Identity(m);
	m[0] = 2 / (right - left);
	m[5] = -(2 / (top - bottom));
	m[10] = -2 / (zFar - zNear);
	m[12] = -1;
	m[13] = -1;

	Matrix_Multiply(g_pProjection, m);
	g_fMatrixChanged = 1;
}

/*
===============
glViewport
===============
*/
void glViewport( GLint x, GLint y, GLsizei width, GLsizei height )
{
	g_ViewportMatrix[0] = width / 2;
	g_ViewportMatrix[5] = height / 2;
	g_ViewportMatrix[10] = -32767;
	g_ViewportMatrix[12] = 2048.0f - (g_iGsVideoWidth / 2 - (x + width / 2));
	g_ViewportMatrix[13] = 2048.0f - (g_iGsVideoHeight / 2 - (y + height / 2));
	g_ViewportMatrix[14] = 32768;
	g_ViewportMatrix[15] = 1;

	g_fMatrixChanged = 1;
}

/*
===============
glDepthRange
===============
*/
void glDepthRange( GLclampf zNear, GLclampf zFar )
{
	float front, back;

	back = (1 - zFar) * 65534 + 1;
	front = (1 - zNear) * 65534 + 1;

	g_ViewportMatrix[14] = (front + back) * 0.5f;
	g_ViewportMatrix[10] = (front - back) * -0.5f;

	g_fMatrixChanged = 1;
}

/*
===============
glPolygonOffset
===============
*/
void glPolygonOffset( GLfloat factor, GLfloat units )
{
	g_OffsetMatrix[14] = units;
	g_fMatrixChanged = 1;
}

/*
===============
glEnable
===============
*/
void glEnable( GLenum cap )
{
	switch (cap)
	{
	case GL_CULL_FACE:
		g_fCullFace = 1;
		break;
	case GL_FOG:
		g_fFog = 1;
		break;
	case GL_DEPTH_TEST:
		g_fDepthTest = 1;
		g_iGsDepthMask = g_iDepthMask;
		g_iGsDepthFunc = g_iDepthFunc;
		break;
	case GL_ALPHA_TEST:
		g_iGsAlphaTest = 1;
		break;
	case GL_BLEND:
		g_fBlend = 1;
		break;
	case GL_TEXTURE_2D:
		g_fTexture = 1;
		break;
	case GL_POLYGON_OFFSET_FILL:
		g_fPolygonOffset = 1;
		break;
	}
}

/*
===============
glDisable
===============
*/
void glDisable( GLenum cap )
{
	switch (cap)
	{
	case GL_CULL_FACE:
		g_fCullFace = 0;
		break;
	case GL_FOG:
		g_fFog = 0;
		break;
	case GL_DEPTH_TEST:
		g_fDepthTest = 0;
		g_iGsDepthMask = 1;
		g_iGsDepthFunc = 1;
		break;
	case GL_ALPHA_TEST:
		g_iGsAlphaTest = 0;
		break;
	case GL_BLEND:
		g_fBlend = 0;
		break;
	case GL_TEXTURE_2D:
		g_fTexture = 0;
		break;
	case GL_POLYGON_OFFSET_FILL:
		g_fPolygonOffset = 0;
		glPolygonOffset(0, 0);
		break;
	}
}

/*
===============
glDepthMask
===============
*/
void glDepthMask( GLboolean flag )
{
	g_iDepthMask = flag == 0;
	if (g_fDepthTest)
		g_iGsDepthMask = g_iDepthMask;
}

/*
===============
glDepthFunc
===============
*/
void glDepthFunc( GLenum func )
{
	switch (func)
	{
	case GL_NEVER:
		g_iDepthFunc = 0;
		break;
	case GL_GREATER:
		g_iDepthFunc = 3;
		break;
	case GL_ALWAYS:
		g_iDepthFunc = 1;
		break;
	default:
		g_iDepthFunc = 2;
		break;
	}

	if (g_fDepthTest)
		g_iGsDepthFunc = g_iDepthFunc;
}

/*
===============
glAlphaFunc
===============
*/
void glAlphaFunc( GLenum func, GLclampf ref )
{
	g_iGsAlphaRef = (int)(ref * 128);

	switch (func)
	{
	case GL_NEVER:
		g_iGsAlphaFunc = 0;
		break;
	case GL_LESS:
		g_iGsAlphaFunc = 2;
		break;
	case GL_EQUAL:
		g_iGsAlphaFunc = 4;
		break;
	case GL_LEQUAL:
		g_iGsAlphaFunc = 3;
		break;
	case GL_GREATER:
		g_iGsAlphaFunc = 6;
		break;
	case GL_NOTEQUAL:
		g_iGsAlphaFunc = 7;
		break;
	case GL_GEQUAL:
		g_iGsAlphaFunc = 5;
		break;
	case GL_ALWAYS:
		g_iGsAlphaFunc = 1;
		break;
	}
}

/*
===============
GL_BlendEquation

(a - b) * c + d
===============
*/
static void GL_BlendEquation( int a, int b, int c, int d, int fix )
{
	g_iGsBlendA = a;
	g_iGsBlendB = b;
	g_iGsBlendC = c;
	g_iGsBlendD = d;
	g_iGsBlendFix = fix;
}

/*
===============
glBlendFunc
===============
*/
void glBlendFunc( GLenum sfactor, GLenum dfactor )
{
	if (sfactor == GL_SRC_ALPHA && dfactor == GL_ONE)
		GL_BlendEquation(0, 2, 0, 1, 0);
	else if (sfactor == GL_ONE && dfactor == GL_ONE)
		GL_BlendEquation(0, 2, 2, 1, 128);
	else if (sfactor == GL_SRC_ALPHA && dfactor == GL_ONE_MINUS_SRC_ALPHA)
		GL_BlendEquation(0, 1, 0, 1, 0);
	else if (sfactor == GL_DST_COLOR && dfactor == GL_SRC_COLOR)
		GL_BlendEquation(1, 2, 0, 2, 0);
	else if (sfactor == GL_ZERO && dfactor == GL_SRC_COLOR)
		GL_BlendEquation(0, 2, 2, 1, 128);
}

/*
===============
glShadeModel
===============
*/
void glShadeModel( GLenum mode )
{
	if (mode == GL_FLAT)
		g_iShadeModel = 0;
	else if (mode == GL_SMOOTH)
		g_iShadeModel = 1;
}

/*
===============
glEnableClientState
===============
*/
void glEnableClientState( GLenum array )
{
	switch (array)
	{
	case GL_VERTEX_ARRAY:
	case GL_COLOR_ARRAY:
	case GL_TEXTURE_COORD_ARRAY:
		gl_clientarrays = 1;
		break;
	}
}

/*
===============
glDisableClientState
===============
*/
void glDisableClientState( GLenum array )
{
	switch (array)
	{
	case GL_VERTEX_ARRAY:
	case GL_COLOR_ARRAY:
	case GL_TEXTURE_COORD_ARRAY:
		gl_clientarrays = 0;
		break;
	}
}

/*
===============
glVertexPointer
===============
*/
void glVertexPointer( GLint size, GLenum type, GLsizei stride, const GLvoid* pointer )
{
	gl_vertexpointer = pointer;
}

/*
===============
glColorPointer
===============
*/
void glColorPointer( GLint size, GLenum type, GLsizei stride, const GLvoid* pointer )
{
	gl_colorpointer = pointer;
}

/*
===============
glTexCoordPointer
===============
*/
void glTexCoordPointer( GLint size, GLenum type, GLsizei stride, const GLvoid* pointer )
{
	gl_texcoordpointer = pointer;
}

/*
===============
glBegin
===============
*/
void glBegin( GLenum mode )
{
	Texture_UploadCurrent();

	gl_numverts = 0;

	switch (mode)
	{
	case GL_TRIANGLE_STRIP:
		gl_primitive = GS_PRIM_TRIANGLE_STRIP;
		break;
	case GL_TRIANGLE_FAN:
	case GL_QUADS:
	case GL_POLYGON:
		gl_primitive = GS_PRIM_TRIANGLE_FAN;
		break;
	}

	g_pNextColor = (float*)GL_UNCACHED(g_VertexBuffers[g_iVertexBuffer].colors);
	g_pNextTexCoord = (float*)GL_UNCACHED(g_VertexBuffers[g_iVertexBuffer].texcoords);
	g_pNextPosition = (float*)GL_UNCACHED(g_VertexBuffers[g_iVertexBuffer].positions);
}

/*
===============
glTexCoord2f
===============
*/
void glTexCoord2f( GLfloat s, GLfloat t )
{
	gl_texcoord[0] = s;
	gl_texcoord[1] = t;
	gl_texcoord[2] = 1;
	gl_texcoord[3] = 0;
}

/*
===============
glColor4ub
===============
*/
void glColor4ub( GLubyte red, GLubyte green, GLubyte blue, GLubyte alpha )
{
	gl_color[0] = red * (1.0f / 255);
	gl_color[1] = green * (1.0f / 255);
	gl_color[2] = blue * (1.0f / 255);
	gl_color[3] = alpha * (1.0f / 255);
}

/*
===============
glColor4ubv
===============
*/
void glColor4ubv( const GLubyte* v )
{
	gl_color[0] = v[0] * (1.0f / 255);
	gl_color[1] = v[1] * (1.0f / 255);
	gl_color[2] = v[2] * (1.0f / 255);
	gl_color[3] = v[3] * (1.0f / 255);
}

/*
===============
glColor3f
===============
*/
void glColor3f( GLfloat red, GLfloat green, GLfloat blue )
{
	gl_color[0] = red;
	gl_color[1] = green;
	gl_color[2] = blue;
	gl_color[3] = 1;
}

/*
===============
glColor4f
===============
*/
void glColor4f( GLfloat red, GLfloat green, GLfloat blue, GLfloat alpha )
{
	gl_color[0] = red;
	gl_color[1] = green;
	gl_color[2] = blue;
	gl_color[3] = alpha;
}

/*
===============
glVertex3f
===============
*/
void glVertex3f( GLfloat x, GLfloat y, GLfloat z )
{
	CopyQuad(g_pNextColor, gl_color);
	CopyQuad(g_pNextTexCoord, gl_texcoord);
	g_pNextPosition[0] = x;
	g_pNextPosition[1] = y;
	g_pNextPosition[2] = z;
	g_pNextPosition[3] = 1;

	g_pNextColor += 4;
	g_pNextTexCoord += 4;
	g_pNextPosition += 4;
	gl_numverts++;
}

/*
===============
glVertex3fv
===============
*/
void glVertex3fv( const GLfloat* v )
{
	CopyQuad(g_pNextColor, gl_color);
	CopyQuad(g_pNextTexCoord, gl_texcoord);
	g_pNextPosition[0] = v[0];
	g_pNextPosition[1] = v[1];
	g_pNextPosition[2] = v[2];
	g_pNextPosition[3] = 1;

	g_pNextColor += 4;
	g_pNextTexCoord += 4;
	g_pNextPosition += 4;
	gl_numverts++;
}

/*
===============
glVertex2f
===============
*/
void glVertex2f( GLfloat x, GLfloat y )
{
	CopyQuad(g_pNextColor, gl_color);
	CopyQuad(g_pNextTexCoord, gl_texcoord);
	g_pNextPosition[0] = x;
	g_pNextPosition[1] = y;
	g_pNextPosition[2] = 0;
	g_pNextPosition[3] = 1;

	g_pNextColor += 4;
	g_pNextTexCoord += 4;
	g_pNextPosition += 4;
	gl_numverts++;
}

/*
===============
glFogf
===============
*/
void glFogf( GLenum pname, GLfloat param )
{
	if (pname == GL_FOG_END)
		g_flFogEnd = param;
	else if (pname == GL_FOG_START)
		g_flFogStart = param;
}

/*
===============
glFogColor3ub
===============
*/
void glFogColor3ub( GLubyte red, GLubyte green, GLubyte blue )
{
	g_iGsFogColor = red | green << 8 | blue << 16;
}

/*
===============
glEnd
===============
*/
void glEnd( void )
{
	if (gl_numverts >= 3)
		GL_DrawArrays(GL_ARRAYS_FLOAT4);
}

/*
===============
glBindTexture
===============
*/
void glBindTexture( GLenum target, GLuint texture )
{
	Texture_Bind(target, texture);
}

/*
===============
glColorTable
===============
*/
void glColorTable( GLenum target, GLenum internalFormat, GLsizei width, GLenum format, GLenum type, const GLvoid* table )
{
	Texture_ColorTable(target, internalFormat, width, format, type, (unsigned char*)table);
}

/*
===============
glTexImage2D
===============
*/
void glTexImage2D( GLenum target, GLint level, GLint internalFormat, GLsizei width, GLsizei height, GLint border,
	GLenum format, GLenum type, const GLvoid* pixels )
{
	Texture_Image2D(target, level, internalFormat, width, height, border, format, type, (unsigned char*)pixels);
}

/*
===============
glTexSubImage2D
===============
*/
void glTexSubImage2D( GLenum target, GLint level, GLint xoffset, GLint yoffset, GLsizei width, GLsizei height,
	GLenum format, GLenum type, const GLvoid* pixels )
{
	Texture_SubImage2D(target, level, xoffset, yoffset, width, height, format, type, (unsigned char*)pixels);
}

/*
===============
glTexEnvf
===============
*/
void glTexEnvf( GLenum target, GLenum pname, GLfloat param )
{
	Texture_Envf(target, pname, param);
}

/*
===============
glTexParameterf
===============
*/
void glTexParameterf( GLenum target, GLenum pname, GLfloat param )
{
	Texture_Parameterf(target, pname, param);
}

/*
===============
glDeleteTextures
===============
*/
void glDeleteTextures( GLsizei n, const GLuint* textures )
{
	Texture_DeleteTextures(n, textures);
}

/*
===============
glGenTextures
===============
*/
void glGenTextures( GLsizei n, GLuint* textures )
{
	Texture_GenTextures(n, textures);
}

/*
===============
glClearColor
===============
*/
void glClearColor( GLclampf red, GLclampf green, GLclampf blue, GLclampf alpha )
{
	g_ClearColor[0] = (int)(red * 255);
	g_ClearColor[1] = (int)(green * 255);
	g_ClearColor[2] = (int)(blue * 255);
	g_ClearColor[3] = (int)(alpha * 128);
}

/*
===============
glClear
===============
*/
void glClear( GLbitfield mask )
{
	uint64_t* packet = GL_ClearBuffer();
	int left = 2048 - (g_iGsVideoWidth >> 1);
	int top = 2048 - (g_iGsVideoHeight >> 1);

	packet[0] = 0x1000000000008006ULL;
	packet[1] = 0x0e;
	packet[2] = 0x30000;
	packet[3] = GS_REG_TEST_1;
	packet[4] = GS_PRIM_SPRITE;
	packet[5] = GS_REG_PRIM;
	packet[6] = g_ClearColor[0] | (int64_t)g_ClearColor[1] << 8 | (int64_t)g_ClearColor[2] << 16
		| (int64_t)g_ClearColor[3] << 24 | 0x100000000ULL;
	packet[7] = GS_REG_RGBAQ;
	packet[8] = (uint64_t)(left * 16) | (uint64_t)(top * 16) << 16;
	packet[9] = GS_REG_XYZ2;
	packet[10] = (uint64_t)((left + g_iGsVideoWidth) * 16) | (uint64_t)((top + g_iGsVideoHeight) * 16) << 16;
	packet[11] = GS_REG_XYZ2;
	packet[12] = 0x50000;
	packet[13] = GS_REG_TEST_1;

	__asm__ __volatile__("sync.l" : : : "memory");
	DMA_STAT = 4;
	GIF_DMA_QWC = 7;
	GIF_DMA_MADR = (uintptr_t)packet | DMA_SCRATCHPAD;
	GIF_DMA_TADR = 0;
	GIF_DMA_CHCR = 0x105;
	__asm__ __volatile__("sync.l" : : : "memory");

	GL_WaitForDma();
}

/*
===============
GL_ClearBuffer
===============
*/
uint64_t* GL_ClearBuffer( void )
{
	if (g_iClearBuffer == 1)
	{
		g_iClearBuffer = 0;
		return (uint64_t*)(SCRATCHPAD + 0x1000);
	}

	g_iClearBuffer = 1;
	return (uint64_t*)SCRATCHPAD;
}

/*
===============
GL_Printf
===============
*/
void GL_Printf( int x, int y, const char* fmt, ... )
{
}

/*
===============
GL_ResetPath
===============
*/
void GL_ResetPath( void )
{
	static const unsigned int codes[8] __attribute__((aligned(16))) =
	{
		0x01000404, 0x20000000, 0x00000000, 0x05000000,
		0x06000000, 0x03000000, 0x02000000, 0x04000000
	};

	VIF1_FBRST = 1;
	VIF1_ERR = 2;
	__asm__ __volatile__(
		"sync.l\n"
		"cfc2	$2, $vi28\n"
		"ori	$2, $2, 0x200\n"
		"ctc2	$2, $vi28\n"
		"sync.p\n"
		: : : "$2");

	VIF1_FIFO = ((const glquad_t*)codes)[0];
	VIF1_FIFO = ((const glquad_t*)codes)[1];
	GIF_CTRL = 1;

	DMA_CTRL |= 1;
}

/*
===============
GL_InitDisplay
===============
*/
void GL_InitDisplay( void )
{
	ee_sema_t sema;

	GL_ResetPath();
	GS_SetVideoMode(0);

	g_fGsVideoInitialized = 1;
	g_fWaitForFlip = 0;
	g_fFlipPending = 0;

	memset(&sema, 0, sizeof(sema));
	sema.max_count = 1;
	sema.init_count = 0;
	g_iFrameSema = CreateSema(&sema);

	g_iVBlankHandler = AddIntcHandler(INTC_VBLANK_START, GL_VBlank, 0);
	EnableIntc(INTC_VBLANK_START);

	GL_SendPacket((uintptr_t)VU1_Draw & 0x0fffffff);
	GL_WaitForDma();
	GL_InitVUMemory();
}

/*
===============
GL_ShutdownDisplay
===============
*/
void GL_ShutdownDisplay( void )
{
	DisableIntc(INTC_VBLANK_START);
	RemoveIntcHandler(INTC_VBLANK_START, g_iVBlankHandler);
}

/*
===============
GL_SwapDisplay
===============
*/
static void GL_SwapDisplay( int noflip )
{
	int shown = g_iDisplayBuffer != 0;

	g_iDisplayBuffer = g_iDisplayBuffer == 0;
	GS_ApplyDisplayEnvironment(g_pGsVideoEnvironment, shown, 1);

	if (noflip)
		g_iDisplayBuffer = g_iDisplayBuffer == 0;

	GS_SubmitDrawEnvironment(g_pGsVideoEnvironment, g_iDisplayBuffer, 1);
	g_iGsFrameBase = g_iGsFrameBases[g_iDisplayBuffer != 0];
}

/*
===============
GL_Flip
===============
*/
void GL_Flip( void )
{
	if (gl_vsync.value)
	{
		g_fNoFlip = gl_noflip.value != 0;
		g_fWaitForFlip = 1;
		g_fFlipPending = 1;
	}
	else
	{
		GL_SwapDisplay(gl_noflip.value != 0);
	}
}

/*
===============
GL_VBlank
===============
*/
int GL_VBlank( int cause )
{
	if (g_fFlipPending == 1)
	{
		g_fFlipPending = 0;
		GL_SwapDisplay(g_fNoFlip);
		iSignalSema(g_iFrameSema);
	}

	__asm__ __volatile__("sync.l\n" "ei\n");
	return 0;
}

/*
===============
GL_ResetFrame
===============
*/
void GL_ResetFrame( void )
{
	g_iClipHint = GL_NICEST;
	g_fInFrame = 1;
}

/*
===============
GL_StopDrawing
===============
*/
void GL_StopDrawing( void )
{
	g_fInFrame = 0;
}

/*
===============
GL_WaitForFlip
===============
*/
void GL_WaitForFlip( void )
{
	if (gl_vsync.value && g_fWaitForFlip == 1)
	{
		g_fWaitForFlip = 0;
		WaitSema(g_iFrameSema);
	}

	g_fInFrame = 1;
}

/*
===============
GL_SetLod
===============
*/
void GL_SetLod( void )
{
	float scale, bias;

	if (gl_simplelod.value || !gl_texturescale)
	{
		scale = gl_loddistance;
	}
	else
	{
		if (gl_texturescale > 1)
			gl_texturescale = 1;
		scale = gl_loddistance / gl_texturescale;
	}

	bias = -(logf(scale) * 1.442695f);
	if (bias < 0)
		bias += 256;

	g_pCurrentTexture->lodBias = (int)(bias * 16);
	g_pCurrentTexture->lodScale = 0;
}

/*
===============
GL_DrawArrays
===============
*/
void GL_DrawArrays( int format )
{
	uint64_t* start;
	uint64_t* packet;

	if (g_fInFrame != 1)
		return;

	if (g_pCurrentTexture->mipmaps)
		GL_SetLod();

	start = packet = GL_PacketBuffer();
	if (g_fMatrixChanged)
		packet = GL_BuildMatrices(packet);
	packet = Texture_PrepareDraw(packet);
	GL_BuildDraw(packet, format);

	GL_WaitForDma();
	GL_SendPacket((uintptr_t)start | DMA_SCRATCHPAD);
}

/*
===============
GL_FlushBatch
===============
*/
void GL_FlushBatch( void )
{
	if (!g_fNewBatch && g_fInFrame == 1)
	{
		GL_BuildBatchEnd(g_pBatch - 2);
		GL_WaitForDma();
		GL_SendPacket((uintptr_t)g_pBatchStart | DMA_SCRATCHPAD);
	}

	g_fNewBatch = 1;
	g_iBatchSize = 0;
}

/*
===============
GL_BatchHasRoom
===============
*/
int GL_BatchHasRoom( void )
{
	return 3 * gl_numverts + 1 + g_iBatchSize < VU_TAG + 1;
}

/*
===============
GL_BatchArrays
===============
*/
void GL_BatchArrays( int format )
{
	int size = 3 * gl_numverts + 1;

	if (size + g_iBatchSize >= VU_TAG + 1)
		GL_FlushBatch();

	if (g_fNewBatch)
	{
		g_iBatchTag = VU_TAG;
		g_iBatchVertex = 0;
		g_fNewBatch = 0;

		if (g_pCurrentTexture->mipmaps)
			GL_SetLod();

		g_pBatch = g_pBatchStart = GL_PacketBuffer();
		if (g_fMatrixChanged)
			g_pBatch = GL_BuildMatrices(g_pBatch);
		g_pBatch = Texture_PrepareDraw(g_pBatch);
	}

	g_pBatch = GL_BuildBatch(g_pBatch, format);

	g_iBatchTag += size;
	g_iBatchVertex += size - 1;
	g_iBatchSize += size;
}

/*
===============
GL_DrawBatch
===============
*/
void GL_DrawBatch( glbatch_t* batch )
{
	if (batch->numverts > 0)
	{
		GL_FlushBatch();
		batch->buffer = batch->buffer == 0;
	}

	batch->numverts = 0;
}

/*
===============
GL_PlaceInBatch
===============
*/
static void GL_PlaceInBatch( glbatch_t* batch, int numverts )
{
	gl_vertexpointer = batch->positions[batch->buffer][batch->numverts];
	gl_colorpointer = batch->colors[batch->buffer][batch->numverts];
	gl_texcoordpointer = batch->texcoords[batch->buffer][batch->numverts];

	batch->position = (float*)GL_UNCACHED(gl_vertexpointer);
	batch->color = (float*)GL_UNCACHED(gl_colorpointer);
	batch->texcoord = (float*)GL_UNCACHED(gl_texcoordpointer);
	batch->numverts += numverts;
}

/*
===============
GL_AddToBatch
===============
*/
void GL_AddToBatch( glbatch_t* batch, int numverts, int primitive, int format )
{
	int added = 0;

	gl_primitive = primitive;
	gl_numverts = numverts;
	gl_clientarrays = 1;

	if (batch->numverts > 0 && batch->numverts + numverts < MAX_GL_VERTS)
	{
		GL_PlaceInBatch(batch, numverts);

		if (GL_BatchHasRoom())
		{
			GL_BatchArrays(format);
			added = 1;
		}
	}

	if (!added)
	{
		GL_DrawBatch(batch);
		GL_UploadCurrentTexture();
		GL_PlaceInBatch(batch, numverts);
		GL_BatchArrays(format);
	}

	gl_clientarrays = 0;
}

/*
===============
GL_PacketBuffer
===============
*/
uint64_t* GL_PacketBuffer( void )
{
	if (g_iPacketBuffer == 1)
	{
		g_iPacketBuffer = 0;
		return (uint64_t*)(SCRATCHPAD + 0x3000);
	}

	g_iPacketBuffer = 1;
	return (uint64_t*)(SCRATCHPAD + 0x2000);
}

/*
===============
GL_GifTag
===============
*/
static inline uint64_t GL_GifTag( int primitive, int count )
{
	uint64_t prim = primitive | g_iShadeModel << 3 | g_fTexture << 4 | g_fFog << 5
		| g_fBlend << 6 | g_iGsContext << 9;

	return 0x3000400000000000ULL | prim << 47 | count;
}

/*
===============
GL_BuildMatrixUpload
===============
*/
static uint64_t* GL_BuildMatrixUpload( uint64_t* packet, uint64_t tag, int address, const float* m )
{
	packet[0] = tag;
	packet[1] = VIF_CODES(VIF_NOP, VIF_UNPACK(UNPACK_V4_32, 4, UNPACK_TOP | address));
	CopyMatrix(packet + 2, m);
	return packet + 10;
}

/*
===============
GL_BuildMatrices
===============
*/
uint64_t* GL_BuildMatrices( uint64_t* packet )
{
	g_fMatrixChanged = 0;

	packet = GL_BuildMatrixUpload(packet, DMA_CNT(20), VU_MATRICES, g_pProjection);
	packet = GL_BuildMatrixUpload(packet, 0, VU_MATRICES + 4, g_pModelview);
	packet = GL_BuildMatrixUpload(packet, 0, VU_MATRICES + 8, g_OffsetMatrix);
	packet = GL_BuildMatrixUpload(packet, 0, VU_MATRICES + 12, g_ViewportMatrix);

	packet[0] = VIF_CODES(VIF_MSCAL(0), VIF_NOP);
	packet[1] = 0;
	return packet + 2;
}

/*
===============
GL_BuildDrawEnd
===============
*/
static uint64_t* GL_BuildDrawEnd( uint64_t* packet )
{
	packet[0] = DMA_END(4);
	packet[1] = VIF_CODES(VIF_STCYCL(1, 1), VIF_UNPACK(UNPACK_V4_32, 1, UNPACK_TOP | VU_TAG));
	packet[2] = GL_GifTag(gl_primitive, gl_numverts | GIF_EOP);
	packet[3] = GIF_REGS;
	packet[4] = VIF_CODES(VIF_STCYCL(1, 1), VIF_UNPACK(UNPACK_S32, 1, UNPACK_TOP | VU_KIND));
	packet[5] = VIF_CODES(gl_primitive, VIF_UNPACK(UNPACK_V4_32, 1, UNPACK_TOP | VU_CLIP_TAG));
	packet[6] = GL_GifTag(GS_PRIM_TRIANGLE_FAN, gl_numverts | GIF_EOP);
	packet[7] = GIF_REGS;
	packet[8] = VIF_CODES(VIF_MSCNT, VIF_NOP);
	packet[9] = VIF_CODES(VIF_NOP, VIF_FLUSH);
	return packet + 10;
}

/*
===============
GL_BuildFloat4
===============
*/
static uint64_t* GL_BuildFloat4( uint64_t* packet, int vertex )
{
	vertex |= gl_numverts << 16 | UNPACK_TOP;

	packet[0] = DMA_REF(g_pDrawTexCoords, gl_numverts);
	packet[1] = VIF_CODES(VIF_STCYCL(1, 3), VIF_UNPACK(UNPACK_V4_32, 0, vertex));
	packet[2] = DMA_REF(g_pDrawColors, gl_numverts);
	packet[3] = VIF_CODES(VIF_NOP, VIF_UNPACK(UNPACK_V4_32, 0, vertex + 1));
	packet[4] = DMA_REF(g_pDrawPositions, gl_numverts);
	packet[5] = VIF_CODES(VIF_NOP, VIF_UNPACK(UNPACK_V4_32, 0, vertex + 2));
	return packet + 6;
}

/*
===============
GL_BuildPacked
===============
*/
static uint64_t* GL_BuildPacked( uint64_t* packet, int vertex, unsigned int texCoordMask, unsigned int positionMask )
{
	int texCoordSize = (gl_numverts + 1) / 2;
	int positionSize = (3 * gl_numverts + 3) / 4;

	packet[0] = DMA_CNT(0);
	packet[1] = VIF_CODES(VIF_STMASK, texCoordMask);
	packet[2] = DMA_REF(g_pDrawTexCoords, texCoordSize);
	packet[3] = VIF_CODES(VIF_STCYCL(3, 1), VIF_UNPACK(UNPACK_V2_32_MASKED, 3 * gl_numverts, UNPACK_TOP | vertex));
	packet[4] = DMA_CNT(0);
	packet[5] = VIF_CODES(VIF_STMASK, positionMask);
	packet[6] = DMA_REF(g_pDrawPositions, positionSize);
	packet[7] = VIF_CODES(VIF_STCYCL(1, 3), VIF_UNPACK(UNPACK_V3_32_MASKED, gl_numverts, UNPACK_TOP | (vertex + 2)));
	return packet + 8;
}

/*
===============
GL_BuildPackedColor
===============
*/
static uint64_t* GL_BuildPackedColor( uint64_t* packet )
{
	int count = gl_numverts << 16;

	packet[0] = DMA_CNT(0);
	packet[1] = VIF_CODES(VIF_STMASK, MASK_TEXCOORD_WHITE);
	packet[2] = DMA_REF(g_pDrawTexCoords, (gl_numverts + 1) / 2);
	packet[3] = VIF_CODES(VIF_STCYCL(1, 3), VIF_UNPACK(UNPACK_V2_32_MASKED, 0, count | UNPACK_TOP));
	packet[4] = DMA_REF(g_pDrawColors, gl_numverts);
	packet[5] = VIF_CODES(VIF_NOP, VIF_UNPACK(UNPACK_V4_32, 0, count | UNPACK_TOP | 1));
	packet[6] = DMA_CNT(0);
	packet[7] = VIF_CODES(VIF_STMASK, MASK_POSITION_FAN);
	packet[8] = DMA_REF(g_pDrawPositions, (3 * gl_numverts + 3) / 4);
	packet[9] = VIF_CODES(VIF_STCYCL(1, 3), VIF_UNPACK(UNPACK_V3_32_MASKED, 0, count | UNPACK_TOP | 2));
	return packet + 10;
}

/*
===============
GL_FogValues
===============
*/
static inline void GL_FogValues( float* out )
{
	float sum = g_flFogEnd + g_flFogStart;
	float range = g_flFogEnd - g_flFogStart;

	out[0] = (sum * -255 / range + 255) * 0.5f;
	out[1] = g_flFogEnd * g_flFogStart * 255 / range;
	out[2] = 0;
}

static uint64_t* GL_BuildWhite( uint64_t* packet, int vertex );

/*
=================
GL_BuildWhiteDraw
=================
*/
uint64_t* GL_BuildWhiteDraw( uint64_t* packet )
{
	packet = GL_BuildWhite(packet, 0);
	return GL_BuildDrawEnd(packet);
}

/*
===============
GL_BuildFog
===============
*/
uint64_t* GL_BuildFog( uint64_t* packet )
{
	packet[0] = DMA_CNT(1);
	packet[1] = VIF_CODES(VIF_STCYCL(1, 1), VIF_NOP);
	((unsigned int*)packet)[4] = VIF_UNPACK(UNPACK_V2_32, 1, UNPACK_TOP | VU_FOG);
	GL_FogValues((float*)packet + 5);
	return packet + 4;
}

/*
===============
GL_BuildLightmap
===============
*/
void GL_BuildLightmap( uint64_t* packet )
{
	int i;

	packet = GL_BuildPacked(packet, 0, MASK_TEXCOORD_LIGHTMAP, MASK_POSITION_LIGHTMAP);

	packet[0] = DMA_END(18);
	packet[1] = VIF_CODES(VIF_STCYCL(5, 3 * gl_numverts + 6), VIF_UNPACK(UNPACK_V4_32, 15, UNPACK_TOP | VU_LIGHTMAP_STATE));
	packet += 2;

	for (i = 0; i < 3; i++)
		packet = Texture_EmitChannel(g_pCurrentTexture, packet, i);

	packet[0] = VIF_CODES(VIF_STCYCL(1, 1), VIF_UNPACK(UNPACK_S32, 1, UNPACK_TOP | VU_KIND));
	packet[1] = VIF_CODES(KIND_LIGHTMAP, VIF_UNPACK(UNPACK_V4_32, 1, UNPACK_TOP | VU_LIGHTMAP_TAG));
	packet[2] = GL_GifTag(GS_PRIM_TRIANGLE_FAN, gl_numverts);
	packet[3] = GIF_REGS;
	packet[4] = VIF_CODES(VIF_MSCNT, VIF_NOP);
	packet[5] = VIF_CODES(VIF_NOP, VIF_FLUSH);
}

/*
===============
GL_BuildWhite
===============
*/
static uint64_t* GL_BuildWhite( uint64_t* packet, int vertex )
{
	packet[0] = DMA_CNT(0);
	packet[1] = VIF_CODES(VIF_STMASK, MASK_TEXCOORD_WHITE);
	packet[2] = DMA_REF(g_pDrawTexCoords, gl_numverts);
	packet[3] = VIF_CODES(VIF_STCYCL(3, 1), VIF_UNPACK(UNPACK_V4_32_MASKED, 3 * gl_numverts, UNPACK_TOP | vertex));
	packet[4] = DMA_REF(g_pDrawPositions, gl_numverts);
	packet[5] = VIF_CODES(VIF_STCYCL(1, 3), VIF_UNPACK(UNPACK_V4_32, gl_numverts, UNPACK_TOP | (vertex + 2)));
	return packet + 6;
}

/*
===============
GL_BuildBatchEnd
===============
*/
void GL_BuildBatchEnd( uint64_t* packet )
{
	unsigned int* code;

	packet[0] |= GIF_EOP;

	packet[2] = DMA_END(g_fFog ? 4 : 3);
	packet[3] = VIF_CODES(VIF_STCYCL(1, 1), VIF_UNPACK(UNPACK_V4_32, 1, UNPACK_TOP | VU_CLIP_TAG));
	packet[4] = GL_GifTag(GS_PRIM_TRIANGLE_FAN, gl_numverts | GIF_EOP);
	packet[5] = GIF_REGS;

	code = (unsigned int*)(packet + 6);
	code[0] = VIF_STCYCL(1, 1);
	code[1] = VIF_UNPACK(UNPACK_S32, 1, UNPACK_TOP | VU_KIND);
	code[2] = g_fCullFace ? KIND_BATCH_CULLED : KIND_BATCH;
	code[3] = VIF_NOP;
	code += 4;

	if (g_fFog)
	{
		code[0] = VIF_UNPACK(UNPACK_V2_32, 1, UNPACK_TOP | VU_FOG);
		GL_FogValues((float*)code + 1);
		code += 4;
	}

	code[0] = VIF_MSCNT;
	code[1] = VIF_NOP;
	code[2] = VIF_NOP;
	code[3] = VIF_FLUSH;
}

/*
===============
GL_InitVUMemory
===============
*/
void GL_InitVUMemory( void )
{
	uint64_t* start = GL_PacketBuffer();
	uint64_t* packet = start;
	float* color;
	int i;

	packet[0] = DMA_END(7);
	packet[1] = VIF_CODES(VIF_NOP, VIF_UNPACK(UNPACK_V4_32, 1, VU_EMPTY_TAG));
	packet[2] = 0x3002c00000008000ULL;
	packet[3] = GIF_REGS;
	packet[4] = 0;
	packet[5] = VIF_CODES(VIF_NOP, VIF_UNPACK(UNPACK_V4_32, 1, 0x200 + VU_EMPTY_TAG));
	packet[6] = 0x3002c00000008000ULL;
	packet[7] = GIF_REGS;

	packet[8] = 0;
	packet[9] = VIF_CODES(VIF_NOP, VIF_STROW);
	color = (float*)(packet + 10);
	for (i = 0; i < 4; i++)
		color[i] = 1;

	packet[12] = 0;
	packet[13] = VIF_CODES(VIF_NOP, VIF_STCOL);
	color = (float*)(packet + 14);
	for (i = 0; i < 4; i++)
		color[i] = 1.333333f;

	GL_SendPacket((uintptr_t)start | DMA_SCRATCHPAD);
}

/*
===============
GL_SelectArrays
===============
*/
static void GL_SelectArrays( void )
{
	if (gl_clientarrays)
	{
		g_pDrawPositions = gl_vertexpointer;
		g_pDrawColors = gl_colorpointer;
		g_pDrawTexCoords = gl_texcoordpointer;
	}
	else
	{
		g_pDrawColors = g_VertexBuffers[g_iVertexBuffer].colors;
		g_pDrawTexCoords = g_VertexBuffers[g_iVertexBuffer].texcoords;
		g_pDrawPositions = g_VertexBuffers[g_iVertexBuffer].positions;
		g_iVertexBuffer = g_iVertexBuffer == 0;
	}
}

/*
===============
GL_BuildDraw
===============
*/
void GL_BuildDraw( uint64_t* packet, int format )
{
	GL_SelectArrays();

	if (g_pCurrentTexture->separateRGB)
	{
		GL_BuildLightmap(packet);
		g_iGsFrameMask = 0;
		return;
	}

	if (g_fFog)
		packet = GL_BuildFog(packet);

	switch (format)
	{
	case GL_ARRAYS_FLOAT4:
		packet = GL_BuildFloat4(packet, 0);
		break;
	case GL_ARRAYS_PACKED:
		packet = GL_BuildPacked(packet, 0, MASK_TEXCOORD_WHITE, MASK_POSITION_FAN);
		break;
	case GL_ARRAYS_PACKED_COLOR:
		packet = GL_BuildPackedColor(packet);
		break;
	default:
		return;
	}

	GL_BuildDrawEnd(packet);
}

/*
===============
GL_BuildBatch
===============
*/
uint64_t* GL_BuildBatch( uint64_t* packet, int format )
{
	GL_SelectArrays();

	switch (format)
	{
	case GL_ARRAYS_FLOAT4:
		packet = GL_BuildFloat4(packet, g_iBatchVertex);
		break;
	case GL_ARRAYS_PACKED:
		packet = GL_BuildPacked(packet, g_iBatchVertex, MASK_TEXCOORD_WHITE, MASK_POSITION_FAN);
		break;
	case GL_ARRAYS_WHITE:
		packet = GL_BuildWhite(packet, g_iBatchVertex);
		break;
	default:
		return packet;
	}

	packet[0] = DMA_CNT(1);
	packet[1] = VIF_CODES(VIF_STCYCL(1, 1), VIF_UNPACK(UNPACK_V4_32, 1, UNPACK_TOP | g_iBatchTag));
	packet[2] = GL_GifTag(gl_primitive, gl_numverts);
	packet[3] = VIF_CODES(GIF_REGS, gl_primitive);
	return packet + 4;
}

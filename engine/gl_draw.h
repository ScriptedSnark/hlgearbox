// draw.h -- these are the only functions outside the refresh allowed
// to touch the vid buffer
#ifndef GL_DRAW_H
#define GL_DRAW_H

#include "console.h"

#define FONT_CHARACTER_COUNT	256

typedef struct fontglyph_s
{
	unsigned char	x;
	signed char		y;
	short			width;
} fontglyph_t;

struct font_s
{
	int			width, height;
	int			rowCount, rowHeight;
	fontglyph_t	glyphs[FONT_CHARACTER_COUNT];
};

typedef struct
{
	char			unused[18];
	short			texnum;
	int				type;
	unsigned short	width, height;
	int				reserved;
} glpic_t;

struct rect_s;
struct mspriteframedesc_s;

#ifdef __cplusplus
extern "C" {
#endif

extern font_t* draw_creditsfont;

extern int scissor_x, scissor_y, scissor_width, scissor_height;
extern int giScissorTest;

void Draw_InitFonts( void );

int Draw_Character( int x, int y, int num );
int Draw_String( int x, int y, char* str );
int Draw_StringLen( const char* psz );

int Draw_MessageFontInfo( short* pWidth );
int Draw_MessageCharacterAdd( int x, int y, int num, int rr, int gg, int bb );

int Font_GetCharacterWidth( font_t* font, int num );
int Font_GetHeight( font_t* font );
int Font_GetStringWidth( font_t* font, const char* psz );

void Draw_Pic( int x, int y, glpic_t* pic );
void Draw_CenterPic( glpic_t* pPic );
void Draw_Loading( void );
void Draw_ConsoleBackground( int lines );
void Draw_FadeScreen( void );

void Draw_FillRGBA( int x, int y, int w, int h, int r, int g, int b, int a );

void EnableScissorTest( int x, int y, int width, int height );
void DisableScissorTest( void );

void Draw_SpriteFrame( struct mspriteframedesc_s* pFrame, int x, int y, const struct rect_s* prcSubRect );
void Draw_SpriteFrameHoles( struct mspriteframedesc_s* pFrame, int x, int y, const struct rect_s* prcSubRect );
void Draw_SpriteFrameAdditive( struct mspriteframedesc_s* pFrame, int x, int y, const struct rect_s* prcSubRect );

#ifdef __cplusplus
}
#endif

#endif // GL_DRAW_H

// screen.h
#ifndef SCREEN_H
#define SCREEN_H

struct vrect_s;

#ifdef __cplusplus
extern "C" {
#endif

extern int giHudLevel;

extern int scr_initialized;		// ready to draw
extern int scr_drawdialog;
extern int scr_drawloading;

extern float scr_con_current;

extern int clearconsole;
extern int clearnotify;

void SCR_Init( void );

void SCR_UpdateScreen( void );

void SCR_CenterPrint( const char* str, int localClient );

void SCR_BeginLoadingPlaque( int localClient );
void SCR_EndLoadingPlaque( void );

void HudSizeUp( void );
void HudSizeDown( void );

void D_FillRect( struct vrect_s* r, unsigned char* color );

#ifdef __cplusplus
}
#endif

#endif // SCREEN_H

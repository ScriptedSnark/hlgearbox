// ui.h
#ifndef UI_H
#define UI_H

#ifdef __cplusplus
extern "C" {
#endif

void UI_Init( void );
void UI_Shutdown( void );
void UI_Draw( void );
void UI_AddMouseEvent( int x, int y );
void UI_AddKeyEvent( int key );
void UI_Disabled( void );

#ifdef __cplusplus
}
#endif

#endif // UI_H

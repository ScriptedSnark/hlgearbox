//
// console
//
#ifndef CONSOLE_H
#define CONSOLE_H

#ifdef __cplusplus
extern "C" {
#endif

typedef struct font_s font_t;

extern int con_loading;
extern int con_totallines;
extern int con_backscroll;
extern int con_vislines;
extern int con_visrows;
extern int con_notifylines;	// scan lines to clear for notify lines
extern int con_linewidth;
extern int con_current;
extern int con_x;
extern int con_forcedup;		// because no entities to refresh
extern int con_initialized;
extern int con_debuglog;
extern char* con_text;
extern font_t* con_font;

extern int con_num_times;
extern float* con_times;		// realtime time the line was generated
extern int* con_time_lines;

void Con_CheckResize( void );
void Con_Init( void );
void Con_Shutdown( void );   // Free overlay line buffer.
void Con_Print( const char* txt );
void Con_Printf( const char* fmt, ... );
void Con_DPrintf( const char* fmt, ... );
void Con_SafePrintf( const char* fmt, ... );
void Con_ClearNotify( void );
void Con_ToggleConsole_f( void );
void Con_DrawInput( void );
int Con_GetInput( char* text, int linepos );
void Con_DrawNotify( void );
void Con_DrawConsole( int lines, int drawinput );

#ifdef __cplusplus
}
#endif

#endif // CONSOLE_H

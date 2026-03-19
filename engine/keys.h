#ifndef KEYS_H
#define KEYS_H

#define MAX_KEYS 400
#define K_TAB 9
#define K_ENTER 13
#define K_ESCAPE 27
#define K_SPACE 32
#define K_BACKSPACE 127
#define K_UPARROW 128
#define K_DOWNARROW 129
#define K_LEFTARROW 130
#define K_RIGHTARROW 131
#define K_ALT 132
#define K_CTRL 133
#define K_SHIFT 134
#define K_F1 135
#define K_F12 146
#define K_PGDN 149
#define K_PGUP 150
#define K_HOME 151
#define K_END 152
#define K_PAUSE 255

#define MAXCMDLINE 256

typedef enum
{
	key_game,
	key_console,
	key_message,
	key_menu,
	key_frontend,
	key_frontend2
} keydest_t;

#ifdef __cplusplus
extern "C" {
#endif

extern char *keybindings[MAX_KEYS];
extern keydest_t key_dest;
extern int key_repeats[MAX_KEYS];
extern int key_lastpress;
extern char key_lines[32][MAXCMDLINE];
extern int key_linepos;
extern int edit_line;
extern int history_line;
extern char chat_buffer[121];
extern int chat_bufferlen;
extern char message_type[32];

void Key_Init( void );
void Key_Event( int key, int down );
void Key_ClearStates( void );
void Key_UpLine( void );
int Key_StringToKeynum( const char *str );
char *Key_KeynumToString( int keynum );
void Key_SetBinding( int key, const char *binding );
void Key_ClearBinding( int key );
int Key_FindBindings( const char *binding, int maxKeys, int firstMatch, int *numKeys, int *keys );

#ifdef __cplusplus
}
#endif

#endif

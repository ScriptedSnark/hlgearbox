#ifndef KEYS_H
#define KEYS_H

//
// these are the key numbers that should be passed to Key_Event
//
#define	K_TAB			9
#define	K_ENTER			13
#define	K_ESCAPE		27
#define	K_SPACE			32

// normal keys should be passed as lowercased ascii

#define	K_BACKSPACE		127
#define	K_UPARROW		128
#define	K_DOWNARROW		129
#define	K_LEFTARROW		130
#define	K_RIGHTARROW	131

#define	K_ALT			132
#define	K_CTRL			133
#define	K_SHIFT			134
#define	K_F1			135
#define	K_F2			136
#define	K_F3			137
#define	K_F4			138
#define	K_F5			139
#define	K_F6			140
#define	K_F7			141
#define	K_F8			142
#define	K_F9			143
#define	K_F10			144
#define	K_F11			145
#define	K_F12			146
#define	K_INS			147
#define	K_DEL			148
#define	K_PGDN			149
#define	K_PGUP			150
#define	K_HOME			151
#define	K_END			152

#define K_PAUSE			255

//
// mouse buttons generate virtual keys
//
#define	K_MOUSE1		200
#define	K_MOUSE2		201
#define	K_MOUSE3		202

//
// joystick buttons
//
#define	K_JOY1			203
#define	K_JOY2			204
#define	K_JOY3			205
#define	K_JOY4			206

// JACK: Intellimouse(c) Mouse Wheel Support

#define K_MWHEELUP		208
#define K_MWHEELDOWN	207

//
// gamepad buttons
//
#define K_PAD_UP			210
#define K_PAD_DOWN			211
#define K_PAD_LEFT			212
#define K_PAD_RIGHT			213
#define K_PAD_TRIANGLE		214
#define K_PAD_X				215
#define K_PAD_SQUARE		216
#define K_PAD_CIRCLE		217
#define K_PAD_L1			218
#define K_PAD_L2			219
#define K_PAD_L3			220
#define K_PAD_R1			221
#define K_PAD_R2			222
#define K_PAD_R3			223
#define K_PAD_SELECT		224
#define K_PAD_START			225
#define K_PAD_LSTICK_UP		226
#define K_PAD_LSTICK_DOWN	227
#define K_PAD_LSTICK_LEFT	228
#define K_PAD_LSTICK_RIGHT	229
#define K_PAD_RSTICK_UP		230
#define K_PAD_RSTICK_DOWN	231
#define K_PAD_RSTICK_LEFT	232
#define K_PAD_RSTICK_RIGHT	233
#define K_PAD_END			336

#define	MAX_KEYS		400

#define	MAXCMDLINE		256

typedef enum { key_game, key_console, key_message, key_menu, key_frontend, key_frontend2 } keydest_t;

#ifdef __cplusplus
extern "C" {
#endif

extern keydest_t	key_dest;
extern char* keybindings[MAX_KEYS];
extern	int		key_repeats[MAX_KEYS];
extern	int		key_lastpress;

extern	char	key_lines[32][MAXCMDLINE];
extern	int		key_linepos;
extern	int		edit_line;
extern	int		history_line;

extern	char	chat_buffer[120 + 1];
extern	int		chat_bufferlen;
extern	char	message_type[32];

void Key_Event( int key, int down );
void Key_ClearStates( void );

int Key_CountBindings( void );
void Key_Init( void );
void Key_UpLine( void );
void Key_SetBinding( int keynum, const char* binding );
void Key_ClearBinding( int keynum );
int Key_FindBindings( const char* binding, int maxKeys, int firstMatch, int* numKeys, int* keys );
int Key_StringToKeynum( const char* str );
char* Key_KeynumToString( int keynum );

#ifdef __cplusplus
}
#endif

#endif // KEYS_H

#include "hud.h"
#include "util.h"
#include "parsemsg.h"
#include "../engine/keys.h"

DECLARE_MESSAGE( m_Button, ButtonHud );

enum
{
	BUTTON_CONTROLLER,
	BUTTON_SELECT,
	BUTTON_START,

	BUTTON_UP,
	BUTTON_LEFT,
	BUTTON_RIGHT,
	BUTTON_DOWN,

	BUTTON_TOP2,
	BUTTON_TOP1,

	BUTTON_ANALOG_UP,
	BUTTON_ANALOG_DOWN,
	BUTTON_ANALOG_RIGHT,
	BUTTON_ANALOG_LEFT,

	BUTTON_ANALOG_UP_SMALL,
	BUTTON_ANALOG_DOWN_SMALL,
	BUTTON_ANALOG_RIGHT_SMALL,
	BUTTON_ANALOG_LEFT_SMALL,

	BUTTON_ANALOG_MOVE,
	BUTTON_ANALOG_PRESS,

	BUTTON_FACE,
	BUTTON_CONTROLLER_TOP
};

#define BUTTONHUD_ATTACK    0x0001
#define BUTTONHUD_ATTACK2   0x0002
#define BUTTONHUD_FORWARD   0x0004
#define BUTTONHUD_BACK      0x0008
#define BUTTONHUD_MOVELEFT  0x0010
#define BUTTONHUD_MOVERIGHT 0x0020
#define BUTTONHUD_JUMP      0x0040
#define BUTTONHUD_DUCK      0x0080
#define BUTTONHUD_RELOAD    0x0100
#define BUTTONHUD_USE       0x0200
#define BUTTONHUD_ALT1      0x0400
#define BUTTONHUD_INVENTORY 0x0800
#define BUTTONHUD_IMPULSE   0x1000

int CHudButton::Init( int localClient )
{
	HOOK_MESSAGE( ButtonHud );

	Reset( localClient );
	gHUD[localClient].AddHudElem( this );

	return 1;
}

void CHudButton::Reset( int localClient )
{
	m_iFlags = 0;
	m_iButtons = 0;

	m_flEndTime = 0;
	m_flNextFlash = 0;
	m_iFlash = 0;
}

int CHudButton::VidInit( int localClient )
{
	Reset( localClient );

	m_rgiSprites[BUTTON_CONTROLLER] = gHUD[localClient].GetSpriteIndex( "ps2_controller" );
	m_rgiSprites[BUTTON_SELECT] = gHUD[localClient].GetSpriteIndex( "ps2_select" );
	m_rgiSprites[BUTTON_START] = gHUD[localClient].GetSpriteIndex( "ps2_start" );

	m_rgiSprites[BUTTON_UP] = gHUD[localClient].GetSpriteIndex( "ps2_up" );
	m_rgiSprites[BUTTON_LEFT] = gHUD[localClient].GetSpriteIndex( "ps2_left" );
	m_rgiSprites[BUTTON_RIGHT] = gHUD[localClient].GetSpriteIndex( "ps2_right" );
	m_rgiSprites[BUTTON_DOWN] = gHUD[localClient].GetSpriteIndex( "ps2_down" );

	m_rgiSprites[BUTTON_TOP2] = gHUD[localClient].GetSpriteIndex( "ps2_top2" );
	m_rgiSprites[BUTTON_TOP1] = gHUD[localClient].GetSpriteIndex( "ps2_top1" );

	m_rgiSprites[BUTTON_ANALOG_UP] = gHUD[localClient].GetSpriteIndex( "ps2_analog_up" );
	m_rgiSprites[BUTTON_ANALOG_UP_SMALL] = gHUD[localClient].GetSpriteIndex( "ps2_analog_up_small" );
	m_rgiSprites[BUTTON_ANALOG_DOWN] = gHUD[localClient].GetSpriteIndex( "ps2_analog_down" );
	m_rgiSprites[BUTTON_ANALOG_DOWN_SMALL] = gHUD[localClient].GetSpriteIndex( "ps2_analog_down_small" );
	m_rgiSprites[BUTTON_ANALOG_RIGHT] = gHUD[localClient].GetSpriteIndex( "ps2_analog_right" );
	m_rgiSprites[BUTTON_ANALOG_RIGHT_SMALL] = gHUD[localClient].GetSpriteIndex( "ps2_analog_right_small" );
	m_rgiSprites[BUTTON_ANALOG_LEFT] = gHUD[localClient].GetSpriteIndex( "ps2_analog_left" );
	m_rgiSprites[BUTTON_ANALOG_LEFT_SMALL] = gHUD[localClient].GetSpriteIndex( "ps2_analog_left_small" );

	m_rgiSprites[BUTTON_ANALOG_MOVE] = gHUD[localClient].GetSpriteIndex( "ps2_analog_move" );
	m_rgiSprites[BUTTON_ANALOG_PRESS] = gHUD[localClient].GetSpriteIndex( "ps2_analog_press" );

	m_rgiSprites[BUTTON_FACE] = gHUD[localClient].GetSpriteIndex( "ps2_button" );
	m_rgiSprites[BUTTON_CONTROLLER_TOP] = gHUD[localClient].GetSpriteIndex( "ps2_controller_top" );

	return 1;
}

int CHudButton::MsgFunc_ButtonHud( int localClient, const char *pszName, int iSize, void *pbuf )
{
	if ( iSize != 4 || !pbuf )
		return 0;

	BEGIN_READ( pbuf, iSize );
	m_iButtons = READ_SHORT();
	m_flEndTime = gHUD[localClient].m_flTime + READ_SHORT() * 0.01f;

	m_iFlags |= HUD_ACTIVE;

	return 1;
}

int FindControllerBinding( const char *command )
{
	for ( int firstMatch = 0; ; firstMatch++ )
	{
		int key;
		int numKeys;

		int finished = Key_FindBindings( command, 1, firstMatch, &numKeys, &key );

		if ( !numKeys )
			return 0;

		if ( key >= K_PAD_UP && key < K_PAD_END )
			return key;

		if ( finished )
			return 0;
	}
}

void CHudButton::DrawSprite( int localClient, int iSprite, int x, int y )
{
	int index = m_rgiSprites[iSprite];

	if ( index < 0 )
		return;

	SPR_Set( gHUD[localClient].GetSprite( index ), 255, 255, 255 );
	SPR_DrawHoles( 0, x, y, &gHUD[localClient].GetSpriteRect( index ) );
}

int CHudButton::Draw( float flTime, int localClient, int iDrawFlags )
{
	if ( !(iDrawFlags & (HUD_DRAW_CENTER | HUD_DRAW_TOP)) )
		return 1;

	if ( !m_iFlags || !(flTime < m_flEndTime) )
		return 0;

	if ( m_flNextFlash <= flTime )
	{
		m_iFlash++;

		if ( m_iFlash >= 3 )
			m_iFlash = 0;

		m_flNextFlash = flTime + 0.5f;
	}

	int index = m_rgiSprites[BUTTON_CONTROLLER];

	if ( index < 0 )
		return 0;

	wrect_t rect = gHUD[localClient].GetSpriteRect( index );
	int x = ScreenWidth / 2 - (rect.right - rect.left) / 2;

	SPR_Set( gHUD[localClient].GetSprite( index ), 255, 255, 255 );
	SPR_DrawHoles( 0, x, 100, &rect );

	DrawSprite( localClient, BUTTON_CONTROLLER_TOP, x + 17, 73 );
	DrawSprite( localClient, BUTTON_CONTROLLER_TOP, x + 92, 73 );

	if ( !m_iFlash )
		return 0;

	int keys[14] = { 0 };
	int numKeys = 0;

	if ( m_iButtons & BUTTONHUD_ATTACK )
		keys[numKeys++] = FindControllerBinding( "+attack 0" );

	if ( m_iButtons & BUTTONHUD_ATTACK2 )
		keys[numKeys++] = FindControllerBinding( "+attack2 0" );

	if ( m_iButtons & BUTTONHUD_FORWARD )
		keys[numKeys++] = FindControllerBinding( "+forward 0" );

	if ( m_iButtons & BUTTONHUD_BACK )
		keys[numKeys++] = FindControllerBinding( "+back 0" );

	if ( m_iButtons & BUTTONHUD_MOVELEFT )
		keys[numKeys++] = FindControllerBinding( "+moveleft 0" );

	if ( m_iButtons & BUTTONHUD_MOVERIGHT )
		keys[numKeys++] = FindControllerBinding( "+moveright 0" );

	if ( m_iButtons & BUTTONHUD_JUMP )
		keys[numKeys++] = FindControllerBinding( "+jump 0" );

	if ( m_iButtons & BUTTONHUD_DUCK )
		keys[numKeys++] = FindControllerBinding( "+duck 0" );

	if ( m_iButtons & BUTTONHUD_RELOAD )
		keys[numKeys++] = FindControllerBinding( "+reload 0" );

	if ( m_iButtons & BUTTONHUD_USE )
		keys[numKeys++] = FindControllerBinding( "+use 0" );

	if ( m_iButtons & BUTTONHUD_ALT1 )
		keys[numKeys++] = FindControllerBinding( "+alt1 0" );

	if ( m_iButtons & BUTTONHUD_INVENTORY )
	{
		keys[numKeys++] = FindControllerBinding( "invnext 0" );
		keys[numKeys++] = FindControllerBinding( "invprev 0" );
	}

	if ( m_iButtons & BUTTONHUD_IMPULSE )
		keys[numKeys] = FindControllerBinding( "impulse 0 100" );

	for ( int i = 0; i < 13 && keys[i]; i++ )
	{
		switch ( keys[i] )
		{
		case K_PAD_UP:
			DrawSprite( localClient, BUTTON_UP, x + 24, 115 );
			break;

		case K_PAD_DOWN:
			DrawSprite( localClient, BUTTON_DOWN, x + 24, 127 );
			break;

		case K_PAD_LEFT:
			DrawSprite( localClient, BUTTON_RIGHT, x + 17, 121 );
			break;

		case K_PAD_RIGHT:
			DrawSprite( localClient, BUTTON_LEFT, x + 30, 121 );
			break;

		case K_PAD_TRIANGLE:
			DrawSprite( localClient, BUTTON_FACE, x + 95, 110 );
			break;

		case K_PAD_X:
			DrawSprite( localClient, BUTTON_FACE, x + 96, 128 );
			break;

		case K_PAD_SQUARE:
			DrawSprite( localClient, BUTTON_FACE, x + 85, 119 );
			break;

		case K_PAD_CIRCLE:
			DrawSprite( localClient, BUTTON_FACE, x + 106, 117 );
			break;

		case K_PAD_L1:
			DrawSprite( localClient, BUTTON_TOP1, x + 17, 87 );
			break;

		case K_PAD_L2:
			DrawSprite( localClient, BUTTON_TOP2, x + 19, 75 );
			break;

		case K_PAD_L3:
			DrawSprite( localClient, BUTTON_ANALOG_DOWN, x + 40, 136 );
			if ( m_iFlash == 2 )
				DrawSprite( localClient, BUTTON_ANALOG_DOWN_SMALL, x + 41, 141 );
			break;

		case K_PAD_R1:
			DrawSprite( localClient, BUTTON_TOP1, x + 94, 87 );
			break;

		case K_PAD_R2:
			DrawSprite( localClient, BUTTON_TOP2, x + 94, 75 );
			break;

		case K_PAD_R3:
			DrawSprite( localClient, BUTTON_ANALOG_DOWN, x + 77, 136 );
			if ( m_iFlash == 2 )
				DrawSprite( localClient, BUTTON_ANALOG_DOWN_SMALL, x + 78, 141 );
			break;

		case K_PAD_SELECT:
			DrawSprite( localClient, BUTTON_SELECT, x + 50, 123 );
			break;

		case K_PAD_START:
			DrawSprite( localClient, BUTTON_START, x + 72, 123 );
			break;

		case K_PAD_LSTICK_UP:
			DrawSprite( localClient, BUTTON_ANALOG_UP, x + 40, 128 );
			if ( m_iFlash == 2 )
				DrawSprite( localClient, BUTTON_ANALOG_UP_SMALL, x + 41, 123 );
			break;

		case K_PAD_LSTICK_DOWN:
			DrawSprite( localClient, BUTTON_ANALOG_DOWN, x + 40, 146 );
			if ( m_iFlash == 2 )
				DrawSprite( localClient, BUTTON_ANALOG_DOWN_SMALL, x + 42, 151 );
			break;

		case K_PAD_LSTICK_LEFT:
			DrawSprite( localClient, BUTTON_ANALOG_LEFT, x + 33, 134 );
			if ( m_iFlash == 2 )
				DrawSprite( localClient, BUTTON_ANALOG_LEFT_SMALL, x + 28, 135 );
			break;

		case K_PAD_LSTICK_RIGHT:
			DrawSprite( localClient, BUTTON_ANALOG_RIGHT, x + 53, 133 );
			if ( m_iFlash == 2 )
				DrawSprite( localClient, BUTTON_ANALOG_RIGHT_SMALL, x + 60, 135 );
			break;

		case K_PAD_RSTICK_UP:
			DrawSprite( localClient, BUTTON_ANALOG_UP, x + 78, 128 );
			if ( m_iFlash == 2 )
				DrawSprite( localClient, BUTTON_ANALOG_UP_SMALL, x + 79, 123 );
			break;

		case K_PAD_RSTICK_DOWN:
			DrawSprite( localClient, BUTTON_ANALOG_DOWN, x + 76, 146 );
			if ( m_iFlash == 2 )
				DrawSprite( localClient, BUTTON_ANALOG_DOWN_SMALL, x + 78, 151 );
			break;

		case K_PAD_RSTICK_LEFT:
			DrawSprite( localClient, BUTTON_ANALOG_LEFT, x + 70, 135 );
			if ( m_iFlash == 2 )
				DrawSprite( localClient, BUTTON_ANALOG_LEFT_SMALL, x + 65, 136 );
			break;

		case K_PAD_RSTICK_RIGHT:
			DrawSprite( localClient, BUTTON_ANALOG_RIGHT, x + 90, 133 );
			if ( m_iFlash == 2 )
				DrawSprite( localClient, BUTTON_ANALOG_RIGHT_SMALL, x + 97, 135 );
			break;
		}
	}

	return 0;
}

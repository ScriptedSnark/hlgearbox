#include "hud.h"
#include "util.h"
#include "parsemsg.h"

DECLARE_MESSAGE( m_ISlave, ISlaveHud );

int CHudISlave::Init( int localClient )
{
	HOOK_MESSAGE( ISlaveHud );
	gHUD[localClient].AddHudElem( this );

	m_iHealth = 100;
	m_iReserved = 0;
	m_iFlags |= HUD_ACTIVE;

	return 1;
}

int CHudISlave::VidInit( int localClient )
{
	m_iFlags |= HUD_ACTIVE;

	m_iCenter = gHUD[localClient].GetSpriteIndex( "islave_center" );
	m_iCharged = gHUD[localClient].GetSpriteIndex( "islave_charged" );
	m_iInner = gHUD[localClient].GetSpriteIndex( "islave_inner" );
	m_iOuter = gHUD[localClient].GetSpriteIndex( "islave_outer" );
	m_iHealthSprite = gHUD[localClient].GetSpriteIndex( "islave_health" );

	return 1;
}

void CHudISlave::Reset( int localClient )
{
	m_iFlags |= HUD_ACTIVE;
	m_iReserved = 0;
	m_iHealth = gHUD[localClient].m_Health.m_iHealth;
}

int CHudISlave::MsgFunc_ISlaveHud( int localClient, const char *pszName, int iSize, void *pbuf )
{
	if ( iSize != 1 || !pbuf )
		return 0;

	BEGIN_READ( pbuf, iSize );
	m_iState = READ_BYTE();

	m_iFlags |= HUD_ACTIVE;

	return 1;
}

inline void CHudISlave::DrawCrosshairSprite( int localClient, int iSprite, int iYOffset, int r, int g, int b )
{
	if ( iSprite < 0 )
		return;

	wrect_t rect = gHUD[localClient].GetSpriteRect( iSprite );
	int x = ScreenWidth / 2 - (rect.right - rect.left) / 2;
	int y = ScreenHeight / 2 - (rect.bottom - rect.top) / 2 + iYOffset;

	SPR_Set( gHUD[localClient].GetSprite(iSprite), r, g, b );
	SPR_DrawAdditive( 0, x, y, &rect );
}

void CHudISlave::DrawCrosshair( int localClient )
{
	switch ( m_iState )
	{
	case ISLAVEHUD_ARMED:
		DrawCrosshairSprite( localClient, m_iCharged, 0, 255, 0, 0 );
		// Fall through

	case ISLAVEHUD_READY:
		DrawCrosshairSprite( localClient, m_iInner, -2, 96, 128, 16 );
		// Fall through

	case ISLAVEHUD_CHARGING:
		DrawCrosshairSprite( localClient, m_iOuter, -2, 96, 128, 16 );
		break;

	case ISLAVEHUD_IDLE:
		break;

	default:
		return;
	}

	if ( m_iState == ISLAVEHUD_ARMED )
		DrawCrosshairSprite( localClient, m_iCenter, 0, 255, 0, 0 );
	else
		DrawCrosshairSprite( localClient, m_iCenter, 0, 96, 128, 16 );
}

int CHudISlave::Draw( float flTime, int localClient, int iDrawFlags )
{
	CHud &hud = gHUD[localClient];

	if ( !(hud.m_iHideHUDDisplay & HIDEHUD_WEAPON_SELECTION) )
		return 0;

	if ( iDrawFlags & (HUD_DRAW_CENTER | HUD_DRAW_WIDE_CENTER) )
		DrawCrosshair( localClient );

	if ( iDrawFlags & (HUD_DRAW_CENTER | HUD_DRAW_BOTTOM) )
	{
		m_iHealth = hud.m_Health.m_iHealth;

		if ( m_iHealthSprite < 0 )
			return 0;

		wrect_t rect = hud.GetSpriteRect( m_iHealthSprite );
		int x = ScreenWidth / 2 - (rect.right - rect.left) / 2;
		int y = ScreenHeight - hud.m_iFontHeight - hud.m_iFontHeight / 2;

		SPR_Set( hud.GetSprite(m_iHealthSprite), 48, 64, 8 );
		SPR_DrawAdditive( 0, x, y, &rect );

		float width = rect.right - rect.left;
		float hidden = width - (m_iHealth * 0.01f * width);

		if ( hidden != width )
		{
			int inset = (int)(hidden * 0.5f);

			rect.left += inset;
			rect.right -= inset;

			SPR_Set( hud.GetSprite(m_iHealthSprite), 96, 128, 16 );
			SPR_DrawAdditive( 0, x + inset, y, &rect );
		}

		return 0;
	}

	return 1;
}

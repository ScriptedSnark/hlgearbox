/***
*
*	Copyright (c) 1999, Valve LLC. All rights reserved.
*	
*	This product contains software technology licensed from Id 
*	Software, Inc. ("Id Technology").  Id Technology (c) 1996 Id Software, Inc. 
*	All Rights Reserved.
*
*   Use, distribution, and modification of this source code and/or resulting
*   object code is restricted to non-commercial enhancements to products from
*   Valve LLC.  All other use, distribution, or modification is prohibited
*   without written permission from Valve LLC.
*
****/
//			
//  hud.h
//
// class CHud declaration
//
// CHud handles the message, calculation, and drawing the HUD
//


#define RGB_YELLOWISH 0x00FFA000 //255,160,0
#define RGB_REDISH 0x00FF1010 //255,160,0
#define RGB_GREENISH 0x0000A000 //0,160,0

typedef struct rect_s
{
	int				left, right, top, bottom;
} wrect_t;

#include "cl_dll.h"
#include "ammo.h"

#define DHN_DRAWZERO 1
#define DHN_2DIGITS  2
#define DHN_3DIGITS  4
#define DHN_4DIGITS  8
#define MIN_ALPHA	 100	

#define		HUDELEM_ACTIVE	1

typedef struct {
	int x, y;
} POSITION;

typedef struct {
	unsigned char r,g,b,a;
} RGBA;


#define HUD_ACTIVE	1
#define HUD_INTERMISSION 2

#define HUD_DRAW_LEFT		(1<<0)
#define HUD_DRAW_RIGHT		(1<<1)
#define HUD_DRAW_CENTER		(1<<2)
#define HUD_DRAW_TOP		(1<<3)
#define HUD_DRAW_BOTTOM		(1<<4)
#define HUD_DRAW_WIDE_CENTER	(1<<5)
#define HUD_DRAW_TITLE		(1<<6)
#define HUD_DRAW_INTERMISSION	(1<<7)

#define MAX_PLAYER_NAME_LENGTH		32


//
//-----------------------------------------------------
//
class CHudBase
{
public:
	POSITION  m_pos;
	int   m_type;
	int	  m_iFlags; // active, moving, 
	virtual int Init( int localClient ) {return 0;}
	virtual int VidInit( int localClient ) {return 0;}
	virtual int Draw( float flTime, int localClient, int iDrawFlags ) {return 0;}
	virtual void Think( int localClient ) {return;}
	virtual void Reset( int localClient ) {return;}
	virtual void InitHUDData( int localClient ) {}		// called every time a server is connected to

};

struct HUDLIST {
	CHudBase	*p;
	HUDLIST		*pNext;
};


//
//-----------------------------------------------------
//
class CHudAmmo: public CHudBase
{
public:
	int Init( int localClient );
	int VidInit( int localClient );
	int Draw( float flTime, int localClient, int iDrawFlags );
	void Think( int localClient );
	void Reset( int localClient );
	int DrawWList( float flTime, int localClient );
	int MsgFunc_CurWeapon( int localClient, const char *pszName, int iSize, void *pbuf);
	int MsgFunc_WeaponList( int localClient, const char *pszName, int iSize, void *pbuf);
	int MsgFunc_AmmoX( int localClient, const char *pszName, int iSize, void *pbuf);
	int MsgFunc_AmmoPickup( int localClient, const char *pszName, int iSize, void *pbuf );
	int MsgFunc_WeapPickup( int localClient, const char *pszName, int iSize, void *pbuf );
	int MsgFunc_ItemPickup( int localClient, const char *pszName, int iSize, void *pbuf );
	int MsgFunc_HideWeapon( int localClient, const char *pszName, int iSize, void *pbuf );
	int MsgFunc_TankUse( int localClient, const char *pszName, int iSize, void *pbuf );
	int MsgFunc_TankAmmo( int localClient, const char *pszName, int iSize, void *pbuf );

	void UserCmd_Slot1( int localClient );
	void UserCmd_Slot2( int localClient );
	void UserCmd_Slot3( int localClient );
	void UserCmd_Slot4( int localClient );
	void UserCmd_Slot5( int localClient );
	void UserCmd_Slot6( int localClient );
	void UserCmd_Slot7( int localClient );
	void UserCmd_Slot8( int localClient );
	void UserCmd_Slot9( int localClient );
	void UserCmd_Slot10( int localClient );
	void UserCmd_Close( int localClient );
	void UserCmd_NextWeapon( int localClient );
	void UserCmd_PrevWeapon( int localClient );
	void UserCmd_NextSlot( int localClient );
	void UserCmd_PrevSlot( int localClient );

private:
	friend void HUD_SetReloadTime( int localClient, float flTime, float flDuration );
	void DrawWStatus( float flTime, int localClient );
	float m_flReloadTime;
	float m_flReloadDuration;
	float m_fFade;
	RGBA  m_rgba;
	WEAPON *m_pWeapon;
	int	m_HUD_bucket0;
	int m_HUD_selection;
	byte m_bUsingTank[MAX_LOCAL_CLIENTS];
	int m_iTankAmmo[MAX_LOCAL_CLIENTS];
	int m_iTankAmmoCapacity[MAX_LOCAL_CLIENTS];

};

//
//-----------------------------------------------------
//

class CHudAmmoSecondary: public CHudBase
{
public:
	int Init( int localClient );
	int VidInit( int localClient );
	void Reset( int localClient );
	int Draw( float flTime, int localClient, int iDrawFlags );

	int MsgFunc_SecAmmoVal( int localClient, const char *pszName, int iSize, void *pbuf );
	int MsgFunc_SecAmmoIcon( int localClient, const char *pszName, int iSize, void *pbuf );

private:
	enum {
		MAX_SEC_AMMO_VALUES = 4
	};

	int m_HUD_ammoicon; // sprite indices
	int m_iAmmoAmounts[MAX_SEC_AMMO_VALUES];
	float m_fFade;
};


#include "health.h"


#define FADE_TIME 100


//
//-----------------------------------------------------
//
class CHudGeiger: public CHudBase
{
public:
	int Init( int localClient );
	int VidInit( int localClient );
	int Draw( float flTime, int localClient, int iDrawFlags );
	int MsgFunc_Geiger( int localClient, const char *pszName, int iSize, void *pbuf);
	
private:
	int m_iGeigerRange;

};

//
//-----------------------------------------------------
//
class CHudTrain: public CHudBase
{
public:
	int Init( int localClient );
	int VidInit( int localClient );
	int Draw( float flTime, int localClient, int iDrawFlags );
	int MsgFunc_Train( int localClient, const char *pszName, int iSize, void *pbuf);

private:
	HSPRITE m_hSprite;
	int m_iPos;

};

//
//-----------------------------------------------------
//
class CHudMOTD : public CHudBase
{
public:
	int Init( int localClient );
	int VidInit( int localClient );
	int Draw( float flTime, int localClient, int iDrawFlags );
	void Reset( int localClient );

	int MsgFunc_MOTD( int localClient, const char *pszName, int iSize, void *pbuf );

protected:
	enum { MAX_MOTD_LENGTH = 241, };
	static int MOTD_DISPLAY_TIME;
	char m_szMOTD[ MAX_MOTD_LENGTH ];
	float m_flActiveTill;
	int m_iLines;
};

//
//-----------------------------------------------------
//
class CHudStatusBar : public CHudBase
{
public:
	int Init( int localClient );
	int VidInit( int localClient );
	int Draw( float flTime, int localClient, int iDrawFlags );
	void Reset( int localClient );
	void ParseStatusString( int line_num, int localClient );

	int MsgFunc_StatusText( int localClient, const char *pszName, int iSize, void *pbuf );
	int MsgFunc_StatusValue( int localClient, const char *pszName, int iSize, void *pbuf );

protected:
	enum { 
		MAX_STATUSTEXT_LENGTH = 128,
		MAX_STATUSBAR_VALUES = 8,
		MAX_STATUSBAR_LINES = 2,
	};

	char m_szStatusText[MAX_STATUSBAR_LINES][MAX_STATUSTEXT_LENGTH];  // a text string describing how the status bar is to be drawn
	char m_szStatusBar[MAX_STATUSBAR_LINES][MAX_STATUSTEXT_LENGTH];	// the constructed bar that is drawn
	int m_iStatusValues[MAX_STATUSBAR_VALUES];  // an array of values for use in the status bar

	int m_bReparseString; // set to TRUE whenever the m_szStatusBar needs to be recalculated
};

//
//-----------------------------------------------------
//
class CHudScoreboard: public CHudBase
{
public:
	int Init( int localClient );
	void InitHUDData( int localClient );
	int VidInit( int localClient );
	int Draw( float flTime, int localClient, int iDrawFlags );
	void UserCmd_ShowScores( int localClient );
	void UserCmd_HideScores( int localClient );
	int MsgFunc_ScoreInfo( int localClient, const char *pszName, int iSize, void *pbuf );
	int MsgFunc_TeamInfo( int localClient, const char *pszName, int iSize, void *pbuf );
	int MsgFunc_TeamScore( int localClient, const char *pszName, int iSize, void *pbuf );
	void DeathMsg( int killer, int victim, int localClient );

	enum { 
		MAX_PLAYERS = 64,
		MAX_TEAMS = 64,
		MAX_TEAM_NAME = 16,
	};

	struct extra_player_info_t {
		short frags;
		short deaths;
		short damage;
		short shotsFired;
		short shotsHit;
		char teamname[MAX_TEAM_NAME];
	};

	struct team_info_t {
		char name[MAX_TEAM_NAME];
		short frags;
		short deaths;
		short ping;
		short packetloss;
		short ownteam;
		short players;
		int already_drawn;
		int scores_overriden;
	};

	hud_player_info_t m_PlayerInfoList[MAX_PLAYERS+1];	   // player info from the engine
	extra_player_info_t m_PlayerExtraInfo[MAX_PLAYERS+1];  // additional player info sent directly to the client dll
	team_info_t m_TeamInfo[MAX_TEAMS+1];

	int m_iNumTeams;

	int m_iLastKilledBy;
	int m_fLastKillTime;
	int m_iPlayerNum;
	int m_iShowscoresHeld;

	void GetAllPlayersInfo( int localClient );

private:
	int DrawPlayers( int localClient, int iDrawFlags, int xpos_rel, float listslot, int nameoffset = 0, char *team = NULL );
};

//
//-----------------------------------------------------
//
class CHudDeathNotice : public CHudBase
{
public:
	int Init( int localClient );
	using CHudBase::InitHUDData;
	void InitHUDData( void );
	void Reset( int localClient );
	int VidInit( int localClient );
	int Draw( float flTime, int localClient, int iDrawFlags );
	int MsgFunc_DeathMsg( int localClient, const char *pszName, int iSize, void *pbuf );

private:
	int m_HUD_d_skull;  // sprite index of skull icon
};

//
//-----------------------------------------------------
//
class CHudMenu : public CHudBase
{
public:
	int Init( int localClient );
	void InitHUDData( int localClient );
	int VidInit( int localClient );
	void Reset( int localClient );
	int Draw( float flTime, int localClient, int iDrawFlags );
	int MsgFunc_ShowMenu( int localClient, const char *pszName, int iSize, void *pbuf );

	void SelectMenuItem( int menu_item );

	int m_fMenuDisplayed;
	int m_bitsValidSlots;
	float m_flShutoffTime;
	int m_fWaitingForMore;
};

//
//-----------------------------------------------------
//
class CHudSayText : public CHudBase
{
public:
	int Init( int localClient );
	void InitHUDData( int localClient );
	int VidInit( int localClient );
	int Draw( float flTime, int localClient, int iDrawFlags );
	int MsgFunc_SayText( int localClient, const char *pszName, int iSize, void *pbuf );
	void SayTextPrint( const char *pszBuf, int iBufSize, int localClient );

private:
	void EnsureTextFitsInOneLineAndWrapIfHaveTo( int line, int localClient );
};

//
//-----------------------------------------------------
//
class CHudBattery: public CHudBase
{
public:
	int Init( int localClient );
	int VidInit( int localClient );
	int Draw( float flTime, int localClient, int iDrawFlags );
	int MsgFunc_Battery( int localClient, const char *pszName,  int iSize, void *pbuf );
	
private:
	HSPRITE m_hSprite1;
	HSPRITE m_hSprite2;
	wrect_t *m_prc1;
	wrect_t *m_prc2;
	int	  m_iBat;	
	float m_fFade;
	int	  m_iHeight;		// width of the battery innards
};


//
//-----------------------------------------------------
//
class CHudFlashlight: public CHudBase
{
public:
	int Init( int localClient );
	int VidInit( int localClient );
	int Draw( float flTime, int localClient, int iDrawFlags );
	void Reset( int localClient );
	int MsgFunc_Flashlight( int localClient, const char *pszName,  int iSize, void *pbuf );
	int MsgFunc_FlashBat( int localClient, const char *pszName,  int iSize, void *pbuf );
	
private:
	HSPRITE m_hSprite1;
	HSPRITE m_hSprite2;
	HSPRITE m_hBeam;
	wrect_t *m_prc1;
	wrect_t *m_prc2;
	wrect_t *m_prcBeam;
	float m_flBat;	
	int	  m_iBat;	
	int	  m_fOn;
	float m_fFade;
	int	  m_iWidth;		// width of the battery innards
};

class CHudCrouch : public CHudBase
{
public:
	int Init( int localClient );
	int VidInit( int localClient );
	void Reset( int localClient );
	int Draw( float flTime, int localClient, int iDrawFlags );
	int MsgFunc_CrouchState( int localClient, const char *pszName, int iSize, void *pbuf );

private:
	HSPRITE m_hsprCrouch;
	HSPRITE m_hsprWalk;
	HSPRITE m_hsprRun;

	wrect_t *m_prcCrouch;
	wrect_t *m_prcWalk;
	wrect_t *m_prcRun;

	int m_iState;
	int m_iWalkWidth;
};

//
//-----------------------------------------------------
//
const int maxHUDMessages = 16;
struct message_parms_t
{
	client_textmessage_t	*pMessage;
	float	time;
	int x, y;
	int	totalWidth, totalHeight;
	int width;
	int lines;
	int lineLength;
	int length;
	int r, g, b;
	int text;
	int fadeBlend;
	float charTime;
	float fadeTime;
};

//
//-----------------------------------------------------
//

#define MAX_LOCALISED_TEXT_LENGTH 1024

class CHudTextMessage: public CHudBase
{
public:
	int Init( int localClient );
	int VidInit( int localClient );
	int Draw( float flTime, int localClient, int iDrawFlags );
	char *LocaliseTextString( const char *msg, char *dst_buffer, int buffer_size );
	char *BufferedLocaliseTextString( const char *msg, char *dst_buffer );
	const char *LookupString( const char *msg_name, int *msg_dest = NULL );
	int MsgFunc_TextMsg( int localClient, const char *pszName, int iSize, void *pbuf);
};

//
//-----------------------------------------------------
//

class CHudMessage: public CHudBase
{
public:
	int Init( int localClient );
	int VidInit( int localClient );
	int Draw( float flTime, int localClient, int iDrawFlags );
	int MsgFunc_HudText( int localClient, const char *pszName, int iSize, void *pbuf);
	int MsgFunc_GameTitle( int localClient, const char *pszName, int iSize, void *pbuf);
	bool IsGameTitleActive() const { return m_gameTitleTime > 0.0f; }

	float FadeBlend( float fadein, float fadeout, float hold, float localTime );
	int	XPosition( float x, int width, int lineWidth, int localClient );
	int YPosition( float y, int height, int localClient );

	void MessageAdd( const char *pName, float time );
	void MessageDrawScan( client_textmessage_t *pMessage, float time, int localClient );
	void MessageScanStart( void );
	void MessageScanNextChar( int localClient );
	void Reset( int localClient );

private:
	float						m_gameTitleTime;
	client_textmessage_t		*m_pMessages[maxHUDMessages];
	float						m_startTime[maxHUDMessages];
	message_parms_t				m_parms;
	client_textmessage_t		*m_pGameTitle;

	int m_HUD_title_life;
	int m_HUD_title_half;
};

//
//-----------------------------------------------------
//
#define MAX_SPRITE_NAME_LENGTH	24

class CHudStatusIcons: public CHudBase
{
public:
	int Init( int localClient );
	int VidInit( int localClient );
	void Reset( int localClient );
	int Draw( float flTime, int localClient, int iDrawFlags );
	int MsgFunc_StatusIcon( int localClient, const char *pszName, int iSize, void *pbuf);

	enum { 
		MAX_ICONSPRITENAME_LENGTH = MAX_SPRITE_NAME_LENGTH,
		MAX_ICONSPRITES = 4,
	};

	
	//had to make these public so CHud could access them (to enable concussion icon)
	//could use a friend declaration instead...
	void EnableIcon( const char *pszIconName, unsigned char red, unsigned char green, unsigned char blue, int localClient );
	void DisableIcon( const char *pszIconName );

private:

	typedef struct
	{
		char szSpriteName[MAX_ICONSPRITENAME_LENGTH];
		HSPRITE spr;
		wrect_t rc;
		unsigned char r, g, b;
	} icon_sprite_t;

	icon_sprite_t m_IconList[MAX_ICONSPRITES];

};

class CHudISlave : public CHudBase
{
public:
	int Init( int localClient );
	int VidInit( int localClient );
	int Draw( float flTime, int localClient, int iDrawFlags );
	void Reset( int localClient );
	int MsgFunc_ISlaveHud( int localClient, const char *pszName, int iSize, void *pbuf );

private:
	void DrawCrosshair( int localClient );
	void DrawCrosshairSprite( int localClient, int iSprite, int iYOffset, int r, int g, int b );

	int m_iCenter;
	int m_iCharged;
	int m_iOuter;
	int m_iInner;
	int m_iState;

	int m_iHealthSprite;
	int m_iHealth;
	int m_iReserved;
};

class CHudButton : public CHudBase
{
public:
	int Init( int localClient );
	int VidInit( int localClient );
	int Draw( float flTime, int localClient, int iDrawFlags );
	void Reset( int localClient );
	int MsgFunc_ButtonHud( int localClient, const char *pszName, int iSize, void *pbuf );

private:
	void DrawSprite( int localClient, int iSprite, int x, int y );

	int m_iButtons;
	int m_rgiSprites[21];

	float m_flEndTime;
	float m_flNextFlash;
	int m_iFlash;
};


//
//-----------------------------------------------------
//

class CHud
{
private:
	HUDLIST						*m_pHudList;
	HSPRITE						m_hsprLogo;
	int							m_iLogo;
	client_sprite_t				*m_pSpriteList;
	int							m_iSpriteCount;
	int							m_iSpriteCountAllRes;
	float						m_flMouseSensitivity;
	int							m_iConcussionEffect; 

public:

	float m_flTime;	   // the current client time
	float m_fOldTime;  // the time at which the HUD was last redrawn
	float m_flTimeDelta; // the difference between flTime and fOldTime
	Vector	m_vecOrigin;
	Vector	m_vecAngles;
	int		m_iKeyBits;
	int		m_iHideHUDDisplay;
	int		m_iFOV;
	int		m_Teamplay;
	int		m_iRes;

private:
	int m_iHudRed;
	int m_iHudGreen;
	int m_iHudBlue;

public:
	int m_iFontHeight;
	unsigned int HudColor() const { return (m_iHudRed << 16) | (m_iHudGreen << 8) | m_iHudBlue; }
	int DrawHudNumber(int x, int y, int iFlags, int iNumber, int r, int g, int b );
	int DrawHudString(int x, int y, int iMaxX, char *szString, int r, int g, int b, int localClient );
	int DrawHudStringReverse( int xpos, int ypos, int iMinX, char *szString, int r, int g, int b, int localClient );
	int DrawHudNumberString( int xpos, int ypos, int iMinX, int iNumber, int r, int g, int b, int localClient );
	int GetNumWidth(int iNumber, int iFlags);

private:
	// the memory for these arrays are allocated in the first call to CHud::VidInit(), when the hud.txt and associated sprites are loaded.
	// freed in ~CHud()
	HSPRITE *m_rghSprites;	/*[HUD_SPRITE_COUNT]*/			// the sprites loaded from hud.txt
	wrect_t *m_rgrcRects;	/*[HUD_SPRITE_COUNT]*/
	char *m_rgszSpriteNames; /*[HUD_SPRITE_COUNT][MAX_SPRITE_NAME_LENGTH]*/

public:
	HSPRITE GetSprite( int index ) 
	{
		return (index < 0) ? 0 : m_rghSprites[index];
	}

	wrect_t& GetSpriteRect( int index )
	{
		return m_rgrcRects[index];
	}

	
	int GetSpriteIndex( const char *SpriteName );	// gets a sprite index, for use in the m_rghSprites[] array

	CHudAmmo	m_Ammo;
	CHudHealth	m_Health;
	CHudGeiger	m_Geiger;
	CHudBattery	m_Battery;
	CHudTrain	m_Train;
	CHudFlashlight m_Flash;
	CHudCrouch m_Crouch;
	CHudMessage m_Message;
	CHudScoreboard m_Scoreboard;
	CHudMOTD    m_MOTD;
	CHudStatusBar    m_StatusBar;
	CHudDeathNotice m_DeathNotice;
	CHudSayText m_SayText;
	CHudMenu	m_Menu;
	CHudAmmoSecondary	m_AmmoSecondary;
	CHudTextMessage m_TextMessage;
	CHudStatusIcons m_StatusIcons;
	CHudISlave m_ISlave;
	CHudButton m_Button;

	void Init( int localClient );
	void VidInit( int localClient );
	void Think( int localClient );
	int Redraw( float flTime, int intermission, int localClient, int iDrawFlags );
	int UpdateClientData( client_data_t *cdata, float time, int localClient );

	~CHud();			// destructor, frees allocated memory

	// user messages
	int MsgFunc_Damage( int localClient, const char *pszName, int iSize, void *pbuf );
	int MsgFunc_GameMode( int localClient, const char *pszName, int iSize, void *pbuf );
	int MsgFunc_HudColor( int localClient, const char *pszName, int iSize, void *pbuf );
	int MsgFunc_Logo( int localClient, const char *pszName,  int iSize, void *pbuf);
	int MsgFunc_ResetHUD( int localClient, const char *pszName,  int iSize, void *pbuf);
	void MsgFunc_InitHUD( int localClient, const char *pszName, int iSize, void *pbuf );
	int MsgFunc_SetFOV( int localClient, const char *pszName,  int iSize, void *pbuf);
	int MsgFunc_Concuss( int localClient, const char *pszName, int iSize, void *pbuf );
	// Screen information
	SCREENINFO	m_scrinfo;

	int	m_iWeaponBits;
	int	m_fPlayerDead;
	int m_iIntermission;

	// sprite indexes
	int m_HUD_number_0;


	void AddHudElem(CHudBase *p);

};

extern CHud gHUD[MAX_LOCAL_CLIENTS];
CHud *HudForClient( int localClient );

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
#ifndef PLAYER_H
#define PLAYER_H

#include "game.h"

#define PLAYER_FATAL_FALL_SPEED		1024// approx 60 feet
#define PLAYER_MAX_SAFE_FALL_SPEED	580// approx 20 feet
#define DAMAGE_FOR_FALL_SPEED		(float) 100 / ( PLAYER_FATAL_FALL_SPEED - PLAYER_MAX_SAFE_FALL_SPEED )// damage per unit per second.
#define PLAYER_MIN_BOUNCE_SPEED		200
#define PLAYER_FALL_PUNCH_THRESHHOLD (float)350 // won't punch player's screen/make scrape noise unless player falling at least this fast.

//
// Player PHYSICS FLAGS bits
//
#define		PFLAG_ONLADDER		( 1<<0 )
#define		PFLAG_ONSWING		( 1<<0 )
#define		PFLAG_ONTRAIN		( 1<<1 )
#define		PFLAG_ONBARNACLE	( 1<<2 )
#define		PFLAG_DUCKING		( 1<<3 )		// In the process of ducking, but totally squatted yet
#define		PFLAG_USING			( 1<<4 )		// Using a continuous entity
#define		PFLAG_OBSERVER		( 1<<5 )		// player is locked in stationary cam mode. Spectators can move, observers can't.

#define EF_TARGET_PLAYER1	0x100
#define EF_TARGET_PLAYER2	0x200

//
// generic player
//
//-----------------------------------------------------
//This is Half-Life player entity
//-----------------------------------------------------
#define CSUITPLAYLIST	4		// max of 4 suit sentences queued up at any time

#define SUIT_GROUP			TRUE
#define	SUIT_SENTENCE		FALSE

#define	SUIT_REPEAT_OK		0
#define SUIT_NEXT_IN_30SEC	30
#define SUIT_NEXT_IN_1MIN	60
#define SUIT_NEXT_IN_5MIN	300
#define SUIT_NEXT_IN_10MIN	600
#define SUIT_NEXT_IN_30MIN	1800
#define SUIT_NEXT_IN_1HOUR	3600

#define CSUITNOREPEAT		32

#define	SOUND_FLASHLIGHT_ON		"items/flashlight1.wav"
#define	SOUND_FLASHLIGHT_OFF	"items/flashlight1.wav"

#define TEAM_NAME_LENGTH	16
#define MAX_SWARM_NODE_HISTORY	11
#define MAX_FAKECLIENT_TRAIL	6
#define PLAYER_HEAD_GROUP		1

enum
{
	COOP_GINA = 1,
	COOP_COLETTE
};

typedef enum
{
	PLAYER_IDLE,
	PLAYER_WALK,
	PLAYER_JUMP,
	PLAYER_SUPERJUMP,
	PLAYER_DIE,
	PLAYER_ATTACK1,
	PLAYER_ATTACK2,
} PLAYER_ANIM;

class CBasePlayer : public CBaseMonster
{
public:
	int					m_iPlayerSound;// the index of the sound list slot reserved for this player
	int					m_iTargetVolume;// ideal sound volume. 
	int					m_iWeaponVolume;// how loud the player's weapon is right now.
	int					m_iExtraSoundTypes;// additional classification for this weapon's sound
	int					m_iWeaponFlash;// brightness of the weapon flash
	float				m_flStopExtraSoundTime;
	
	float				m_flFlashLightTime;	// Time until next battery draw/Recharge
	int					m_iFlashBattery;		// Flashlight Battery Draw

	int					m_afButtonLast;
	int					m_afButtonPressed;
	int					m_afButtonReleased;
	
	edict_t			   *m_pentSndLast;			// last sound entity to modify player room type
	float				m_flSndRoomtype;		// last roomtype set by sound entity
	float				m_flSndRange;			// dist from player to sound entity

	float				m_flFallVelocity;
	
	int					m_rgItems[MAX_ITEMS];
	int					m_fKnownItem;		// True when a new item needs to be added
	int					m_fNewAmmo;			// True when a new item has been added

	unsigned int		m_afPhysicsFlags;	// physics flags - set when 'normal' physics should be revisited or overriden
	float				m_fNextSuicideTime; // the time after which the player can next use the suicide command


// these are time-sensitive things that we keep track of
	float				m_flTimeStepSound;	// when the last stepping sound was made
	float				m_flTimeWeaponIdle; // when to play another weapon idle animation.
	float				m_flSwimTime;		// how long player has been underwater
	float				m_flDuckTime;		// how long we've been ducking
	float				m_flWallJumpTime;	// how long until next walljump

	float				m_flSuitUpdate;					// when to play next suit update
	int					m_rgSuitPlayList[CSUITPLAYLIST];// next sentencenum to play for suit update
	int					m_iSuitPlayNext;				// next sentence slot for queue storage;
	int					m_rgiSuitNoRepeat[CSUITNOREPEAT];		// suit sentence no repeat list
	float				m_rgflSuitNoRepeatTime[CSUITNOREPEAT];	// how long to wait before allowing repeat
	int					m_lastDamageAmount;		// Last damage taken
	float				m_tbdPrev;				// Time-based damage timer

	float				m_flgeigerRange;		// range to nearest radiation source
	float				m_flgeigerDelay;		// delay per update of range msg to client
	int					m_igeigerRangePrev;
	int					m_iStepLeft;			// alternate left/right foot stepping sound
	char				m_szTextureName[CBTEXTURENAMEMAX];	// current texture name we're standing on
	char				m_chTextureType;		// current texture type

	int					m_idrowndmg;			// track drowning damage taken
	int					m_idrownrestored;		// track drowning damage restored

	int					m_bitsHUDDamage;		// Damage bits for the current fame. These get sent to 
												// the hude via the DAMAGE message
	BOOL				m_fInitHUD;				// True when deferred HUD restart msg needs to be sent
	BOOL				m_fGameHUDInitialized;
	int					m_iTrain;				// Train control position
	BOOL				m_fWeapon;				// Set this to FALSE to force a reset of the current weapon HUD info

	EHANDLE				m_pTank;				// the tank which the player is currently controlling,  NULL if no tank
	float				m_fDeadTime;			// the time at which the player died  (used in PlayerDeathThink())

	BOOL			m_fNoPlayerSound;	// a debugging feature. Player makes no sound if this is true. 
	BOOL			m_fLongJump; // does this player have the longjump module?

	float       m_tSneaking;
	int			m_iUpdateTime;		// stores the number of frame ticks before sending HUD update messages
	int			m_iClientHealth;	// the health currently known by the client.  If this changes, send a new
	int			m_iClientBattery;	// the Battery currently known by the client.  If this changes, send a new
	int			m_iHideHUD;		// the players hud weapon info is to be hidden
	int			m_iClientHideHUD;
	int			m_iFOV;			// field of view
	int			m_iClientFOV;	// client's known FOV
	// usable player items 
	CBasePlayerItem	*m_rgpPlayerItems[MAX_ITEM_TYPES];
	CBasePlayerItem *m_pActiveItem;
	CBasePlayerItem *m_pClientActiveItem;  // client version of the active item
	CBasePlayerItem *m_pLastItem;
	// shared ammo slots
	int	m_rgAmmo[MAX_AMMO_SLOTS];
	int	m_rgAmmoLast[MAX_AMMO_SLOTS];

	Vector				m_vecAutoAim;
	Vector				m_vecLastAutoAim;
	BOOL				m_fOnTarget;
	EHANDLE				m_hAutoAimTarget;
	int					m_iDeaths;
	float				m_iRespawnFrames;	// used in PlayerDeathThink() to make sure players can always respawn
	int					m_iShotsFired;
	int					m_iShotsHit;
	int					m_iDamageTaken;
	BOOL				m_fFlashBatteryUpdate;

	int m_lastx, m_lasty;  // These are the previous update's crosshair angles, DON"T SAVE/RESTORE

	int m_nCustomSprayFrames;// Custom clan logo frames for this player
	float	m_flNextDecalTime;// next time this player can spray a decal

	char m_szTeamName[TEAM_NAME_LENGTH];
	int m_iTeamNum;
	int m_piSwarmNodeHistory[MAX_SWARM_NODE_HISTORY];
	int m_iSwarmHistoryIdx;
	Vector m_vecFakeClientTrail[MAX_FAKECLIENT_TRAIL];
	int m_iFakeClientTrailStart;
	int m_iFakeClientTrailEnd;
	BYTE m_rgUnusedTrail[12];
	int m_iFakeClientTrailGoal;
	Vector m_vecFakeClientWaypoint;
	float m_flLastJumpTime;
	BOOL m_fDoubleJumped;
	BYTE m_rgUnusedJump[4];
	int m_afFakeClientFlags;
	int m_afFakeClientConditions;
	EHANDLE m_hFakeClientAttacker;
	Vector m_vecFakeClientOldOrigin;
	float m_flFakeClientForwardMove;
	float m_flFakeClientMaxSpeed;
	float m_flFakeClientLadderDirection;
	float m_flFakeClientMoveRoll;
	float m_flFakeClientLadderTime;
	BOOL m_fFakeClientAttackPaused;
	float m_flNextFakeClientAttack;
	BYTE m_rgUnusedAttack[8];
	EHANDLE m_hFakeClientItem;
	float m_flFakeClientHealthChargerTime;
	float m_flFakeClientRechargeTime;
	float m_flFakeClientRightBlockedTime;
	float m_flFakeClientLeftBlockedTime;
	float m_flNextFakeClientItemSearch;
	int m_iUnusedFakeClient1;
	int m_iUnusedFakeClient2;
	BYTE m_iFakeClientSkill;
	float m_flFakeClientUseTime;
	BYTE m_rgUnusedUse[8];
	float m_flFakeClientChargeTime;
	float m_flFakeClientLadderYaw;
	float m_flFakeClientCoverTime;
	BYTE m_iFakeClientWeapon;
	int m_iUnusedWeapon;
	float m_flFakeClientEnemyLostTime;
	float m_flFakeClientObstacleTime;
	float m_flNextFakeClientSentence;
	Vector m_vecFakeClientAim;
	float m_flNextFakeClientLook;
	BOOL m_fInfiniteAmmo;
	float m_flDefaultGravity;

	virtual void Spawn( void );
	void Pain( void );

//	virtual void Think( void );
	virtual void Jump( void );
	virtual void Duck( void );
	virtual void PreThink( void );
	virtual void PostThink( void );
	virtual Vector GetGunPosition( void );
	virtual int TakeHealth( float flHealth, int bitsDamageType );
	virtual void TraceAttack( entvars_t *pevAttacker, float flDamage, Vector vecDir, TraceResult *ptr, int bitsDamageType);
	virtual int TakeDamage( entvars_t* pevInflictor, entvars_t* pevAttacker, float flDamage, int bitsDamageType);
	virtual void	Killed( entvars_t *pevAttacker, int iGib );
	virtual int BloodColor( void );
	virtual int ISoundMask( void );
	void PlaySentence( const char *pszSentence, float duration, float volume, float attenuation );
	virtual Vector BodyTarget( const Vector &posSrc ) { return Center( ) + pev->view_ofs * RANDOM_FLOAT( 0.5, 1.1 ); };		// position to shoot at
	virtual void StartSneaking( void ) { m_tSneaking = gpGlobals->time - 1; }
	virtual void StopSneaking( void ) { m_tSneaking = gpGlobals->time + 30; }
	virtual BOOL IsSneaking( void ) { return m_tSneaking <= gpGlobals->time; }
	virtual BOOL IsAlive( void ) { return (pev->deadflag == DEAD_NO) && pev->health > 0; }
	virtual BOOL ShouldFadeOnDeath( void ) { return FALSE; }
	virtual	BOOL IsPlayer( void ) { return TRUE; }			// Spectators should return FALSE for this, they aren't "players" as far as game logic is concerned

	virtual BOOL IsNetClient( void ) { return TRUE; }		// Bots should return FALSE for this, they can't receive NET messages
															// Spectators should return TRUE for this
	virtual const char *TeamID( void );
	BOOL IsSameTeam( CBaseEntity *pEntity );
	BOOL IsSameTeam( entvars_t *pevEntity );

	virtual int		Save( CSave &save );
	virtual int		Restore( CRestore &restore );
	void RenewItems(void);
	void PackDeadPlayerItems( void );
	void RemoveAllItems( BOOL removeSuit );
	BOOL SwitchWeapon( CBasePlayerItem *pWeapon );

	// JOHN:  sends custom messages if player HUD data has changed  (eg health, ammo)
	virtual void UpdateClientData( void );
	
	static	TYPEDESCRIPTION m_playerSaveData[];

	// Player is moved across the transition by other means
	virtual int		ObjectCaps( void ) { return CBaseMonster :: ObjectCaps() & ~FCAP_ACROSS_TRANSITION; }
	virtual void	Precache( void );
	BOOL			IsOnLadder( void );
	BOOL			FlashlightIsOn( void );
	void			FlashlightTurnOn( void );
	void			FlashlightTurnOff( void );
	
	void UpdatePlayerSound ( void );
	void DeathSound ( void );

	int Classify ( void );
	void SetAnimation( PLAYER_ANIM playerAnim );
	void SetWeaponAnimType( const char *szExtention );
	BOOL m_fShowScores;
	EHANDLE m_hTargetedEnemy;
	Vector m_vecLastAngle;
	Vector m_vecLastTargetPos;
	EHANDLE m_hTargetingSpot;
	BOOL m_fFirstTargetView;
	EHANDLE m_hUseableHighlight;
	EHANDLE m_hLastUseableItem;
	float m_flNextUseableCheck;
	char m_szAnimExtention[32];

	// custom player functions
	virtual void ImpulseCommands( void );
	void CheatImpulseCommands( int iImpulse );

	void StartDeathCam( void );
	void StartObserver( Vector vecPosition, Vector vecViewAngle );

	void AddPoints( int score, BOOL bAllowNegativeScore );
	void AddPointsToTeam( int score, BOOL bAllowNegativeScore );
	void SendScoreInfo( int destination, edict_t *recipient = NULL );
	void SendScoreInfo( int destination, edict_t *recipient, int playerIndex );
	BOOL AddPlayerItem( CBasePlayerItem *pItem );
	BOOL RemovePlayerItem( CBasePlayerItem *pItem );
	void DropPlayerItem ( char *pszItemName );
	BOOL HasPlayerItem( CBasePlayerItem *pCheckItem );
	BOOL HasNamedPlayerItem( const char *pszItemName );
	BOOL HasWeapons( void );// do I have ANY weapons?
	void SelectPrevItem( int iItem );
	void SelectNextItem( int iItem );
	void SelectLastItem(void);
	void SelectItem(const char *pstr);
	void ItemPreFrame( void );
	void ItemPostFrame( void );
	void GiveNamedItem( const char *szName );
	void EnableControl(BOOL fControl);
	void SetDefaultGravity( float gravity );

	int  GiveAmmo( int iAmount, char *szName, int iMax );
	void SendAmmoUpdate(void);

	void WaterMove( void );
	void CheckWaterJump( void );
	void PlayerDeathThink( void );
	void InitFakeClient( void );
	void FakeClientThink( void );
	void FakeClientUse( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );
	void FakeClientTouch( CBaseEntity *pOther );
	void PlayerUse( void );

	void CheckSuitUpdate();
	void SetSuitUpdate(char *name, int fgroup, int iNoRepeat);
	void UpdateGeigerCounter( void );
	void CheckTimeBasedDamage( void );
	void UpdateStepSound( void );
	void PlayStepSound(int step, float fvol);

	BOOL FBecomeProne ( void );
	void BarnacleVictimBitten ( entvars_t *pevBarnacle );
	void BarnacleVictimReleased ( void );
	void InitInfiniteAmmo( BOOL fFallback, BOOL *pRulesAmmo = NULL );
	static int GetAmmoIndex(const char *psz);
	int AmmoInventory( int iAmmoIndex );
	int Illumination( void );

	void ResetAutoaim( void );
	virtual Vector GetAutoaimVector( float flDelta );
	virtual Vector GetAutoaimVectorOld( float flDelta );
	Vector AutoaimDeflection( Vector &vecSrc, float flDist, float flDelta  );
	void LocalClientViewChanged( int iPlayer, float *pAngles, const float *pTargetPosition );
	void ClearTargetedEnemy( void );
	void ClearTarget( void );

	void ForceClientDllUpdate( void );  // Forces all client .dll specific data to be resent to client.

	void DeathMessage( entvars_t *pevKiller );

	void SetCustomDecalFrames( int nFrames );
	int GetCustomDecalFrames( void );

private:
	void SetMinimumAmmo( const char *pszAmmo, int iCount );
	void GiveInfiniteAmmo( void );
	void SetFakeClientWeapon( CBasePlayerItem *pWeapon );
	void SetFakeClientSkill( void );
	float FakeClientChangeYaw( float flSpeed );
	BOOL FakeClientHasPrimaryAmmo( CBasePlayerItem *pItem );
	BOOL FakeClientTakeDamage( entvars_t *pevInflictor, entvars_t *pevAttacker, float flDamage, int bitsDamageType );
	void FakeClientKilled( void );
	void FakeClientFindEscape( const Vector &vecThreat, float flDistance );
	void FakeClientEscapeRoute( const Vector &vecGoal );
	BOOL FakeClientCanJump( void );
	BOOL FakeClientCanDuck( void );
	void FakeClientClimbLadder( void );
	BOOL FakeClientFollowTarget( float flMoved, float flTurn );
	BOOL FakeClientCanMoveLeft( void );
	BOOL FakeClientCanMoveRight( void );
	void FakeClientFindItem( void );
	int FakeClientYawError( const Vector &vecDir );
	BOOL FakeClientItemVisible( const Vector &vecOrigin );
	CBasePlayerItem *FakeClientFindWeapon( int iId );
	void FakeClientUseButton( void );
	void FakeClientSwimOut( void );
	BOOL FakeClientForwardBlocked( TraceResult *ptr );
	void FakeClientTurnFromWall( TraceResult *ptr );
	void FakeClientFollowRoute( float flExpectedMove, float flMoved, float flTurn );
	void FakeClientMoveToWaypoint( float flMoved, float flSlowDown );
	void FakeClientEscapeBackwards( void );
	void FakeClientRecordTrail( void );
	BOOL FakeClientFindTrail( Vector &vecGoal );
	BOOL FakeClientAdvanceTrail( Vector &vecGoal );
	BOOL FakeClientCanReachTrail( const Vector &vecGoal );
	BOOL FakeClientAttack( float flTurn );
	void FakeClientAimAtPoint( const Vector &vecDirection );
	Vector FakeClientAimPoint( CBaseEntity *pEnemy );
	BOOL FakeClientFireWeapon( Vector vecTarget );
	BOOL FakeClientRocketClear( const Vector &vecTarget );
	void FakeClientAttackCover( void );
	BOOL FakeClientChooseWeapon( void );
	void FakeClientLook( int iDistance );
	CBaseEntity *FakeClientBestVisibleEnemy( void );
	BOOL FakeClientGetEnemy( void );
	BOOL IsUsingISlaveWeapon( void );
	void AcquireTarget( const Vector &vecSrc, float flDist, float flDelta );
	void CheckUseable( void );
	void SetUseableHighlight( CBaseEntity *pObject );
	Vector AutoaimDeflectionOld( Vector &vecSrc, float flDist, float flDelta );
	void ResetAutoaimOld( void );
};

inline void CBasePlayer::ClearTarget( void )
{
	CBaseEntity *pTarget = m_hTargetedEnemy;
	if ( pTarget )
		ClearBits( pTarget->pev->effects, entindex() == 1 ? EF_TARGET_PLAYER1 : EF_TARGET_PLAYER2 );

	m_hTargetedEnemy = NULL;
	UTIL_Remove( m_hTargetingSpot );
	m_hTargetingSpot = NULL;
	if ( g_engfuncs.pfnSetLocalClientTarget )
		g_engfuncs.pfnSetLocalClientTarget( entindex(), 0 );
}

inline void CBasePlayer::SetMinimumAmmo( const char *pszAmmo, int iCount )
{
	int iAmmo = GetAmmoIndex( pszAmmo );
	if ( iAmmo >= 0 && iAmmo < MAX_AMMO_SLOTS && m_rgAmmo[iAmmo] < iCount )
		m_rgAmmo[iAmmo] = iCount;
}

inline void CBasePlayer::InitInfiniteAmmo( BOOL fFallback, BOOL *pRulesAmmo )
{
	cvar_t *pInfiniteAmmo = GetEngineCVar( "cheat_infammo" );
	BOOL fInfiniteAmmo = pInfiniteAmmo ? pInfiniteAmmo->value > 0 : fFallback;
	if ( pRulesAmmo )
		*pRulesAmmo = fInfiniteAmmo;
	m_fInfiniteAmmo = fInfiniteAmmo;
	if ( m_fInfiniteAmmo )
		GiveInfiniteAmmo();
}

inline void CBasePlayer::GiveInfiniteAmmo( void )
{
	ALERT( at_console, "Infinite Ammo.\n" );
	SetMinimumAmmo( "9mm", 250 );
	SetMinimumAmmo( "ARgrenades", 10 );
	SetMinimumAmmo( "buckshot", 125 );
	SetMinimumAmmo( "357", 36 );
	SetMinimumAmmo( "rockets", 5 );
	SetMinimumAmmo( "bolts", 50 );
	SetMinimumAmmo( "uranium", 100 );
}

extern int gmsgScoreInfo;

inline void CBasePlayer::SendScoreInfo( int destination, edict_t *recipient )
{
	SendScoreInfo( destination, recipient, entindex() );
}

inline void CBasePlayer::SendScoreInfo( int destination, edict_t *recipient, int playerIndex )
{
	MESSAGE_BEGIN( destination, gmsgScoreInfo, NULL, recipient );
		WRITE_BYTE( playerIndex );
		WRITE_SHORT( pev->frags );
		WRITE_SHORT( m_iDeaths );
		WRITE_SHORT( m_iDamageTaken );
		WRITE_SHORT( m_iShotsFired );
		WRITE_SHORT( m_iShotsHit );
	MESSAGE_END();
}

#define AUTOAIM_2DEGREES  0.0348994967025
#define AUTOAIM_5DEGREES  0.08715574274766
#define AUTOAIM_8DEGREES  0.1391731009601
#define AUTOAIM_10DEGREES 0.1736481776669


extern int	gmsgHudText;
extern BOOL gInitHUD;

#endif // PLAYER_H

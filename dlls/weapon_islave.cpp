#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "player.h"
#include "weapons.h"
#include "effects.h"
#include "gamerules.h"
#include "skill.h"
#include "decals.h"
#include "host.h"
#include "MethodPointerTable.h"

extern int gmsgISlaveHud;
extern int gEvilImpulse101;

void FindHullIntersection( const Vector &vecSrc, TraceResult &tr, float *mins, float *maxs, edict_t *pEntity );

void ISlaveDebug( char *pszName, int value )
{
	ALERT( at_console, "%s %d\n", pszName, value );
}

#define ISLAVE_CHARGE_BEAMS	8
#define ISLAVE_ZAP_BEAMS	4

enum
{
	ISLAVE_IDLE1 = 0,
	ISLAVE_IDLE2,

	ISLAVE_HIT1,
	ISLAVE_MISS1,
	ISLAVE_MISS2,
	ISLAVE_HIT2,
	ISLAVE_MISS3,
	ISLAVE_HIT3,

	ISLAVE_CHARGE,
	ISLAVE_ZAP_READY,
	ISLAVE_ZAP_FIRE,
	ISLAVE_ZAP_CANCEL
};

enum
{
	ISLAVEHUD_IDLE = 0,
	ISLAVEHUD_READY,
	ISLAVEHUD_CHARGING,
	ISLAVEHUD_ARMED
};

const char *g_pISlaveVoiceSounds[] =
{
	"scientist/gibberish01.wav",
	"scientist/gibberish02.wav",
	"scientist/gibberish03.wav",
};

class CWeaponISlave : public CBasePlayerWeapon
{
public:
	void Spawn( void );
	void Precache( void );
	int GetItemInfo( ItemInfo *p );
	int iItemSlot( void ) { return 1; }

	BOOL Deploy( void );
	void Holster( void );
	void PrimaryAttack( void );
	void SecondaryAttack( void );
	void WeaponIdle( void );

	int Save( CSave &save );
	int Restore( CRestore &restore );

	void Smack( void );
	void ZapDone( void );

	int m_iSwing;
	TraceResult m_trHit;

	float m_flZapTime;
	CBeam *m_pBeam[ISLAVE_CHARGE_BEAMS];
	CBeam *m_pZapBeam[ISLAVE_ZAP_BEAMS];
	int m_iBeams;
	float m_flUpdateBeamTime;

	int m_iHudState;

private:
	void SendHudState( int state );

	void StartCharge( void );
	void ArmBeam( int side );
	void BeamGlow( void );
	void ClearBeams( void );

	void FireZap( void );
	Vector ZapSpread( const Vector &vecDir, const Vector &vecSpread );
	void ZapBeam( int side );
	void ZapDamage( TraceResult &tr, float flDamage );
	void CancelZap( void );
};

LINK_ENTITY_TO_CLASS( weapon_islave, CWeaponISlave );

TYPEDESCRIPTION gWeaponISlaveSaveData[] =
{
	DEFINE_FIELD( CWeaponISlave, m_iSwing, FIELD_INTEGER ),
	DEFINE_FIELD( CWeaponISlave, m_flZapTime, FIELD_TIME ),
	DEFINE_FIELD( CWeaponISlave, m_flUpdateBeamTime, FIELD_TIME ),
	DEFINE_FIELD( CWeaponISlave, m_iHudState, FIELD_INTEGER ),
};

IMPLEMENT_SAVERESTORE_TABLE( CWeaponISlave, CBasePlayerWeapon, gWeaponISlaveSaveData );

void CWeaponISlave::Spawn( void )
{
	Precache();

	m_iId = WEAPON_ISLAVE;
	SET_MODEL( ENT(pev), "models/w_crowbar.dol" );

	m_flUpdateBeamTime = 0;
	m_iHudState = ISLAVEHUD_IDLE;
	m_iClip = WEAPON_NOCLIP;

	FallInit();
}

void CWeaponISlave::Precache( void )
{
	PRECACHE_MODEL( "models/v_slave.dol" );
	PRECACHE_MODEL( "models/w_crowbar.dol" );
	PRECACHE_MODEL( "models/p_crowbar.dol" );
	PRECACHE_MODEL( "sprites/lgtning.spz" );

	PRECACHE_SOUND( "debris/zap1.wav" );
	PRECACHE_SOUND( "debris/zap4.wav" );

	PRECACHE_SOUND( "zombie/claw_strike1.wav" );
	PRECACHE_SOUND( "zombie/claw_strike2.wav" );
	PRECACHE_SOUND( "zombie/claw_strike3.wav" );
	PRECACHE_SOUND( "zombie/claw_miss1.wav" );
	PRECACHE_SOUND( "zombie/claw_miss2.wav" );

	PRECACHE_SOUND( "aslave/slv_word5.wav" );
	PRECACHE_SOUND( "aslave/slv_word7.wav" );
	PRECACHE_SOUND( "aslave/slv_word3.wav" );
	PRECACHE_SOUND( "aslave/slv_word4.wav" );

	PRECACHE_SOUND( "scientist/gibberish01.wav" );
	PRECACHE_SOUND( "scientist/gibberish02.wav" );
	PRECACHE_SOUND( "scientist/gibberish03.wav" );

	for ( int i = 0; i < ISLAVE_CHARGE_BEAMS; i++ )
	{
		if ( m_pBeam[i] )
			m_pBeam[i] = NULL;
	}

	m_iBeams = 0;

	for ( int i = 0; i < ISLAVE_ZAP_BEAMS; i++ )
	{
		if ( m_pZapBeam[i] )
			m_pZapBeam[i] = NULL;
	}
}

BOOL EmitISlaveVoice( edict_t *pEntity, int channel, const char *sample, float volume, float attenuation, int flags, int pitch )
{
	if ( !sample )
		return FALSE;

	CBaseEntity *pFirstPlayer = CBaseEntity::Instance( INDEXENT(1) );

	if ( !pFirstPlayer || !pFirstPlayer->IsPlayer() )
		return FALSE;

	CBasePlayer *pPlayer = (CBasePlayer *)pFirstPlayer;

	if ( !(pPlayer->m_iHideHUD & HIDEHUD_WEAPON_SELECTION) )
		return FALSE;

	if ( !(strstr( sample, "scientist" ) || strstr( sample, "!SC" ) ||
		   strstr( sample, "barney" ) || strstr( sample, "!BA" )) ||
		 strstr( sample, "pain" ) || strstr( sample, "scream" ) )
		return FALSE;

	EMIT_SOUND_DYN2( pEntity, channel, g_pISlaveVoiceSounds[RANDOM_LONG(0, 2)], volume, attenuation, flags, pitch );

	return TRUE;
}

int CWeaponISlave::GetItemInfo( ItemInfo *p )
{
	p->pszName = STRING(pev->classname);
	p->pszAmmo1 = NULL;
	p->iMaxAmmo1 = -1;
	p->pszAmmo2 = NULL;
	p->iMaxAmmo2 = -1;
	p->iMaxClip = WEAPON_NOCLIP;
	p->iSlot = 0;
	p->iPosition = 2;
	p->iId = WEAPON_ISLAVE;
	p->iWeight = -1;

	return 1;
}

void CWeaponISlave::SendHudState( int state )
{
	m_iHudState = state;

	MESSAGE_BEGIN( MSG_ONE, gmsgISlaveHud, NULL, m_pPlayer->pev );
		WRITE_BYTE( m_iHudState );
	MESSAGE_END();
}

BOOL CWeaponISlave::Deploy( void )
{
	m_pPlayer->m_iFOV = 120;
	m_pPlayer->m_iHideHUD |= HIDEHUD_WEAPON_SELECTION;
	m_pPlayer->m_iHideHUD |= HIDEHUD_HEALTH;

	SendHudState( ISLAVEHUD_IDLE );

	return DefaultDeploy( "models/v_slave.dol", NULL, ISLAVE_IDLE1, "crowbar" );
}

void CWeaponISlave::Holster( void )
{
	if ( gEvilImpulse101 )
	{
		m_pPlayer->m_iHideHUD &= ~HIDEHUD_WEAPON_SELECTION;
		m_pPlayer->m_iHideHUD &= ~HIDEHUD_HEALTH;
		m_pPlayer->m_iFOV = 90;
	}

	m_pPlayer->m_flNextAttack = gpGlobals->time + 0.5f;

	ClearBeams();
	m_flZapTime = 0;
	SendHudState( ISLAVEHUD_IDLE );

	m_pPlayer->pev->viewmodel = 0;
	m_pPlayer->pev->weaponmodel = 0;
}

void CWeaponISlave::StartCharge( void )
{
	m_flZapTime = gpGlobals->time + 1.3f;
	SendWeaponAnim( ISLAVE_CHARGE );

	Vector vecSrc = m_pPlayer->GetGunPosition();

	if ( host_numclients == 1 )
	{
		MESSAGE_BEGIN( MSG_PVS, SVC_TEMPENTITY, vecSrc );
			WRITE_BYTE( TE_DLIGHT );
			WRITE_COORD( vecSrc.x );
			WRITE_COORD( vecSrc.y );
			WRITE_COORD( vecSrc.z );
			WRITE_BYTE( 12 );
			WRITE_BYTE( 255 );
			WRITE_BYTE( 180 );
			WRITE_BYTE( 96 );
			WRITE_BYTE( 13 );
			WRITE_BYTE( 0 );
		MESSAGE_END();
	}

	SendHudState( ISLAVEHUD_CHARGING );
	m_flUpdateBeamTime = gpGlobals->time;
}

void CWeaponISlave::ArmBeam( int side )
{
	if ( m_iBeams >= ISLAVE_CHARGE_BEAMS )
		return;

	UTIL_MakeVectors( m_pPlayer->pev->v_angle + m_pPlayer->pev->punchangle );
	Vector vecSrc = m_pPlayer->GetGunPosition() + gpGlobals->v_up * 36 + gpGlobals->v_right * side * 16 + gpGlobals->v_forward * 32;

	TraceResult tr;
	float flDist = 1;

	for ( int i = 0; i < 3; i++ )
	{
		Vector vecAim = gpGlobals->v_right * side * RANDOM_FLOAT(0, 1)
			+ gpGlobals->v_up * RANDOM_FLOAT(-1, 1);

		TraceResult tr1;
		UTIL_TraceLine( vecSrc, vecSrc + vecAim * 512, dont_ignore_monsters, ENT(pev), &tr1 );

		if ( tr1.flFraction < flDist )
		{
			tr = tr1;
			flDist = tr.flFraction;
		}
	}

	if ( flDist == 1 )
		return;

	CBeam *pBeam = CBeam::BeamCreate( "sprites/lgtning.spz", 30 );
	m_pBeam[m_iBeams] = pBeam;

	if ( !pBeam )
		return;

	pBeam->PointEntInit( tr.vecEndPos, m_pPlayer->entindex() );
	pBeam->SetEndAttachment( side < 0 ? 2 : 1 );
	pBeam->SetColor( 96, 128, 16 );
	pBeam->SetBrightness( 64 );
	pBeam->SetNoise( 80 );
	pBeam->pev->spawnflags |= SF_BEAM_TEMPORARY;

	m_iBeams++;
}

void CWeaponISlave::BeamGlow( void )
{
	int b = m_iBeams * 32;

	if ( b > 255 )
		b = 255;

	for ( int i = 0; i < m_iBeams; i++ )
	{
		if ( m_pBeam[i]->GetBrightness() != 255 )
			m_pBeam[i]->SetBrightness( b );
	}
}

void CWeaponISlave::ClearBeams( void )
{
	for ( int i = 0; i < ISLAVE_CHARGE_BEAMS; i++ )
	{
		if ( m_pBeam[i] )
		{
			UTIL_Remove( m_pBeam[i] );
			m_pBeam[i] = NULL;
		}
	}

	m_iBeams = 0;
	pev->skin = 0;

	for ( int i = 0; i < ISLAVE_ZAP_BEAMS; i++ )
	{
		if ( m_pZapBeam[i] )
		{
			UTIL_Remove( m_pZapBeam[i] );
			m_pZapBeam[i] = NULL;
		}
	}

	STOP_SOUND( ENT(pev), CHAN_WEAPON, "debris/zap4.wav" );
}

void CWeaponISlave::FireZap( void )
{
	SendWeaponAnim( ISLAVE_ZAP_FIRE );
	m_flNextSecondaryAttack = gpGlobals->time + 1;
	m_flTimeWeaponIdle = gpGlobals->time + 5;

	ZapBeam( 1 );
	ZapBeam( -1 );

	for ( int i = 0; i < ISLAVE_CHARGE_BEAMS; i++ )
	{
		if ( m_pBeam[i] )
		{
			UTIL_Remove( m_pBeam[i] );
			m_pBeam[i] = NULL;
		}
	}

	m_iBeams = 0;
	pev->skin = 0;
	m_flZapTime = 0;

	SetThink( &CWeaponISlave::ZapDone );
	pev->nextthink = gpGlobals->time + 0.3f;
}

void CWeaponISlave::ZapDone( void )
{
	m_iHudState = ISLAVEHUD_IDLE;
	ClearBeams();
}

Vector CWeaponISlave::ZapSpread( const Vector &vecDir, const Vector &vecSpread )
{
	Vector vecForward, vecRight, vecUp;
	g_engfuncs.pfnAngleVectors( vecDir, vecForward, vecRight, vecUp );

	float x, y;

	do
	{
		x = RANDOM_FLOAT(-0.5, 0.5) + RANDOM_FLOAT(-0.5, 0.5);
		y = RANDOM_FLOAT(-0.5, 0.5) + RANDOM_FLOAT(-0.5, 0.5);
	}
	while ( x*x + y*y > 1 );

	return vecDir + vecRight * x * vecSpread.x + vecUp * y * vecSpread.y;
}

void CWeaponISlave::ZapDamage( TraceResult &tr, float flDamage )
{
	CBaseEntity *pEntity = Instance( tr.pHit );

	if ( !pEntity || !pEntity->pev->takedamage || m_pPlayer->pev->deadflag != DEAD_NO )
		return;

	ClearMultiDamage();
	pEntity->TraceAttack( m_pPlayer->pev, flDamage, gpGlobals->v_forward, &tr, DMG_SHOCK );
	ApplyMultiDamage( m_pPlayer->pev, m_pPlayer->pev );

	if ( !pEntity->IsPlayer() && m_pPlayer->pev->deadflag == DEAD_NO )
		m_pPlayer->TakeHealth( (100 - m_pPlayer->pev->health) * 0.1f, DMG_GENERIC );

	if ( g_pGameRules->FPlayerCanTakeDamage( m_pPlayer, pEntity ) )
		m_pPlayer->m_iShotsHit++;
}

void CWeaponISlave::ZapBeam( int side )
{
	Vector vecSrc = m_pPlayer->GetGunPosition();
	UTIL_MakeVectors( m_pPlayer->pev->v_angle + m_pPlayer->pev->punchangle );
	Vector vecAim = gpGlobals->v_forward;

	if ( side < 0 )
		vecAim = ZapSpread( vecAim, VECTOR_CONE_5DEGREES );

	TraceResult tr;
	UTIL_TraceLine( vecSrc, vecSrc + vecAim * 8192, dont_ignore_monsters, m_pPlayer->edict(), &tr );

	int iBeam = side > 0;
	CBeam *pBeam = CBeam::BeamCreate( "sprites/lgtning.spz", 50 );
	m_pZapBeam[iBeam] = pBeam;

	if ( !pBeam )
		return;

	float flCharge = (1.3f - fabs( m_flZapTime - gpGlobals->time )) / 1.3f;

	if ( flCharge > 1 || m_iHudState == ISLAVEHUD_ARMED )
		flCharge = 1;

	float flDamage = gSkillData.plrDmgISlaveZap * flCharge * 0.5f;

	pBeam->PointEntInit( tr.vecEndPos, m_pPlayer->entindex() );
	pBeam->SetEndAttachment( side < 0 ? 2 : 1 );
	pBeam->SetColor( 180, 255, 96 );
	pBeam->SetBrightness( flCharge * 255 );
	pBeam->SetNoise( 20 );
	pBeam->pev->spawnflags |= SF_BEAM_TEMPORARY;

	m_pPlayer->m_iShotsFired++;

	if ( flCharge >= 0.95f )
	{
		TraceResult tr2;
		Vector vecSpread = ZapSpread( gpGlobals->v_forward, VECTOR_CONE_15DEGREES );
		UTIL_TraceLine( vecSrc, vecSrc + vecSpread * 8192, dont_ignore_monsters, m_pPlayer->edict(), &tr2 );

		m_pPlayer->m_iShotsFired++;
		ZapDamage( tr2, flDamage );

		CBeam *pExtraBeam = CBeam::BeamCreate( "sprites/lgtning.spz", 65 );
		m_pZapBeam[iBeam + 2] = pExtraBeam;

		if ( pExtraBeam )
		{
			pExtraBeam->PointEntInit( tr2.vecEndPos, m_pPlayer->entindex() );
			pExtraBeam->SetEndAttachment( side < 0 ? 2 : 1 );
			pExtraBeam->SetColor( 130, 255, 70 );
			pExtraBeam->SetBrightness( 255 );
			pExtraBeam->SetNoise( 30 );
			pExtraBeam->pev->spawnflags |= SF_BEAM_TEMPORARY;

			UTIL_DecalTrace( &tr2, RANDOM_LONG(DECAL_BIGSHOT1, DECAL_BIGSHOT5) );
		}
	}

	ZapDamage( tr, flDamage );

	if ( g_pGameRules->IsCoOp() || g_pGameRules->IsMultiplayer() )
	{
		int iPlayer = g_pGameRules->IsCoOp() && host_numclients == 1 ? m_pPlayer->m_iTeamNum : m_pPlayer->entindex();
		m_pPlayer->SendScoreInfo( MSG_ALL, NULL, iPlayer );
	}

	UTIL_DecalTrace( &tr, RANDOM_LONG(DECAL_BIGSHOT1, DECAL_BIGSHOT5) );
}

void CWeaponISlave::CancelZap( void )
{
	m_flNextSecondaryAttack = gpGlobals->time + 1.5f;
	m_flZapTime = 0;

	SendHudState( ISLAVEHUD_IDLE );
	SendWeaponAnim( ISLAVE_ZAP_CANCEL );
	ClearBeams();
}

void CWeaponISlave::PrimaryAttack( void )
{
	UTIL_MakeVectors( m_pPlayer->pev->v_angle );
	Vector vecSrc = m_pPlayer->GetGunPosition();
	Vector vecEnd = vecSrc + gpGlobals->v_forward * 32;

	ClearBeams();

	if ( m_iHudState )
		SendHudState( ISLAVEHUD_IDLE );

	m_flZapTime = 0;

	TraceResult tr;
	UTIL_TraceLine( vecSrc, vecEnd, dont_ignore_monsters, m_pPlayer->edict(), &tr );

	if ( tr.flFraction >= 1 )
	{
		UTIL_TraceHull( vecSrc, vecEnd, dont_ignore_monsters, head_hull, m_pPlayer->edict(), &tr );

		if ( tr.flFraction < 1 )
		{
			CBaseEntity *pHit = Instance( tr.pHit );

			if ( !pHit || pHit->IsBSPModel() )
				FindHullIntersection( vecSrc, tr, VEC_DUCK_HULL_MIN, VEC_DUCK_HULL_MAX, m_pPlayer->edict() );

			vecEnd = tr.vecEndPos;
		}
	}

	if ( tr.flFraction >= 1 )
	{
		m_flNextPrimaryAttack = gpGlobals->time + 0.6f;

		switch ( m_iSwing )
		{
		case 0:
			SendWeaponAnim( ISLAVE_MISS1 );
			break;

		case 1:
			SendWeaponAnim( ISLAVE_MISS2 );
			break;

		case 2:
			SendWeaponAnim( ISLAVE_MISS3 );
			m_flNextPrimaryAttack = gpGlobals->time + 0.75f;
			break;

		default:
			SendWeaponAnim( ISLAVE_MISS1 );
			m_iSwing = 0;
			break;
		}

		switch ( RANDOM_LONG(0, 1) )
		{
		case 0:
			EMIT_SOUND_DYN( m_pPlayer->edict(), CHAN_WEAPON, "zombie/claw_miss1.wav", 1, ATTN_NORM, 0, 94 + RANDOM_LONG(0, 15) );
			break;

		case 1:
			EMIT_SOUND_DYN( m_pPlayer->edict(), CHAN_WEAPON, "zombie/claw_miss2.wav", 1, ATTN_NORM, 0, 94 + RANDOM_LONG(0, 15) );
			break;
		}
	}
	else
	{
		m_flNextPrimaryAttack = gpGlobals->time + 0.4f;

		CBaseEntity *pEntity = Instance( tr.pHit );

		if ( !pEntity )
			return;

		switch ( m_iSwing )
		{
		case 0:
			SendWeaponAnim( ISLAVE_HIT1 );
			break;

		case 1:
			SendWeaponAnim( ISLAVE_HIT2 );
			break;

		case 2:
			SendWeaponAnim( ISLAVE_HIT3 );
			m_flNextPrimaryAttack = gpGlobals->time + 0.45f;
			break;

		default:
			SendWeaponAnim( ISLAVE_HIT1 );
			m_iSwing = 0;
			break;
		}

		ClearMultiDamage();
		pEntity->TraceAttack( m_pPlayer->pev, gSkillData.plrDmgISlave, gpGlobals->v_forward, &tr, DMG_CLUB );
		ApplyMultiDamage( m_pPlayer->pev, m_pPlayer->pev );

		if ( !pEntity->IsPlayer() && pEntity->pev->takedamage && m_pPlayer->pev->deadflag == DEAD_NO )
			m_pPlayer->TakeHealth( (100 - m_pPlayer->pev->health) * 0.1f, DMG_GENERIC );

		BOOL fWorld = TRUE;

		if ( pEntity && pEntity->Classify() != CLASS_NONE && pEntity->Classify() != CLASS_MACHINE )
		{
			switch ( RANDOM_LONG(0, 2) )
			{
			case 0:
				EMIT_SOUND_DYN( m_pPlayer->edict(), CHAN_ITEM, "zombie/claw_strike1.wav", 1, ATTN_NORM, 0, 98 + RANDOM_LONG(0, 3) );
				break;

			case 1:
				EMIT_SOUND_DYN( m_pPlayer->edict(), CHAN_ITEM, "zombie/claw_strike2.wav", 1, ATTN_NORM, 0, 98 + RANDOM_LONG(0, 3) );
				break;

			case 2:
				EMIT_SOUND_DYN( m_pPlayer->edict(), CHAN_ITEM, "zombie/claw_strike3.wav", 1, ATTN_NORM, 0, 98 + RANDOM_LONG(0, 3) );
				break;
			}

			fWorld = FALSE;
		}

		if ( fWorld )
		{
			switch ( RANDOM_LONG(0, 2) )
			{
			case 0:
				EMIT_SOUND_DYN( m_pPlayer->edict(), CHAN_ITEM, "zombie/claw_strike1.wav", 1, ATTN_NORM, 0, 98 + RANDOM_LONG(0, 3) );
				break;

			case 1:
				EMIT_SOUND_DYN( m_pPlayer->edict(), CHAN_ITEM, "zombie/claw_strike2.wav", 1, ATTN_NORM, 0, 98 + RANDOM_LONG(0, 3) );
				break;

			case 2:
				EMIT_SOUND_DYN( m_pPlayer->edict(), CHAN_ITEM, "zombie/claw_strike3.wav", 1, ATTN_NORM, 0, 98 + RANDOM_LONG(0, 3) );
				break;
			}
		}

		m_trHit = tr;
		SetThink( &CWeaponISlave::Smack );
		pev->nextthink = gpGlobals->time + 0.2f;

		m_pPlayer->m_iWeaponVolume = 512;
	}

	m_pPlayer->SetAnimation( PLAYER_ATTACK1 );

	m_iSwing++;
	if ( m_iSwing >= 3 )
		m_iSwing = 0;

	m_flNextPrimaryAttack = gpGlobals->time + 0.3f;
}

void CWeaponISlave::SecondaryAttack( void )
{
	if ( m_flZapTime == 0 )
	{
		StartCharge();
		return;
	}

	if ( m_flZapTime <= gpGlobals->time )
	{
		if ( m_iHudState != ISLAVEHUD_READY )
		{
			CancelZap();
			return;
		}

		SendHudState( ISLAVEHUD_ARMED );
		m_flZapTime = gpGlobals->time + 0.5f;
		SendWeaponAnim( ISLAVE_ZAP_READY );
	}

	m_pPlayer->pev->velocity.x = 0;
	m_pPlayer->pev->velocity.y = 0;

	if ( m_iHudState == ISLAVEHUD_CHARGING && m_flZapTime - gpGlobals->time <= 0.65f )
		SendHudState( ISLAVEHUD_READY );

	if ( m_flUpdateBeamTime < gpGlobals->time )
	{
		ArmBeam( 1 );
		ArmBeam( -1 );
		BeamGlow();

		EMIT_SOUND_DYN( m_pPlayer->edict(), CHAN_WEAPON, "debris/zap4.wav", 1, ATTN_NORM, 0, 100 + m_iBeams * 10 );
		UTIL_SetActuator( m_pPlayer, 1, RANDOM_LONG(125, 175), RANDOM_LONG(25, 35) );

		m_flUpdateBeamTime = gpGlobals->time + 0.15f;
	}

	m_pPlayer->SetAnimation( PLAYER_ATTACK2 );
}

void CWeaponISlave::WeaponIdle( void )
{
	m_pPlayer->GetAutoaimVector( AUTOAIM_10DEGREES );

	if ( m_flZapTime )
	{
		FireZap();
		SendHudState( ISLAVEHUD_IDLE );
		return;
	}

	if ( gpGlobals->time < m_flTimeWeaponIdle )
		return;

	switch ( RANDOM_LONG(0, 3) )
	{
	case 0:
		EMIT_SOUND_DYN( m_pPlayer->edict(), CHAN_WEAPON, "aslave/slv_word5.wav", RANDOM_FLOAT(0.3, 0.8), ATTN_NORM, 0, PITCH_NORM );
		break;

	case 1:
		EMIT_SOUND_DYN( m_pPlayer->edict(), CHAN_WEAPON, "aslave/slv_word7.wav", RANDOM_FLOAT(0.3, 0.8), ATTN_NORM, 0, PITCH_NORM );
		break;

	case 2:
		EMIT_SOUND_DYN( m_pPlayer->edict(), CHAN_WEAPON, "aslave/slv_word3.wav", RANDOM_FLOAT(0.3, 0.8), ATTN_NORM, 0, PITCH_NORM );
		break;

	case 3:
		EMIT_SOUND_DYN( m_pPlayer->edict(), CHAN_WEAPON, "aslave/slv_word4.wav", RANDOM_FLOAT(0.3, 0.8), ATTN_NORM, 0, PITCH_NORM );
		break;
	}

	if ( RANDOM_LONG(0, 1) == 0 )
	{
		SendWeaponAnim( ISLAVE_IDLE1 );
		m_flTimeWeaponIdle = gpGlobals->time + RANDOM_FLOAT(8, 15);
	}
	else
	{
		SendWeaponAnim( ISLAVE_IDLE2 );
		m_flTimeWeaponIdle = gpGlobals->time + RANDOM_FLOAT(10, 20);
	}
}

void CWeaponISlave::Smack( void )
{
	CBaseEntity *pEntity = Instance( m_trHit.pHit );

	if ( pEntity )
	{
		if ( pEntity->Classify() == CLASS_NONE || pEntity->Classify() == CLASS_MACHINE )
			UTIL_SetActuator( m_pPlayer, 1, 170, 25 );
		else
			UTIL_SetActuator( m_pPlayer, 1, 120, 50 );
	}
	else if ( m_trHit.flFraction != 1 )
		UTIL_SetActuator( m_pPlayer, 1, 120, 50 );
}

void RegisterWeaponISlaveMethods()
{
	RegisterMethodPointer("333", &CWeaponISlave::Smack);
	RegisterMethodPointer("334", &CWeaponISlave::ZapDone);
}

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "effects.h"
#include "weapons.h"
#include "skill.h"
#include "host.h"
#include "MethodPointerTable.h"

#define SF_COLLAR_REPEAT	1
#define COLLAR_MAX_BEAMS	12
#define COLLAR_ARM_BEAMS	9

class CISlaveCollar : public CBaseToggle
{
public:
	void Spawn( void );
	void Precache( void );
	void Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );

	int Save( CSave &save );
	int Restore( CRestore &restore );

	void ZapThink( void );
	void ResetThink( void );
	void DoneThink( void );

	CBeam *m_pBeam[COLLAR_MAX_BEAMS];
	int m_iBeams;
	float m_flNextUse;
	BOOL m_fCollarOn;

private:
	void PowerUp( void );
	void ArmBeam( int side );
	void BeamGlow( void );
	void WackBeam( int side, CBaseEntity *pEntity );
	void ZapBeam( int side );
	void ClearBeams( void );
	void ClearArmBeams( void );
};

LINK_ENTITY_TO_CLASS( item_slave_collar, CISlaveCollar );

TYPEDESCRIPTION gISlaveCollarSaveData[] =
{
	DEFINE_ARRAY( CISlaveCollar, m_pBeam, FIELD_CLASSPTR, COLLAR_MAX_BEAMS ),
	DEFINE_FIELD( CISlaveCollar, m_iBeams, FIELD_INTEGER ),
	DEFINE_FIELD( CISlaveCollar, m_flNextUse, FIELD_TIME ),
	DEFINE_FIELD( CISlaveCollar, m_fCollarOn, FIELD_BOOLEAN ),
};

IMPLEMENT_SAVERESTORE_TABLE( CISlaveCollar, CBaseToggle, gISlaveCollarSaveData );

void CISlaveCollar::Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value )
{
	if ( gpGlobals->time < m_flNextUse )
		return;

	if ( (pev->spawnflags & SF_COLLAR_REPEAT) && m_fCollarOn )
	{
		ClearBeams();
		m_fCollarOn = FALSE;

		SetThink( NULL );
		pev->nextthink = gpGlobals->time;
	}
	else
	{
		PowerUp();

		SetThink( &CISlaveCollar::ZapThink );
		pev->nextthink = gpGlobals->time + 2;

		m_fCollarOn = TRUE;
	}
}

void CISlaveCollar::PowerUp( void )
{
	UTIL_MakeAimVectors( pev->angles );

	if ( host_numclients == 1 && !m_iBeams )
	{
		Vector vecLight = pev->origin + gpGlobals->v_forward * 2;

		MESSAGE_BEGIN( MSG_PVS, SVC_TEMPENTITY, vecLight );
			WRITE_BYTE( TE_DLIGHT );
			WRITE_COORD( vecLight.x );
			WRITE_COORD( vecLight.y );
			WRITE_COORD( vecLight.z );
			WRITE_BYTE( 12 );
			WRITE_BYTE( 255 );
			WRITE_BYTE( 180 );
			WRITE_BYTE( 96 );
			WRITE_BYTE( 20 / pev->framerate );
			WRITE_BYTE( 0 );
		MESSAGE_END();
	}

	ArmBeam( 1 );
	ArmBeam( 2 );
	ArmBeam( 3 );
	BeamGlow();

	EMIT_SOUND_DYN( ENT(pev), CHAN_WEAPON, "debris/zap4.wav", 1, ATTN_NORM, 0, 100 + m_iBeams * 10 );
}

void CISlaveCollar::ZapThink( void )
{
	ClearBeams();
	UTIL_MakeAimVectors( pev->angles );

	ZapBeam( 1 );
	ZapBeam( 2 );
	ZapBeam( 3 );

	EMIT_SOUND_DYN( ENT(pev), CHAN_WEAPON, "hassault/hw_shoot1.wav", 1, ATTN_NORM, 0, RANDOM_LONG(130, 160) );

	SetThink( &CISlaveCollar::DoneThink );
	pev->nextthink = gpGlobals->time + 2;
}

void CISlaveCollar::ResetThink( void )
{
	ClearArmBeams();

	EMIT_SOUND_DYN( ENT(pev), CHAN_WEAPON, "hassault/hw_shoot1.wav", 1, ATTN_NORM, 0, RANDOM_LONG(130, 160) );

	SetThink( &CISlaveCollar::DoneThink );
	pev->nextthink = gpGlobals->time + 2;
}

void CISlaveCollar::DoneThink( void )
{
	if ( pev->spawnflags & SF_COLLAR_REPEAT )
	{
		PowerUp();

		SetThink( &CISlaveCollar::ResetThink );
		pev->nextthink = gpGlobals->time + 2;
	}
	else
	{
		ClearBeams();
		m_fCollarOn = FALSE;
	}
}

void CISlaveCollar::Spawn( void )
{
	Precache();

	SET_MODEL( ENT(pev), "models/collar_test.dol" );
	UTIL_SetSize( pev, VEC_HUMAN_HULL_MIN, VEC_HUMAN_HULL_MAX );

	pev->solid = SOLID_BBOX;
	pev->movetype = MOVETYPE_NONE;
	pev->effects = 0;

	DROP_TO_FLOOR( ENT(pev) );

	m_fCollarOn = FALSE;
}

void CISlaveCollar::Precache( void )
{
	PRECACHE_MODEL( "models/collar_test.dol" );
	PRECACHE_MODEL( "sprites/lgtning.spz" );

	PRECACHE_SOUND( "debris/zap1.wav" );
	PRECACHE_SOUND( "debris/zap4.wav" );
	PRECACHE_SOUND( "weapons/electro4.wav" );
	PRECACHE_SOUND( "hassault/hw_shoot1.wav" );

	UTIL_PrecacheOther( "test_effect" );
}

void CISlaveCollar::ArmBeam( int side )
{
	if ( m_iBeams >= COLLAR_MAX_BEAMS )
		return;

	UTIL_MakeAimVectors( pev->angles );
	Vector vecSrc = pev->origin + gpGlobals->v_up * 36 + gpGlobals->v_right * side * 16 + gpGlobals->v_forward * 32;

	TraceResult tr;
	float flDist = 1;

	for ( int i = 0; i < 3; i++ )
	{
		Vector vecAim = gpGlobals->v_right * side * RANDOM_FLOAT(0, 1) + gpGlobals->v_up * RANDOM_FLOAT(-1, 1);

		TraceResult tr1;
		UTIL_TraceLineEx( vecSrc, vecSrc + vecAim * 512, dont_ignore_monsters, ENT(pev), &tr1 );

		if ( tr1.flFraction < flDist )
		{
			tr = tr1;
			flDist = tr.flFraction;
		}
	}

	if ( flDist == 1 )
		return;

	DecalGunshot( &tr, BULLET_PLAYER_CROWBAR );

	CBeam *pBeam = CBeam::BeamCreate( "sprites/lgtning.spz", 30 );
	m_pBeam[m_iBeams] = pBeam;

	if ( !pBeam )
		return;

	Vector vecPos, vecAngles;
	GetAttachment( side - 1, vecPos, vecAngles );

	pBeam->PointsInit( tr.vecEndPos, vecPos );
	pBeam->SetColor( 96, 128, 16 );
	pBeam->SetBrightness( 64 );
	pBeam->SetNoise( 80 );

	m_iBeams++;
}

void CISlaveCollar::BeamGlow( void )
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

void CISlaveCollar::WackBeam( int side, CBaseEntity *pEntity )
{
	if ( m_iBeams >= COLLAR_MAX_BEAMS || !pEntity )
		return;

	CBeam *pBeam = CBeam::BeamCreate( "sprites/lgtning.spz", 30 );
	m_pBeam[m_iBeams] = pBeam;

	if ( !pBeam )
		return;

	Vector vecPos, vecAngles;
	GetAttachment( side - 1, vecPos, vecAngles );

	pBeam->PointsInit( pEntity->Center(), vecPos );
	pBeam->SetColor( 180, 255, 96 );
	pBeam->SetBrightness( 255 );
	pBeam->SetNoise( 80 );

	m_iBeams++;
}

void CISlaveCollar::ZapBeam( int side )
{
	if ( m_iBeams >= COLLAR_MAX_BEAMS )
		return;

	UTIL_MakeVectors( pev->angles );

	Vector vecSrc = pev->origin + gpGlobals->v_up * 36;
	float deflection = 0.01f;
	Vector vecAim = gpGlobals->v_forward + gpGlobals->v_right * side * RANDOM_FLOAT(0, deflection) +
		gpGlobals->v_up * RANDOM_FLOAT(-deflection, deflection);

	TraceResult tr;
	UTIL_TraceLine( vecSrc, vecSrc + vecAim * 1024, dont_ignore_monsters, ENT(pev), &tr );

	CBaseEntity *pEntity = Instance( tr.pHit );

	if ( pEntity && pEntity->pev->takedamage )
	{
		ClearMultiDamage();
		pEntity->TraceAttack( pev, gSkillData.slaveDmgZap, vecAim, &tr, DMG_SHOCK );
		pEntity->TakeDamage( pev, pev, gSkillData.slaveDmgZap, DMG_SHOCK );
	}

	UTIL_TraceLine( vecSrc, vecSrc + vecAim * 1024, ignore_monsters, ENT(pev), &tr );

	CBeam *pBeam = CBeam::BeamCreate( "sprites/lgtning.spz", 50 );
	m_pBeam[COLLAR_MAX_BEAMS - side] = pBeam;

	if ( !pBeam )
		return;

	Vector vecPos, vecAngles;
	GetAttachment( side - 1, vecPos, vecAngles );

	pBeam->PointsInit( tr.vecEndPos, vecPos );
	pBeam->SetColor( 180, 255, 96 );
	pBeam->SetBrightness( 255 );
	pBeam->SetNoise( 20 );

	UTIL_EmitAmbientSound( ENT(pev), tr.vecEndPos, "weapons/electro4.wav", 0.5, ATTN_NORM, 0, RANDOM_LONG(140, 160) );
}

void CISlaveCollar::ClearBeams( void )
{
	for ( int i = 0; i < COLLAR_MAX_BEAMS; i++ )
	{
		if ( m_pBeam[i] )
		{
			UTIL_Remove( m_pBeam[i] );
			m_pBeam[i] = NULL;
		}
	}

	m_iBeams = 0;
	STOP_SOUND( ENT(pev), CHAN_WEAPON, "debris/zap4.wav" );
}

void CISlaveCollar::ClearArmBeams( void )
{
	for ( int i = 0; i < COLLAR_ARM_BEAMS; i++ )
	{
		if ( m_pBeam[i] )
		{
			UTIL_Remove( m_pBeam[i] );
			m_pBeam[i] = NULL;
		}
	}

	m_iBeams = 0;
	STOP_SOUND( ENT(pev), CHAN_WEAPON, "debris/zap4.wav" );
}

void RegisterISlaveCollarMethods()
{
	RegisterMethodPointer("259", &CISlaveCollar::ZapThink);
	RegisterMethodPointer("260", &CISlaveCollar::ResetThink);
	RegisterMethodPointer("261", &CISlaveCollar::DoneThink);
}

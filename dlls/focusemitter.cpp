#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "monsters.h"
#include "effects.h"
#include "weapons.h"
#include "MethodPointerTable.h"

enum
{
	EMITTER_INTACT,
	EMITTER_DAMAGED,
	EMITTER_BROKEN,
	EMITTER_DESTROYED
};

#define EMITTER_CTRL_YAW	0
#define EMITTER_CTRL_PITCH	1

class CFocusEmitter : public CBaseMonster
{
public:
	void	Spawn( void );
	void	Precache( void );
	void	KeyValue( KeyValueData *pkvd );
	void	Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );
	void	SetObjectCollisionBox( void );

	void	TraceAttack( entvars_t *pevAttacker, float flDamage, Vector vecDir, TraceResult *ptr, int bitsDamageType );
	int		TakeDamage( entvars_t *pevInflictor, entvars_t *pevAttacker, float flDamage, int bitsDamageType );
	void	Killed( entvars_t *pevAttacker, int iGib );

	void	DeployThink( void );
	void	DropThink( void );
	void	RotateThink( void );

private:
	void	AimAtTarget( void );
	float	TargetYaw( const Vector &vecDirection );

	EHANDLE		m_hEmitterTarget;
	CBeam		*m_pTargetBeam;
	CBeam		*m_pEmitterBeam;

	float		m_flIdealYaw;
	float		m_flYaw;
	float		m_flYawRemaining;

	float		m_flIdealPitch;
	float		m_flPitch;
	float		m_flPitchRemaining;

	float		m_flTurnCount;
	int			m_iUnused;
	BOOL		m_fDeployed;
	BOOL		m_fRotating;
	BOOL		m_fUsedAgain;

	string_t	m_iszDeployTarget;
	string_t	m_iszDeathTarget;

	int			m_rgUnused[5];
	int			m_iDamageState;
	int			m_iExplosionSprite;
	float		m_flNextTurn;
};

LINK_ENTITY_TO_CLASS( item_focusemitter, CFocusEmitter );

void CFocusEmitter::KeyValue( KeyValueData *pkvd )
{
	if ( FStrEq( pkvd->szKeyName, "deploy_target" ) )
		m_iszDeployTarget = pkvd->szValue && *pkvd->szValue ? ALLOC_STRING( pkvd->szValue ) : 0;
	else if ( FStrEq( pkvd->szKeyName, "death_target" ) )
		m_iszDeathTarget = pkvd->szValue && *pkvd->szValue ? ALLOC_STRING( pkvd->szValue ) : 0;
	else
	{
		CBaseMonster::KeyValue( pkvd );
		return;
	}

	pkvd->fHandled = TRUE;
}

void CFocusEmitter::Spawn( void )
{
	Precache();

	SET_MODEL( ENT(pev), "models/focus_emitter.dol" );
	UTIL_SetSize( pev, Vector( -64, -64, 0 ), Vector( 64, 64, 128 ) );

	pev->solid = SOLID_BBOX;
	pev->movetype = MOVETYPE_NONE;
	pev->effects = 0;
	pev->frame = 0;

	pev->health = pev->max_health = gSkillData.focusHealth;
	pev->takedamage = DAMAGE_YES;
	m_bloodColor = DONT_BLEED;
	pev->deadflag = DEAD_NO;

	m_IdealActivity = ACT_IDLE;
	m_IdealMonsterState = MONSTERSTATE_IDLE;
	pev->flags |= FL_MONSTER;

	InitBoneControllers();

	SetThink( &CFocusEmitter::DropThink );
	pev->nextthink = gpGlobals->time + 0.1f;

	m_flIdealYaw = m_flYaw = 0;
	SetBoneController( EMITTER_CTRL_YAW, 0 );

	m_flIdealPitch = m_flPitch = 0;
	SetBoneController( EMITTER_CTRL_PITCH, 0 );

	m_iDamageState = EMITTER_INTACT;
	m_fUsedAgain = FALSE;
	m_fRotating = FALSE;
	m_fDeployed = FALSE;
	m_MonsterState = MONSTERSTATE_NONE;
}

void CFocusEmitter::Precache( void )
{
	PRECACHE_MODEL( "models/focus_emitter.dol" );
	PRECACHE_MODEL( "sprites/laserbeam.spz" );
	PRECACHE_SOUND( "debris/beamstart5.wav" );

	m_iExplosionSprite = PRECACHE_MODEL( "sprites/fexplo.spz" );
}

void CFocusEmitter::SetObjectCollisionBox( void )
{
	pev->absmin = pev->origin + Vector( -240, -240, 0 );
	pev->absmax = pev->origin + Vector( 240, 240, 480 );
}

void CFocusEmitter::DropThink( void )
{
	if ( DROP_TO_FLOOR( ENT(pev) ) == 0 )
	{
		ALERT( at_error, "Item %s fell out of level at %f,%f,%f", STRING(pev->classname),
			pev->origin.x, pev->origin.y, pev->origin.z );
		UTIL_Remove( this );
	}
}

void CFocusEmitter::DeployThink( void )
{
	DispatchAnimEvents( 0.1f );
	StudioFrameAdvance();

	if ( m_fSequenceFinished )
	{
		if ( m_iDamageState == EMITTER_DESTROYED )
		{
			SetThink( NULL );
			FireTargets( STRING(m_iszDeathTarget), this, this, USE_TOGGLE, 0 );
		}
		else
		{
			pev->sequence = LookupSequence( "idle_open" );
			pev->frame = 0;
			ResetSequenceInfo();

			m_fDeployed = TRUE;
			m_fRotating = TRUE;

			m_pEmitterBeam = CBeam::BeamCreate( "sprites/laserbeam.spz", 30 );
			m_pEmitterBeam->EntsInit( entindex(), entindex() );
			m_pEmitterBeam->SetStartAttachment( 1 );
			m_pEmitterBeam->SetEndAttachment( 2 );

			m_pEmitterBeam->SetColor( 255, 255, 255 );
			m_pEmitterBeam->SetBrightness( 192 );
			m_pEmitterBeam->SetScrollRate( 20 );

			FireTargets( STRING(m_iszDeployTarget), this, this, USE_TOGGLE, 0 );

			SetThink( &CFocusEmitter::RotateThink );
			m_flNextTurn = 0;
			pev->nextthink = gpGlobals->time + 0.1f;

			SetBodygroup( 1, 1 );
		}
	}
	else
	{
		if ( m_iDamageState == EMITTER_DESTROYED )
		{
			MESSAGE_BEGIN( MSG_PVS, SVC_TEMPENTITY, pev->origin );
				WRITE_BYTE( TE_EXPLOSION );
				WRITE_COORD( pev->origin.x + RANDOM_FLOAT( -150, 150 ) );
				WRITE_COORD( pev->origin.y + RANDOM_FLOAT( -150, 150 ) );
				WRITE_COORD( pev->origin.z + RANDOM_FLOAT( 0, 150 ) );
				WRITE_SHORT( g_sModelIndexFireball );
				WRITE_BYTE( 30 + RANDOM_LONG( 0, 29 ) );
				WRITE_BYTE( 12 );
				WRITE_BYTE( TE_EXPLFLAG_NONE );
			MESSAGE_END();

			MESSAGE_BEGIN( MSG_PVS, SVC_TEMPENTITY, pev->origin );
				WRITE_BYTE( TE_SMOKE );
				WRITE_COORD( pev->origin.x + RANDOM_FLOAT( -150, 150 ) );
				WRITE_COORD( pev->origin.y + RANDOM_FLOAT( -150, 150 ) );
				WRITE_COORD( pev->origin.z + RANDOM_FLOAT( 0, 150 ) );
				WRITE_SHORT( g_sModelIndexSmoke );
				WRITE_BYTE( 100 );
				WRITE_BYTE( 10 );
			MESSAGE_END();
		}

		pev->nextthink = gpGlobals->time + 0.1f;
	}
}

float CFocusEmitter::TargetYaw( const Vector &vecDirection )
{
	if ( vecDirection != g_vecZero )
		return UTIL_VecToYaw( vecDirection );

	return pev->angles.y;
}

void CFocusEmitter::AimAtTarget( void )
{
	CBaseEntity *pTarget = m_hEmitterTarget;

	if ( !pTarget )
		return;

	Vector vecStart, vecEnd, vecAngles;
	GetAttachment( 1, vecStart, vecAngles );
	GetAttachment( 2, vecEnd, vecAngles );
	vecStart.z = vecEnd.z;

	Vector vecDirection = pTarget->pev->origin - vecStart;
	m_flIdealYaw = TargetYaw( vecDirection );

	if ( m_flIdealYaw > 360 )
		m_flIdealYaw -= 360;
	else if ( m_flIdealYaw < 0 )
		m_flIdealYaw += 360;

	m_flYawRemaining = UTIL_AngleDiff( m_flIdealYaw, m_flYaw );

	vecAngles = UTIL_VecToAngles( vecDirection );
	m_flIdealPitch = -vecAngles.x;
	m_flPitchRemaining = UTIL_AngleDiff( m_flIdealPitch, m_flPitch );
}

void CFocusEmitter::RotateThink( void )
{
	pev->nextthink = gpGlobals->time + 0.1f;
	DispatchAnimEvents( 0.1f );
	StudioFrameAdvance();

	if ( m_fSequenceFinished )
	{
		if ( m_iDamageState == EMITTER_DESTROYED )
		{
			SetThink( NULL );
			FireTargets( STRING(m_iszDeathTarget), this, this, USE_TOGGLE, 0 );
		}
	}
	else
	{
		if ( m_iDamageState == EMITTER_DESTROYED )
		{
			MESSAGE_BEGIN( MSG_PVS, SVC_TEMPENTITY, pev->origin );
				WRITE_BYTE( TE_EXPLOSION );
				WRITE_COORD( pev->origin.x + RANDOM_FLOAT( -150, 150 ) );
				WRITE_COORD( pev->origin.y + RANDOM_FLOAT( -150, 150 ) );
				WRITE_COORD( pev->origin.z + RANDOM_FLOAT( 0, 150 ) );
				WRITE_SHORT( g_sModelIndexFireball );
				WRITE_BYTE( 30 + RANDOM_LONG( 0, 29 ) );
				WRITE_BYTE( 12 );
				WRITE_BYTE( TE_EXPLFLAG_NONE );
			MESSAGE_END();

			MESSAGE_BEGIN( MSG_PVS, SVC_TEMPENTITY, pev->origin );
				WRITE_BYTE( TE_SMOKE );
				WRITE_COORD( pev->origin.x + RANDOM_FLOAT( -150, 150 ) );
				WRITE_COORD( pev->origin.y + RANDOM_FLOAT( -150, 150 ) );
				WRITE_COORD( pev->origin.z + RANDOM_FLOAT( 0, 150 ) );
				WRITE_SHORT( g_sModelIndexSmoke );
				WRITE_BYTE( 100 );
				WRITE_BYTE( 10 );
			MESSAGE_END();
		}

		pev->nextthink = gpGlobals->time + 0.1f;
	}

	if ( gpGlobals->time < m_flNextTurn )
		return;

	m_flNextTurn = gpGlobals->time + 0.1f;

	if ( m_flIdealYaw == m_flYaw )
	{
		CBaseEntity *pTarget = m_hEmitterTarget;

		if ( pTarget )
		{
			m_pTargetBeam = CBeam::BeamCreate( "sprites/laserbeam.spz", 30 );
			m_pTargetBeam->PointEntInit( pTarget->pev->origin, entindex() );
			m_pTargetBeam->SetEndAttachment( 3 );

			m_pTargetBeam->SetColor( 255, 255, 255 );
			m_pTargetBeam->SetBrightness( 192 );
			m_pTargetBeam->LiveForTime( 1 );
			m_pTargetBeam->SetScrollRate( 20 );

			EMIT_SOUND( ENT(pev), CHAN_VOICE, "debris/beamstart5.wav", VOL_NORM, 0.2f );
			m_flNextTurn = gpGlobals->time + 1.0f;

			FireTargets( STRING(pev->target), this, this, USE_TOGGLE, 0 );

			pTarget = m_hEmitterTarget;
			if ( pTarget )
				pTarget->Use( this, this, USE_TOGGLE, 256 );

			m_hEmitterTarget = NULL;
		}

		return;
	}

	float flYawStep = m_flYawRemaining < 0 ? max( m_flYawRemaining, -5.0f ) : min( m_flYawRemaining, 5.0f );
	m_flYaw += flYawStep;
	m_flYawRemaining -= flYawStep;

	if ( m_flYaw > 360 )
		m_flYaw -= 360;
	else if ( m_flYaw < 0 )
		m_flYaw += 360;

	float flController = m_flYaw - pev->angles.y;
	if ( flController > 360 )
		flController = fmod( flController, 360.0 );

	SetBoneController( EMITTER_CTRL_YAW, flController );

	if ( m_flIdealPitch != m_flPitch )
	{
		float flPitchStep = m_flPitchRemaining < 0 ? max( m_flPitchRemaining, -5.0f ) : min( m_flPitchRemaining, 5.0f );
		m_flPitch += flPitchStep;
		m_flPitchRemaining -= flPitchStep;

		if ( m_flPitch > 360 )
			m_flPitch -= 360;
		else if ( m_flPitch < 0 )
			m_flPitch += 360;

		SetBoneController( EMITTER_CTRL_PITCH, m_flPitch );
	}

	m_flTurnCount += 1;
}

void CFocusEmitter::Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value )
{
	if ( value == USE_AIM_EMITTER )
	{
#if HLGBX_FIXES
		if ( pActivator && FClassnameIs( pActivator->pev, "info_emittertarget" ) )
#else
		if ( FClassnameIs( pActivator->pev, "info_emittertarget" ) )
#endif
		{
			m_hEmitterTarget = pActivator;
			AimAtTarget();
			m_flTurnCount = 5;
		}
	}
	else if ( !m_fDeployed )
	{
		pev->sequence = LookupSequence( "deploy" );
		pev->frame = 0;
		ResetSequenceInfo();

		SetThink( &CFocusEmitter::DeployThink );
		pev->nextthink = gpGlobals->time + 0.1f;
	}
	else if ( !m_fRotating )
	{
		SetThink( &CFocusEmitter::RotateThink );
		m_flNextTurn = 0;
		pev->nextthink = gpGlobals->time + 0.1f;

		m_fRotating = TRUE;
		m_fUsedAgain = FALSE;
	}
	else
		m_fUsedAgain = TRUE;
}

void CFocusEmitter::TraceAttack( entvars_t *pevAttacker, float flDamage, Vector vecDir, TraceResult *ptr, int bitsDamageType )
{
	UTIL_Ricochet( ptr->vecEndPos, RANDOM_FLOAT( 0.5f, 1.5f ) );
	pev->dmgtime = gpGlobals->time;

	if ( !pevAttacker || FClassnameIs( pevAttacker, "monster_alienflyer" ) )
		flDamage = 1;
	else
		flDamage = 0;

	CBaseMonster::TraceAttack( pevAttacker, flDamage, vecDir, ptr, bitsDamageType );
}

int CFocusEmitter::TakeDamage( entvars_t *pevInflictor, entvars_t *pevAttacker, float flDamage, int bitsDamageType )
{
	flDamage = 0;

	if ( pevAttacker && FClassnameIs( pevAttacker, "monster_alienflyer" ) &&
		pevInflictor && FClassnameIs( pevInflictor, "monster_alienflyer" ) && bitsDamageType == 0 )
		flDamage = 1;

	float flThird = pev->max_health * (1.0f / 3.0f);

	if ( pev->health - flDamage < flThird && m_iDamageState < EMITTER_BROKEN )
	{
		pev->sequence = LookupSequence( "broken2" );
		pev->frame = 0;
		ResetSequenceInfo();

		m_iDamageState = EMITTER_BROKEN;
	}
	else if ( pev->health - flDamage < flThird + flThird && m_iDamageState <= EMITTER_INTACT )
	{
		pev->sequence = LookupSequence( "broken1" );
		pev->frame = 0;
		ResetSequenceInfo();

		m_iDamageState = EMITTER_DAMAGED;
	}

	return CBaseMonster::TakeDamage( pevInflictor, pevAttacker, flDamage, bitsDamageType );
}

void CFocusEmitter::Killed( entvars_t *pevAttacker, int iGib )
{
	pev->sequence = LookupSequence( "death" );
	pev->frame = 0;
	ResetSequenceInfo();

	SetThink( &CFocusEmitter::DeployThink );
	pev->nextthink = gpGlobals->time + 0.1f;

	m_iDamageState = EMITTER_DESTROYED;
	pev->takedamage = DAMAGE_NO;
}

void RegisterFocusEmitterMethods( void )
{
	RegisterMethodPointer( "107", &CFocusEmitter::DeployThink );
	RegisterMethodPointer( "108", &CFocusEmitter::DropThink );
	RegisterMethodPointer( "110", &CFocusEmitter::RotateThink );
}

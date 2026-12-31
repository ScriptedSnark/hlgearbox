#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "MethodPointerTable.h"

#define SF_EYESCANNER_LOCKED 1

enum
{
	EYESCANNER_IDLE,
	EYESCANNER_OPENING,
	EYESCANNER_CLOSING
};

class CEyeScanner : public CBaseToggle
{
public:
	void Spawn( void );
	void Precache( void );
	void KeyValue( KeyValueData *pkvd );

	int Save( CSave &save );
	int Restore( CRestore &restore );

	int ObjectCaps( void ) { return FCAP_IMPULSE_USE; }
	void SetObjectCollisionBox( void );

	void Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );
	void Animate( void );

	float m_flStopUseTime;
	CBaseEntity *m_pActivator;

	string_t m_iszLockedTarget;
	string_t m_iszUnlockedTarget;

	int m_iMoving;
	float m_flResetDelay;
	float m_flNextUseTime;
};

TYPEDESCRIPTION gEyeScannerSaveData[] =
{
	DEFINE_FIELD( CEyeScanner, m_flStopUseTime, FIELD_TIME ),
	DEFINE_FIELD( CEyeScanner, m_pActivator, FIELD_CLASSPTR ),
	DEFINE_FIELD( CEyeScanner, m_iszLockedTarget, FIELD_STRING ),
	DEFINE_FIELD( CEyeScanner, m_iszUnlockedTarget, FIELD_STRING ),
	DEFINE_FIELD( CEyeScanner, m_iMoving, FIELD_INTEGER ),
	DEFINE_FIELD( CEyeScanner, m_flResetDelay, FIELD_FLOAT ),
	DEFINE_FIELD( CEyeScanner, m_flNextUseTime, FIELD_TIME ),
};

IMPLEMENT_SAVERESTORE_TABLE( CEyeScanner, CBaseToggle, gEyeScannerSaveData );

void CEyeScanner::KeyValue( KeyValueData *pkvd )
{
	if ( FStrEq( pkvd->szKeyName, "locked_target" ) )
	{
		m_iszLockedTarget = ALLOC_STRING( pkvd->szValue );
		pkvd->fHandled = TRUE;
	}
	else if ( FStrEq( pkvd->szKeyName, "unlocked_target" ) )
	{
		m_iszUnlockedTarget = ALLOC_STRING( pkvd->szValue );
		pkvd->fHandled = TRUE;
	}
	else if ( FStrEq( pkvd->szKeyName, "reset_delay" ) )
	{
		m_flResetDelay = atof( pkvd->szValue );
		pkvd->fHandled = TRUE;
	}
	else
		CBaseToggle::KeyValue( pkvd );
}

void CEyeScanner::Spawn( void )
{
	pev->solid = SOLID_NOT;
	pev->movetype = MOVETYPE_NONE;
	pev->effects = 0;

	pev->frame = 0;
	pev->skin = 0;

	Precache();
	SET_MODEL( edict(), "models/eye_scanner.dol" );

	if ( pev->angles.y == 0 || pev->angles.y == 180 )
		UTIL_SetSize( pev, Vector( -3, -5, 0 ), Vector( 3, 5, 64 ) );
	else
		UTIL_SetSize( pev, Vector( -5, -3, 0 ), Vector( 5, 3, 64 ) );
}

void CEyeScanner::Precache( void )
{
	PRECACHE_MODEL( "models/eye_scanner.dol" );
}

void CEyeScanner::SetObjectCollisionBox( void )
{
	if ( pev->angles.y == 0 || pev->angles.y == 180 )
	{
		pev->absmin = pev->origin + Vector( -3, -5, 0 );
		pev->absmax = pev->origin + Vector( 3, 5, 64 );
	}
	else
	{
		pev->absmin = pev->origin + Vector( -5, -3, 0 );
		pev->absmax = pev->origin + Vector( 5, 3, 64 );
	}
}

void CEyeScanner::Animate( void )
{
	DispatchAnimEvents( 0.1f );
	StudioFrameAdvance();

	if ( m_fSequenceFinished )
	{
		if ( m_iMoving == EYESCANNER_OPENING )
		{
			pev->sequence = LookupSequence( "idle_OPEN" );
			pev->frame = 0;
			ResetSequenceInfo();

			m_iMoving = EYESCANNER_IDLE;
			m_flStopUseTime = gpGlobals->time + 2.5f;
		}
		else if ( m_iMoving == EYESCANNER_CLOSING )
		{
			pev->sequence = LookupSequence( "idle_CLOSED" );
			pev->frame = 0;
			ResetSequenceInfo();

			m_iMoving = EYESCANNER_IDLE;

			SetThink( NULL );
			pev->nextthink = gpGlobals->time;

			return;
		}
	}

	if ( m_iMoving )
		pev->nextthink = gpGlobals->time + 0.1f;
	else
	{
		if ( pev->skin >= 3 )
			pev->skin = 1;
		else
			pev->skin++;

		if ( m_flStopUseTime > gpGlobals->time )
			pev->nextthink = gpGlobals->time + 0.15f;
		else
		{
			pev->skin = 0;
			m_pActivator = NULL;
			pev->nextthink = gpGlobals->time + 0.1f;

			pev->sequence = LookupSequence( "DEACTIVATE" );
			pev->frame = 0;
			ResetSequenceInfo();

			m_iMoving = EYESCANNER_CLOSING;
		}
	}
}

void CEyeScanner::Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value )
{
	if ( m_pActivator || !(m_flNextUseTime < gpGlobals->time) )
		return;

	if ( pActivator && ( pActivator->pev->origin - pev->origin ).Length2D() > 24 )
		return;

	SetThink( &CEyeScanner::Animate );
	pev->nextthink = gpGlobals->time + 0.1f;

	m_pActivator = pActivator;
	m_iMoving = EYESCANNER_OPENING;

	pev->sequence = LookupSequence( "ACTIVATE" );
	pev->frame = 0;
	ResetSequenceInfo();

	m_flNextUseTime = gpGlobals->time + m_flResetDelay;

	if ( FBitSet( pev->spawnflags, SF_EYESCANNER_LOCKED ) && m_pActivator && m_pActivator->IsPlayer() &&
		( !m_sMaster || !UTIL_IsMasterTriggered( m_sMaster, m_pActivator ) ) )
	{
		if ( m_iszLockedTarget )
			FireTargets( STRING(m_iszLockedTarget), m_pActivator, this, USE_TOGGLE, 0 );
	}
	else if ( m_iszUnlockedTarget )
		FireTargets( STRING(m_iszUnlockedTarget), m_pActivator, this, USE_TOGGLE, 0 );
}

void RegisterEyeScannerMethods()
{
	RegisterMethodPointer("106", &CEyeScanner::Animate);
}

LINK_ENTITY_TO_CLASS( item_eyescanner, CEyeScanner );

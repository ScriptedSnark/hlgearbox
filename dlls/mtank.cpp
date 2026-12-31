#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "monsters.h"
#include "effects.h"
#include "weapons.h"
#include "MethodPointerTable.h"

enum
{
	MTANK_IDLE,
	MTANK_FIRE,
	MTANK_ACTIVE,
	MTANK_REVERSE = 4,
	MTANK_DIE
};

#define MTANK_CTRL_PITCH	0
#define MTANK_CTRL_YAW		1

#define MTANK_ATTACH_MUZZLE	0
#define MTANK_ATTACH_EYES	1

class CMTankShell : public CBaseEntity
{
public:
	void Spawn( void );
	void Precache( void );
	int Classify( void ) { return CLASS_NONE; }

	void ExplodeTouch( CBaseEntity *pOther );

	int m_iTrail;
};

LINK_ENTITY_TO_CLASS( monster_tank_shell, CMTankShell );

void CMTankShell::Spawn( void )
{
	Precache();

	pev->movetype = MOVETYPE_FLY;
	pev->solid = SOLID_BBOX;
	pev->gravity = 0.5f;

	SET_MODEL( ENT(pev), "models/tankshell.dol" );
	UTIL_SetOrigin( pev, pev->origin );
	UTIL_SetSize( pev, g_vecZero, g_vecZero );

	SetTouch( &CMTankShell::ExplodeTouch );
}

void CMTankShell::Precache( void )
{
	PRECACHE_MODEL( "models/tankshell.dol" );
	m_iTrail = PRECACHE_MODEL( "sprites/streak.spz" );
}

void CMTankShell::ExplodeTouch( CBaseEntity *pOther )
{
	SetTouch( NULL );
	int contents = UTIL_PointContents( pev->origin );
	SetThink( NULL );

	if ( pev->dmg == 0 )
		pev->dmg = 100;

	MESSAGE_BEGIN( MSG_PVS, SVC_TEMPENTITY, pev->origin );
		WRITE_BYTE( TE_EXPLOSION );
		WRITE_COORD( pev->origin.x );
		WRITE_COORD( pev->origin.y );
		WRITE_COORD( pev->origin.z );

		if ( contents == CONTENTS_WATER )
			WRITE_SHORT( g_sModelIndexWExplosion );
		else
			WRITE_SHORT( g_sModelIndexFireball );

		WRITE_BYTE( 10 );
		WRITE_BYTE( 15 );
		WRITE_BYTE( TE_EXPLFLAG_NONE );
	MESSAGE_END();

	entvars_t *pevAttacker = VARS(pev->owner);
	pev->owner = NULL;

	::RadiusDamage( pev->origin, pev, pevAttacker, pev->dmg, 128, CLASS_NONE, DMG_BLAST | DMG_ALWAYSGIB );
	UTIL_Remove( this );
}

class CMTank : public CBaseMonster
{
public:
	void Spawn( void );
	void Precache( void );
	void KeyValue( KeyValueData *pkvd );

	int Save( CSave &save );
	int Restore( CRestore &restore );

	int Classify( void ) { return CLASS_MACHINE; }
	int BloodColor( void ) { return DONT_BLEED; }
	void GibMonster( void ) {}

	void TraceAttack( entvars_t *pevAttacker, float flDamage, Vector vecDir, TraceResult *ptr, int bitsDamageType );
	int TakeDamage( entvars_t *pevInflictor, entvars_t *pevAttacker, float flDamage, int bitsDamageType );

	void SearchThink( void );
	void ActiveThink( void );
	void DeathThink( void );
	void InitializeThink( void );
	void TankUse( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );

	int m_iMinPitch;
	int m_iBaseTurnRate;
	float m_fTurnRate;
	int m_iOrientation;

	Vector m_vecLastSight;
	float m_flLastSight;
	float m_flMaxWait;

	int m_iSearchSpeed;
	float m_flFireRate;
	float m_flNextFireTime;
	float m_flStartYaw;

	Vector m_vecCurAngles;
	Vector m_vecGoalAngles;

	string_t m_iszSpriteSmoke;
	string_t m_iszSpriteFlash;
	float m_spriteScale;

	int m_iShellDamage;
	int m_iTankRange;

private:
	void Fire( const Vector &vecOrigin, const Vector &vecForward );
	void TankTrace( const Vector &vecStart, const Vector &vecForward, const Vector &vecSpread, TraceResult &tr );

	void SetTankSequence( int sequence );
	BOOL MoveTurret( void );
};

LINK_ENTITY_TO_CLASS( monster_tank, CMTank );

TYPEDESCRIPTION gMTankSaveData[] =
{
	DEFINE_FIELD( CMTank, m_iMinPitch, FIELD_INTEGER ),
	DEFINE_FIELD( CMTank, m_iBaseTurnRate, FIELD_INTEGER ),
	DEFINE_FIELD( CMTank, m_fTurnRate, FIELD_FLOAT ),
	DEFINE_FIELD( CMTank, m_iOrientation, FIELD_INTEGER ),
	DEFINE_FIELD( CMTank, m_vecLastSight, FIELD_POSITION_VECTOR ),
	DEFINE_FIELD( CMTank, m_flLastSight, FIELD_TIME ),
	DEFINE_FIELD( CMTank, m_flMaxWait, FIELD_FLOAT ),
	DEFINE_FIELD( CMTank, m_iSearchSpeed, FIELD_INTEGER ),
	DEFINE_FIELD( CMTank, m_flFireRate, FIELD_FLOAT ),
	DEFINE_FIELD( CMTank, m_flNextFireTime, FIELD_FLOAT ),
	DEFINE_FIELD( CMTank, m_flStartYaw, FIELD_FLOAT ),
	DEFINE_FIELD( CMTank, m_vecCurAngles, FIELD_VECTOR ),
	DEFINE_FIELD( CMTank, m_vecGoalAngles, FIELD_VECTOR ),
	DEFINE_FIELD( CMTank, m_iszSpriteSmoke, FIELD_STRING ),
	DEFINE_FIELD( CMTank, m_iszSpriteFlash, FIELD_STRING ),
	DEFINE_FIELD( CMTank, m_spriteScale, FIELD_FLOAT ),
	DEFINE_FIELD( CMTank, m_iShellDamage, FIELD_INTEGER ),
	DEFINE_FIELD( CMTank, m_iTankRange, FIELD_INTEGER ),
};

IMPLEMENT_SAVERESTORE_TABLE( CMTank, CBaseMonster, gMTankSaveData );

void CMTank::KeyValue( KeyValueData *pkvd )
{
	if ( FStrEq( pkvd->szKeyName, "orientation" ) )
		m_iOrientation = atoi( pkvd->szValue );
	else if ( FStrEq( pkvd->szKeyName, "turnrate" ) )
		m_iBaseTurnRate = atoi( pkvd->szValue );
	else if ( FStrEq( pkvd->szKeyName, "firerate" ) )
		m_flFireRate = atof( pkvd->szValue );
	else if ( FStrEq( pkvd->szKeyName, "spritesmoke" ) )
		m_iszSpriteSmoke = ALLOC_STRING( pkvd->szValue );
	else if ( FStrEq( pkvd->szKeyName, "spriteflash" ) )
		m_iszSpriteFlash = ALLOC_STRING( pkvd->szValue );
	else if ( FStrEq( pkvd->szKeyName, "spritescale" ) )
		m_spriteScale = atof( pkvd->szValue );
	else if ( FStrEq( pkvd->szKeyName, "minpitch" ) )
		m_iMinPitch = atoi( pkvd->szValue );
	else if ( FStrEq( pkvd->szKeyName, "shelldamage" ) )
		m_iShellDamage = atoi( pkvd->szValue );
	else if ( FStrEq( pkvd->szKeyName, "tankrange" ) )
		m_iTankRange = atoi( pkvd->szValue );
	else
	{
		CBaseMonster::KeyValue( pkvd );
		return;
	}

	pkvd->fHandled = TRUE;
}

void CMTank::Spawn( void )
{
	Precache();

	SET_MODEL( ENT(pev), "models/tank.dol" );

	pev->health = 1000;
	pev->nextthink = gpGlobals->time + 1.0f;
	pev->movetype = MOVETYPE_FLY;
	pev->sequence = MTANK_IDLE;
	pev->frame = 0;
	pev->solid = SOLID_SLIDEBOX;
	pev->takedamage = DAMAGE_AIM;

	Vector vecEyes, vecAngles;
	GetAttachment( MTANK_ATTACH_EYES, vecEyes, vecAngles );
	pev->view_ofs = vecEyes - pev->origin;

	pev->mins = Vector( -200, -200, 0 );
	pev->maxs = Vector( 200, 200, 108 );
	UTIL_SetSize( pev, pev->mins, pev->maxs );

	SetBits( pev->flags, FL_MONSTER );
	SetUse( &CMTank::TankUse );

	ResetSequenceInfo();
	SetBoneController( MTANK_CTRL_PITCH, 0 );
	SetBoneController( MTANK_CTRL_YAW, 0 );

	m_flFieldOfView = -1;

	SetThink( &CMTank::InitializeThink );
	pev->nextthink = gpGlobals->time + 0.3f;
}

void CMTank::Precache( void )
{
	PRECACHE_MODEL( "models/tank.dol" );

	if ( m_iszSpriteSmoke )
		PRECACHE_MODEL( (char *)STRING(m_iszSpriteSmoke) );

	if ( m_iszSpriteFlash )
		PRECACHE_MODEL( (char *)STRING(m_iszSpriteFlash) );

	UTIL_PrecacheOther( "monster_tank_shell" );
}

void CMTank::TankUse( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value )
{
}

void CMTank::InitializeThink( void )
{
	SetBoneController( MTANK_CTRL_PITCH, 0 );
	SetBoneController( MTANK_CTRL_YAW, 0 );

	if ( !m_iBaseTurnRate )
		m_iBaseTurnRate = 30;

	if ( !m_flMaxWait )
		m_flMaxWait = 15;

	if ( !m_flFireRate )
		m_flFireRate = 5;

	if ( !m_iTankRange )
		m_iTankRange = 1200;

	m_flStartYaw = pev->angles.y;

	if ( m_iOrientation == 1 )
	{
		pev->idealpitch = 0;
		pev->angles.x = 0;
		SetBits( pev->effects, EF_INVLIGHT );
		pev->angles.y += 180;

		if ( pev->angles.y >= 360 )
			pev->angles.y -= 360;
	}

	m_vecGoalAngles.x = 0;
	m_flLastSight = gpGlobals->time + m_flMaxWait;

	SetThink( &CMTank::SearchThink );
	pev->nextthink = gpGlobals->time + 0.1f;
}

void CMTank::SearchThink( void )
{
	StudioFrameAdvance();
	pev->nextthink = gpGlobals->time + 0.3f;

	CBaseEntity *pEnemy = m_hEnemy;

	if ( pEnemy && !pEnemy->IsAlive() )
		m_hEnemy = NULL;

	if ( !m_hEnemy )
	{
		Look( m_iTankRange );
		m_hEnemy = BestVisibleEnemy();
	}

	if ( m_hEnemy )
		SetThink( &CMTank::ActiveThink );
}

void CMTank::ActiveThink( void )
{
	pev->nextthink = gpGlobals->time + 0.1f;
	StudioFrameAdvance();

	CBaseEntity *pEnemy = m_hEnemy;

	if ( !pEnemy )
	{
		m_flLastSight = gpGlobals->time + m_flMaxWait;
		SetThink( &CMTank::SearchThink );

		return;
	}

	if ( !pEnemy->IsAlive() )
	{
		if ( m_flLastSight == 0 )
			m_flLastSight = gpGlobals->time + 0.5f;
		else if ( m_flLastSight < gpGlobals->time )
		{
			m_hEnemy = NULL;
			m_flLastSight = gpGlobals->time + m_flMaxWait;
			SetThink( &CMTank::SearchThink );

			return;
		}
	}

	Vector vecEye = pev->origin + pev->view_ofs;
	Vector vecTarget = pEnemy->BodyTarget( vecEye );
	vecTarget = pEnemy->Center() + pEnemy->pev->view_ofs;
	BOOL fVisible = FVisible( vecTarget );

	Vector vecDir = vecTarget - vecEye;
	float flDistance = vecDir.Length();
	Vector vecAngles = UTIL_VecToAngles( vecDir );

	if ( fVisible && flDistance <= m_iTankRange )
		m_vecLastSight = vecTarget;
	else
	{
		if ( m_flLastSight == 0 )
			m_flLastSight = gpGlobals->time + 0.5f;
		else if ( m_flLastSight < gpGlobals->time )
		{
			m_hEnemy = NULL;
			m_flLastSight = gpGlobals->time + m_flMaxWait;
			SetThink( &CMTank::SearchThink );

			return;
		}

		fVisible = FALSE;
	}

	UTIL_MakeAimVectors( m_vecCurAngles );

	if ( DotProduct( vecDir.Normalize(), gpGlobals->v_forward ) > 0.866f && gpGlobals->time >= m_flNextFireTime )
	{
		Vector vecMuzzle, vecMuzzleAngles;
		GetAttachment( MTANK_ATTACH_MUZZLE, vecMuzzle, vecMuzzleAngles );

		SetTankSequence( MTANK_FIRE );
		Fire( vecMuzzle, gpGlobals->v_forward );
		m_flNextFireTime = gpGlobals->time + m_flFireRate;
	}
	else
		SetTankSequence( MTANK_ACTIVE );

	if ( fVisible )
	{
		if ( vecAngles.y > 360 )
			vecAngles.y -= 360;
		if ( vecAngles.y < 0 )
			vecAngles.y += 360;

		if ( vecAngles.x < -180 )
			vecAngles.x += 360;
		if ( vecAngles.x > 180 )
			vecAngles.x -= 360;

		if ( m_iOrientation )
		{
			if ( vecAngles.x < -90 )
				vecAngles.x = -90;
			else if ( vecAngles.x > -m_iMinPitch )
				vecAngles.x = -m_iMinPitch;
		}
		else
		{
			if ( vecAngles.x > 90 )
				vecAngles.x = 90;
			else if ( vecAngles.x < m_iMinPitch )
				vecAngles.x = m_iMinPitch;
		}

		m_vecGoalAngles.y = vecAngles.y;
		m_vecGoalAngles.x = vecAngles.x;
	}

	MoveTurret();
}

void CMTank::TankTrace( const Vector &vecStart, const Vector &vecForward, const Vector &vecSpread, TraceResult &tr )
{
	// get circular gaussian spread
	float x, y, z;

	do {
		x = RANDOM_FLOAT(-0.5,0.5) + RANDOM_FLOAT(-0.5,0.5);
		y = RANDOM_FLOAT(-0.5,0.5) + RANDOM_FLOAT(-0.5,0.5);
		z = x*x+y*y;
	} while (z > 1);

	Vector vecDir = vecForward +
		x * vecSpread.x * gpGlobals->v_right +
		y * vecSpread.y * gpGlobals->v_up;
	Vector vecEnd;

	vecEnd = vecStart + vecDir * 4096;
	UTIL_TraceLine( vecStart, vecEnd, dont_ignore_monsters, edict(), &tr );
}

void CMTank::Fire( const Vector &vecOrigin, const Vector &vecForward )
{
	if ( m_iszSpriteSmoke )
	{
		CSprite *pSprite = CSprite::SpriteCreate( STRING(m_iszSpriteSmoke), vecOrigin, TRUE );

		pSprite->AnimateAndDie( RANDOM_FLOAT( 15, 20 ) );
		pSprite->SetTransparency( kRenderTransAlpha, pev->rendercolor.x, pev->rendercolor.y,
			pev->rendercolor.z, 255, kRenderFxNone );
		pSprite->pev->velocity.z = RANDOM_FLOAT( 40, 80 );
		pSprite->SetScale( m_spriteScale );
	}

	if ( m_iszSpriteFlash )
	{
		CSprite *pSprite = CSprite::SpriteCreate( STRING(m_iszSpriteFlash), vecOrigin, TRUE );

		pSprite->AnimateAndDie( 60 );
		pSprite->SetTransparency( kRenderTransAdd, 255, 255, 255, 255, kRenderFxNoDissipation );
		pSprite->SetScale( m_spriteScale );
	}

	edict_t *pentShell = CREATE_ENTITY();

	if ( !pentShell )
		return;

	CMTankShell *pShell = GetClassPtr( (CMTankShell *)VARS(pentShell) );
	pShell->pev->classname = MAKE_STRING("monster_tank_shell");
	pShell->Spawn();

	pShell->pev->origin = vecOrigin;
	pShell->pev->angles = UTIL_VecToAngles( vecForward );
	pShell->pev->angles.x -= 90;

	if ( pShell->pev->angles.x < 0 )
		pShell->pev->angles.x += 360;

	pShell->pev->owner = edict();
	pShell->pev->velocity = vecForward * 900;
	pShell->pev->speed = 900;
	pShell->pev->avelocity.z = 10;
	pShell->pev->dmg = m_iShellDamage;
}

void CMTank::SetTankSequence( int sequence )
{
	if ( pev->sequence == sequence )
		return;

	if ( sequence <= MTANK_IDLE || sequence > MTANK_ACTIVE || (pev->sequence != MTANK_FIRE && pev->sequence != MTANK_ACTIVE) )
		pev->frame = 0;

	pev->sequence = sequence;
	ResetSequenceInfo();

	if ( sequence == MTANK_REVERSE )
	{
		pev->frame = 255;
		pev->framerate = -1;
	}
	else if ( sequence == MTANK_DIE )
		pev->framerate = 1;
}

int CMTank::TakeDamage( entvars_t *pevInflictor, entvars_t *pevAttacker, float flDamage, int bitsDamageType )
{
	if ( !pev->takedamage )
		return 0;

	pev->health -= flDamage;

	if ( pev->health <= 0 )
	{
		pev->health = 0;
		pev->takedamage = DAMAGE_NO;
		pev->dmgtime = gpGlobals->time;
		ClearBits( pev->flags, FL_MONSTER );

		SetUse( NULL );
		SetThink( &CMTank::DeathThink );

		SUB_UseTargets( this, USE_ON, 0 );
		pev->nextthink = gpGlobals->time + 0.1f;

		return 0;
	}

	return 1;
}

void CMTank::DeathThink( void )
{
	StudioFrameAdvance();
	pev->nextthink = gpGlobals->time + 0.1f;

	if ( pev->deadflag != DEAD_DEAD )
		SetTankSequence( MTANK_DIE );

	if ( gpGlobals->time < pev->dmgtime + RANDOM_FLOAT( 0, 2 ) )
	{
		MESSAGE_BEGIN( MSG_BROADCAST, SVC_TEMPENTITY );
			WRITE_BYTE( TE_SMOKE );
			WRITE_COORD( RANDOM_FLOAT( pev->absmin.x, pev->absmax.x ) );
			WRITE_COORD( RANDOM_FLOAT( pev->absmin.y, pev->absmax.y ) );
			WRITE_COORD( pev->origin.z - m_iOrientation * 64 );
			WRITE_SHORT( g_sModelIndexSmoke );
			WRITE_BYTE( 25 );
			WRITE_BYTE( 10 - 5 * m_iOrientation );
		MESSAGE_END();
	}

	if ( gpGlobals->time < pev->dmgtime + RANDOM_FLOAT( 0, 5 ) )
	{
		Vector vecSparks;

		vecSparks.x = RANDOM_FLOAT( pev->absmin.x, pev->absmax.x );
		vecSparks.y = RANDOM_FLOAT( pev->absmin.y, pev->absmax.y );

		if ( m_iOrientation )
			vecSparks.z = RANDOM_FLOAT( pev->absmin.z, pev->origin.z );
		else
			vecSparks.z = RANDOM_FLOAT( pev->origin.z, pev->absmax.z );

		UTIL_Sparks( vecSparks );
	}

	if ( m_fSequenceFinished && !MoveTurret() && pev->dmgtime + 5.0f < gpGlobals->time )
	{
		pev->framerate = 0;
		SetThink( NULL );
	}
}

void CMTank::TraceAttack( entvars_t *pevAttacker, float flDamage, Vector vecDir, TraceResult *ptr, int bitsDamageType )
{
	if ( bitsDamageType & (DMG_BULLET | DMG_SLASH | DMG_CLUB) )
	{
		if ( !(bitsDamageType & DMG_CLUB) && (pev->dmgtime != gpGlobals->time || RANDOM_LONG( 0, 10 ) == 0) )
		{
			UTIL_Ricochet( ptr->vecEndPos, RANDOM_FLOAT( 1, 2 ) );
			pev->dmgtime = gpGlobals->time;
		}

		flDamage = 0.1f;
	}

	if ( pev->takedamage )
		AddMultiDamage( pevAttacker, this, flDamage, bitsDamageType );
}

BOOL CMTank::MoveTurret( void )
{
	BOOL fMoved = FALSE;

	if ( m_vecCurAngles.x != m_vecGoalAngles.x )
	{
		float direction = m_vecCurAngles.x < m_vecGoalAngles.x ? 1 : -1;
		m_vecCurAngles.x += m_fTurnRate * (direction * 0.1f);

		if ( direction == 1 ? m_vecGoalAngles.x < m_vecCurAngles.x : m_vecCurAngles.x < m_vecGoalAngles.x )
			m_vecCurAngles.x = m_vecGoalAngles.x;

		SetBoneController( MTANK_CTRL_PITCH, m_iOrientation ? m_vecCurAngles.x : -m_vecCurAngles.x );
		fMoved = TRUE;
	}

	if ( m_vecCurAngles.y != m_vecGoalAngles.y )
	{
		float direction = m_vecCurAngles.y < m_vecGoalAngles.y ? 1 : -1;
		float distance = fabsf( m_vecGoalAngles.y - m_vecCurAngles.y );

		if ( distance > 180 )
		{
			direction = -direction;
			distance = 360 - distance;
		}

		if ( distance > 30 )
		{
			if ( m_fTurnRate < 10 * m_iBaseTurnRate )
				m_fTurnRate += m_iBaseTurnRate;
		}
		else if ( m_fTurnRate > 45 )
			m_fTurnRate -= m_iBaseTurnRate;
		else
			m_fTurnRate += m_iBaseTurnRate;

		m_vecCurAngles.y += m_fTurnRate * (direction * 0.1f);

		if ( m_vecCurAngles.y < 0 )
			m_vecCurAngles.y += 360;
		else if ( m_vecCurAngles.y >= 360 )
			m_vecCurAngles.y -= 360;

		if ( distance < m_iBaseTurnRate * 0.05f )
			m_vecCurAngles.y = m_vecGoalAngles.y;

		if ( m_iOrientation )
			SetBoneController( MTANK_CTRL_YAW, pev->angles.y - 180 - m_vecCurAngles.y );
		else
			SetBoneController( MTANK_CTRL_YAW, m_vecCurAngles.y - pev->angles.y );

		fMoved = TRUE;
	}

	if ( !fMoved )
		m_fTurnRate = m_iBaseTurnRate;

	return fMoved;
}

void RegisterMonsterTankMethods( void )
{
	RegisterMethodPointer("171", &CMTank::SearchThink);
	RegisterMethodPointer("172", &CMTank::ActiveThink);
	RegisterMethodPointer("173", &CMTank::DeathThink);
	RegisterMethodPointer("174", &CMTank::InitializeThink);
	RegisterMethodPointer("175", &CMTankShell::ExplodeTouch);
	RegisterMethodPointer("176", &CMTank::TankUse);
}

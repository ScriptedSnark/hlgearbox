#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "monsters.h"
#include "soundent.h"
#include "weapons.h"
#include "effects.h"

#define SF_FLYER_WAITFORTRIGGER	0x40
#define MAX_FLYER_GRUNTS		3
#define MAX_FLYER_TRACKS		10

class CAlienFlyer : public CBaseMonster
{
public:
	void Spawn( void );
	void Precache( void );
	void KeyValue( KeyValueData *pkvd );

	int Save( CSave &save );
	int Restore( CRestore &restore );

	int ObjectCaps( void ) { return 0; }
	int Classify( void ) { return CLASS_ALIEN_MONSTER; }
	int BloodColor( void ) { return BLOOD_COLOR_YELLOW; }

	int TakeDamage( entvars_t *pevInflictor, entvars_t *pevAttacker, float flDamage, int bitsDamageType );
	void Killed( entvars_t *pevAttacker, int iGib );
	void TraceAttack( entvars_t *pevAttacker, float flDamage, Vector vecDir, TraceResult *ptr, int bitsDamageType );

	void StartupUse( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );
	void AttackThink( void );
	void UpdateGoal( BOOL fNewTrack );
	void FlyThink( void );
	void Flight( void );

	void HitTouch( CBaseEntity *pOther );
	void CrashTouch( CBaseEntity *pOther );
	void DyingThink( void );
	void ShowDamage( void );

	CBaseMonster *MakeGrunt( Vector vecSrc );

	CBaseEntity *m_pGoalEnt;
	Vector m_vel1;
	Vector m_vel2;
	Vector m_pos1;
	Vector m_pos2;
	Vector m_ang1;
	Vector m_ang2;

	float m_startTime;
	float m_dTime;
	Vector m_velocity;
	float m_flIdealtilt;
	float m_flRotortilt;

	float m_flRightHealth;
	float m_flLeftHealth;
	BYTE m_rgUnusedHealth[4];

	int m_iSpriteTexture;
	string_t m_iszDeathTarget;
	BYTE m_rgUnusedDeath[4];

	int m_iExplode;
	int m_iGibs;
	int m_iShockwave;
	int m_iDoLeftSmokePuff;
	int m_iDoRightSmokePuff;
	BYTE m_rgUnusedSmoke[4];

	EHANDLE m_hGrunt[MAX_FLYER_GRUNTS];

	int m_iTracks;
	int m_iTrack;
	string_t m_iszTrack[MAX_FLYER_TRACKS];
	BOOL m_fNewTrack;
	BOOL m_fSkipAttack;
};

LINK_ENTITY_TO_CLASS( monster_alienflyer, CAlienFlyer );

TYPEDESCRIPTION gAlienFlyerSaveData[] =
{
	DEFINE_FIELD( CAlienFlyer, m_pGoalEnt, FIELD_CLASSPTR ),
	DEFINE_FIELD( CAlienFlyer, m_vel1, FIELD_VECTOR ),
	DEFINE_FIELD( CAlienFlyer, m_vel2, FIELD_VECTOR ),
	DEFINE_FIELD( CAlienFlyer, m_pos1, FIELD_POSITION_VECTOR ),
	DEFINE_FIELD( CAlienFlyer, m_pos2, FIELD_POSITION_VECTOR ),
	DEFINE_FIELD( CAlienFlyer, m_ang1, FIELD_VECTOR ),
	DEFINE_FIELD( CAlienFlyer, m_ang2, FIELD_VECTOR ),
	DEFINE_FIELD( CAlienFlyer, m_startTime, FIELD_TIME ),
	DEFINE_FIELD( CAlienFlyer, m_dTime, FIELD_FLOAT ),
	DEFINE_FIELD( CAlienFlyer, m_velocity, FIELD_VECTOR ),
	DEFINE_FIELD( CAlienFlyer, m_flIdealtilt, FIELD_FLOAT ),
	DEFINE_FIELD( CAlienFlyer, m_flRotortilt, FIELD_FLOAT ),
	DEFINE_FIELD( CAlienFlyer, m_flRightHealth, FIELD_FLOAT ),
	DEFINE_FIELD( CAlienFlyer, m_flLeftHealth, FIELD_FLOAT ),
	DEFINE_FIELD( CAlienFlyer, m_iDoLeftSmokePuff, FIELD_INTEGER ),
	DEFINE_FIELD( CAlienFlyer, m_iDoRightSmokePuff, FIELD_INTEGER ),
	DEFINE_FIELD( CAlienFlyer, m_iszDeathTarget, FIELD_STRING ),
};

IMPLEMENT_SAVERESTORE_TABLE( CAlienFlyer, CBaseMonster, gAlienFlyerSaveData );

void CAlienFlyer :: KeyValue( KeyValueData *pkvd )
{
	if ( FStrEq( pkvd->szKeyName, "death_target" ) )
	{
		m_iszDeathTarget = pkvd->szValue && *pkvd->szValue ? ALLOC_STRING( pkvd->szValue ) : 0;
		pkvd->fHandled = TRUE;
	}
	else
	{
		CBaseMonster::KeyValue( pkvd );

		if ( !pkvd->fHandled && !strncmp( pkvd->szKeyName, "aftrack_", 8 ) )
		{
			int iTrack = pkvd->szKeyName[8] - '0';
			m_iszTrack[iTrack] = ALLOC_STRING( pkvd->szValue );

			if ( m_iTracks < iTrack + 1 )
				m_iTracks = iTrack + 1;
		}
	}
}

void CAlienFlyer :: Spawn( void )
{
	Precache();

	pev->movetype = MOVETYPE_FLY;
	pev->solid = SOLID_BBOX;

	SET_MODEL( ENT(pev), "models/flyer.dol" );
	UTIL_SetSize( pev, Vector( -400, -400, -100 ), Vector( 400, 400, 32 ) );
	UTIL_SetOrigin( pev, pev->origin );

	pev->flags |= FL_MONSTER;
	pev->takedamage = DAMAGE_YES;

	m_flRightHealth = 200;
	m_flLeftHealth = 200;
	pev->health = gSkillData.flyerHealth;
	pev->max_health = gSkillData.flyerHealth;

	m_flFieldOfView = 0;

	pev->sequence = 0;
	ResetSequenceInfo();
	pev->frame = RANDOM_LONG( 0, 255 );
	InitBoneControllers();

	int i;

	for ( i = 0; i < MAX_FLYER_GRUNTS; i++ )
		m_hGrunt[i] = NULL;

	SetThink( &CAlienFlyer::FlyThink );
	m_startTime = gpGlobals->time;
	SetUse( &CAlienFlyer::StartupUse );

	if ( pev->spawnflags & SF_FLYER_WAITFORTRIGGER )
	{
		pev->effects |= EF_NODRAW;
		pev->solid = SOLID_NOT;
	}
	else
	{
		pev->nextthink = gpGlobals->time + 1.0;
	}

	m_pos2 = pev->origin;
	m_ang2 = pev->angles;
	m_vel2 = pev->velocity;
}

void CAlienFlyer :: Precache( void )
{
	UTIL_PrecacheOther( "monster_alien_grunt" );

	PRECACHE_MODEL( "models/flyer.dol" );
	PRECACHE_MODEL( "models/HVR.dol" );

	PRECACHE_SOUND( "ambience/mechwhine.wav" );
	PRECACHE_SOUND( "weapons/mortarhit.wav" );
	PRECACHE_SOUND( "debris/beamstart1.wav" );

	m_iSpriteTexture = PRECACHE_MODEL( "sprites/xenobeam.spz" );
	m_iSpriteTexture = PRECACHE_MODEL( "sprites/laserbeam.spz" );
	m_iExplode = PRECACHE_MODEL( "sprites/fexplo.spz" );
	m_iGibs = PRECACHE_MODEL( "models/flyer_gibs.dol" );
	m_iShockwave = PRECACHE_MODEL( "sprites/shockwave.spz" );
}

void CAlienFlyer :: StartupUse( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value )
{
	pev->nextthink = gpGlobals->time + 0.1;
	pev->solid = SOLID_BBOX;
	pev->effects &= ~EF_NODRAW;
}

void CAlienFlyer :: AttackThink( void )
{
	if ( m_fSkipAttack )
	{
		m_fSkipAttack = FALSE;
		SetThink( &CAlienFlyer::FlyThink );
		pev->nextthink = gpGlobals->time + 0.1;

		return;
	}

	UTIL_MakeVectors( pev->angles );
	Vector vecSrc = pev->origin + gpGlobals->v_forward * 64;
	TraceResult tr;

	CSoundEnt::InsertSound( bits_SOUND_DANGER, tr.vecEndPos, 400, 0.3 );
	EMIT_SOUND( ENT(pev), CHAN_WEAPON, "debris/beamstart1.wav", 1.0, 0.2 );

	UTIL_TraceLine( vecSrc, vecSrc + Vector( 0, 0, -8192 ), ignore_monsters, ENT(pev), &tr );

	CBeam *pBeam = CBeam::BeamCreate( "sprites/xenobeam.spz", 255 );
	pBeam->PointsInit( vecSrc, tr.vecEndPos );
	pBeam->SetColor( 254, 244, 233 );
	pBeam->SetNoise( 3 );
	pBeam->SetScrollRate( 40 );
	pBeam->SetBrightness( 150 );
	pBeam->LiveForTime( 1.0 );

	pBeam = CBeam::BeamCreate( "sprites/laserbeam.spz", 30 );
	pBeam->PointsInit( vecSrc, tr.vecEndPos );
	pBeam->SetColor( 255, 255, 255 );
	pBeam->SetNoise( 100 );
	pBeam->SetScrollRate( 35 );
	pBeam->SetBrightness( 125 );
	pBeam->LiveForTime( 1.0 );

	MESSAGE_BEGIN( MSG_PAS, SVC_TEMPENTITY, tr.vecEndPos );
		WRITE_BYTE( TE_BEAMCYLINDER );
		WRITE_COORD( tr.vecEndPos.x );
		WRITE_COORD( tr.vecEndPos.y );
		WRITE_COORD( tr.vecEndPos.z + 16 );
		WRITE_COORD( tr.vecEndPos.x );
		WRITE_COORD( tr.vecEndPos.y );
		WRITE_COORD( tr.vecEndPos.z + 16 + 1920 );
		WRITE_SHORT( m_iShockwave );
		WRITE_BYTE( 0 );
		WRITE_BYTE( 0 );
		WRITE_BYTE( 4 );
		WRITE_BYTE( 16 );
		WRITE_BYTE( 0 );
		WRITE_BYTE( 254 );
		WRITE_BYTE( 244 );
		WRITE_BYTE( 233 );
		WRITE_BYTE( 255 );
		WRITE_BYTE( 0 );
	MESSAGE_END();

	MESSAGE_BEGIN( MSG_PAS, SVC_TEMPENTITY, tr.vecEndPos );
		WRITE_BYTE( TE_BEAMCYLINDER );
		WRITE_COORD( tr.vecEndPos.x );
		WRITE_COORD( tr.vecEndPos.y );
		WRITE_COORD( tr.vecEndPos.z + 16 );
		WRITE_COORD( tr.vecEndPos.x );
		WRITE_COORD( tr.vecEndPos.y );
		WRITE_COORD( tr.vecEndPos.z + 16 + 960 );
		WRITE_SHORT( m_iShockwave );
		WRITE_BYTE( 0 );
		WRITE_BYTE( 0 );
		WRITE_BYTE( 4 );
		WRITE_BYTE( 16 );
		WRITE_BYTE( 0 );
		WRITE_BYTE( 255 );
		WRITE_BYTE( 255 );
		WRITE_BYTE( 255 );
		WRITE_BYTE( 255 );
		WRITE_BYTE( 0 );
	MESSAGE_END();

	SetThink( &CAlienFlyer::FlyThink );
	pev->nextthink = gpGlobals->time + 1.0;
	m_startTime += 1.0;

	RadiusDamage( tr.vecEndPos, pev, pev, gSkillData.flyerDamage, CLASS_NONE, DMG_SHOCK );

	CBaseEntity *pEmitter = UTIL_FindEntityByClassname( NULL, "item_focusemitter" );

	if ( pEmitter )
		pEmitter->TakeDamage( pev, pev, 1, 0 );
}

void CAlienFlyer :: UpdateGoal( BOOL fNewTrack )
{
	if ( m_pGoalEnt )
	{
		if ( fNewTrack )
		{
			m_pos1 = pev->origin;
			m_ang1 = pev->angles;
			m_vel1 = m_velocity;
		}
		else
		{
			m_pos1 = m_pos2;
			m_ang1 = m_ang2;
			m_vel1 = m_vel2;
		}

		m_pos2 = m_pGoalEnt->pev->origin;
		m_ang2 = m_pGoalEnt->pev->angles;

		UTIL_MakeAimVectors( Vector( 0, m_ang2.y, 0 ) );
		m_vel2 = gpGlobals->v_forward * m_pGoalEnt->pev->speed;

		if ( fNewTrack )
			m_startTime = gpGlobals->time;
		else
			m_startTime += m_dTime;

		m_dTime = 2.0 * (m_pos1 - m_pos2).Length() / (m_vel1.Length() + m_pGoalEnt->pev->speed);

		if ( m_ang1.y - m_ang2.y < -180 )
			m_ang1.y += 360;
		else if ( m_ang1.y - m_ang2.y > 180 )
			m_ang1.y -= 360;

		if ( m_pGoalEnt->pev->speed < 400 )
			m_flIdealtilt = 0;
		else
			m_flIdealtilt = -90;
	}
	else
	{
		ALERT( at_console, "alienflyer missing target" );
	}
}

void CAlienFlyer :: FlyThink( void )
{
	StudioFrameAdvance();
	pev->nextthink = gpGlobals->time + 0.1;

	if ( m_pGoalEnt == NULL && !FStringNull( pev->target ) )
	{
		if ( m_iTracks )
			m_pGoalEnt = CBaseEntity::Instance( FIND_ENTITY_BY_TARGETNAME( NULL, STRING( m_iszTrack[m_iTrack] ) ) );
		else
			m_pGoalEnt = CBaseEntity::Instance( FIND_ENTITY_BY_TARGETNAME( NULL, STRING( pev->target ) ) );

		ALERT( at_console, "Alien Flyer Goal Ent: %s\n", STRING( pev->target ) );
		UpdateGoal( TRUE );
	}

	if ( gpGlobals->time > m_startTime + m_dTime )
	{
		if ( m_pGoalEnt == NULL || m_pGoalEnt->pev->speed == 0 )
		{
			SetThink( &CAlienFlyer::AttackThink );

			if ( m_fNewTrack )
				m_fSkipAttack = TRUE;
		}

		if ( m_pGoalEnt )
		{
			if ( !FStringNull( m_pGoalEnt->pev->message ) )
				FireTargets( STRING( m_pGoalEnt->pev->message ), this, this, USE_TOGGLE, 0 );

			m_pGoalEnt = CBaseEntity::Instance( FIND_ENTITY_BY_TARGETNAME( NULL, STRING( m_pGoalEnt->pev->target ) ) );
			ALERT( at_console, "Alien Flyer Goal Ent: %s\n", STRING( m_pGoalEnt->pev->targetname ) );
		}

		m_fNewTrack = FALSE;
		UpdateGoal( FALSE );
	}

	Flight();
	ShowDamage();
}

void CAlienFlyer :: Flight( void )
{
	float t = gpGlobals->time - m_startTime;
	float scale = 1.0 / m_dTime;
	float f = UTIL_SplineFraction( t * scale, 1.0 );

	Vector pos = (m_pos1 + m_vel1 * t) * (1.0 - f) + (m_pos2 - m_vel2 * (m_dTime - t)) * f;
	Vector ang = m_ang1 * (1.0 - f) + m_ang2 * f;
	m_velocity = m_vel1 * (1.0 - f) + m_vel2 * f;

	UTIL_SetOrigin( pev, pos );
	pev->angles = ang;
	UTIL_MakeAimVectors( pev->angles );
}

void CAlienFlyer :: HitTouch( CBaseEntity *pOther )
{
	pev->nextthink = gpGlobals->time + 2.0;
}

int CAlienFlyer :: TakeDamage( entvars_t *pevInflictor, entvars_t *pevAttacker, float flDamage, int bitsDamageType )
{
	if ( pevInflictor->owner == edict() )
		return 0;

	if ( bitsDamageType & DMG_BLAST )
		flDamage *= 2;

	return CBaseEntity::TakeDamage( pevInflictor, pevAttacker, flDamage, bitsDamageType );
}

void CAlienFlyer :: Killed( entvars_t *pevAttacker, int iGib )
{
	pev->movetype = MOVETYPE_TOSS;
	pev->gravity = 0.3;
	pev->velocity = m_velocity;

	float x = RANDOM_FLOAT( -20, 20 );
	float z = RANDOM_FLOAT( -50, 50 );
	pev->avelocity = Vector( x, 0, z );

	STOP_SOUND( ENT(pev), CHAN_STATIC, "ambience/mechwhine.wav" );

	UTIL_SetSize( pev, Vector( -32, -32, -64 ), Vector( 32, 32, 0 ) );

	SetThink( &CAlienFlyer::DyingThink );
	SetTouch( &CAlienFlyer::CrashTouch );
	pev->nextthink = gpGlobals->time + 0.1;

	pev->health = 0;
	pev->takedamage = DAMAGE_NO;
	m_startTime = gpGlobals->time + 4.0;
}

void CAlienFlyer :: CrashTouch( CBaseEntity *pOther )
{
	if ( pOther->pev->solid == SOLID_BSP )
	{
		SetTouch( NULL );
		m_startTime = gpGlobals->time;
		pev->nextthink = gpGlobals->time;
		m_velocity = pev->velocity;
	}
}

void CAlienFlyer :: DyingThink( void )
{
	StudioFrameAdvance();
	pev->nextthink = gpGlobals->time + 0.1;
	pev->avelocity = pev->avelocity * 1.02;

	if ( m_startTime > gpGlobals->time )
	{
		UTIL_MakeAimVectors( pev->angles );
		ShowDamage();

		Vector vecSpot = pev->origin + pev->velocity * 0.2;

		MESSAGE_BEGIN( MSG_PVS, SVC_TEMPENTITY, vecSpot );
			WRITE_BYTE( TE_EXPLOSION );
			WRITE_COORD( vecSpot.x + RANDOM_FLOAT( -150, 150 ) );
			WRITE_COORD( vecSpot.y + RANDOM_FLOAT( -150, 150 ) );
			WRITE_COORD( vecSpot.z + RANDOM_FLOAT( -150, -50 ) );
			WRITE_SHORT( g_sModelIndexFireball );
			WRITE_BYTE( RANDOM_LONG( 0, 29 ) + 30 );
			WRITE_BYTE( 12 );
			WRITE_BYTE( TE_EXPLFLAG_NONE );
		MESSAGE_END();

		MESSAGE_BEGIN( MSG_PVS, SVC_TEMPENTITY, vecSpot );
			WRITE_BYTE( TE_SMOKE );
			WRITE_COORD( vecSpot.x + RANDOM_FLOAT( -150, 150 ) );
			WRITE_COORD( vecSpot.y + RANDOM_FLOAT( -150, 150 ) );
			WRITE_COORD( vecSpot.z + RANDOM_FLOAT( -150, -50 ) );
			WRITE_SHORT( g_sModelIndexSmoke );
			WRITE_BYTE( 100 );
			WRITE_BYTE( 10 );
		MESSAGE_END();

		vecSpot = pev->origin + (pev->mins + pev->maxs) * 0.5;

		MESSAGE_BEGIN( MSG_PVS, SVC_TEMPENTITY, vecSpot );
			WRITE_BYTE( TE_BREAKMODEL );
			WRITE_COORD( vecSpot.x );
			WRITE_COORD( vecSpot.y );
			WRITE_COORD( vecSpot.z );
			WRITE_COORD( 800 );
			WRITE_COORD( 800 );
			WRITE_COORD( 132 );
			WRITE_COORD( pev->velocity.x );
			WRITE_COORD( pev->velocity.y );
			WRITE_COORD( pev->velocity.z );
			WRITE_BYTE( 50 );
			WRITE_SHORT( m_iGibs );
			WRITE_BYTE( 1 );
			WRITE_BYTE( 200 );
			WRITE_BYTE( BREAK_FLESH );
		MESSAGE_END();

		pev->flags &= ~FL_ONGROUND;
		pev->nextthink = gpGlobals->time + 0.2;

		return;
	}

	Vector vecSpot = pev->origin + (pev->mins + pev->maxs) * 0.5;

	MESSAGE_BEGIN( MSG_PVS, SVC_TEMPENTITY, vecSpot );
		WRITE_BYTE( TE_SPRITE );
		WRITE_COORD( vecSpot.x );
		WRITE_COORD( vecSpot.y );
		WRITE_COORD( vecSpot.z + 512 );
		WRITE_SHORT( m_iExplode );
		WRITE_BYTE( 250 );
		WRITE_BYTE( 255 );
	MESSAGE_END();

	MESSAGE_BEGIN( MSG_PAS, SVC_TEMPENTITY, pev->origin );
		WRITE_BYTE( TE_BEAMCYLINDER );
		WRITE_COORD( pev->origin.x );
		WRITE_COORD( pev->origin.y );
		WRITE_COORD( pev->origin.z );
		WRITE_COORD( pev->origin.x );
		WRITE_COORD( pev->origin.y );
		WRITE_COORD( pev->origin.z + 2000 );
		WRITE_SHORT( m_iSpriteTexture );
		WRITE_BYTE( 0 );
		WRITE_BYTE( 0 );
		WRITE_BYTE( 4 );
		WRITE_BYTE( 32 );
		WRITE_BYTE( 0 );
		WRITE_BYTE( 255 );
		WRITE_BYTE( 255 );
		WRITE_BYTE( 192 );
		WRITE_BYTE( 128 );
		WRITE_BYTE( 0 );
	MESSAGE_END();

	EMIT_SOUND( ENT(pev), CHAN_STATIC, "weapons/mortarhit.wav", 1.0, 0.3 );
	RadiusDamage( pev->origin, pev, pev, 300, CLASS_NONE, DMG_BLAST );

	vecSpot = pev->origin + (pev->mins + pev->maxs) * 0.5;

	MESSAGE_BEGIN( MSG_PAS, SVC_TEMPENTITY, vecSpot );
		WRITE_BYTE( TE_BREAKMODEL );
		WRITE_COORD( vecSpot.x );
		WRITE_COORD( vecSpot.y );
		WRITE_COORD( vecSpot.z + 64 );
		WRITE_COORD( 800 );
		WRITE_COORD( 800 );
		WRITE_COORD( 128 );
		WRITE_COORD( m_velocity.x );
		WRITE_COORD( m_velocity.y );
		WRITE_COORD( fabs( m_velocity.z ) * 0.25 );
		WRITE_BYTE( 40 );
		WRITE_SHORT( m_iGibs );
		WRITE_BYTE( 15 );
		WRITE_BYTE( 200 );
		WRITE_BYTE( BREAK_FLESH );
	MESSAGE_END();

	if ( !FStringNull( m_iszDeathTarget ) )
		FireTargets( STRING( m_iszDeathTarget ), this, this, USE_TOGGLE, 0 );

	UTIL_Remove( this );
}

void CAlienFlyer :: ShowDamage( void )
{
	if ( m_iDoLeftSmokePuff > 0 || RANDOM_LONG( 0, 99 ) > m_flLeftHealth )
	{
		Vector vecSrc = pev->origin - gpGlobals->v_right * 340;

		MESSAGE_BEGIN( MSG_PVS, SVC_TEMPENTITY, vecSrc );
			WRITE_BYTE( TE_SMOKE );
			WRITE_COORD( vecSrc.x );
			WRITE_COORD( vecSrc.y );
			WRITE_COORD( vecSrc.z );
			WRITE_SHORT( g_sModelIndexSmoke );
			WRITE_BYTE( RANDOM_LONG( 0, 9 ) + 20 );
			WRITE_BYTE( 12 );
		MESSAGE_END();

		if ( m_iDoLeftSmokePuff > 0 )
			m_iDoLeftSmokePuff--;
	}

	if ( m_iDoRightSmokePuff > 0 || RANDOM_LONG( 0, 99 ) > m_flRightHealth )
	{
		Vector vecSrc = pev->origin + gpGlobals->v_right * 340;

		MESSAGE_BEGIN( MSG_PVS, SVC_TEMPENTITY, vecSrc );
			WRITE_BYTE( TE_SMOKE );
			WRITE_COORD( vecSrc.x );
			WRITE_COORD( vecSrc.y );
			WRITE_COORD( vecSrc.z );
			WRITE_SHORT( g_sModelIndexSmoke );
			WRITE_BYTE( RANDOM_LONG( 0, 9 ) + 20 );
			WRITE_BYTE( 12 );
		MESSAGE_END();

		if ( m_iDoRightSmokePuff > 0 )
			m_iDoRightSmokePuff--;
	}
}

void CAlienFlyer :: TraceAttack( entvars_t *pevAttacker, float flDamage, Vector vecDir, TraceResult *ptr, int bitsDamageType )
{
	if ( m_iTracks )
	{
		int iTrack = ((int)pev->max_health - (int)pev->health) / ((int)pev->max_health / m_iTracks);

		if ( iTrack != m_iTrack )
		{
			m_iTrack++;

			if ( m_iTrack < m_iTracks )
			{
				m_fNewTrack = TRUE;
				m_pGoalEnt = CBaseEntity::Instance( FIND_ENTITY_BY_TARGETNAME( NULL, STRING( m_iszTrack[m_iTrack] ) ) );
				ALERT( at_console, "Alien Flyer Goal Ent: %s\n", STRING( pev->target ) );
				UpdateGoal( TRUE );
			}
		}
	}

	CBaseMonster::TraceAttack( pevAttacker, flDamage, vecDir, ptr, bitsDamageType );
}

CBaseMonster *CAlienFlyer :: MakeGrunt( Vector vecSrc )
{
	int i;

	for ( i = 0; i < MAX_FLYER_GRUNTS; i++ )
	{
		if ( m_hGrunt[i] != NULL && m_hGrunt[i]->IsAlive() )
			continue;

		if ( m_hGrunt[i] != NULL && m_hGrunt[i]->pev->rendermode == kRenderNormal )
			m_hGrunt[i]->SUB_StartFadeOut();

		edict_t *pent = CREATE_NAMED_ENTITY( MAKE_STRING( "monster_alien_grunt" ) );

		if ( FNullEnt( pent ) )
		{
			ALERT( at_console, "NULL Ent in AlienFlyer!\n" );
			return NULL;
		}

		entvars_t *pevGrunt = VARS(pent);

		pevGrunt->origin = vecSrc;
		pevGrunt->angles = pev->angles;
		pevGrunt->spawnflags |= SF_MONSTER_FALL_TO_GROUND;

		DispatchSpawn( pent );

		CBaseMonster *pGrunt = CBaseEntity::Instance( pent )->MyMonsterPointer();
		pGrunt->m_vecLastPosition = pev->origin - vecSrc;
		m_hGrunt[i] = pGrunt;

		return pGrunt;
	}

	return NULL;
}

void RegisterAlienFlyerMethods( void )
{
	RegisterMethodPointer( "010", &CAlienFlyer::FlyThink );
	RegisterMethodPointer( "011", &CAlienFlyer::AttackThink );
	RegisterMethodPointer( "012", &CAlienFlyer::DyingThink );
	RegisterMethodPointer( "013", &CAlienFlyer::CrashTouch );
	RegisterMethodPointer( "014", &CAlienFlyer::StartupUse );
}

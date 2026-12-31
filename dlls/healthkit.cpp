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
#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "monsters.h"
#include "weapons.h"
#include "nodes.h"
#include "player.h"
#include "items.h"
#include "gamerules.h"
#include "MethodPointerTable.h"

extern int gmsgItemPickup;
extern int gEvilImpulse101;

class CHealthKit : public CItem
{
	void Spawn( void );
	void Precache( void );
	BOOL MyTouch( CBasePlayer *pPlayer );

/*
	virtual int		Save( CSave &save ); 
	virtual int		Restore( CRestore &restore );
	
	static	TYPEDESCRIPTION m_SaveData[];
*/

};


LINK_ENTITY_TO_CLASS( item_healthkit, CHealthKit );

/*
TYPEDESCRIPTION	CHealthKit::m_SaveData[] = 
{

};


IMPLEMENT_SAVERESTORE( CHealthKit, CItem);
*/

void CHealthKit :: Spawn( void )
{
	Precache( );
	SET_MODEL(ENT(pev), "models/w_medkit.dol");

	CItem::Spawn();
}

void CHealthKit::Precache( void )
{
	PRECACHE_MODEL("models/w_medkit.dol");
	PRECACHE_SOUND("items/smallmedkit1.wav");
}

BOOL CHealthKit::MyTouch( CBasePlayer *pPlayer )
{
	if ( !gEvilImpulse101 && (pPlayer->m_iHideHUD & HIDEHUD_WEAPON_SELECTION) )
		return FALSE;

	if ( pPlayer->TakeHealth( gSkillData.healthkitCapacity, DMG_GENERIC ) )
	{
		MESSAGE_BEGIN( MSG_ONE, gmsgItemPickup, NULL, pPlayer->pev );
			WRITE_STRING( STRING(pev->classname) );
		MESSAGE_END();

		EMIT_SOUND(ENT(pPlayer->pev), CHAN_ITEM, "items/smallmedkit1.wav", 1, ATTN_NORM);

		if ( g_pGameRules->ItemShouldRespawn( this ) )
		{
			Respawn();
		}
		else
		{
			UTIL_Remove(this);	
		}

		return TRUE;
	}

	return FALSE;
}



//-------------------------------------------------------------
// Wall mounted health kit
//-------------------------------------------------------------
class CWallHealth : public CBaseToggle
{
public:
	void Spawn( );
	void Precache( void );
	void Off(void);
	void Recharge(void);
	void KeyValue( KeyValueData *pkvd );
	void Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );
	virtual int	ObjectCaps( void ) { return (CBaseToggle :: ObjectCaps() | FCAP_CONTINUOUS_USE) & ~FCAP_ACROSS_TRANSITION; }
	virtual int		Save( CSave &save );
	virtual int		Restore( CRestore &restore );

	static	TYPEDESCRIPTION m_SaveData[];

	float m_flNextCharge; 
	int		m_iReactivate ; // DeathMatch Delay until reactvated
	int		m_iJuice;
	int		m_iOn;			// 0 = off, 1 = startup, 2 = going
	float   m_flSoundTime;
};

TYPEDESCRIPTION CWallHealth::m_SaveData[] =
{
	DEFINE_FIELD( CWallHealth, m_flNextCharge, FIELD_TIME),
	DEFINE_FIELD( CWallHealth, m_iReactivate, FIELD_INTEGER),
	DEFINE_FIELD( CWallHealth, m_iJuice, FIELD_INTEGER),
	DEFINE_FIELD( CWallHealth, m_iOn, FIELD_INTEGER),
	DEFINE_FIELD( CWallHealth, m_flSoundTime, FIELD_TIME),
};

IMPLEMENT_SAVERESTORE( CWallHealth, CBaseEntity );

LINK_ENTITY_TO_CLASS(func_healthcharger, CWallHealth);


void CWallHealth::KeyValue( KeyValueData *pkvd )
{
	if (	FStrEq(pkvd->szKeyName, "style") ||
				FStrEq(pkvd->szKeyName, "height") ||
				FStrEq(pkvd->szKeyName, "value1") ||
				FStrEq(pkvd->szKeyName, "value2") ||
				FStrEq(pkvd->szKeyName, "value3"))
	{
		pkvd->fHandled = TRUE;
	}
	else if (FStrEq(pkvd->szKeyName, "dmdelay"))
	{
		m_iReactivate = atoi(pkvd->szValue);
		pkvd->fHandled = TRUE;
	}
	else
		CBaseToggle::KeyValue( pkvd );
}

void CWallHealth::Spawn()
{
	Precache( );

	pev->solid		= SOLID_BSP;
	pev->movetype	= MOVETYPE_PUSH;

	UTIL_SetOrigin(pev, pev->origin);		// set size and link into world
	UTIL_SetSize(pev, pev->mins, pev->maxs);
	SET_MODEL(ENT(pev), STRING(pev->model) );
	m_iJuice = gSkillData.healthchargerCapacity;
	pev->frame = 0;			

}

void CWallHealth::Precache()
{
	PRECACHE_SOUND("items/medshot4.wav");
	PRECACHE_SOUND("items/medshotno1.wav");
	PRECACHE_SOUND("items/medcharge4.wav");
}


void CWallHealth::Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value )
{ 
	// Make sure that we have a caller
	if (!pActivator)
		return;
	// if it's not a player, ignore
	if ( !pActivator->IsPlayer() )
		return;

	// if there is no juice left, turn it off
	if (m_iJuice <= 0)
	{
		pev->frame = 1;			
		Off();
	}

	// if the player doesn't have the suit, or there is no juice left, make the deny noise
	if ((m_iJuice <= 0) || (!(pActivator->pev->weapons & (1U << WEAPON_SUIT))))
	{
		if (m_flSoundTime <= gpGlobals->time)
		{
			m_flSoundTime = gpGlobals->time + 0.62;
			EMIT_SOUND(ENT(pev), CHAN_ITEM, "items/medshotno1.wav", 1.0, ATTN_NORM );
		}
		return;
	}

	pev->nextthink = pev->ltime + 0.25;
	SetThink(&CWallHealth::Off);

	// Time to recharge yet?

	if (m_flNextCharge >= gpGlobals->time)
		return;

	// Play the on sound or the looping charging sound
	if (!m_iOn)
	{
		m_iOn++;
		EMIT_SOUND(ENT(pev), CHAN_ITEM, "items/medshot4.wav", 1.0, ATTN_NORM );
		m_flSoundTime = 0.56 + gpGlobals->time;
	}
	if ((m_iOn == 1) && (m_flSoundTime <= gpGlobals->time))
	{
		m_iOn++;
		EMIT_SOUND(ENT(pev), CHAN_STATIC, "items/medcharge4.wav", 1.0, ATTN_NORM );
	}


	// charge the player
	CBasePlayer *pPlayer = (CBasePlayer *)pActivator;
	if ( pActivator->IsPlayer() && (pPlayer->m_iHideHUD & HIDEHUD_WEAPON_SELECTION) )
	{
		pPlayer->TakeDamage( pPlayer->pev, pPlayer->pev, 1, DMG_GENERIC );
		m_iJuice--;
	}
	else if ( pPlayer->TakeHealth( 1, DMG_GENERIC ) )
	{
		m_iJuice--;
	}

	// govern the rate of charge
	m_flNextCharge = gpGlobals->time + 0.1;
}

void CWallHealth::Recharge(void)
{
	EMIT_SOUND(ENT(pev), CHAN_ITEM, "items/medshot4.wav", 1.0, ATTN_NORM );
	m_iJuice = gSkillData.healthchargerCapacity;
	pev->frame = 0;			
	SetThink( &CWallHealth::SUB_DoNothing );
}

void CWallHealth::Off(void)
{
	// Stop looping sound.
	if (m_iOn > 1)
		STOP_SOUND( ENT(pev), CHAN_STATIC, "items/medcharge4.wav" );

	m_iOn = 0;

	if ((!m_iJuice) &&  ( ( m_iReactivate = g_pGameRules->FlHealthChargerRechargeTime() ) > 0) )
	{
		pev->nextthink = pev->ltime + m_iReactivate;
		SetThink(&CWallHealth::Recharge);
	}
	else
		SetThink( &CWallHealth::SUB_DoNothing );
}

class CWallHealthNewCanister : public CBaseAnimating
{
public:
	void Spawn( void );
	void Precache( void );
	int Save( CSave &save );
	int Restore( CRestore &restore );
	void Animate( void );
	void SetLevel( int iLevel );
	void SetDraining( BOOL fDraining );

	BOOL m_fDraining;
	BOOL m_fSettling;
};

LINK_ENTITY_TO_CLASS( item_healthchargercan, CWallHealthNewCanister );

TYPEDESCRIPTION gWallHealthNewCanisterSaveData[] =
{
	DEFINE_FIELD( CWallHealthNewCanister, m_fDraining, FIELD_BOOLEAN ),
	DEFINE_FIELD( CWallHealthNewCanister, m_fSettling, FIELD_BOOLEAN ),
};

IMPLEMENT_SAVERESTORE_TABLE( CWallHealthNewCanister, CBaseAnimating, gWallHealthNewCanisterSaveData );

void CWallHealthNewCanister::Spawn( void )
{
	Precache();
	pev->solid = SOLID_NOT;
	SET_MODEL( edict(), "models/health_charger_both.dol" );
	pev->movetype = MOVETYPE_NONE;
	UTIL_SetOrigin( pev, pev->origin );

	pev->rendermode = kRenderTransAlpha;
	pev->renderamt = 150;

	pev->sequence = LookupSequence( "still" );
	pev->frame = 0;
	ResetSequenceInfo();
	SetBoneController( 0, 0 );

	SetThink( &CWallHealthNewCanister::Animate );
	pev->nextthink = gpGlobals->time + 0.1f;
	m_fSettling = FALSE;
	m_fDraining = FALSE;
}

void CWallHealthNewCanister::Precache( void )
{
	PRECACHE_MODEL( "models/health_charger_both.dol" );
}

void CWallHealthNewCanister::Animate( void )
{
	DispatchAnimEvents( 0.1f );
	StudioFrameAdvance();
	if ( m_fSequenceFinished && !m_fSequenceLoops )
	{
		if ( m_fSettling )
		{
			pev->sequence = LookupSequence( "still" );
			m_fSettling = FALSE;
		}
		pev->frame = 0;
		ResetSequenceInfo();
	}
	pev->nextthink = gpGlobals->time + 0.1f;
}

void CWallHealthNewCanister::SetLevel( int iLevel )
{
	SetBoneController( 0, iLevel * 0.1f - 11.0f );
}

void CWallHealthNewCanister::SetDraining( BOOL fDraining )
{
	if ( fDraining )
	{
		if ( !m_fDraining )
		{
			m_fSettling = FALSE;
			m_fDraining = TRUE;

			pev->sequence = LookupSequence( "slosh" );
			pev->frame = 0;
			ResetSequenceInfo();
		}
	}
	else if ( m_fDraining )
	{
		m_fDraining = FALSE;
		m_fSettling = TRUE;

		pev->sequence = LookupSequence( "to_rest" );
		pev->frame = 0;
		ResetSequenceInfo();
	}
}

CWallHealthNewCanister *HealthChargerCanisterCreate( Vector vecOrigin, Vector vecAngles )
{
	CWallHealthNewCanister *pCanister = GetClassPtr( (CWallHealthNewCanister *)NULL );
	pCanister->pev->classname = MAKE_STRING( "item_healthchargercan" );
	pCanister->pev->origin = vecOrigin;
	pCanister->pev->angles = vecAngles;
	pCanister->Spawn();
	return pCanister;
}

enum
{
	CHARGER_NONE,
	CHARGER_REST,
	CHARGER_READY
};

#define CHARGER_CTRL_ARM	0
#define CHARGER_CTRL_EYE	1

class CWallHealthNew : public CBaseToggle
{
public:
	void Spawn( void );
	void Precache( void );
	void KeyValue( KeyValueData *pkvd );
	int ObjectCaps( void ) { return FCAP_CONTINUOUS_USE | FCAP_ACROSS_TRANSITION; }
	int Save( CSave &save );
	int Restore( CRestore &restore );
	void Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );
	void Off( void );
	void Recharge( void );
	BOOL FindPlayer( void );
	float ChargerYaw( Vector &vecDirection );
	void TrackPlayer( void );
	void SetLights( BOOL fOn );
	void StartThink( void );
	void Animate( void );

	float m_flNextCharge;
	float m_flReactivate;
	int m_iJuice;
	int m_iOn;
	float m_flSoundTime;
	float m_flNextReactivate;
	EHANDLE m_hCanister;
	EHANDLE m_hPlayer;
	BOOL m_fPlayerIsNear;
	int m_iIdleState;
	float m_flIdealArmYaw;
	float m_flIdealEyeYaw;
	float m_flCurrentArmYaw;
	float m_flCurrentEyeYaw;
	float m_flOffTime;
	BOOL m_fLightsOn;
	BOOL m_fRestore;
};

LINK_ENTITY_TO_CLASS( item_healthcharger, CWallHealthNew );

TYPEDESCRIPTION gWallHealthNewSaveData[] =
{
	DEFINE_FIELD( CWallHealthNew, m_flNextCharge, FIELD_TIME ),
	DEFINE_FIELD( CWallHealthNew, m_flReactivate, FIELD_FLOAT ),
	DEFINE_FIELD( CWallHealthNew, m_iJuice, FIELD_INTEGER ),
	DEFINE_FIELD( CWallHealthNew, m_iOn, FIELD_INTEGER ),
	DEFINE_FIELD( CWallHealthNew, m_flSoundTime, FIELD_TIME ),
	DEFINE_FIELD( CWallHealthNew, m_flNextReactivate, FIELD_TIME ),
	DEFINE_FIELD( CWallHealthNew, m_hCanister, FIELD_EHANDLE ),
	DEFINE_FIELD( CWallHealthNew, m_hPlayer, FIELD_EHANDLE ),
	DEFINE_FIELD( CWallHealthNew, m_fPlayerIsNear, FIELD_BOOLEAN ),
	DEFINE_FIELD( CWallHealthNew, m_iIdleState, FIELD_INTEGER ),
	DEFINE_FIELD( CWallHealthNew, m_flIdealArmYaw, FIELD_FLOAT ),
	DEFINE_FIELD( CWallHealthNew, m_flIdealEyeYaw, FIELD_FLOAT ),
	DEFINE_FIELD( CWallHealthNew, m_flCurrentArmYaw, FIELD_FLOAT ),
	DEFINE_FIELD( CWallHealthNew, m_flCurrentEyeYaw, FIELD_FLOAT ),
	DEFINE_FIELD( CWallHealthNew, m_flOffTime, FIELD_TIME ),
	DEFINE_FIELD( CWallHealthNew, m_fLightsOn, FIELD_BOOLEAN ),
};

int CWallHealthNew::Save( CSave &save )
{
	if ( !CBaseToggle::Save( save ) )
		return 0;
	return save.WriteFields( "CWallHealthNew", this, gWallHealthNewSaveData, ARRAYSIZE(gWallHealthNewSaveData) );
}

int CWallHealthNew::Restore( CRestore &restore )
{
	if ( !CBaseToggle::Restore( restore ) )
		return 0;
	m_fRestore = TRUE;
	return restore.ReadFields( "CWallHealthNew", this, gWallHealthNewSaveData, ARRAYSIZE(gWallHealthNewSaveData) );
}

void CWallHealthNew::KeyValue( KeyValueData *pkvd )
{
	if ( FStrEq( pkvd->szKeyName, "style" ) ||
		 FStrEq( pkvd->szKeyName, "height" ) ||
		 FStrEq( pkvd->szKeyName, "value1" ) ||
		 FStrEq( pkvd->szKeyName, "value2" ) ||
		 FStrEq( pkvd->szKeyName, "value3" ) )
	{
		pkvd->fHandled = TRUE;
	}
	else if ( FStrEq( pkvd->szKeyName, "dmdelay" ) )
	{
		m_flReactivate = atof( pkvd->szValue );
		pkvd->fHandled = TRUE;
	}
	else
		CBaseToggle::KeyValue( pkvd );
}

void CWallHealthNew::Spawn( void )
{
	Precache();
	pev->solid = SOLID_BBOX;
	SET_MODEL( edict(), "models/health_charger_body.dol" );
	if ( pev->angles.y < 0 )
		pev->angles.y += 360;

	if ( pev->angles.y == 0 || pev->angles.y == 180 )
		UTIL_SetSize( pev, Vector(-16, -18, 0), Vector(16, 18, 32) );
	else
		UTIL_SetSize( pev, Vector(-18, -16, 0), Vector(18, 16, 32) );

	float flYaw = pev->angles.y;
	if ( (flYaw >= 0 && flYaw <= 45) || (flYaw > 315 && flYaw <= 360) )
		pev->view_ofs = Vector(4, -8, 32);
	else if ( flYaw > 45 && flYaw <= 135 )
		pev->view_ofs = Vector(8, -4, 32);
	else if ( flYaw > 135 && flYaw <= 225 )
		pev->view_ofs = Vector(-4, 8, 32);
	else if ( flYaw > 225 && flYaw <= 315 )
		pev->view_ofs = Vector(-8, 4, 32);

	m_hCanister = HealthChargerCanisterCreate( pev->origin, pev->angles );

	m_flNextReactivate = 0;
	m_fPlayerIsNear = FALSE;
	m_iIdleState = CHARGER_NONE;
	m_fLightsOn = FALSE;

	pev->movetype = MOVETYPE_PUSH;
	pev->skin = 0;
	pev->sequence = LookupSequence( "still" );
	pev->frame = 0;
	ResetSequenceInfo();

	SetBoneController( CHARGER_CTRL_ARM, 0 );
	SetBoneController( CHARGER_CTRL_EYE, 0 );
	m_flOffTime = 0;
	m_flCurrentArmYaw = m_flIdealArmYaw = 0;
	m_flCurrentEyeYaw = m_flIdealEyeYaw = 0;

	UTIL_SetOrigin( pev, pev->origin );
	m_iJuice = gSkillData.healthchargerCapacity;

	SetThink( &CWallHealthNew::StartThink );
	pev->nextthink = pev->ltime + 0.5f;
}

void CWallHealthNew::Precache( void )
{
	PRECACHE_MODEL( "models/health_charger_body.dol" );
	UTIL_PrecacheOther( "item_healthchargercan" );

	PRECACHE_SOUND( "items/medshot4.wav" );
	PRECACHE_SOUND( "items/medshotno1.wav" );
	PRECACHE_SOUND( "items/medcharge4.wav" );
}

void CWallHealthNew::Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value )
{
	CWallHealthNewCanister *pCanister = (CWallHealthNewCanister *)(CBaseEntity *)m_hCanister;
	if ( !pActivator || !pActivator->IsPlayer() )
		return;

	Vector vecDelta = pActivator->pev->origin - pev->origin;
	if ( sqrtf( vecDelta.x * vecDelta.x + vecDelta.y * vecDelta.y ) > 48 )
		return;

	if ( m_iJuice <= 0 || !(pActivator->pev->weapons & (1U << WEAPON_SUIT)) )
	{
		if ( m_flSoundTime <= gpGlobals->time )
		{
			m_flSoundTime = gpGlobals->time + 0.62f;
			EMIT_SOUND( edict(), CHAN_ITEM, "items/medshotno1.wav", 1, ATTN_NORM );
		}
		return;
	}

	m_flOffTime = gpGlobals->time + 0.25f;
	if ( m_flNextCharge >= gpGlobals->time )
		return;

	if ( !m_iOn )
	{
		m_iOn = 1;
		EMIT_SOUND( edict(), CHAN_ITEM, "items/medshot4.wav", 1, ATTN_NORM );
		m_flSoundTime = gpGlobals->time + 0.56f;
#if HLGBX_FIXES
		if ( pCanister )
#endif
			pCanister->SetDraining( TRUE );

		pev->sequence = LookupSequence( "give_shot" );
		pev->frame = 0;
		ResetSequenceInfo();
	}
	if ( m_iOn == 1 && m_flSoundTime <= gpGlobals->time )
	{
		m_iOn = 2;
		EMIT_SOUND( edict(), CHAN_STATIC, "items/medcharge4.wav", 1, ATTN_NORM );
	}

	if ( pActivator->IsPlayer() && (((CBasePlayer *)pActivator)->m_iHideHUD & HIDEHUD_WEAPON_SELECTION) )
	{
		pActivator->TakeDamage( pActivator->pev, pActivator->pev, 1, DMG_GENERIC );
		m_iJuice--;
	}
	else if ( pActivator->TakeHealth( 1, DMG_GENERIC ) )
	{
		m_iJuice--;
#if HLGBX_FIXES
		if ( pCanister )
#endif
			pCanister->SetLevel( m_iJuice / gSkillData.healthchargerCapacity * 100.0f );
	}

	if ( m_iJuice <= 0 )
	{
		pev->skin = 1;
		Off();
	}
	m_flNextCharge = gpGlobals->time + 0.1f;
}

void CWallHealthNew::Recharge( void )
{
	CWallHealthNewCanister *pCanister = (CWallHealthNewCanister *)(CBaseEntity *)m_hCanister;

	EMIT_SOUND( edict(), CHAN_ITEM, "items/medshot4.wav", 1, ATTN_NORM );
	m_iJuice = gSkillData.healthchargerCapacity;
	m_flNextReactivate = 0;
	if ( pCanister )
		pCanister->SetLevel( 100 );
}

void CWallHealthNew::Off( void )
{
	CWallHealthNewCanister *pCanister = (CWallHealthNewCanister *)(CBaseEntity *)m_hCanister;
	if ( m_iOn > 1 )
		STOP_SOUND( edict(), CHAN_STATIC, "items/medcharge4.wav" );

	m_iOn = 0;

	pev->sequence = LookupSequence( "retract_shot" );
	pev->frame = 0;
	ResetSequenceInfo();
	if ( pCanister )
		pCanister->SetDraining( FALSE );

	if ( !m_iJuice )
	{
		m_flReactivate = g_pGameRules->FlHealthChargerRechargeTime();
		if ( m_flReactivate > 0 )
			m_flNextReactivate = gpGlobals->time + m_flReactivate;
	}
	m_flOffTime = 0;
}

BOOL CWallHealthNew::FindPlayer( void )
{
	BOOL fVisible = TRUE;
	for ( int i = 1; i <= gpGlobals->maxClients; i++ )
	{
		CBaseEntity *pPlayer = UTIL_PlayerByIndex( i );
		if ( !pPlayer )
			continue;
		Vector vecDelta = pPlayer->pev->origin - pev->origin;
		if ( sqrtf( DotProduct( vecDelta, vecDelta ) ) < 96 )
		{
			if ( !(CBaseEntity *)m_hPlayer )
			{
				TraceResult tr;
				Vector vecEye = pev->origin + pev->view_ofs;
				UTIL_TraceLine( vecEye, pPlayer->BodyTarget( vecEye ), ignore_monsters, ignore_glass, edict(), &tr );
				if ( tr.flFraction != 1.0f )
					fVisible = FALSE;
			}
			if ( fVisible )
			{
				m_hPlayer = pPlayer;
				return TRUE;
			}
		}
	}
	m_hPlayer = NULL;
	return FALSE;
}

float CWallHealthNew::ChargerYaw( Vector &vecDirection )
{
	if ( vecDirection == g_vecZero )
		return pev->angles.y;
	return UTIL_VecToYaw( vecDirection );
}

void CWallHealthNew::TrackPlayer( void )
{
	Vector vecArm = pev->origin;
	float flYaw = pev->angles.y;
	if ( (flYaw >= 0 && flYaw <= 45) || (flYaw > 315 && flYaw <= 360) )
		vecArm = vecArm + Vector(4, 8, 16);
	else if ( flYaw > 45 && flYaw <= 135 )
		vecArm = vecArm + Vector(-8, -4, 16);
	else if ( flYaw > 135 && flYaw <= 225 )
		vecArm = vecArm + Vector(-4, -8, 16);
	else if ( flYaw > 225 && flYaw <= 315 )
		vecArm = vecArm + Vector(8, 4, 16);

	Vector vecDirection = m_hPlayer->pev->origin - vecArm;
	m_flIdealArmYaw = UTIL_AngleDistance( ChargerYaw( vecDirection ), pev->angles.y );

	Vector vecEye = pev->origin;
	if ( (flYaw >= 0 && flYaw <= 45) || (flYaw > 315 && flYaw <= 360) )
		vecEye = vecEye + Vector(4, -8, 32);
	else if ( flYaw > 45 && flYaw <= 135 )
		vecEye = vecEye + Vector(8, -4, 32);
	else if ( flYaw > 135 && flYaw <= 225 )
		vecEye = vecEye + Vector(-4, 8, 32);
	else if ( flYaw > 225 && flYaw <= 315 )
		vecEye = vecEye + Vector(-8, 4, 32);
	else
		vecEye = vecEye + pev->view_ofs;

	vecDirection = m_hPlayer->pev->origin - vecEye;
	m_flIdealEyeYaw = UTIL_AngleDistance( ChargerYaw( vecDirection ), pev->angles.y );
}

void CWallHealthNew::SetLights( BOOL fOn )
{
	if ( fOn == m_fLightsOn )
		return;

	for ( int i = 1; i <= 3; i++ )
	{
		MESSAGE_BEGIN( MSG_BROADCAST, SVC_TEMPENTITY );
			WRITE_BYTE( TE_ELIGHT );
			WRITE_SHORT( entindex() + 4096 * i );
			WRITE_COORD( pev->origin.x );
			WRITE_COORD( pev->origin.y );
			WRITE_COORD( pev->origin.z );
			WRITE_COORD( i == 3 ? 8 : 16 );
			WRITE_BYTE( 192 );
			WRITE_BYTE( 192 );
			WRITE_BYTE( 192 );
			WRITE_BYTE( !fOn );
			WRITE_COORD( 0 );
		MESSAGE_END();
	}
	m_fLightsOn = fOn;
}

void CWallHealthNew::StartThink( void )
{
	SetThink( &CWallHealthNew::Animate );
	pev->nextthink = pev->ltime + 0.1f;
}

void CWallHealthNew::Animate( void )
{
	if ( m_fRestore && m_fLightsOn )
	{
		m_fLightsOn = FALSE;
		m_fRestore = FALSE;
	}

	DispatchAnimEvents( 0.1f );
	StudioFrameAdvance();
	if ( m_fSequenceFinished )
	{
		if ( m_fPlayerIsNear && m_iIdleState == CHARGER_READY && m_iOn )
		{
			pev->sequence = LookupSequence( "shot_idle" );
			pev->frame = 0;
			ResetSequenceInfo();
		}
		else if ( m_fPlayerIsNear && m_iIdleState != CHARGER_READY && !m_iOn )
		{
			pev->sequence = LookupSequence( "prep_shot" );
			pev->frame = 0;
			ResetSequenceInfo();
			m_iIdleState = CHARGER_READY;
		}
		else if ( !m_fPlayerIsNear && m_iIdleState != CHARGER_REST && !m_iOn )
		{
			pev->sequence = LookupSequence( "still" );
			pev->frame = 0;
			ResetSequenceInfo();
			m_iIdleState = CHARGER_REST;
		}
	}

	if ( m_flNextReactivate > 0 && m_flNextReactivate < gpGlobals->time )
		Recharge();
	if ( m_flOffTime > 0 && m_flOffTime < gpGlobals->time )
		Off();

	if ( m_iJuice > 0 && FindPlayer() )
	{
		if ( !m_fPlayerIsNear )
		{
			pev->sequence = LookupSequence( "deploy" );
			pev->frame = 0;
			ResetSequenceInfo();
			m_fPlayerIsNear = TRUE;

			EMIT_SOUND( edict(), CHAN_ITEM, "items/medshot4.wav", 1, ATTN_NORM );
			m_flSoundTime = gpGlobals->time + 0.56f;
		}
		TrackPlayer();

		if ( m_flIdealArmYaw != m_flCurrentArmYaw )
		{
			if ( m_flIdealArmYaw < m_flCurrentArmYaw )
				m_flCurrentArmYaw -= min( m_flCurrentArmYaw - m_flIdealArmYaw, 5.0f );
			else
				m_flCurrentArmYaw += min( m_flIdealArmYaw - m_flCurrentArmYaw, 5.0f );
			m_flCurrentArmYaw = m_flIdealArmYaw;
			SetBoneController( CHARGER_CTRL_ARM, m_flCurrentArmYaw );
		}
		if ( m_flIdealEyeYaw != m_flCurrentEyeYaw )
		{
			if ( m_flIdealEyeYaw < m_flCurrentEyeYaw )
				m_flCurrentEyeYaw -= min( m_flCurrentEyeYaw - m_flIdealEyeYaw, 5.0f );
			else
				m_flCurrentEyeYaw += min( m_flIdealEyeYaw - m_flCurrentEyeYaw, 5.0f );
			m_flCurrentEyeYaw = m_flIdealEyeYaw;
			SetBoneController( CHARGER_CTRL_EYE, m_flCurrentEyeYaw );
		}
	}
	else if ( m_fPlayerIsNear )
	{
		m_flIdealArmYaw = 0;
		SetBoneController( CHARGER_CTRL_ARM, 0 );

		pev->sequence = LookupSequence( "retract_arm" );
		pev->frame = 0;
		ResetSequenceInfo();
		m_fPlayerIsNear = FALSE;
	}

	pev->nextthink = pev->ltime + 0.1f;
}

void RegisterHealthChargerMethods()
{
	RegisterMethodPointer("144", &CWallHealth::Recharge);
	RegisterMethodPointer("145", &CWallHealthNew::Animate);
	RegisterMethodPointer("146", &CWallHealthNew::StartThink);
	RegisterMethodPointer("147", &CWallHealthNewCanister::Animate);
	RegisterMethodPointer("148", &CWallHealth::Off);
}

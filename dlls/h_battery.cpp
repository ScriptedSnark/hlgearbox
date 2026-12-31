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
/*

===== h_battery.cpp ========================================================

  battery-related code

*/

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "monsters.h"
#include "player.h"
#include "saverestore.h"
#include "gamerules.h"
#include "effects.h"
#include "MethodPointerTable.h"

class CRecharge : public CBaseToggle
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

TYPEDESCRIPTION CRecharge::m_SaveData[] =
{
	DEFINE_FIELD( CRecharge, m_flNextCharge, FIELD_TIME ),
	DEFINE_FIELD( CRecharge, m_iReactivate, FIELD_INTEGER),
	DEFINE_FIELD( CRecharge, m_iJuice, FIELD_INTEGER),
	DEFINE_FIELD( CRecharge, m_iOn, FIELD_INTEGER),
	DEFINE_FIELD( CRecharge, m_flSoundTime, FIELD_TIME ),
};

IMPLEMENT_SAVERESTORE( CRecharge, CBaseEntity );

LINK_ENTITY_TO_CLASS(func_recharge, CRecharge);


void CRecharge::KeyValue( KeyValueData *pkvd )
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

void CRecharge::Spawn()
{
	Precache( );

	pev->solid		= SOLID_BSP;
	pev->movetype	= MOVETYPE_PUSH;

	UTIL_SetOrigin(pev, pev->origin);		// set size and link into world
	UTIL_SetSize(pev, pev->mins, pev->maxs);
	SET_MODEL(ENT(pev), STRING(pev->model) );
	m_iJuice = gSkillData.suitchargerCapacity;
	pev->frame = 0;			
}

void CRecharge::Precache()
{
	PRECACHE_SOUND("items/suitcharge1.wav");
	PRECACHE_SOUND("items/suitchargeno1.wav");
	PRECACHE_SOUND("items/suitchargeok1.wav");
}


void CRecharge::Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value )
{ 
	// Make sure that we have a caller
	// if it's not a player, ignore
	if ( !pActivator || !FClassnameIs(pActivator->pev, "player") )
		return;

	if ( pActivator->IsPlayer() &&
		(((CBasePlayer *)pActivator)->m_iHideHUD & HIDEHUD_WEAPON_SELECTION) )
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
			EMIT_SOUND(ENT(pev), CHAN_ITEM, "items/suitchargeno1.wav", 0.85, ATTN_NORM );
		}
		return;
	}

	pev->nextthink = pev->ltime + 0.25;
	SetThink(&CRecharge::Off);

	// Time to recharge yet?

	if (m_flNextCharge >= gpGlobals->time)
		return;

	m_hActivator = pActivator;

	//only recharge the player

	if (!m_hActivator->IsPlayer() )
		return;
	
	// Play the on sound or the looping charging sound
	if (!m_iOn)
	{
		m_iOn++;
		EMIT_SOUND(ENT(pev), CHAN_ITEM, "items/suitchargeok1.wav", 0.85, ATTN_NORM );
		m_flSoundTime = 0.56 + gpGlobals->time;
	}
	if ((m_iOn == 1) && (m_flSoundTime <= gpGlobals->time))
	{
		m_iOn++;
		EMIT_SOUND(ENT(pev), CHAN_STATIC, "items/suitcharge1.wav", 0.85, ATTN_NORM );
	}


	// charge the player
	if (m_hActivator->pev->armorvalue < 100)
	{
		m_iJuice--;
		m_hActivator->pev->armorvalue += 1;

		if (m_hActivator->pev->armorvalue > 100)
			m_hActivator->pev->armorvalue = 100;
	}

	// govern the rate of charge
	m_flNextCharge = gpGlobals->time + 0.1;
}

void CRecharge::Recharge(void)
{
	m_iJuice = gSkillData.suitchargerCapacity;
	pev->frame = 0;			
	SetThink( &CRecharge::SUB_DoNothing );
}

void CRecharge::Off(void)
{
	// Stop looping sound.
	if (m_iOn > 1)
		STOP_SOUND( ENT(pev), CHAN_STATIC, "items/suitcharge1.wav" );

	m_iOn = 0;

	if ((!m_iJuice) &&  ( ( m_iReactivate = g_pGameRules->FlHEVChargerRechargeTime() ) > 0) )
	{
		pev->nextthink = pev->ltime + m_iReactivate;
		SetThink(&CRecharge::Recharge);
	}
	else
		SetThink( &CRecharge::SUB_DoNothing );
}

class CRechargeField : public CBaseEntity
{
public:
	void Spawn( void );
	void Precache( void );
};

LINK_ENTITY_TO_CLASS( item_rechargefield, CRechargeField );

void CRechargeField::Spawn( void )
{
	Precache();
	pev->solid = SOLID_NOT;
	SET_MODEL( ENT(pev), "models/field.dol" );
	pev->movetype = MOVETYPE_NONE;
	UTIL_SetOrigin( pev, pev->origin );

	pev->rendermode = kRenderTransAlpha;
	pev->renderamt = 150;
}

void CRechargeField::Precache( void )
{
	PRECACHE_MODEL( "models/field.dol" );
}

CRechargeField *RechargeFieldCreate( Vector vecOrigin, Vector vecAngles )
{
	CRechargeField *pField = GetClassPtr( (CRechargeField *)NULL );
	pField->pev->classname = MAKE_STRING( "item_rechargefield" );
	pField->pev->origin = vecOrigin;
	pField->pev->angles = vecAngles;
	pField->Spawn();
	return pField;
}

enum recharge_state_e
{
	RECHARGE_NONE,
	RECHARGE_REST,
	RECHARGE_READY
};

#define HEV_CTRL_EYE		0
#define HEV_CTRL_CYLINDER1	1
#define HEV_CTRL_CYLINDER2	2
#define HEV_CTRL_ARM		3

#define HEV_BEAM_END		3
#define HEV_BEAM_START		4

class CRechargeNew : public CBaseToggle
{
public:
	void Spawn( void );
	void Precache( void );
	void KeyValue( KeyValueData *pkvd );
	void Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );
	int ObjectCaps( void ) { return CBaseToggle::ObjectCaps() | FCAP_CONTINUOUS_USE; }
	int Save( CSave &save );
	int Restore( CRestore &restore );
	void StartThink( void );
	void ChargerThink( void );
	void Off( void );
	void Recharge( void );
	BOOL FindPlayer( void );
	void TrackPlayer( void );
	float AngleToTarget( Vector vecDir );
	void SetLights( BOOL fOn );
	void SetCylinderLight( int iRadius );

	float m_flNextCharge;
	float m_flReactivate;
	int m_iJuice;
	int m_iOn;
	float m_flSoundTime;
	float m_flNextReactivate;
	EHANDLE m_hField;
	EHANDLE m_hPlayer;
	CBeam *m_pBeam;
	BOOL m_fPlayerIsNear;
	int m_iIdleState;
	float m_flIdealArmYaw;
	float m_flIdealEyeYaw;
	float m_flCurrentArmYaw;
	float m_flCurrentEyeYaw;
	float m_flOffTime;
	BOOL m_fLightsOn;
	BYTE m_rgUnused[4];
	float m_flCylinderRotation;
	BOOL m_fRestored;
};

LINK_ENTITY_TO_CLASS( item_recharge, CRechargeNew );

void CRechargeNew::SetLights( BOOL fOn )
{
	if ( fOn == m_fLightsOn )
		return;

	for ( int i = 1; i <= 2; i++ )
	{
		MESSAGE_BEGIN( MSG_BROADCAST, SVC_TEMPENTITY );
			WRITE_BYTE( TE_ELIGHT );
			WRITE_SHORT( entindex() + (i << 12) );
			WRITE_COORD( pev->origin.x );
			WRITE_COORD( pev->origin.y );
			WRITE_COORD( pev->origin.z );
			WRITE_COORD( 16 );
			WRITE_BYTE( 192 );
			WRITE_BYTE( 192 );
			WRITE_BYTE( 192 );
			WRITE_BYTE( !fOn );
			WRITE_COORD( 0 );
		MESSAGE_END();
	}
	m_fLightsOn = fOn;
}

void CRechargeNew::SetCylinderLight( int iRadius )
{
	MESSAGE_BEGIN( MSG_BROADCAST, SVC_TEMPENTITY );
		WRITE_BYTE( TE_ELIGHT );
		WRITE_SHORT( entindex() + (3 << 12) );
		WRITE_COORD( pev->origin.x );
		WRITE_COORD( pev->origin.y );
		WRITE_COORD( pev->origin.z );
		WRITE_COORD( iRadius );
		WRITE_BYTE( 192 );
		WRITE_BYTE( 192 );
		WRITE_BYTE( 0 );
		WRITE_BYTE( !iRadius );
		WRITE_COORD( 0 );
	MESSAGE_END();
}

TYPEDESCRIPTION gRechargeNewSaveData[] =
{
	DEFINE_FIELD( CRechargeNew, m_flNextCharge, FIELD_TIME ),
	DEFINE_FIELD( CRechargeNew, m_flReactivate, FIELD_FLOAT ),
	DEFINE_FIELD( CRechargeNew, m_iJuice, FIELD_INTEGER ),
	DEFINE_FIELD( CRechargeNew, m_iOn, FIELD_INTEGER ),
	DEFINE_FIELD( CRechargeNew, m_flSoundTime, FIELD_TIME ),
	DEFINE_FIELD( CRechargeNew, m_flNextReactivate, FIELD_TIME ),
	DEFINE_FIELD( CRechargeNew, m_hField, FIELD_EHANDLE ),
	DEFINE_FIELD( CRechargeNew, m_fPlayerIsNear, FIELD_BOOLEAN ),
	DEFINE_FIELD( CRechargeNew, m_iIdleState, FIELD_INTEGER ),
	DEFINE_FIELD( CRechargeNew, m_flIdealArmYaw, FIELD_FLOAT ),
	DEFINE_FIELD( CRechargeNew, m_flIdealEyeYaw, FIELD_FLOAT ),
	DEFINE_FIELD( CRechargeNew, m_flCurrentArmYaw, FIELD_FLOAT ),
	DEFINE_FIELD( CRechargeNew, m_flCurrentEyeYaw, FIELD_FLOAT ),
	DEFINE_FIELD( CRechargeNew, m_flOffTime, FIELD_TIME ),
	DEFINE_FIELD( CRechargeNew, m_fLightsOn, FIELD_BOOLEAN ),
	DEFINE_FIELD( CRechargeNew, m_flCylinderRotation, FIELD_FLOAT ),
	DEFINE_FIELD( CRechargeNew, m_pBeam, FIELD_CLASSPTR ),
};

int CRechargeNew::Save( CSave &save )
{
	if ( !CBaseToggle::Save( save ) )
		return 0;
	return save.WriteFields( "CRechargeNew", this, gRechargeNewSaveData, ARRAYSIZE(gRechargeNewSaveData) );
}

int CRechargeNew::Restore( CRestore &restore )
{
	if ( !CBaseToggle::Restore( restore ) )
		return 0;
	m_fRestored = TRUE;
	return restore.ReadFields( "CRechargeNew", this, gRechargeNewSaveData, ARRAYSIZE(gRechargeNewSaveData) );
}

void CRechargeNew::KeyValue( KeyValueData *pkvd )
{
	if ( FStrEq( pkvd->szKeyName, "style" ) || FStrEq( pkvd->szKeyName, "height" ) ||
		FStrEq( pkvd->szKeyName, "value1" ) || FStrEq( pkvd->szKeyName, "value2" ) || FStrEq( pkvd->szKeyName, "value3" ) )
	{
		pkvd->fHandled = TRUE;
	}
	else if ( FStrEq( pkvd->szKeyName, "dmdelay" ) )
	{
		m_flReactivate = atoi( pkvd->szValue );
		pkvd->fHandled = TRUE;
	}
	else
		CBaseToggle::KeyValue( pkvd );
}

void CRechargeNew::Spawn( void )
{
	Precache();
	pev->solid = SOLID_BBOX;
	SET_MODEL( ENT(pev), "models/hev.dol" );

	if ( pev->angles.y < 0 )
		pev->angles.y += 360;

	if ( pev->angles.y == 0 || pev->angles.y == 180 )
		UTIL_SetSize( pev, Vector(-16, -18, 0), Vector(16, 18, 32) );
	else
		UTIL_SetSize( pev, Vector(-18, -16, 0), Vector(18, 16, 32) );

	float flYaw = pev->angles.y;
	if ( (flYaw >= 0 && flYaw <= 45) || (flYaw > 315 && flYaw <= 360) )
		pev->view_ofs = Vector(4, -8, 16);
	else if ( flYaw > 45 && flYaw <= 135 )
		pev->view_ofs = Vector(8, -4, 16);
	else if ( flYaw > 135 && flYaw <= 225 )
		pev->view_ofs = Vector(-4, 8, 16);
	else if ( flYaw > 225 && flYaw <= 315 )
		pev->view_ofs = Vector(-8, 4, 16);

	m_hField = RechargeFieldCreate( pev->origin, pev->angles );

	m_flNextReactivate = 0;
	m_fPlayerIsNear = FALSE;
	m_iIdleState = RECHARGE_NONE;
	m_fLightsOn = FALSE;

	pev->movetype = MOVETYPE_PUSH;
	pev->skin = 0;
	pev->sequence = LookupSequence( "rest" );
	pev->frame = 0;
	ResetSequenceInfo();

	SetBoneController( HEV_CTRL_ARM, 0 );
	SetBoneController( HEV_CTRL_EYE, 0 );
	SetBoneController( HEV_CTRL_CYLINDER1, 0 );
	SetBoneController( HEV_CTRL_CYLINDER2, 0 );
	m_flCurrentArmYaw = m_flIdealArmYaw = 0;
	m_flCurrentEyeYaw = m_flIdealEyeYaw = 0;
	m_flOffTime = 0;

	UTIL_SetOrigin( pev, pev->origin );
	m_iJuice = gSkillData.suitchargerCapacity;

	SetThink( &CRechargeNew::StartThink );
	pev->nextthink = pev->ltime + 0.5f;

	m_flCylinderRotation = 0;
	m_pBeam = CBeam::BeamCreate( "sprites/lgtning.spz", 6 );
	if ( m_pBeam )
	{
		m_pBeam->EntsInit( entindex(), entindex() );
		m_pBeam->SetEndAttachment( HEV_BEAM_END );
		m_pBeam->SetStartAttachment( HEV_BEAM_START );
		m_pBeam->SetColor( 128, 192, 0 );
		m_pBeam->SetBrightness( 0 );
		m_pBeam->SetNoise( 15 );
	}
}

void CRechargeNew::Precache( void )
{
	PRECACHE_MODEL( "models/hev.dol" );
	UTIL_PrecacheOther( "item_rechargefield" );

	PRECACHE_SOUND( "items/suitcharge1.wav" );
	PRECACHE_SOUND( "items/suitchargeno1.wav" );
	PRECACHE_SOUND( "items/suitchargeok1.wav" );
}

void CRechargeNew::Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value )
{
	if ( !pActivator || !pActivator->IsPlayer() )
		return;
	if ( (pActivator->pev->origin - pev->origin).Length2D() > 48 )
		return;
	if ( ((CBasePlayer *)pActivator)->m_iHideHUD & HIDEHUD_WEAPON_SELECTION )
		return;

	if ( m_iJuice <= 0 || !(pActivator->pev->weapons & (1U << WEAPON_SUIT)) )
	{
		if ( m_flSoundTime <= gpGlobals->time )
		{
			m_flSoundTime = gpGlobals->time + 0.62f;
			EMIT_SOUND( ENT(pev), CHAN_ITEM, "items/suitchargeno1.wav", 0.85, ATTN_NORM );
		}
		return;
	}

	m_flOffTime = gpGlobals->time + 0.25f;
	if ( m_flNextCharge >= gpGlobals->time )
		return;

	if ( !m_iOn )
	{
		m_iOn = 1;
		EMIT_SOUND( ENT(pev), CHAN_ITEM, "items/suitchargeok1.wav", 0.85, ATTN_NORM );
		m_flSoundTime = gpGlobals->time + 0.56f;

		pev->sequence = LookupSequence( "give_charge" );
		pev->frame = 0;
		ResetSequenceInfo();
#if HLGBX_FIXES
		if ( m_pBeam )
#endif
			m_pBeam->SetBrightness( 196 );
	}
	if ( m_iOn == 1 && m_flSoundTime <= gpGlobals->time )
	{
		m_iOn = 2;
		EMIT_SOUND( ENT(pev), CHAN_STATIC, "items/suitcharge1.wav", 0.85, ATTN_NORM );
	}

	if ( pActivator->pev->armorvalue < 100 )
	{
		m_iJuice--;
		pActivator->pev->armorvalue += 1;
		if ( pActivator->pev->armorvalue > 100 )
			pActivator->pev->armorvalue = 100;
		if ( m_iJuice <= 0 )
		{
			pev->skin = 1;
			Off();
		}
	}
	m_flNextCharge = gpGlobals->time + 0.1f;
}

void CRechargeNew::Recharge( void )
{
	m_flNextReactivate = 0;
	m_iJuice = gSkillData.suitchargerCapacity;
}

void CRechargeNew::Off( void )
{
	if ( m_iOn >= 2 )
		STOP_SOUND( ENT(pev), CHAN_STATIC, "items/suitcharge1.wav" );
	m_iOn = 0;

	pev->sequence = LookupSequence( "retract_charge" );
	pev->frame = 0;
	ResetSequenceInfo();

	if ( !m_iJuice )
	{
		m_flReactivate = g_pGameRules->FlHEVChargerRechargeTime();
		if ( m_flReactivate > 0 )
			m_flNextReactivate = gpGlobals->time + m_flReactivate;
	}
	if ( m_pBeam )
		m_pBeam->SetBrightness( m_iJuice ? 96 : 0 );
	m_flOffTime = 0;
}

BOOL CRechargeNew::FindPlayer( void )
{
	BOOL fVisible = TRUE;
	for ( int i = 1; i <= gpGlobals->maxClients; i++ )
	{
		CBaseEntity *pPlayer = UTIL_PlayerByIndex( i );
		if ( !pPlayer || (pPlayer->pev->origin - pev->origin).Length() >= 96 )
			continue;

		CBaseEntity *pCurrentPlayer = m_hPlayer;
		if ( !pCurrentPlayer )
		{
			TraceResult tr;
			Vector vecSrc = pev->origin + pev->view_ofs;
			UTIL_TraceLine( vecSrc, pPlayer->BodyTarget( vecSrc ), ignore_monsters, ignore_glass, ENT(pev), &tr );
			if ( tr.flFraction != 1.0 )
				fVisible = FALSE;
		}
		if ( fVisible )
		{
			m_hPlayer = pPlayer;
			return TRUE;
		}
	}
	m_hPlayer = NULL;
	return FALSE;
}

float CRechargeNew::AngleToTarget( Vector vecDir )
{
	if ( vecDir == g_vecZero )
		return pev->angles.y;
	return UTIL_VecToYaw( vecDir );
}

void CRechargeNew::TrackPlayer( void )
{
	Vector vecArm = pev->origin;
	Vector vecEye = pev->origin;
	float flYaw = pev->angles.y;
	if ( (flYaw >= 0 && flYaw <= 45) || (flYaw > 315 && flYaw <= 360) )
	{
		vecArm = vecArm + Vector(4, 0, 16);
		vecEye = vecEye + Vector(4, -8, 16);
	}
	else if ( flYaw > 45 && flYaw <= 135 )
	{
		vecArm = vecArm + Vector(0, -4, 16);
		vecEye = vecEye + Vector(8, -4, 16);
	}
	else if ( flYaw > 135 && flYaw <= 225 )
	{
		vecArm = vecArm + Vector(-4, 0, 16);
		vecEye = vecEye + Vector(-4, 8, 16);
	}
	else if ( flYaw > 225 && flYaw <= 315 )
	{
		vecArm = vecArm + Vector(0, 4, 16);
		vecEye = vecEye + Vector(-8, 4, 16);
	}

	m_flIdealArmYaw = AngleToTarget( m_hPlayer->pev->origin - vecArm ) - pev->angles.y;
	if ( m_flIdealArmYaw > 180 )
		m_flIdealArmYaw -= 360;
	if ( m_flIdealArmYaw < -180 )
		m_flIdealArmYaw += 360;

	m_flIdealEyeYaw = AngleToTarget( m_hPlayer->pev->origin - vecEye ) - pev->angles.y;
	if ( m_flIdealEyeYaw > 180 )
		m_flIdealEyeYaw -= 360;
	if ( m_flIdealEyeYaw < -180 )
		m_flIdealEyeYaw += 360;
}

void CRechargeNew::StartThink( void )
{
	SetThink( &CRechargeNew::ChargerThink );
	pev->nextthink = pev->ltime + 0.1f;
}

void CRechargeNew::ChargerThink( void )
{
	if ( m_fRestored )
	{
		if ( m_pBeam )
		{
			m_pBeam->SetEndAttachment( HEV_BEAM_END );
			m_pBeam->SetStartAttachment( HEV_BEAM_START );
		}
		if ( m_fLightsOn )
			m_fLightsOn = FALSE;
		m_fRestored = FALSE;
	}

	DispatchAnimEvents( 0.1f );
	StudioFrameAdvance();
	if ( m_fSequenceFinished )
	{
		if ( m_fPlayerIsNear )
		{
			if ( m_iIdleState == RECHARGE_READY && m_iOn )
			{
				pev->sequence = LookupSequence( "charge_idle" );
				pev->frame = 0;
				ResetSequenceInfo();
			}
			else if ( m_iIdleState != RECHARGE_READY && !m_iOn )
			{
				pev->sequence = LookupSequence( "prep_charge" );
				pev->frame = 0;
				ResetSequenceInfo();
				m_iIdleState = RECHARGE_READY;
			}
		}
		else if ( m_iIdleState != RECHARGE_REST && !m_iOn )
		{
			pev->sequence = LookupSequence( "rest" );
			pev->frame = 0;
			ResetSequenceInfo();
			m_iIdleState = RECHARGE_REST;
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

			EMIT_SOUND( ENT(pev), CHAN_ITEM, "items/suitchargeok1.wav", 0.85, ATTN_NORM );
			m_flSoundTime = gpGlobals->time + 0.56f;
			if ( m_pBeam )
				m_pBeam->SetBrightness( 96 );
		}

		TrackPlayer();
		if ( m_flIdealArmYaw != m_flCurrentArmYaw )
		{
			if ( m_flIdealArmYaw < m_flCurrentArmYaw )
				m_flCurrentArmYaw -= min( m_flCurrentArmYaw - m_flIdealArmYaw, 5.0f );
			else
				m_flCurrentArmYaw += min( m_flIdealArmYaw - m_flCurrentArmYaw, 5.0f );
			m_flCurrentArmYaw = m_flIdealArmYaw;
			SetBoneController( HEV_CTRL_ARM, m_flCurrentArmYaw );
		}
		if ( m_flIdealEyeYaw != m_flCurrentEyeYaw )
		{
			if ( m_flIdealEyeYaw < m_flCurrentEyeYaw )
				m_flCurrentEyeYaw -= min( m_flCurrentEyeYaw - m_flIdealEyeYaw, 5.0f );
			else
				m_flCurrentEyeYaw += min( m_flIdealEyeYaw - m_flCurrentEyeYaw, 5.0f );
			m_flCurrentEyeYaw = m_flIdealEyeYaw;
			SetBoneController( HEV_CTRL_EYE, m_flCurrentEyeYaw );
		}
	}
	else if ( m_fPlayerIsNear )
	{
		m_flIdealArmYaw = 0;
		SetBoneController( HEV_CTRL_EYE, m_flIdealArmYaw );

		pev->sequence = LookupSequence( "retract_arm" );
		pev->frame = 0;
		ResetSequenceInfo();
		m_fPlayerIsNear = FALSE;
		if ( m_pBeam )
			m_pBeam->SetBrightness( 0 );
	}

	if ( m_iOn )
	{
		if ( m_flCylinderRotation < 360 )
			m_flCylinderRotation += 10;
		else
			m_flCylinderRotation = 0;
		SetBoneController( HEV_CTRL_CYLINDER1, m_flCylinderRotation );
		SetBoneController( HEV_CTRL_CYLINDER2, 360 - m_flCylinderRotation );
	}
	pev->nextthink = pev->ltime + 0.1f;
}

void RegisterRechargeMethods()
{
	RegisterMethodPointer("132", &CRecharge::Recharge);
	RegisterMethodPointer("133", &CRechargeNew::ChargerThink);
	RegisterMethodPointer("134", &CRechargeNew::StartThink);
	RegisterMethodPointer("135", &CRecharge::Off);
}

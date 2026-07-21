#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "client.h"
#include "player.h"
#include "weapons.h"
#include "gamerules.h"
#include "game.h"
#include "host.h"

extern DLL_GLOBAL BOOL g_fGameOver;
extern int gmsgGameMode;
extern int gmsgHudColor;

#define SWAP(a,b,temp)	((temp)=(a),(a)=(b),(b)=(temp))

CHalfLifeCoOp::CHalfLifeCoOp( void )
{
	m_DisableDeathMessages = FALSE;
	m_DisableDeathPenalty = FALSE;

	for ( int i = ARRAYSIZE( m_rgPlayerSlots ) - 1; i >= 0; i-- )
		m_rgPlayerSlots[i] = 0;

	m_iCurrentRole = 1;
	m_iPlayerCount = 0;
	m_iSidekickCount = 0;

	m_fUseSidekickSpawn = FALSE;
	m_fSidekicksSpawned = FALSE;
	m_flSidekickSpawnTime = 0;

	m_fInfiniteAmmo = FALSE;

	CVAR_SET_FLOAT( "mp_allowmonsters", 1 );
	m_fUpdatePlayerModels = FALSE;

	RefreshSkillData();
}

void CHalfLifeCoOp::RefreshSkillData( void )
{
	CVAR_SET_FLOAT( "skill", 2 );
	CGameRules::RefreshSkillData();
}

void CHalfLifeCoOp::Think( void )
{
	cvar_t *pSlowmo = GetEngineCVar( "cheat_slowmo" );

	if ( pSlowmo && pSlowmo->value > 0 && m_flSlowmoEndTime <= gpGlobals->time )
		SERVER_COMMAND( "host_framerate 0\n" );

	if ( g_fGameOver )
	{
		CHalfLifeMultiplay::Think();
		return;
	}

	if ( m_fUpdatePlayerModels )
	{
		for ( int i = 1; i <= gpGlobals->maxClients; i++ )
		{
			CBasePlayer *pPlayer = (CBasePlayer *)UTIL_PlayerByIndex( i );

			if ( pPlayer )
			{
				int iBody = pPlayer->m_iTeamNum == 1;
				pPlayer->SetBodygroup( 1, iBody );
				pPlayer->pev->skin = iBody;
			}
		}

		m_fUpdatePlayerModels = FALSE;
	}

	if ( host_numclients < 2 && !m_fSidekicksSpawned && m_iPlayerCount > 0 &&
		 m_flSidekickSpawnTime != 0 && m_flSidekickSpawnTime < gpGlobals->time )
	{
		for ( int i = ARRAYSIZE( m_rgPlayerSlots ) - m_iPlayerCount; i > 0; i-- )
			CreateSidekick();

		m_fSidekicksSpawned = TRUE;
	}
}

BOOL CHalfLifeCoOp::FAllowFlashlight( void )
{
	return FALSE;
}

BOOL CHalfLifeCoOp::IsMultiplayer( void )
{
	return FALSE;
}

BOOL CHalfLifeCoOp::IsDeathmatch( void )
{
	return FALSE;
}

BOOL CHalfLifeCoOp::IsTeamplay( void )
{
	return TRUE;
}

BOOL CHalfLifeCoOp::IsCoOp( void )
{
	return TRUE;
}

const char *CHalfLifeCoOp::GetGameDescription( void )
{
	return "HL Coopplay";
}

BOOL CHalfLifeCoOp::ClientCommand( CBasePlayer *, const char *pcmd )
{
	if ( FStrEq( pcmd, "menuselect" ) )
	{
		int argc = CMD_ARGC();

		return TRUE;
	}

	if ( FStrEq( pcmd, "coopsidekick" ) )
	{
		CreateSidekick();
		return TRUE;
	}

	if ( FStrEq( pcmd, "coopswitch" ) )
	{
		if ( host_numclients == 1 )
		{
			SwitchCoOpPlayer();
			return TRUE;
		}

		const char *pszMapName = STRING( gpGlobals->mapname );
		int length = strlen( pszMapName );
		if ( length >= 5 && !strncmp( "outro", pszMapName + length - 5, 5 ) )
			return TRUE;

		if ( CMD_ARGC() < 2 )
			return FALSE;

		int iClient = atoi( CMD_ARGV(1) );
		if ( iClient >= 0 && iClient < gpGlobals->maxClients )
		{
			CBasePlayer *pClient = (CBasePlayer *)UTIL_PlayerByIndex( iClient + 1 );
			if ( pClient )
			{
				char szCommand[32];

				pClient->m_fShowScores = !pClient->m_fShowScores;

				if ( pClient->m_fShowScores )
					sprintf( szCommand, "+showscores %d\n", iClient );
				else
					sprintf( szCommand, "-showscores %d\n", iClient );

				CLIENT_COMMAND( pClient->edict(), szCommand );
			}
		}

		return TRUE;
	}

	if ( FStrEq( pcmd, "slowmo" ) )
	{
		cvar_t *pSlowmo = GetEngineCVar( "cheat_slowmo" );

		if ( pSlowmo && pSlowmo->value > 0 && m_flNextSlowmoTime <= gpGlobals->time )
		{
			m_flSlowmoEndTime = gpGlobals->time + 4.0f;
			m_flNextSlowmoTime = gpGlobals->time + 25.0f;

			if ( host_numclients < 2 )
				SERVER_COMMAND( "host_framerate 0.006\n" );
			else
				SERVER_COMMAND( "host_framerate 0.007\n" );
		}

		return TRUE;
	}

	return FALSE;
}

void CHalfLifeCoOp::CreateSidekick( void )
{
	const char *pszName = coopslave.value > 0 ? "R-4913" : "Colette";
	edict_t *pEntity = g_engfuncs.pfnCreateFakeClient ? g_engfuncs.pfnCreateFakeClient( pszName ) : NULL;

	if ( FNullEnt( pEntity ) )
	{
		UTIL_ClientPrintAll( HUD_PRINTNOTIFY, "Max. Players reached.  Can't create AI Player!\n" );
		if ( g_engfuncs.pfnIsDedicatedServer )
			IS_DEDICATED_SERVER();

		return;
	}

	CBasePlayer *pPlayer = GetClassPtr( (CBasePlayer *)&pEntity->v );
	if ( g_engfuncs.pfnGetInfoKeyBuffer && g_engfuncs.pfnSetClientKeyValue )
	{
		if ( coopslave.value > 0 )
			g_engfuncs.pfnSetClientKeyValue( pPlayer->entindex(), g_engfuncs.pfnGetInfoKeyBuffer( pPlayer->edict() ), "model", "dm_slave" );
		else
			g_engfuncs.pfnSetClientKeyValue( pPlayer->entindex(), g_engfuncs.pfnGetInfoKeyBuffer( pPlayer->edict() ), "model", "ginacol" );
	}

	char szRejectReason[128];
	pszName = coopslave.value > 0 ? "R-4913" : "Colette";

	ClientConnect( pEntity, pszName, "127.0.0.1", szRejectReason );
	DispatchSpawn( pEntity );
	pPlayer->InitFakeClient();

	m_iSidekickCount++;
}

BOOL CHalfLifeCoOp::RemoveSidekick( Vector &vecOrigin, Vector &vecAngles, CBasePlayer *pPlayer )
{
	for ( int i = 0; i < ARRAYSIZE( m_rgPlayerSlots ); i++ )
	{
		CBasePlayer *pSidekick = (CBasePlayer *)UTIL_PlayerByIndex( m_rgPlayerSlots[i] );

		if ( pSidekick && FBitSet( pSidekick->pev->flags, FL_FAKECLIENT ) )
		{
			vecOrigin = pSidekick->pev->origin;
			SwapPlayerState( pPlayer, pSidekick );
			ClearBits( pPlayer->pev->flags, FL_FAKECLIENT );
			UTIL_Remove( pSidekick );

			m_rgPlayerSlots[i] = 0;
			m_iPlayerCount--;

			return TRUE;
		}
	}

	return FALSE;
}

void CHalfLifeCoOp::SwitchCoOpPlayer( void )
{
	CBasePlayer *pLocal = (CBasePlayer *)UTIL_PlayerByIndex( m_rgPlayerSlots[0] );
	CBasePlayer *pSidekick = (CBasePlayer *)UTIL_PlayerByIndex( m_rgPlayerSlots[1] );

	if ( !pLocal || !pSidekick || !((pLocal->pev->flags | pSidekick->pev->flags) & FL_FAKECLIENT) )
		return;

	SwapPlayerState( pSidekick, pLocal );

	ClearBits( pLocal->pev->flags, FL_FAKECLIENT );
	ClearSwitchTarget( pLocal );

	if ( coopslave.value <= 0 )
	{
		BOOL fFirstPlayer = pLocal->m_iTeamNum == 1;

		MESSAGE_BEGIN( MSG_ONE, gmsgHudColor, NULL, pLocal->edict() );
			WRITE_BYTE( fFirstPlayer ? 160 : 255 );
			WRITE_BYTE( fFirstPlayer ? 160 : 128 );
			WRITE_BYTE( fFirstPlayer ? 192 : 64 );
		MESSAGE_END();
	}

	SetBits( pSidekick->pev->flags, FL_FAKECLIENT );
	pSidekick->m_hFakeClientAttacker = NULL;
	pSidekick->m_afFakeClientFlags = 0;
	ClearSwitchTarget( pSidekick );

	m_iCurrentRole = m_iCurrentRole == 1 ? 2 : 1;
}

void CHalfLifeCoOp::ClearSwitchTarget( CBasePlayer *pPlayer )
{
	CBaseEntity *pTarget = pPlayer->m_hTargetedEnemy;

	if ( !pTarget )
		return;

	ClearBits( pTarget->pev->effects, EF_TARGET_PLAYER1 );
	pPlayer->m_hTargetedEnemy = NULL;

	UTIL_Remove( pPlayer->m_hTargetingSpot );
	pPlayer->m_hTargetingSpot = NULL;

	if ( g_engfuncs.pfnSetLocalClientTarget )
		g_engfuncs.pfnSetLocalClientTarget( 1, 0 );
}

void CHalfLifeCoOp::SwapPlayerState( CBasePlayer *pSidekick, CBasePlayer *pLocal )
{
	if ( !pSidekick || !pSidekick->IsAlive() || !pLocal )
		return;

	entvars_t *pevLocal = pLocal->pev;
	entvars_t *pevSidekick = pSidekick->pev;

	Vector vecTemp = pevLocal->origin;
	pevLocal->origin = pevSidekick->origin;
	UTIL_SetOrigin( pevLocal, pevLocal->origin );

	pevSidekick->origin = vecTemp;
	UTIL_SetOrigin( pevSidekick, pevSidekick->origin );

	SWAP( pevLocal->v_angle, pevSidekick->v_angle, vecTemp );
	pevLocal->fixangle = pevSidekick->fixangle = 1;

	SWAP( pevLocal->angles, pevSidekick->angles, vecTemp );
	pevLocal->ideal_yaw = pevLocal->angles.y;
	pevSidekick->ideal_yaw = pevSidekick->angles.y;

	SWAP( pevLocal->velocity, pevSidekick->velocity, vecTemp );
	SWAP( pevLocal->avelocity, pevSidekick->avelocity, vecTemp );

	if ( g_engfuncs.pfnGetInfoKeyBuffer && g_engfuncs.pfnInfoKeyValue && g_engfuncs.pfnSetClientKeyValue )
	{
		char szModel[128];
		char *pLocalInfo = g_engfuncs.pfnGetInfoKeyBuffer( pLocal->edict() );
		strncpy( szModel, g_engfuncs.pfnInfoKeyValue( pLocalInfo, "model" ), sizeof(szModel) );
		szModel[sizeof(szModel) - 1] = 0;

		char *pSidekickInfo = g_engfuncs.pfnGetInfoKeyBuffer( pSidekick->edict() );

		g_engfuncs.pfnSetClientKeyValue( pLocal->entindex(), pLocalInfo, "model", g_engfuncs.pfnInfoKeyValue( pSidekickInfo, "model" ) );
		g_engfuncs.pfnSetClientKeyValue( pSidekick->entindex(), pSidekickInfo, "model", szModel );
	}

	CBasePlayerItem *rgpItems[MAX_ITEM_TYPES];

	memcpy( rgpItems, pLocal->m_rgpPlayerItems, sizeof(rgpItems) );
	memcpy( pLocal->m_rgpPlayerItems, pSidekick->m_rgpPlayerItems, sizeof(rgpItems) );
	memcpy( pSidekick->m_rgpPlayerItems, rgpItems, sizeof(rgpItems) );

	for ( int i = 0; i < MAX_ITEM_TYPES; i++ )
	{
		for ( CBasePlayerItem *pItem = pLocal->m_rgpPlayerItems[i]; pItem; pItem = pItem->m_pNext )
			pItem->m_pPlayer = pLocal;
	}

	for ( int i = 0; i < MAX_ITEM_TYPES; i++ )
	{
		for ( CBasePlayerItem *pItem = pSidekick->m_rgpPlayerItems[i]; pItem; pItem = pItem->m_pNext )
			pItem->m_pPlayer = pSidekick;
	}

	CBasePlayerItem *pTemp;

	SWAP( pLocal->m_pActiveItem, pSidekick->m_pActiveItem, pTemp );
	SWAP( pLocal->m_pLastItem, pSidekick->m_pLastItem, pTemp );

	int rgAmmo[MAX_AMMO_SLOTS];

	memcpy( rgAmmo, pLocal->m_rgAmmo, sizeof(rgAmmo) );
	memcpy( pLocal->m_rgAmmo, pSidekick->m_rgAmmo, sizeof(rgAmmo) );
	memcpy( pSidekick->m_rgAmmo, rgAmmo, sizeof(rgAmmo) );

	pLocal->SwitchWeapon( pLocal->m_pActiveItem );
	pSidekick->SwitchWeapon( pSidekick->m_pActiveItem );

	float flTemp;
	int iTemp;

	SWAP( pevLocal->health, pevSidekick->health, flTemp );
	SWAP( pevLocal->armorvalue, pevSidekick->armorvalue, flTemp );
	SWAP( pLocal->m_flFallVelocity, pSidekick->m_flFallVelocity, flTemp );
	SWAP( pevLocal->weapons, pevSidekick->weapons, iTemp );
	SWAP( pevLocal->deadflag, pevSidekick->deadflag, iTemp );

	SWAP( pevLocal->view_ofs, pevSidekick->view_ofs, vecTemp );
	SWAP( pevLocal->movetype, pevSidekick->movetype, iTemp );
	SWAP( pevLocal->solid, pevSidekick->solid, iTemp );
	SWAP( pevLocal->flags, pevSidekick->flags, iTemp );
	SetBits( pevSidekick->flags, FL_FAKECLIENT );
	SWAP( pevLocal->takedamage, pevSidekick->takedamage, flTemp );

	SWAP( pevLocal->mins, pevSidekick->mins, vecTemp );
	SWAP( pevLocal->maxs, pevSidekick->maxs, vecTemp );

	UTIL_SetSize( pevLocal, pevLocal->mins, pevLocal->maxs );
	UTIL_SetSize( pevSidekick, pevSidekick->mins, pevSidekick->maxs );

	SWAP( pLocal->m_flFlashLightTime, pSidekick->m_flFlashLightTime, flTemp );
	SWAP( pLocal->m_iFlashBattery, pSidekick->m_iFlashBattery, iTemp );

	BOOL fLocalLight = pLocal->FlashlightIsOn();

	if ( pSidekick->FlashlightIsOn() )
		pLocal->FlashlightTurnOn();
	else
		pLocal->FlashlightTurnOff();

	if ( fLocalLight )
		pSidekick->FlashlightTurnOn();
	else
		pSidekick->FlashlightTurnOff();

	SWAP( pevLocal->sequence, pevSidekick->sequence, iTemp );
	SWAP( pevLocal->gaitsequence, pevSidekick->gaitsequence, iTemp );
	SWAP( pevLocal->frame, pevSidekick->frame, flTemp );

	pLocal->m_hEnemy = NULL;
	pSidekick->m_hEnemy = NULL;

	SWAP( pLocal->m_iTeamNum, pSidekick->m_iTeamNum, iTemp );
	SWAP( pevLocal->frags, pevSidekick->frags, flTemp );
	SWAP( pLocal->m_iDeaths, pSidekick->m_iDeaths, iTemp );
	SWAP( pLocal->m_iShotsFired, pSidekick->m_iShotsFired, iTemp );
	SWAP( pLocal->m_iShotsHit, pSidekick->m_iShotsHit, iTemp );
	SWAP( pLocal->m_iDamageTaken, pSidekick->m_iDamageTaken, iTemp );

	if ( coopslave.value <= 0 )
	{
		if ( pevLocal->modelindex > 0 )
		{
			int iBody = pLocal->m_iTeamNum == 1;
			pLocal->SetBodygroup( 1, iBody );
			pevLocal->skin = iBody;
		}

		if ( pevSidekick->modelindex > 0 )
		{
			int iBody = pSidekick->m_iTeamNum == 1;
			pSidekick->SetBodygroup( 1, iBody );
			pevSidekick->skin = iBody;
		}
	}
}

BOOL CHalfLifeCoOp::ClientConnected( edict_t *, const char *, const char *, char [128] )
{
	return TRUE;
}

void CHalfLifeCoOp::InitHUD( CBasePlayer *pPlayer )
{
	CHalfLifeMultiplay::InitHUD( pPlayer );

	if ( g_engfuncs.pfnGetInfoKeyBuffer && g_engfuncs.pfnSetClientKeyValue )
	{
		char *pszName;

		if ( coopslave.value > 0 )
		{
			g_engfuncs.pfnSetClientKeyValue( pPlayer->entindex(), g_engfuncs.pfnGetInfoKeyBuffer( pPlayer->edict() ), "model", "dm_slave" );

			if ( pPlayer->m_iTeamNum == 1 )
				pszName = "X-8973";
			else
				pszName = "R-4913";
		}
		else
		{
			g_engfuncs.pfnSetClientKeyValue( pPlayer->entindex(), g_engfuncs.pfnGetInfoKeyBuffer( pPlayer->edict() ), "model", "ginacol" );

			if ( pPlayer->m_iTeamNum == 1 )
				pszName = "Gina";
			else
				pszName = "Colette";
		}

		g_engfuncs.pfnSetClientKeyValue( pPlayer->entindex(), g_engfuncs.pfnGetInfoKeyBuffer( pPlayer->edict() ), "name", pszName );
	}

	BOOL fFirstPlayer = pPlayer->m_iTeamNum == 1;

	MESSAGE_BEGIN( MSG_ONE, gmsgHudColor, NULL, pPlayer->edict() );
		WRITE_BYTE( fFirstPlayer ? 160 : 255 );
		WRITE_BYTE( fFirstPlayer ? 160 : 128 );
		WRITE_BYTE( fFirstPlayer ? 192 : 64 );
	MESSAGE_END();

	if ( m_fInfiniteAmmo )
		pPlayer->SendAmmoUpdate();

	m_fUpdatePlayerModels = TRUE;
}

void CHalfLifeCoOp::ClientDisconnected( edict_t * )
{
}

void CHalfLifeCoOp::UpdateGameMode( CBasePlayer *pPlayer )
{
	MESSAGE_BEGIN( MSG_ONE, gmsgGameMode, NULL, pPlayer->edict() );
		WRITE_BYTE( 1 );
	MESSAGE_END();
}

float CHalfLifeCoOp::FlPlayerFallDamage( CBasePlayer *pPlayer )
{
	pPlayer->m_flFallVelocity -= PLAYER_MAX_SAFE_FALL_SPEED;

	return pPlayer->m_flFallVelocity * DAMAGE_FOR_FALL_SPEED;
}

BOOL CHalfLifeCoOp::FPlayerCanTakeDamage( CBasePlayer *pPlayer, CBaseEntity *pAttacker )
{
	if ( pAttacker != pPlayer && pAttacker && pAttacker->IsPlayer() )
		return FALSE;

	return CHalfLifeMultiplay::FPlayerCanTakeDamage( pPlayer, pAttacker );
}

BOOL CHalfLifeCoOp::ShouldAutoAim( CBasePlayer *pPlayer, edict_t *pTarget )
{
	CBaseEntity *pEntity = CBaseEntity::Instance( pTarget );

	if ( pEntity && pEntity->IsPlayer() )
		return PlayerRelationship( pPlayer, pEntity ) != GR_TEAMMATE;

	return TRUE;
}

int CHalfLifeCoOp::AddPlayer( CBasePlayer *pPlayer )
{
	for ( int i = 0; i < ARRAYSIZE( m_rgPlayerSlots ); i++ )
	{
		if ( !m_rgPlayerSlots[i] )
		{
			m_rgPlayerSlots[i] = pPlayer->entindex();
			m_iPlayerCount++;

			return i + 1;
		}
	}

	return 0;
}

int CHalfLifeCoOp::FindPlayerSlot( CBasePlayer *pPlayer )
{
	for ( int i = 0; i < ARRAYSIZE( m_rgPlayerSlots ); i++ )
	{
		if ( m_rgPlayerSlots[i] == pPlayer->entindex() )
			return i + 1;
	}

	return 0;
}

void CHalfLifeCoOp::RemovePlayer( CBasePlayer *pPlayer )
{
	for ( int i = 0; i < ARRAYSIZE( m_rgPlayerSlots ); i++ )
	{
		if ( m_rgPlayerSlots[i] == pPlayer->entindex() )
		{
			m_rgPlayerSlots[i] = 0;
			m_iPlayerCount--;

			return;
		}
	}
}

void CHalfLifeCoOp::PlayerSpawn( CBasePlayer *pPlayer )
{
	SetBits( pPlayer->pev->weapons, 1U << WEAPON_SUIT );

	CBaseEntity *pEquipment = NULL;

	while ( (pEquipment = UTIL_FindEntityByClassname( pEquipment, "game_player_equip" )) != NULL )
		pEquipment->Touch( pPlayer );

	if ( m_iSidekickCount > 0 && m_iPlayerCount == ARRAYSIZE( m_rgPlayerSlots ) )
		RemoveSidekick( m_vecSidekickOrigin, m_vecSidekickAngles, pPlayer );

	pPlayer->m_iTeamNum = AddPlayer( pPlayer );
	GetPlayerSpawnSpot( pPlayer );

	m_flSidekickSpawnTime = gpGlobals->time + 1;
	pPlayer->InitInfiniteAmmo( FALSE, &m_fInfiniteAmmo );
}

edict_t *CHalfLifeCoOp::GetPlayerSpawnSpot( CBasePlayer *pPlayer )
{
	if ( !m_fUseSidekickSpawn )
		return CHalfLifeMultiplay::GetPlayerSpawnSpot( pPlayer );

	pPlayer->pev->origin = m_vecSidekickOrigin + Vector( 0, 0, 1 );
	pPlayer->pev->v_angle = g_vecZero;
	pPlayer->pev->velocity = g_vecZero;
	pPlayer->pev->angles = m_vecSidekickAngles;
	pPlayer->pev->punchangle = g_vecZero;
	pPlayer->pev->fixangle = TRUE;

	m_fUseSidekickSpawn = FALSE;

	return NULL;
}

void CHalfLifeCoOp::PlayerThink( CBasePlayer * )
{
}

BOOL CHalfLifeCoOp::FPlayerCanRespawn( CBasePlayer * )
{
	return FALSE;
}

float CHalfLifeCoOp::FlPlayerSpawnTime( CBasePlayer * )
{
	return gpGlobals->time;
}

int CHalfLifeCoOp::IPointsForKill( CBasePlayer *pAttacker, CBasePlayer *pKilled )
{
	if ( !pKilled )
		return 0;

	if ( pAttacker && pAttacker != pKilled && PlayerRelationship( pAttacker, pKilled ) == GR_TEAMMATE )
		return -1;

	return 1;
}

void CHalfLifeCoOp::PlayerKilled( CBasePlayer *pVictim, entvars_t *, entvars_t * )
{
	const char *pszTarget = pVictim->m_iTeamNum == 1 ? "decay_player1_dead" : "decay_player2_dead";
	edict_t *pentTrigger = FIND_ENTITY_BY_TARGETNAME( NULL, pszTarget );

	if ( FNullEnt( pentTrigger ) )
	{
		ALERT( at_error, "Could not find trigger_enddecay for player death!\n" );
		return;
	}

	CBaseEntity *pTrigger = CBaseEntity::Instance( pentTrigger );

	if ( pTrigger )
		pTrigger->Use( pVictim, pVictim, USE_TOGGLE, 0 );
}

void CHalfLifeCoOp::DeathNotice( CBasePlayer *, entvars_t *, entvars_t * )
{
}

void CHalfLifeCoOp::MonsterKilled( CBaseMonster *pVictim, entvars_t *pevKiller, entvars_t * )
{
	if ( !pevKiller )
		return;

	CBaseEntity *pKiller = CBaseEntity::Instance( pevKiller );

	if ( !pKiller || !pKiller->IsPlayer() || pVictim->IsPlayer() )
		return;

	CBasePlayer *pPlayer = (CBasePlayer *)pKiller;
	pevKiller->frags += IPointsForMonsterKill( pPlayer, pVictim );
	pPlayer->SendScoreInfo( MSG_ALL, NULL, host_numclients == 1 ? pPlayer->m_iTeamNum : pPlayer->entindex() );
}

int CHalfLifeCoOp::IPointsForMonsterKill( CBasePlayer *, CBaseMonster *pVictim )
{
	return pVictim != NULL;
}

int CHalfLifeCoOp::DeadPlayerWeapons( CBasePlayer * )
{
	return GR_PLR_DROP_GUN_NO;
}

int CHalfLifeCoOp::PlayerRelationship( CBaseEntity *, CBaseEntity * )
{
	return GR_TEAMMATE;
}

BOOL CHalfLifeCoOp::PlayTextureSounds( void )
{
	return TRUE;
}

BOOL CHalfLifeCoOp::FAllowMonsters( void )
{
	return TRUE;
}

CBasePlayer *CHalfLifeCoOp::GetPlayerByTeamNumber( int teamNumber )
{
	for ( int i = 1; i <= gpGlobals->maxClients; i++ )
	{
		edict_t *pEdict = INDEXENT( i );

		if ( FNullEnt( pEdict ) || pEdict->free )
			continue;

		CBasePlayer *pPlayer = (CBasePlayer *)CBaseEntity::Instance( pEdict );

		if ( pPlayer && pPlayer->m_iTeamNum == teamNumber )
			return pPlayer;
	}

	return NULL;
}

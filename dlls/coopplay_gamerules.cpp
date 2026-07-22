#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "player.h"
#include "gamerules.h"
#include "game.h"
#include "weapons.h"

extern DLL_GLOBAL BOOL g_fGameOver;
extern int gmsgGameMode;

CHalfLifeCoopplay::CHalfLifeCoopplay( void )
{
	m_DisableDeathMessages = FALSE;
	m_DisableDeathPenalty = FALSE;

	CVAR_SET_FLOAT( "mp_allowmonsters", 1 );
}

void CHalfLifeCoopplay::Think( void )
{
	if ( g_fGameOver )
		CHalfLifeMultiplay::Think();
}

BOOL CHalfLifeCoopplay::IsTeamplay( void )
{
	return TRUE;
}

BOOL CHalfLifeCoopplay::IsCoOp( void )
{
	return TRUE;
}

BOOL CHalfLifeCoopplay::IsCoopplay( void )
{
	return TRUE;
}

const char *CHalfLifeCoopplay::GetGameDescription( void )
{
	return "HL Coopplay";
}

BOOL CHalfLifeCoopplay::ClientCommand( CBasePlayer *, const char *pcmd )
{
	if ( FStrEq( pcmd, "menuselect" ) )
	{
		int argc = CMD_ARGC();

		return TRUE;
	}

	return FALSE;
}

void CHalfLifeCoopplay::UpdateGameMode( CBasePlayer *pPlayer )
{
	MESSAGE_BEGIN( MSG_ONE, gmsgGameMode, NULL, pPlayer->edict() );
		WRITE_BYTE( 1 );
	MESSAGE_END();
}

float CHalfLifeCoopplay::FlPlayerFallDamage( CBasePlayer *pPlayer )
{
	pPlayer->m_flFallVelocity -= PLAYER_MAX_SAFE_FALL_SPEED;

	return pPlayer->m_flFallVelocity * DAMAGE_FOR_FALL_SPEED;
}

BOOL CHalfLifeCoopplay::ShouldAutoAim( CBasePlayer *pPlayer, edict_t *pTarget )
{
	CBaseEntity *pEntity = CBaseEntity::Instance( pTarget );

	if ( pEntity && pEntity->IsPlayer() )
		return PlayerRelationship( pPlayer, pEntity ) != GR_TEAMMATE;

	return TRUE;
}

BOOL CHalfLifeCoopplay::FPlayerCanRespawn( CBasePlayer * )
{
	return TRUE;
}

float CHalfLifeCoopplay::FlPlayerSpawnTime( CBasePlayer * )
{
	return gpGlobals->time;
}

int CHalfLifeCoopplay::IPointsForKill( CBasePlayer *pAttacker, CBasePlayer *pKilled )
{
	if ( !pKilled )
		return 0;

	if ( pAttacker && pAttacker != pKilled && PlayerRelationship( pAttacker, pKilled ) == GR_TEAMMATE )
		return -1;

	return 1;
}

void CHalfLifeCoopplay::PlayerKilled( CBasePlayer *pVictim, entvars_t *pevKiller, entvars_t *pevInflictor )
{
	if ( !m_DisableDeathPenalty )
		CHalfLifeMultiplay::PlayerKilled( pVictim, pevKiller, pevInflictor );
}

void CHalfLifeCoopplay::DeathNotice( CBasePlayer *, entvars_t *, entvars_t * )
{
}

void CHalfLifeCoopplay::MonsterKilled( CBaseMonster *pVictim, entvars_t *pevKiller, entvars_t * )
{
	if ( !pevKiller )
		return;

	CBaseEntity *pKiller = CBaseEntity::Instance( pevKiller );

	if ( !pKiller || !pKiller->IsPlayer() || pVictim->IsPlayer() )
		return;

	CBasePlayer *pPlayer = (CBasePlayer *)pKiller;
	pevKiller->frags += IPointsForMonsterKill( pPlayer, pVictim );
	pPlayer->SendScoreInfo( MSG_ALL );
}

int CHalfLifeCoopplay::IPointsForMonsterKill( CBasePlayer *, CBaseMonster *pVictim )
{
	return pVictim != NULL;
}

int CHalfLifeCoopplay::WeaponShouldRespawn( CBasePlayerItem *pWeapon )
{
	if ( coopweprespawn.value > 0 )
		return CHalfLifeMultiplay::WeaponShouldRespawn( pWeapon );

	return GR_WEAPON_RESPAWN_NO;
}

float CHalfLifeCoopplay::FlWeaponRespawnTime( CBasePlayerItem *pWeapon )
{
	if ( coopweprespawn.value > 0 )
		return CHalfLifeMultiplay::FlWeaponRespawnTime( pWeapon );

	return -1;
}

float CHalfLifeCoopplay::FlWeaponTryRespawn( CBasePlayerItem *pWeapon )
{
	if ( coopweprespawn.value > 0 && pWeapon && pWeapon->m_iId && (pWeapon->iFlags() & ITEM_FLAG_LIMITINWORLD) &&
		NUMBER_OF_ENTITIES() >= gpGlobals->maxEntities - 100 )
		return FlWeaponRespawnTime( pWeapon );

	return 0;
}

int CHalfLifeCoopplay::ItemShouldRespawn( CItem *pItem )
{
	if ( coopweprespawn.value > 0 )
		return CHalfLifeMultiplay::ItemShouldRespawn( pItem );

	return GR_ITEM_RESPAWN_NO;
}

float CHalfLifeCoopplay::FlItemRespawnTime( CItem *pItem )
{
	if ( coopweprespawn.value > 0 )
		return CHalfLifeMultiplay::FlItemRespawnTime( pItem );

	return -1;
}

int CHalfLifeCoopplay::AmmoShouldRespawn( CBasePlayerAmmo *pAmmo )
{
	if ( coopweprespawn.value > 0 )
		return CHalfLifeMultiplay::AmmoShouldRespawn( pAmmo );

	return GR_AMMO_RESPAWN_NO;
}

float CHalfLifeCoopplay::FlAmmoRespawnTime( CBasePlayerAmmo *pAmmo )
{
	if ( coopweprespawn.value > 0 )
		return CHalfLifeMultiplay::FlAmmoRespawnTime( pAmmo );

	return -1;
}

float CHalfLifeCoopplay::FlHealthChargerRechargeTime( void )
{
	return coopweprespawn.value > 0 ? 60 : 0;
}

int CHalfLifeCoopplay::DeadPlayerWeapons( CBasePlayer * )
{
	return GR_PLR_DROP_GUN_NO;
}

BOOL CHalfLifeCoopplay::FAllowMonsters( void )
{
	return TRUE;
}

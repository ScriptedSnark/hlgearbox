#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "gamerules.h"
#include "game.h"
#include "weapons.h"

int CHalfLifeCoOp::WeaponShouldRespawn( CBasePlayerItem *pWeapon )
{
	if ( coopweprespawn.value > 0 )
		return CHalfLifeMultiplay::WeaponShouldRespawn( pWeapon );

	return GR_WEAPON_RESPAWN_NO;
}

float CHalfLifeCoOp::FlWeaponRespawnTime( CBasePlayerItem *pWeapon )
{
	if ( coopweprespawn.value > 0 )
		return CHalfLifeMultiplay::FlWeaponRespawnTime( pWeapon );

	return -1;
}

float CHalfLifeCoOp::FlWeaponTryRespawn( CBasePlayerItem *pWeapon )
{
	if ( coopweprespawn.value > 0 && pWeapon && pWeapon->m_iId && (pWeapon->iFlags() & ITEM_FLAG_LIMITINWORLD) &&
		NUMBER_OF_ENTITIES() >= gpGlobals->maxEntities - 100 )
		return FlWeaponRespawnTime( pWeapon );

	return 0;
}

int CHalfLifeCoOp::ItemShouldRespawn( CItem *pItem )
{
	if ( coopweprespawn.value > 0 )
		return CHalfLifeMultiplay::ItemShouldRespawn( pItem );

	return GR_ITEM_RESPAWN_NO;
}

float CHalfLifeCoOp::FlItemRespawnTime( CItem *pItem )
{
	if ( coopweprespawn.value > 0 )
		return CHalfLifeMultiplay::FlItemRespawnTime( pItem );

	return -1;
}

int CHalfLifeCoOp::AmmoShouldRespawn( CBasePlayerAmmo *pAmmo )
{
	if ( coopweprespawn.value > 0 )
		return CHalfLifeMultiplay::AmmoShouldRespawn( pAmmo );

	return GR_AMMO_RESPAWN_NO;
}

float CHalfLifeCoOp::FlAmmoRespawnTime( CBasePlayerAmmo *pAmmo )
{
	if ( coopweprespawn.value > 0 )
		return CHalfLifeMultiplay::FlAmmoRespawnTime( pAmmo );

	return -1;
}

float CHalfLifeCoOp::FlHealthChargerRechargeTime( void )
{
	return coopweprespawn.value > 0 ? 60 : 0;
}

float CHalfLifeCoOp::FlHEVChargerRechargeTime( void )
{
	return coopweprespawn.value > 0 ? 60 : 0;
}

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

===== h_export.cpp ========================================================

  Entity classes exported by Halflife.

*/

#include "extdll.h"

// Holds engine functionality callbacks
enginefuncs_t g_engfuncs;
globalvars_t  *gpGlobals;

void RegisterFlockingFlyerMethods();
void RegisterAirtankMethods();
void RegisterAlienFlyerMethods();
void RegisterApacheMethods();
void RegisterBarnacleMethods();
void RegisterTalkMonsterMethods();
void RegisterBigMommaMethods();
void RegisterBrushModelMethods();
void RegisterBullsquidMethods();
void RegisterButtonMethods();
void RegisterCombatMethods();
#if !defined( OEM_BUILD ) && !defined( HLDEMO_BUILD )
void RegisterControllerMethods();
void RegisterCrossbowMethods();
#endif
void RegisterCrowbarMethods();
void RegisterDoorMethods();
void RegisterEffectMethods();
void RegisterExplosionMethods();
void RegisterEyeScannerMethods();
void RegisterFocusEmitterMethods();
void RegisterControllerHudMethods();
void RegisterBreakableMethods();
void RegisterGrenadeMethods();
void RegisterRechargeMethods();
void RegisterLegacyCineMethods();
void RegisterWeaponItemMethods();
void RegisterHeadCrabMethods();
void RegisterHealthChargerMethods();
void RegisterHumanGruntMethods();
void RegisterWorldMethods();
void RegisterHornetMethods();
#if !defined( OEM_BUILD ) && !defined( HLDEMO_BUILD )
void RegisterIchthyosaurMethods();
#endif
void RegisterISlaveCollarMethods();
void RegisterWeaponISlaveMethods();
void RegisterItemMethods();
void RegisterLeechMethods();
void RegisterLightMethods();
void RegisterMonsterMakerMethods();
void RegisterMonsterMethods();
void RegisterMonsterTankMethods();
void RegisterMortarMethods();
#if !defined( OEM_BUILD ) && !defined( HLDEMO_BUILD )
void RegisterNihilanthMethods();
#endif
void RegisterNodeMethods();
void RegisterOspreyMethods();
void RegisterPlatformMethods();
void RegisterPlayerMethods();
#ifndef OEM_BUILD
void RegisterRpgMethods();
#endif
#if !defined( OEM_BUILD ) && !defined( HLDEMO_BUILD )
void RegisterSatchelMethods();
#endif
void RegisterScientistMethods();
void RegisterScriptedMethods();
void RegisterSoundMethods();
#if !defined( OEM_BUILD ) && !defined( HLDEMO_BUILD )
void RegisterSqueakGrenadeMethods();
#endif
void RegisterBaseEntityMethods();
#if !defined( OEM_BUILD ) && !defined( HLDEMO_BUILD )
void RegisterTentacleMethods();
void RegisterTentacleDecayMethods();
#endif
void RegisterTriggerMethods();
void RegisterTripmineMethods();
void RegisterTurretMethods();

extern "C" void GiveFnptrsToDll( enginefuncs_t *pengfuncsFromEngine, globalvars_t *pGlobals )
{
	memcpy(&g_engfuncs, pengfuncsFromEngine, sizeof(enginefuncs_t));
	gpGlobals = pGlobals;
	RegisterFlockingFlyerMethods();
	RegisterAirtankMethods();
	RegisterAlienFlyerMethods();
	RegisterApacheMethods();
	RegisterBarnacleMethods();
	RegisterTalkMonsterMethods();
	RegisterBigMommaMethods();
	RegisterBrushModelMethods();
	RegisterBullsquidMethods();
	RegisterButtonMethods();
	RegisterCombatMethods();
#if !defined( OEM_BUILD ) && !defined( HLDEMO_BUILD )
	RegisterControllerMethods();
	RegisterCrossbowMethods();
#endif
	RegisterCrowbarMethods();
	RegisterDoorMethods();
	RegisterEffectMethods();
	RegisterExplosionMethods();
	RegisterEyeScannerMethods();
	RegisterFocusEmitterMethods();
	RegisterControllerHudMethods();
	RegisterBreakableMethods();
	RegisterGrenadeMethods();
	RegisterRechargeMethods();
	RegisterLegacyCineMethods();
	RegisterWeaponItemMethods();
	RegisterHeadCrabMethods();
	RegisterHealthChargerMethods();
	RegisterHumanGruntMethods();
	RegisterWorldMethods();
	RegisterHornetMethods();
#if !defined( OEM_BUILD ) && !defined( HLDEMO_BUILD )
	RegisterIchthyosaurMethods();
#endif
	RegisterISlaveCollarMethods();
	RegisterWeaponISlaveMethods();
	RegisterItemMethods();
	RegisterLeechMethods();
	RegisterLightMethods();
	RegisterMonsterMakerMethods();
	RegisterMonsterMethods();
	RegisterMonsterTankMethods();
	RegisterMortarMethods();
#if !defined( OEM_BUILD ) && !defined( HLDEMO_BUILD )
	RegisterNihilanthMethods();
#endif
	RegisterNodeMethods();
	RegisterOspreyMethods();
	RegisterPlatformMethods();
	RegisterPlayerMethods();
#ifndef OEM_BUILD
	RegisterRpgMethods();
#endif
#if !defined( OEM_BUILD ) && !defined( HLDEMO_BUILD )
	RegisterSatchelMethods();
#endif
	RegisterScientistMethods();
	RegisterScriptedMethods();
	RegisterSoundMethods();
#if !defined( OEM_BUILD ) && !defined( HLDEMO_BUILD )
	RegisterSqueakGrenadeMethods();
#endif
	RegisterBaseEntityMethods();
#if !defined( OEM_BUILD ) && !defined( HLDEMO_BUILD )
	RegisterTentacleMethods();
	RegisterTentacleDecayMethods();
#endif
	RegisterTriggerMethods();
	RegisterTripmineMethods();
	RegisterTurretMethods();
}




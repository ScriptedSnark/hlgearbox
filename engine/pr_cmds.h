// pr_cmds.h
#ifndef PR_CMDS_H
#define PR_CMDS_H

#include <stdio.h>
#include "eiface.h"

#ifdef __cplusplus
extern "C" {
#endif

void PF_makevectors_I( const float* rgflVector );
float PF_Time( void );
void PF_setorigin_I( edict_t* e, const float* org );
void SetMinMaxSize( edict_t* e, const float* min, const float* max, qboolean rotate );
void PF_setsize_I( edict_t* e, const float* rgflMin, const float* rgflMax );
void PF_setmodel_I( edict_t* e, const char* m );
int PF_modelindex( const char* pstr );
int ModelFrames( int modelIndex );
void PF_bprint( char* s );
void PF_sprint( char* s, int entnum );
void ServerPrint( const char* szMsg );
void ClientPrintf( edict_t* pEdict, PRINT_TYPE ptype, const char* szMsg );
float PF_vectoyaw_I( const float* rgflVector );
void PF_vectoangles_I( const float* rgflVectorIn, float* rgflVectorOut );
void PF_particle_I( const float* org, const float* dir, float color, float count );
void PF_ambientsound_I( edict_t* entity, float* pos, const char* samp, float vol, float attenuation, int fFlags, int pitch );
void PF_sound_I( edict_t* entity, int channel, const char* sample, float volume, float attenuation, int fFlags, int pitch );
void PF_traceline_DLL( const float* v1, const float* v2, int fNoMonsters, edict_t* pentToSkip, TraceResult* ptr );
void PF_tracelineEx_DLL( const float* v1, const float* v2, int fNoMonsters, edict_t* pentToSkip, TraceResult* ptr );
void TraceHull( const float* v1, const float* v2, int fNoMonsters, int hullNumber, edict_t* pentToSkip, TraceResult* ptr );
void TraceSphere( const float* v1, const float* v2, int fNoMonsters, float radius, edict_t* pentToSkip, TraceResult* ptr );
void TraceModel( const float* v1, const float* v2, int hullNumber, edict_t* pent, TraceResult* ptr );
const char* TraceTexture( edict_t* pTextureEntity, const float* v1, const float* v2 );
void SV_SetGlobalTrace( const trace_t* ptrace );
void PF_TraceToss_DLL( edict_t* pent, edict_t* pentToIgnore, TraceResult* ptr );
int TraceMonsterHull( edict_t* pEdict, const float* v1, const float* v2, int fNoMonsters, edict_t* pentToSkip, TraceResult* ptr );
edict_t* PF_checkclient_I( edict_t* pEdict );
edict_t* PVSFindEntities( edict_t* pplayer );
void PF_stuffcmd_I( edict_t* pEdict, char* szFmt, ... );
void PF_localcmd_I( char* str );
void PF_localexec_I( void );
edict_t* FindEntityInSphere( edict_t* pEdictStartSearchAfter, const float* org, float rad );
edict_t* PF_Spawn_I( void );
edict_t* CreateNamedEntity( int className );
void PF_Remove_I( edict_t* ed );
edict_t* FindEntityByString( edict_t* pEdictStartSearchAfter, const char* pszField, const char* pszValue );
int GetEntityIllum( edict_t* pEnt );
void PR_CheckEmptyString( const char* s );
int PF_precache_sound_I( char* s );
int PF_precache_generic_I( char* s );
int PF_IsMapValid_I( char* mapname );
int PF_NumberOfEntities_I( void );
char* PF_GetInfoKeyBuffer_I( edict_t* e );
char* PF_InfoKeyValue_I( char* infobuffer, char* key );
void PF_SetKeyValue_I( char* infobuffer, char* key, char* value );
void PF_SetClientKeyValue_I( int clientIndex, char* infobuffer, char* key, char* value );
int PF_walkmove_I( edict_t* ent, float yaw, float dist, int iMode );
int PF_droptofloor_I( edict_t* ent );
int PF_DecalIndex( const char* name );
void PF_lightstyle_I( int style, char* val );
int PF_checkbottom_I( edict_t* pEdict );
int PF_pointcontents_I( const float* rgflVector );
void PF_aim_I( edict_t* ent, float speed, float* rgflReturn );
void PF_changeyaw_I( edict_t* ent );
void PF_changepitch_I( edict_t* ent );
void PF_setview_I( const edict_t* clientent, const edict_t* viewent );
void PF_crosshairangle_I( const edict_t* clientent, float pitch, float yaw );
edict_t* PF_CreateFakeClient_I( const char* netname );
void PF_MessageBegin_I( int msg_dest, int msg_type, const float* pOrigin, edict_t* ed );
void PF_MessageEnd_I( void );
void PF_WriteByte_I( int iValue );
void PF_WriteChar_I( int iValue );
void PF_WriteShort_I( int iValue );
void PF_WriteLong_I( int iValue );
void PF_WriteAngle_I( float flValue );
void PF_WriteCoord_I( float flValue );
void PF_WriteString_I( const char* sz );
void PF_WriteEntity_I( int iValue );
void PF_makestatic_I( edict_t* ent );
void PF_StaticDecal( const float* origin, int decalIndex, int entityIndex, int modelIndex );
void PF_setspawnparms_I( edict_t* ent );
void PF_changelevel_I( char* s1, char* s2 );
void PF_changemap_I( const char* map );
void SeedRandomNumberGenerator( void );
int ran1( void );
float RandomFloat( float flLow, float flHigh );
int RandomLong( long lLow, long lHigh );
void PF_FadeVolume( const edict_t* ent, int fadePercent, int fadeOutSeconds, int holdTime, int fadeInSeconds );
void PF_SetClientMaxspeed( const edict_t* clientent, float maxspeed );
int PF_GetPlayerUserId( edict_t* e );
unsigned int PF_GetPlayerWONId( edict_t* e );
void PF_BuildSoundMsg_I( edict_t* entity, int channel, const char* sample, float volume, float attenuation, int fFlags, int pitch, int msg_dest, int msg_type, const float* pOrigin, edict_t* ed );
int PF_IsDedicatedServer( void );
void PF_SetLocalClientTarget( int player, int target );
void EngineFprintf( FILE* pfile, char* szFmt, ... );

#ifdef __cplusplus
}
#endif

#endif // PR_CMDS_H

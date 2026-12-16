// pr_edict.h
#ifndef PR_EDICT_H
#define PR_EDICT_H

#include "cvar.h"

#ifdef __cplusplus
extern "C" {
#endif

void ED_ClearEdict( edict_t* e );
void ED_Count( void );
char* ED_NewString( const char* string );
char* ED_ParseEdict( char* data, edict_t* ent );
void ED_LoadFromFile( char* data );
edict_t* EDICT_NUM( int n );

void SuckOutClassname( char* szInputStream, edict_t* pEdict );
void InitEntityDLLFields( edict_t* pEdict );
void ED_AllocLeafs( edict_t* ent, int count );
void ED_FreeLeafs( edict_t* ent );

void* PvAllocEntPrivateData( edict_t* pEdict, long cb );
void* PvEntPrivateData( edict_t* pEdict );
void FreeEntPrivateData( edict_t* pEdict );
edict_t* PEntityOfEntOffset( int iEntOffset );
int EntOffsetOfPEntity( const edict_t* pEdict );
int IndexOfEdict( const edict_t* pEdict );
edict_t* PEntityOfEntIndex( int iEntIndex );
const char* SzFromIndex( int iString );
entvars_t* GetVarsOfEnt( edict_t* pEdict );
edict_t* FindEntityByVars( entvars_t* pvars );
float CVarGetFloat( const char* szVarName );
const char* CVarGetString( const char* szVarName );
void CVarSetFloat( const char* szVarName, float flValue );
void CVarSetString( const char* szVarName, const char* szValue );
void CVarRegister( cvar_t* pCvar );
int AllocEngineString( const char* szValue );
void SaveSpawnParms( edict_t* pEdict );
void* GetModelPtr( edict_t* pEdict );

#ifdef __cplusplus
}
#endif

#endif // PR_EDICT_H

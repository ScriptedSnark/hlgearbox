// world.h
#ifndef WORLD_H
#define WORLD_H

#include <stddef.h>
#include "model.h"

#define MOVE_NORMAL         0 // normal trace
#define MOVE_NOMONSTERS     1 // ignore monsters (edicts with flags (FL_MONSTER|FL_FAKECLIENT|FL_CLIENT) set)
#define MOVE_MISSILE        2 // extra size for monsters

typedef struct areanode_s
{
	int		axis;		// -1 = leaf node
	float	dist;
	struct areanode_s* children[2];
	link_t	trigger_edicts;
	link_t	solid_edicts;
} areanode_t;

#ifndef STRUCT_FROM_LINK
#define	STRUCT_FROM_LINK(l, t, m) ((t*)((char*)l - offsetof(t, m)))
#endif

#define	AREA_DEPTH	4
#define	AREA_NODES	32

#ifdef __cplusplus
extern "C" {
#endif

extern	areanode_t	sv_areanodes[AREA_NODES];
extern	int			sv_numareanodes;

void SV_ClearWorld( void );
// called after the world model has been loaded, before linking any entities

void SV_UnlinkEdict( edict_t* ent );
// call before removing an entity, and before trying to move one,
// so it doesn't clip against itself
// flags ent->v.modified

void SV_LinkEdict( edict_t* ent, qboolean touch_triggers );
// Needs to be called any time an entity changes origin, mins, maxs, or solid
// flags ent->v.modified
// sets ent->v.absmin and ent->v.absmax
// if touchtriggers, calls prog functions for the intersected triggers

int SV_PointContents( const float* p );
int SV_TruePointContents( const float* p );
// returns the CONTENTS_* value from the world at the given point.
// does not check any entities at all

edict_t* SV_TestEntityPosition( edict_t* ent );

void SV_TouchLinks( edict_t* ent, areanode_t* node );

hull_t* SV_HullForBox( const float* mins, const float* maxs );
hull_t* SV_HullForBsp( edict_t* ent, const float* mins, const float* maxs, float* offset );
hull_t* SV_HullForEntity( edict_t* ent, const float* mins, const float* maxs, float* offset );
qboolean SV_RecursiveHullCheck( const hull_t* hull, int num, float p1f, float p2f, const float* p1, const float* p2, trace_t* trace );
int SV_HullPointContents( const hull_t* hull, int num, const float* p );

trace_t SV_ClipMoveToEntity( edict_t* ent, const float* start, const float* mins, const float* maxs, const float* end );

void SV_MoveBounds( const float* start, const float* mins, const float* maxs, const float* end, float* boxmins, float* boxmaxs );

trace_t SV_MoveNoEnts( const float* start, const float* mins, const float* maxs, const float* end, int type, edict_t* passedict );
trace_t SV_Move( const float* start, const float* mins, const float* maxs, const float* end, int type, edict_t* passedict, qboolean monsterClipBrush );
trace_t SV_MoveBox( const float* start, const float* mins, const float* maxs, const float* end, int type, edict_t* passedict, qboolean monsterClipBrush );
// mins and maxs are reletive

// if the entire move stays in a solid volume, trace.allsolid will be set

// if the starting point is in a solid, it will be allowed to move out
// to an open area

// nomonsters is used for line of sight or edge testing, where mosnters
// shouldn't be considered solid objects

// passedict is explicitly excluded from clipping checks (normally NULL)

#ifdef __cplusplus
}
#endif

#endif // WORLD_H

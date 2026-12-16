// pmove.h
#ifndef PMOVE_H
#define PMOVE_H

#include "cvardef.h"
#include "protocol.h"
#include "usermsg.h"

struct edict_s;
struct model_s;
struct hull_s;

#define PLAYER_DUCKING_MULTIPLIER 0.333f

#define PM_NORMAL			0x00000000
#define PM_STUDIO_IGNORE	0x00000001		// Skip studio models
#define PM_STUDIO_BOX		0x00000002		// Use boxes for non-complex studio models (even in traceline)
#define PM_GLASS_IGNORE		0x00000004		// Ignore entities with non-normal rendermode

typedef struct
{
	float	normal[3];
	float	dist;
} pmplane_t;

typedef struct
{
	int			allsolid;	      // if true, plane is not valid
	int			startsolid;	      // if true, the initial point was in a solid area
	int			inopen, inwater;  // End point is in empty space or in water
	float		fraction;		  // time completed, 1.0 = didn't hit anything
	float		endpos[3];		  // final position
	pmplane_t	plane;		      // surface normal at impact
	int			ent;			  // entity at impact
	float		deltavelocity[3]; // Change in player's velocity caused by impact.
								  // Only run on server.
	int			hitgroup;
} pmtrace_t;


#define	MAX_PHYSENTS 600 		  // Must have room for all entities in the world.
#define	MAX_MOVEENTS 16
typedef struct
{
	float			origin[3];            // Model's origin in world coordinates.
	struct model_s*	model;		          // only for bsp models
	struct model_s*	studiomodel;		  // SOLID_BBOX, but studio clip intersections.
	float			mins[3], maxs[3];	  // only for non-bsp models
	int				info;		          // For client or server to use to identify (index into edicts or cl_entities)
	float			angles[3];            // rotated entities need this info for hull testing to work.

	int				solid;				  // Triggers and func_door type WATER brushes are SOLID_NOT
	int				skin;                 // BSP Contents for such things like fun_door water brushes.
	int				rendermode;			  // So we can ignore glass

	// Complex collision detection.
	float			frame;
	int				sequence;
	unsigned char	controller[4];
	unsigned char	blending[2];
} physent_t;


typedef struct
{
	int			player_index;	// So we don't try to run the PM_CheckStuck nudging too quickly.
	int			server;			// For debugging, are we running physics code on server side?

	float		time;			// Realtime on host, for reckoning duck timing

	float		origin[3];		// Movement origin.
	float		angles[3];		// Movement view angles.
	float		velocity[3];	// Current movement direction.
	float		movedir[3];		// For waterjumping, a forced forward velocity so we can fly over lip of ledge.
	float		basevelocity[3];// Velocity of the conveyor we are standing, e.g.

	// For ducking/dead
	float		view_ofs[3];	// Our eye position.
	float		flDuckTime;		// Time we started duck
	int			bInDuck;		// In process of ducking or ducked already?

	int			flags;			// FL_ONGROUND, FL_DUCKING, etc.
	int			usehull;		// 0 = regular player hull, 1 = ducked player hull, 2 = point hull
	float		gravity;		// Our current gravity and friction.
	float		friction;
	int			oldbuttons;		// Buttons last usercmd
	float		waterjumptime;	// Amount of time left in jumping out of water cycle.
	int			dead;			// Are we a dead player?
	int			spectator;		// Should we use spectator physics model?
	int			movetype;		// Our movement type, NOCLIP, WALK, FLY

	float		maxspeed;

	// world state
	// Number of entities to clip against.
	int			numphysent;
	physent_t	physents[MAX_PHYSENTS];
	// Number of momvement entities (ladders)
	int			nummoveent;
	physent_t	moveents[MAX_MOVEENTS];

	// input to run through physics.
	usercmd_t	cmd;

	// Trace results for objects we collided with.
	int				numtouch;
	pmtrace_t		touchindex[MAX_PHYSENTS];
} playermove_t;

#ifdef __cplusplus
extern "C" {
#endif

extern	playermove_t	pmove[MAX_LOCAL_CLIENTS];
extern	int		onground[MAX_LOCAL_CLIENTS];
extern	int		waterlevel[MAX_LOCAL_CLIENTS];
extern	int		watertype[MAX_LOCAL_CLIENTS];

extern	float	frametime;

extern	float	forward[3], right[3], up[3];

extern	float	player_mins[3][3];
extern	float	player_maxs[3][3];

extern	unsigned char* g_playertouch;
extern	int		sv_playertouchbytes;

extern	cvar_t	cl_showclip;
extern	cvar_t	cl_printclip;

extern	cvar_t	pm_nostudio;
extern	cvar_t	pm_nocomplex;
extern	cvar_t	pm_worldonly;
extern	cvar_t	pm_pushfix;
extern	cvar_t	pm_nostucktouch;

void PlayerMove( int server, int localClient );
void Pmove_Init( void );

void PM_Accelerate( const float* wishdir, float wishspeed, float accel, int localClient );
void PM_CheckVelocity( int localClient );
int PM_CheckWater( int localClient );
int PM_AddToTouched( pmtrace_t tr, const float* impactvelocity, int localClient );
void PM_ViewEntity( void );

struct hull_s* PM_HullForBsp( physent_t* pe, float* offset, int localClient );
int PM_HullPointContents( const struct hull_s* hull, int num, const float* p );
int PM_PointContents( const float* p, int localClient );
int PM_WaterEntity( const float* p, int localClient );
int PM_TruePointContents( const float* p, int localClient );
int PM_TestPlayerPosition( const float* pos, int localClient );
pmtrace_t PM_PlayerMove( const float* start, const float* end, int traceFlags, int localClient );
pmtrace_t PM_PlayerMove2( const float* start, const float* end, int localClient );

void SV_PreRunCmd( void );
void PF_RunPlayerMove_I( struct edict_s* fakeclient, const float* viewangles, float forwardmove, float sidemove, float upmove,
	unsigned short buttons, unsigned char impulse, unsigned char msec );

#ifdef __cplusplus
}
#endif

#endif // PMOVE_H

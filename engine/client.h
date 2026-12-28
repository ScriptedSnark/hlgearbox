// client.h

#ifndef CLIENT_H
#define CLIENT_H

#ifndef CONST_H
typedef float vec3_t[3];
#include "const.h"
#endif
#include "cvardef.h"
#include "net.h"
#include "custom.h"
#include "model.h"
#include "protocol.h"
#include "resource.h"
#include "usermsg.h"

#define MAX_MAPSTRING				2048
#define MAX_SERVERNAME				260
#define CL_ENTITY_SIZE				416
#define CL_ENTITY_BACKUP			512
#define CL_ENTITY_ORIGIN_OFFSET		132
#define CL_ENTITY_ANGLES_OFFSET		144
#define MAX_SOUNDS					512
#define MAX_VISEDICTS				CL_ENTITY_BACKUP
#define MAX_BEAMENTS				64
#define MAX_DLIGHTS					32
#define MAX_ELIGHTS					64		// entity only point lights

struct entity_state_s;
struct efrag_s;
struct mnode_s;

typedef enum
{
	ca_dedicated = 0,	// This is a dedicated server, client code is inactive
	ca_disconnected,	// full screen console with no connection
	ca_connecting,		// netchan_t established, waiting for svc_serverdata
	ca_connected,		// processing data lists, donwloading, etc
	ca_uninitialized,	// valid netcon, autodownloading
	ca_active			// everything is in, so frames can be rendered
} cactive_t;

typedef struct cl_entity_s
{
	unsigned char controller[4];
	unsigned char blending[2];
	unsigned char prevseqblending[2];
	unsigned char prevcontroller[4];
	unsigned char prevblending[2];
	unsigned char mouthopen;
	unsigned char mouthcount;

	int			rendermode;
	int			renderamt;
	int			renderfx;

	int			movetype;
	int			body;
	int			sequence;
	int			prevsequence;
	int			index;					// index into cl_entities
	int			colormap;
	int			skin;
	int			visframe;				// last frame this entity was found in an active leaf
	int			unused[2];
	int			aiment;
	int			weaponmodel;
	void* scoreboard;					// identify player
	struct model_s* model;				// NULL = no model
	struct efrag_s* efrag;				// linked list of efrags
	struct mnode_s* topnode;			// for bmodels, first world node that splits bmodel, or NULL if not split

	float		framerate;
	float		frame;
	float		syncbase;				// for client-side animations
	float		animtime;
	float		scale;
	float		lastmove;
	float		prevanimtime;
	float		prevframe;
	float		sequencetime;
	int			unused2;

	float		origin[3];
	float		angles[3];
	float		prevorigin[3];
	float		prevangles[3];
	float		attachment[4][3];

	struct
	{
		unsigned char r, g, b;
	} rendercolor;
	unsigned int cvFloorColor[4];

	int			baseline[37];			// to fill in defaults in updates
	int			resetlatched;
	int			unused3;
	int			effects;
	int			unused4;
	int			mouthavg;
} cl_entity_t;

typedef struct dlight_s
{
	float		origin[3];
	float		radius;
	struct
	{
		unsigned char r, g, b;
	} color;
	float		die;					// stop lighting after this time
	float		decay;					// drop this each second
	float		minlight;				// don't add when contributing less
	int			key;
	int			dark;					// subtracts light instead of adding
} dlight_t;

// Structure used for fading in and out client sound volume.
typedef struct soundfade_s
{
	int			nStartPercent;

	// How far to adjust client's volume down by.
	int			nClientSoundFadePercent;

	// realtime when we started adjusting volume
	float		soundFadeStartTime;

	// # of seconds to get to faded out state
	int			soundFadeOutTime;
	// # of seconds to hold
	int			soundFadeHoldTime;
	// # of seconds to restore
	int			soundFadeInTime;
} soundfade_t;

#define MAX_DL_STATS				8

typedef struct
{
	qboolean	bUsed;
	float		fTime;
	int			nBytesRemaining;
} downloadtime_t;

//
// the client_static_t structure is persistant through an arbitrary number
// of server connections
//
typedef struct client_static_s
{
	cactive_t	state;
	netchan_t	netchan;
	float		connect_time;			// If gap of connect_time to realtime > 3000, then resend connect packet
	int			connect_retry;			// After CL_CONNECTION_RETRIES, give up...
	int			challenge;				// from the server to use for connecting
	unsigned char authprotocol;
	int			signon;					// 0 to SIGNONS
	char		servername[MAX_SERVERNAME];	// name of server from original connect
	int			mapchecked;
	float		latency;
	char		mapstring[MAX_QPATH];
	char		spawnparms[MAX_MAPSTRING];	// to restart a level
	char		userinfo[196];
	void* download;						// file transfer from server
	int			downloadinprogress;		// TRUE if downloading is in progress
	int			custom;					// TRUE is downloading a custom resource
	int			doneregistering;
	int			nTotalToTransfer;
	int			nRemainingToTransfer;
	float		fLastStatusUpdate;		// The time of the last download status
	float		fLastDownloadTime;		// The last time the file was downloaded
	downloadtime_t rgDownloads[MAX_DL_STATS];
	int			downloadnumber;
	soundfade_t	soundfade;				// Client sound fading object
} client_static_t;

typedef struct player_info_s
{
	int			userid;					// User id on server
	char		userinfo[196];
	char		name[32];
	short		ping;
	unsigned char packet_loss;
	int			spectator;
	char		model[64];
	int			topcolor;
	int			bottomcolor;
	customization_t customdata;
	float		maxspeed;
} player_info_t;

// player_state_t is the information needed by a player entity
// to do move prediction and to generate a drawable entity
typedef struct player_state_s
{
	int			messagenum;				// all player's won't be updated each frame
	float		state_time;
	float		received_time;			// timestamp when the state was received
	usercmd_t	command;				// last command for prediction
	unsigned char number;
	float		prevorigin[3];			// last predicted origin
	float		predorigin[3];			// delta
	float		origin[3];
	float		viewangles[3];
	float		velocity[3];
	int			movetype;
	int			modelindex;
	float		frame;
	int			skinnum;
	int			effects;				// MUZZLE FLASH, e.g.
	int			flags;					// dead, gib, etc
	int			physflags;				// FL_ONGROUND, FL_DUCKING, etc.
	int			rendermode;
	int			renderamt;
	struct
	{
		unsigned char r, g, b;
	} rendercolor;
	int			renderfx;
	int			sequence;
	float		animtime;
	float		framerate;
	int			body;
	unsigned char controller[4];
	unsigned char blending[2];
	int			weaponmodel;
	int			gaitsequence;
	float		basevelocity[3];
	float		friction;
} player_state_t;

typedef struct
{
	int			num_entities;
	struct entity_state_s* entities;
} frame_entities_t;

typedef struct frame_s
{
	usercmd_t	cmd;					// cmd that generated the frame
	float		senttime;				// time cmd was sent off
	int			delta_sequence;			// sequence number to delta from, -1 = full update
	float		receivedtime;			// time message was received, or -1
	int			invalid;				// true if the packet_entities delta was invalid
	player_state_t playerstate[MAX_CLIENTS];	// message received that reflects performing the usercmd
	frame_entities_t packet_entities;
	unsigned short playerinfobytes;
	unsigned short packetentitybytes;
	unsigned short tentitybytes;
	unsigned short soundbytes;
	unsigned short msgbytes;
} frame_t;

//
// the client_state_t structure is wiped completely at every
// server signon
//
typedef struct client_state_s
{
	int			max_edicts;
	int			num_entities;			// held in cl_entities array
	int			num_resources;
	int			validsequence;
	char		serverinfo[512];
	int			servercount;			// server identification for prespawns
	unsigned int serverCRC;				// To determine if client is playing hacked .map. (entities lump is skipped)
	unsigned int clientdllCRC;
	int			parsecount;				// server message counter
	int			parsecountmod;
	float		parsecounttime;
	float		frame_lerp;
	usercmd_t	cmd;					// last command sent to the server
	int			stats[MAX_CL_STATS];	// health, etc
	int			weapons;
	float		viewangles[3];
	float		mvelocity[2][3];		// update by server, used for lean+bob
	float		velocity[3];
	float		punchangle[3];			// temporary offset
	float		crosshairangle[3];
	float		simorg[3];
	float		simvel[3];
	float		simangles[3];
	float		maxspeed;
	float		viewheight;
	float		idealpitch;
	int			light_level;			// light level at player's position including dlights
	int			paused;					// send over by server
	int			onground;
	int			inwater;
	int			waterlevel;
	int			intermission;			// don't change view angle, full screen, etc
	int			completed_time;			// latched ffrom time at intermission start
	float		mtime[2];				// the timestamp of last two messages
	float		time;
	float		oldtime;
	frame_t* frames;
	int			playernum;				// player entity.  skips world. Add 1 to get cl_entitites index;
	int			spectator;				// we're spectating
	int			maxclients;
	int			gametype;
	char		levelname[40];			// for display on solo scoreboard
	int			cdtrack;
	int			looptrack;
	cl_entity_t	viewent;				// the gun model
	float		weaponstarttime;
	int			weaponsequence;
	dlight_t* pLight[MAX_CLIENTS];
	player_info_t players[MAX_CLIENTS];
	int			viewentity;				// cl_entitites[cl.viewentity] == player point of view
	struct model_s* worldmodel;			// cl_entitites[0].model
	model_t* model_precache[MAX_MODELS];
	struct sfx_s* sound_precache[MAX_SOUNDS];
	float		viewtargetposition[3];
	int			viewtarget;
} client_state_t;

typedef struct movevars_s
{
	float		gravity;
	float		stopspeed;
	float		maxspeed;
	float		spectatormaxspeed;
	float		accelerate;
	float		airaccelerate;
	float		wateraccelerate;
	float		friction;
	float		edgefriction;
	float		waterfriction;
	float		entgravity;
	float		bounce;
	float		stepsize;
	float		maxvelocity;
	float		zmax;
	float		waveHeight;
	char		skyName[32];
} movevars_t;

#define MAX_STYLESTRING				64
#define SIGNONS						3				// signon messages to receive before connected

typedef struct
{
	int			length;
	char		map[MAX_STYLESTRING];
} lightstyle_t;

#ifdef __cplusplus
extern "C" {
#endif

#define MAX_DATA_HISTORY	64

extern int bitcounts[32 + 8];
extern int playerbitcounts[32];
extern int custombitcounts[32];
extern int last_data[MAX_DATA_HISTORY];
extern int msg_buckets[MAX_DATA_HISTORY];
extern int total_data[MAX_DATA_HISTORY];

extern client_state_t cl[MAX_LOCAL_CLIENTS];
extern client_static_t cls[MAX_LOCAL_CLIENTS];
extern cvar_t cl_name[MAX_LOCAL_CLIENTS];
extern cvar_t cl_model[MAX_LOCAL_CLIENTS];

void LocalClients_InitCvars( void );
extern unsigned char* cl_entities[MAX_LOCAL_CLIENTS];
extern float scr_fov_value[MAX_LOCAL_CLIENTS];
extern unsigned char* cl_entity_buffers[MAX_LOCAL_CLIENTS][2];
extern int cl_update_backup[MAX_LOCAL_CLIENTS];
extern int cl_update_mask[MAX_LOCAL_CLIENTS];
extern movevars_t movevars;
extern lightstyle_t cl_lightstyle[MAX_LIGHTSTYLES];
extern dlight_t cl_dlights[MAX_DLIGHTS];
extern dlight_t cl_elights[MAX_ELIGHTS];
extern cvar_t cl_pred_maxtime;
extern cvar_t cl_pred_fraction;
extern cvar_t cl_backspeed;
extern cvar_t cl_dumpents;
extern cvar_t cl_downloadinterval;
extern int cl_playerindex;

extern int autocam[MAX_LOCAL_CLIENTS];
extern int spec_track[MAX_LOCAL_CLIENTS];	// player# of who we are tracking

extern int cl_numvisedicts[MAX_LOCAL_CLIENTS];
extern int cl_oldnumvisedicts[MAX_LOCAL_CLIENTS];
extern cl_entity_t* cl_visedicts[MAX_LOCAL_CLIENTS];
extern cl_entity_t* cl_oldvisedicts[MAX_LOCAL_CLIENTS];
extern int cl_numbeamentities[MAX_LOCAL_CLIENTS];
extern cl_entity_t* cl_beamentities[MAX_LOCAL_CLIENTS][MAX_BEAMENTS];

//=============================================================================

//
// CL_MAIN.C
//
dlight_t* CL_AllocDlight( int key );
dlight_t* CL_AllocElight( int key );
void CL_DecayLights( void );
void CL_TouchLight( dlight_t* dl );

void CL_Init( int localClient );
void CL_Shutdown( int localClient );
void CL_UpdateSoundFade( int localClient );
void CL_SendResourceListBlock( void );
void CL_CreateCustomizationList( void );
void CL_CreateResourceList( void );
void CL_PrintLogos( void );
void CL_FullServerinfo_f( void );
void CL_ClearClientState( int localClient );
void CL_ClearState( int bQuiet, int localClient );
void CL_Disconnect( int localClient );
void CL_Disconnect_f( void );
void CL_Connect_f( int localClient );
void CL_Retry_f( void );
void CL_SignonReply( int localClient );
void CL_CheckForResend( int localClient );
void CL_ConnectionlessPacket( int localClient );
void CL_ReadFromServer( int localClient );
float CL_LerpPoint( int localClient );

//
// cl_input
//
void CL_SendCmd( int localClient );

//
// cl_ents.c
//
void CL_FreePacketEntities( frame_entities_t* pack );
void CL_ParsePacketEntities( int delta, int localClient );
void CL_ParsePlayerinfo( int localClient );
void CL_SetSolidEntities( int localClient );
void CL_EmitEntities( int localClient );
void CL_Particle( float* origin, int color, float life, int zpos, int zvel );
void CL_PrintEntity( const cl_entity_t* ent );

//
// cl_cam.c
//
void CL_InitCam( void );
void Cam_Reset( int localClient );
void Cam_Track( usercmd_t* cmd, int localClient );
void Cam_FinishMove( usercmd_t* cmd, int localClient );
void Cam_GetTopDownOrigin( const float* source, float* dest );
void Cam_GetPredictedTopDownOrigin( float* v, int localClient );
void Cam_GetPredictedFirstPersonOrigin( float* v, int localClient );

//
// cl_pred.c
//
void CL_InitPrediction( void );
void CL_PredictMove( int localClient );

//
// cl_parse.c
//
cl_entity_t* CL_EntityNum( int num, int localClient );
void CL_UserMsgs_f( void );
void CL_DumpMessageLoad_f( void );
void CL_BitCounts_f( void );
void CL_PrintResource( int index, resource_t* pResource );
void CL_ParseServerMessage( int localClient );
int CL_RequestMissingResources( int localClient );
void CL_UpdateDownloadCount( void );
void CL_AddToResourceList( resource_t* pResource, resource_t* pList );
void CL_ClearResourceList( resource_t* pList );
void CL_RemoveFromResourceList( resource_t* pResource );
void CL_DeallocateDynamicData( int localClient );
void CL_PlayerDropped( int nPlayerNumber, int localClient );
int CL_CheckCRCs( char* pszMap );

#ifdef __cplusplus
}
#endif

#endif

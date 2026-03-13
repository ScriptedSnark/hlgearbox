#ifndef CLIENT_H
#define CLIENT_H

#include "net.h"
#include "model.h"
#include "protocol.h"
#include "usermsg.h"

#define MAX_MAPSTRING 2048
#define MAX_SERVERNAME 260
#define CL_ENTITY_SIZE 416
#define CL_ENTITY_BACKUP 512
#define CL_ENTITY_ORIGIN_OFFSET 132
#define CL_ENTITY_ANGLES_OFFSET 144
#define MAX_SOUNDS 512

typedef enum
{
	ca_dedicated,
	ca_disconnected,
	ca_connecting,
	ca_connected,
	ca_uninitialized,
	ca_active
} cactive_t;

typedef struct soundfade_s
{
	int nStartPercent;
	int nClientSoundFadePercent;
	float soundFadeStartTime;
	int soundFadeOutTime;
	int soundFadeHoldTime;
	int soundFadeInTime;
} soundfade_t;

typedef struct client_static_s
{
	cactive_t state;
	netchan_t netchan;
	float connect_time;
	int connect_retry;
	int challenge;
	unsigned char authprotocol;
	int signon;
	char servername[MAX_SERVERNAME];
	float latency;
	char spawnparms[MAX_MAPSTRING];
	char userinfo[196];
	void *download;
	int downloadinprogress;
	int custom;
	int doneregistering;
	soundfade_t soundfade;
} client_static_t;

typedef struct player_info_s
{
	int userid;
	char userinfo[196];
	char name[32];
	int spectator;
	char model[64];
	int topcolor;
	int bottomcolor;
	float maxspeed;
} player_info_t;

typedef struct frame_s
{
	usercmd_t cmd;
	float senttime;
	int delta_sequence;
	float receivedtime;
} frame_t;

typedef struct client_state_s
{
	int num_entities;
	int num_resources;
	int validsequence;
	char serverinfo[512];
	int servercount;
	unsigned int serverCRC;
	unsigned int clientdllCRC;
	int parsecount;
	int parsecountmod;
	float parsecounttime;
	usercmd_t cmd;
	int stats[MAX_CL_STATS];
	int weapons;
	float viewangles[3];
	float mvelocity[2][3];
	float punchangle[3];
	float crosshairangle[3];
	float simorg[3];
	float simvel[3];
	float simangles[3];
	float maxspeed;
	float viewheight;
	float idealpitch;
	int light_level;
	int paused;
	int onground;
	int inwater;
	int waterlevel;
	int intermission;
	int completed_time;
	float mtime[2];
	float time;
	float oldtime;
	frame_t *frames;
	int playernum;
	int spectator;
	int maxclients;
	int gametype;
	char levelname[40];
	int cdtrack;
	int looptrack;
	player_info_t players[MAX_CLIENTS];
	int viewentity;
	struct model_s *worldmodel;
	model_t *model_precache[MAX_MODELS];
	struct sfx_s *sound_precache[MAX_SOUNDS];
	float viewtargetposition[3];
	int viewtarget;
} client_state_t;

typedef struct movevars_s
{
	float gravity;
	float stopspeed;
	float maxspeed;
	float spectatormaxspeed;
	float accelerate;
	float airaccelerate;
	float wateraccelerate;
	float friction;
	float edgefriction;
	float waterfriction;
	float entgravity;
	float bounce;
	float stepsize;
	float maxvelocity;
	float zmax;
	float waveHeight;
	char skyName[32];
} movevars_t;

#define MAX_LIGHTSTYLES 64
#define MAX_STYLESTRING 64
#define SIGNONS 3

typedef struct
{
	int length;
	char map[MAX_STYLESTRING];
} lightstyle_t;

#ifdef __cplusplus
extern "C" {
#endif

extern client_state_t cl[MAX_LOCAL_CLIENTS];
extern client_static_t cls[MAX_LOCAL_CLIENTS];
extern unsigned char *cl_entities[MAX_LOCAL_CLIENTS];
extern float scr_fov_value[MAX_LOCAL_CLIENTS];
extern unsigned char *cl_entity_buffers[MAX_LOCAL_CLIENTS][2];
extern int cl_update_backup[MAX_LOCAL_CLIENTS];
extern int cl_update_mask[MAX_LOCAL_CLIENTS];
extern movevars_t movevars;
extern lightstyle_t cl_lightstyle[MAX_LIGHTSTYLES];

void CL_SendCmd( int localClient );
void CL_ReadFromServer( int localClient );
void CL_CheckForResend( int localClient );
void CL_Connect_f( int localClient );
void CL_Disconnect( int localClient );
void CL_Disconnect_f( void );
void CL_Retry_f( void );
void CL_Init( int localClient );
void CL_ClearState( int localClient );
void CL_ConnectionlessPacket( int localClient );
void CL_SignonReply( int localClient );
void CL_ParseServerMessage( int localClient );
void CL_ParseServerInfo( int localClient );
void CL_ParseResourceList( int localClient );
int CL_RequestMissingResources( int localClient );
void CL_ParseMovevars( int localClient );
void CL_SendResourceListBlock( void );
void CL_FullServerinfo_f( void );
void CL_ParseClientMaxspeed( int localClient );
void CL_ParseSoundFade( int localClient );
void CL_UpdateSoundFade( int localClient );

#ifdef __cplusplus
}
#endif

#endif

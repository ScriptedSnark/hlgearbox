// server.h
#ifndef SERVER_H
#define SERVER_H

#include "client.h"
#include "crc.h"
#include "cvardef.h"
#include "net.h"
#include "model.h"
#include "protocol.h"
#include "resource.h"

struct edict_s;
struct customization_s;

#define MAX_SERVER_SOUNDS		512
#define MAX_GENERIC				512
#define MAX_RESOURCES			1280
#define MAX_SERVER_DATAGRAM		4000
#define MAX_LOCALINFO_STRING	32768
#define MAX_MULTICAST			1024
#define MAX_SIGNON_BUFFERS		16
#define MAX_INFO_STRING			196
#define MAX_PACKET_ENTITIES		256

typedef struct client_s
{
	int active;
	int spawned;
	int connected;
	int uploading;
	int spec_track;
	int spectator;
	int fakeclient;
	int privileged;
	netchan_t netchan;
	usercmd_t lastcmd;
	float localtime;
	float connection_started;
	float svtimebase;
	float maxspeed;
	struct edict_s* edict;
	struct edict_s* pViewEntity;
	int chokecount;
	int delta_sequence;
	int send_message;
	int sendsignon;
	int sendinfo;
	float nextsendinfo;
	int userid;
	int wonid;
	char userinfo[MAX_INFO_STRING];
	int saveSize;
	char hashedcdkey[33];
	char name[32];
	int topcolor;
	int bottomcolor;
	sizebuf_t datagram;
	byte datagram_buf[4000];
	byte* download;			// file being downloaded
	int downloadsize;		// total bytes
	int downloadcount;		// bytes sent
	int downloadresume;
	CRC32_t downloadCRC;
	int customdownload;
	int downloadblocksize;
	resource_t resourcesonhand;
	resource_t resourcesneeded;
	void* upload;			// Handle of file being uploaded
	resource_t* uploadresource;	// The resource we're trying to retrieve from the client (e.g. spray)
	int uploadinprogress;
	int nTotalSize;
	int nTotalToTransfer;
	int nRemainingToTransfer;
	float fLastStatusUpdate;
	float fLastUploadTime;
	downloadtime_t rgUploads[MAX_DL_STATS];
	int nCurUpload;
	int uploaddoneregistering;
	struct customization_s* customdata;	// Head of custom client data list
	int oldbuttons;
	float flDuckTime;
	int bInDuck;
} client_t;

typedef struct server_log_s
{
	int active;
	int net_log;
	netadr_t net_address;
	void* file;
} server_log_t;

typedef struct server_static_s
{
	int maxclients;
	int maxclientslimit;
	int spawncount;			// number of servers spawned since start,
					// used to check late spawns
	int serverflags;		// episode completion information
	client_t* clients;
	unsigned int packets;
	server_log_t log;
} server_static_t;

typedef enum
{
	ss_dead,
	ss_loading,
	ss_active
} server_state_t;

typedef struct modinfo_s
{
	int bIsMod;
	char szInfo[256];
	char szDL[256];
	char szHLVersion[32];
	int version;
	int size;
	int svonly;
	int cldll;
} modinfo_t;

typedef struct server_s
{
	int active;			// false if only a net client
	int paused;
	int loadgame;			// handle connections specially
	float time;
	char name[64];			// map name
	char startspot[64];
	char modelname[64];		// maps/<name>.bsp, for model_precache[0]
	int num_resources;
	resource_t resources[MAX_RESOURCES];
	int num_edicts;
	int max_edicts;
	struct edict_s* edicts;
	sizebuf_t datagram;
	byte datagram_buf[MAX_SERVER_DATAGRAM];
	sizebuf_t reliable_datagram;	// copied to all clients at end of frame
	byte reliable_datagram_buf[MAX_SERVER_DATAGRAM];
	sizebuf_t multicast;
	byte multicast_buf[MAX_MULTICAST];
	sizebuf_t signon;
	byte signon_buffers[MAX_SIGNON_BUFFERS][MAX_SERVER_DATAGRAM];
	int signon_sizes[MAX_SIGNON_BUFFERS];
	int num_signon_buffers;
	int lastcheck;			// used by PF_checkclient
	float lastchecktime;
	model_t* worldmodel;
	unsigned int worldmapCRC;
	unsigned int clientSideDllCRC;
	const char* model_precache[MAX_MODELS];
	model_t* models[MAX_MODELS];
	const char* sound_precache[MAX_SERVER_SOUNDS];	// NULL terminated
	int sound_precache_hashed;
	short sound_hash[1023];
	const char* generic_precache[MAX_GENERIC];	// NULL terminated
	server_state_t state;
	const char* lightstyles[MAX_LIGHTSTYLES];
} server_t;

//============================================================================

#ifdef __cplusplus
extern "C" {
#endif

extern	server_static_t	svs;				// persistant server info
extern	server_t		sv;					// local server

extern	client_t* host_client;

extern	struct edict_s* sv_player;

extern	int		sv_canpause;
extern	int		sv_playermodel;
extern	int		current_skill;

extern	char	localinfo[MAX_LOCALINFO_STRING];
extern	char	localmodels[MAX_MODELS][5];

extern	cvar_t	sv_lan, sv_minrate, sv_maxrate, sv_timeout;
extern	cvar_t	fakelag;
extern	cvar_t	sv_gravity, sv_friction, edgefriction, sv_stopspeed;
extern	cvar_t	sv_maxspeed, sv_accelerate, sv_stepsize, sv_bounce;
extern	cvar_t	sv_airaccelerate, sv_wateraccelerate, sv_waterfriction, sv_spectatormaxspeed;
extern	cvar_t	sv_zmax, sv_wateramp, sv_skyname, sv_maxvelocity;
extern	cvar_t	sv_idealpitchscale, sv_showcmd;

//============================================================================

//
// sv_main.c
//
void SV_DeallocateDynamicData( void );
void SV_ReallocateDynamicData( void );
void SV_Init( void );
void SV_CountPlayers( int* clients, int* spectators );
extern	modinfo_t	gmodinfo;

void SV_ResetModInfo( void );
void SV_Logos_f( void );

void SV_StartParticle( const float* org, const float* dir, int color, int count );
void SV_StartSound( struct edict_s* entity, int channel, const char* sample, int volume, float attenuation, int fFlags, int pitch );
int SV_BuildSoundMsg( struct edict_s* entity, int channel, const char* sample, int volume, float attenuation,
	int fFlags, int pitch, const float* origin, sizebuf_t* buffer );
int SV_LookupSoundIndex( const char* sample );
void SV_BuildHashedSoundLookupTable( void );
void SV_AddSampleToHashedLookupTable( const char* pszSample, int iSampleIndex );
int IsSinglePlayerGame( void );
int SV_PointLeafnum( const float* p );
int SV_ValidClientMulticast( client_t* client, int soundLeaf, int to );
void SV_Multicast( const float* origin, int to, int reliable );

void SV_WriteMovevarsToClient( sizebuf_t* message );
void SV_SetMoveVars( void );
void SV_QueryMovevarsChanged( void );
void SV_SendServerinfo( client_t* client );
void SV_New_f( void );
void SV_PTrack_f( void );
void SV_SpawnSpectator( void );

void SV_ConnectionlessPacket( void );
void SV_ReadPackets( void );
void SV_CheckTimeouts( void );
int SV_CalcPing( client_t* cl );
void SV_ClearDatagram( void );
void SV_FullClientUpdate( client_t* cl, sizebuf_t* sb );

byte* SV_FatPVS( const float* org );
void SV_WritePlayersToClient( client_t* client, const byte* pvs, sizebuf_t* msg );
void SV_WriteEntitiesToClient( client_t* client, sizebuf_t* msg );
void SV_WriteClientdataToMessage( client_t* client, sizebuf_t* msg );
void SV_SendClientMessages( void );
void SV_ExtractFromUserinfo( client_t* cl );

int SV_ModelIndex( const char* name );
void SV_CheckSignonBuffer( void );
void SV_SendResourceListBlock_f( void );
void SV_Customization( client_t* pPlayer, resource_t* pResource, int bSkipPlayer );
void SV_PropagateCustomizations( void );
void SV_BroadcastCommand( const char* fmt, ... );
void SV_ActivateServer( int runPhysics );
int SV_SpawnServer( const char* server, const char* startspot );
void SV_LoadEntities( void );
void SV_ClearEntities( void );

int PF_RegUserMsg( const char* pszName, int iSize );
void SV_SendUserReg( sizebuf_t* sb );
void SV_LinkNewUserMsgs( void );

//
// sv_user.c
//
void SV_SetIdealPitch( void );
void SV_RunCmd( usercmd_t* ucmd, int localClient );
void SV_PostRunCmd( void );
void SV_ExecuteClientMessage( client_t* cl, int localClient );
void SV_Drop_f( void );
int SV_SetPlayer( int idnum );
void SV_ShowServerinfo_f( void );

//
// sv_upld.c
//
void SV_ParseUpload( void );
void SV_PrintResource( int index, resource_t* pResource );
void SV_PrintResourceLists_f( void );
void SV_PrintCusomizations_f( void );
void SV_CreateCustomizationList( client_t* pHost );
void SV_RegisterResources( void );
void SV_MoveToOnHandList( resource_t* pResource );
int SV_SizeofResourceList( resource_t* pList, int* nWorldSize, int* nModelsSize, int* nDecalsSize, int* nSoundsSize, int* nSkinsSize, int* nGenericSize );
void SV_AddToResourceList( resource_t* pResource, resource_t* pList );
int SV_EstimateNeededResources( void );
void SV_ClearResourceLists( client_t* cl );
void SV_ClearResourceList( resource_t* pList );
void SV_RemoveFromResourceList( resource_t* pResource );
void SV_RequestMissingResourcesFromClients( void );
int SV_RequestMissingResources( void );
void SV_ParseResourceList( void );

typedef enum
{
	RD_NONE = 0,
	RD_CLIENT,
	RD_PACKET
} redirect_t;
extern	redirect_t	sv_redirected;
void Host_FlushRedirect( void );
void Host_BeginRedirect( redirect_t rd, netadr_t* addr );
void Host_EndRedirect( void );

void Host_RemoteCommand( netadr_t* net_from );

void SV_ClientPrintf( const char* fmt, ... );
void SV_BroadcastPrintf( const char* fmt, ... );
void Host_ClientCommands( const char* fmt, ... );
void SV_DropClient( client_t* cl, int crash );
void SV_ClearClientStates( void );
void SV_InactivateClients( void );

//
// pr_cmds.c
//
int PF_precache_model_I( char* name );
void PF_SetClientMaxspeed( const struct edict_s* clientent, float maxspeed );
void PF_FadeVolume( const struct edict_s* ent, int fadePercent, int fadeOutSeconds, int holdTime, int fadeInSeconds );

#ifdef __cplusplus
}
#endif

#endif // SERVER_H

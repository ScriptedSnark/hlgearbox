// sound.h -- client sound i/o functions
#ifndef SOUND_H
#define SOUND_H

#include "cvardef.h"
#include "resource.h"
#include "zone.h"

#define	MAX_SFX				512
#define	PAINTBUFFER_SIZE	512
#define	NUM_AMBIENTS		4		// automatic ambient sounds

// sound engine rate defines
#define SOUND_DMA_SPEED		22050		// hardware playback rate
#define SOUND_11k			11025		// 11khz sample rate
#define SOUND_22k			22050		// 22khz sample rate
#define SOUND_44k			44100		// 44khz sample rate

#define WAVSTREAM_SECTORS	16

// sentence groups
#define CBSENTENCENAME_MAX		16
#define CVOXFILESENTENCEMAX		1536		// max number of sentences in game. NOTE: this must match
											// CVOXFILESENTENCEMAX in dlls\util.h!!!

#define CHAR_STREAM			'*'		// as one of 1st 2 chars in name, indicates streaming wav data
#define CHAR_USERVOX		'?'		// as one of 1st 2 chars in name, indicates user realtime voice data
#define CHAR_SENTENCE		'!'		// as one of 1st 2 chars in name, indicates sentence wav
#define CHAR_DRYMIX			'#'		// as one of 1st 2 chars in name, indicates wav bypasses dsp fx

//=====================================================================
// FX presets
//=====================================================================

#define SXROOM_OFF			0

#define SXROOM_GENERIC		1		// general, low reflective, diffuse room

#define SXROOM_METALIC_S	2		// highly reflective, parallel surfaces
#define SXROOM_METALIC_M	3
#define SXROOM_METALIC_L	4

#define SXROOM_TUNNEL_S		5		// resonant reflective, long surfaces
#define SXROOM_TUNNEL_M		6
#define SXROOM_TUNNEL_L		7

#define SXROOM_CHAMBER_S	8		// diffuse, moderately reflective surfaces
#define SXROOM_CHAMBER_M	9
#define SXROOM_CHAMBER_L	10

#define SXROOM_BRITE_S		11		// diffuse, highly reflective
#define SXROOM_BRITE_M		12
#define SXROOM_BRITE_L		13

#define SXROOM_WATER1		14		// underwater fx
#define SXROOM_WATER2		15
#define SXROOM_WATER3		16

#define SXROOM_CONCRETE_S	17		// bare, reflective, parallel surfaces
#define SXROOM_CONCRETE_M	18
#define SXROOM_CONCRETE_L	19

#define SXROOM_OUTSIDE1		20		// echoing, moderately reflective
#define SXROOM_OUTSIDE2		21		// echoing, dull
#define SXROOM_OUTSIDE3		22		// echoing, very dull

#define SXROOM_CAVERN_S		23		// large, echoing area
#define SXROOM_CAVERN_M		24
#define SXROOM_CAVERN_L		25

#define SXROOM_WEIRDO1		26
#define SXROOM_WEIRDO2		27
#define SXROOM_WEIRDO3		28

#define CSXROOM				29

typedef struct
{
	int left;
	int right;
} portable_samplepair_t;

enum
{
	SFX_GLOBAL,
	SFX_GAME,
	SFX_LEVEL
};

typedef struct sfx_s
{
	char 	name[MAX_QPATH];
	int		source;
	unsigned char	stream;
	cache_user_t	cache;
	int		servercount;
} sfx_t;

typedef struct
{
	int 	length;
	int 	loopstart;
	int 	speed;
	int 	width;
	int 	stereo;
	unsigned char	data[1];		// variable sized
} sfxcache_t;

typedef struct
{
	int				gamealive;
	int				soundalive;
	int				splitbuffer;
	int				channels;
	int				samples;				// mono samples in buffer
	int				submission_chunk;		// don't mix less than this #
	int				samplepos;				// in mono samples
	int				samplebits;
	int				speed;
	int				dmaspeed;
	unsigned char*	buffer;
} dma_t;

typedef struct channel_s
{
	sfx_t*	sfx;			// sfx number
	int		leftvol;		// 0-255 volume
	int		rightvol;		// 0-255 volume
	int		end;			// end time in global paintsamples
	int		pos;			// sample position in sfx
	int		looping;		// where to loop, -1 = no looping
	int		entnum;			// to allow overriding a specific sound
	int		entchannel;		//
	float	origin[3];		// origin of sound effect
	float	dist_mult;		// distance multiplier (attenuation/clipK)
	int		master_vol;		// 0-255 master volume
	int		isentence;		// true if playing linked sentence
	int		iword;
	int		pitch;

	unsigned char	stream_reading;
	signed char		stream_request;
	unsigned char	is_static;
	unsigned char	stream_state;
	int				stream_length;
	unsigned char*	stream_data;
} channel_t;

typedef struct
{
	int		rate;
	int		width;
	int		channels;
	int		loopstart;
	int		samples;
	int		dataofs;		// chunk starts this many bytes from file start
} wavinfo_t;

typedef struct
{
	int		csamplesplayed;
	int		csamplesinmem;
	wavinfo_t info;
	int		lastposloaded;
	int		sampleoffset;
	unsigned char*	buffer;
	int		sector;
	int		sectors;
	int		length;
	int		sectorsread;
	int		bytesread;
} wavstream_t;

typedef struct
{
	int		volume;					// increase percent, ie: 125 = 125% increase
	int		pitch;					// pitch shift up percent
	int		start;					// offset start of wave percent
	int		end;					// offset end of wave percent
	int		cbtrim;					// end of wave after being trimmed to 'end'
	int		fKeepCached;			// 1 if this word was already in cache before sentence referenced it
	int		samplefrac;				// if pitch shifting, this is position into wav * 256
	int		timecompress;			// % of wave to skip during playback (causes no pitch shift)
	sfx_t*	sfx;					// name and cache pointer
} voxword_t;

#define CVOXWORDMAX		32

struct cl_entity_s;

#ifdef __cplusplus
extern "C" {
#endif

void S_Init( int localClient );
void S_Startup( void );
void S_Shutdown( void );
void S_StartDynamicSound( int entnum, int entchannel, sfx_t* sfx, const float* origin, float fvol, float attenuation, int flags, int pitch, int localClient );
void S_StartStaticSound( int entnum, int entchannel, sfx_t* sfxin, const float* origin, float fvol, float attenuation, int flags, int pitch, int localClient );
void S_StopSound( int entnum, int entchannel, int localClient );
void S_StopAllSounds( int clear, int localClient );
void S_ClearBuffer( void );
void S_StoreListener( const float* origin, const float* forward, const float* right, const float* up, int localClient );
void S_Update( const float* origin, const float* forward, const float* right, const float* up, int localClient );
void S_UpdateSplit( void );
void S_ExtraUpdate( int localClient );
void S_Update_( int localClient );

void S_RegisterVolumeCvars( void );
void S_UpdateVolume( void );

void S_AddGlobalSound( const char* name, void* data );
void S_InitGameSounds( void );
void S_AddGameSound( const char* name, void* data );
void S_ClearGameSounds( void );
void S_InitLevelSounds( void );
sfx_t* S_FindPrecachedSound( const char* name );

sfx_t* S_PrecacheSound( const char* name );
void S_BeginPrecaching( void );
void S_EndPrecaching( void );
void S_PaintChannels( int endtime, int localClient );

// spatializes a channel
void SND_Spatialize( channel_t* ch, int localClient );
void SND_SpatializeSplit( channel_t* ch );

// initializes cycling through a DMA buffer and returns information on it
int SNDDMA_Init( void );

// gets the current DMA position
int SNDDMA_GetDMAPos( void );

void SNDDMA_ClearBuffer( void );

void SNDDMA_Shutdown( void );

// ====================================================================
// User-setable variables
// ====================================================================

#define	MAX_CHANNELS			128
#define	MAX_DYNAMIC_CHANNELS	8

extern channel_t    channels[MAX_CHANNELS];
// 0 to MAX_DYNAMIC_CHANNELS-1	= normal entity sounds
// MAX_DYNAMIC_CHANNELS to MAX_DYNAMIC_CHANNELS + NUM_AMBIENTS -1 = water, etc
// MAX_DYNAMIC_CHANNELS + NUM_AMBIENTS to total_channels = static sounds

extern int			total_channels;

extern int		paintedtime;
extern float listener_origin[3];
extern float listener_forward[3];
extern float listener_right[3];
extern float listener_up[3];
extern volatile dma_t* shm;
extern volatile dma_t sn;
extern float sound_nominal_clip_dist;

extern cvar_t snd_show;
extern cvar_t loadas8bit;
extern cvar_t bgmvolume;
extern cvar_t volume;
extern cvar_t suitvolume;
extern cvar_t hisound;
extern cvar_t stereosound;
extern cvar_t nosound;
extern cvar_t pause_sound;

extern int snd_initialized;
extern int snd_precaching;

extern int snd_blocked;

extern int sound_started;

void S_Play( void );
void S_PlayVol( void );
void S_Say( void );
void S_StopAllSoundsC( void );
void S_LocalSound( const char* sound );
sfxcache_t* S_LoadSound( sfx_t* s, channel_t* ch );
sfxcache_t* S_LoadSoundFromMemory( sfx_t* s, channel_t* ch, unsigned char* data, int length );
sfxcache_t* S_LoadStreamSound( sfx_t* s, channel_t* ch );
int S_FinishStreamSound( sfx_t* s, channel_t* ch );
sfx_t* S_FindName( const char* name, int* pfInCache );

void SND_InitScaletable( void );
void SNDDMA_Submit( void );

void S_BlockSound( void );
void S_UnblockSound( void );

void Snd_ReleaseBuffer( void );
void Snd_AcquireBuffer( void );

void S_AmbientOff( void );
void S_AmbientOn( void );
void S_FreeChannel( channel_t* ch, int localClient );

wavinfo_t GetWavinfo( const char* name, unsigned char* wav, int wavlength );
void ResampleSfx( sfx_t* sfx, int inrate, int inwidth, unsigned char* data );

void SND_PaintChannelFrom8( channel_t* ch, sfxcache_t* sc, int count );
void SND_PaintChannelFrom8Offs( channel_t* ch, sfxcache_t* sc, int count, int offset );
void SND_PaintChannelFrom16Offs( channel_t* ch, sfxcache_t* sc, int count, int offset );

//=============================================================================

void S_TransferStereo16( int end );
void S_TransferPaintBuffer( int endtime );
void S_MixChannelsToPaintbuffer( int end, int fPaintHiresSounds, int localClient );
int S_CheckWavEnd( channel_t* ch, sfxcache_t** psc, int ltime, int ichan, int localClient );

struct cl_entity_s* SND_EntityForSound( int entnum, int localClient );
void SND_MoveMouth( channel_t* ch, sfxcache_t* sc, int count, int localClient );
void SND_CloseMouth( channel_t* ch, int localClient );
void SND_InitMouth( int entnum, int entchannel, int localClient );

// DSP Routines

void SX_Init( void );
void SX_Free( void );
void SX_ReloadRoomFX( void );
void SX_RoomFX( int count, int fFilter, int fTimefx, int localClient );

// WAVE Stream

extern wavstream_t wavstreams[MAX_CHANNELS];

void	Wavstream_Init( void );
void	Wavstream_Close( int i );
int		Wavstream_GetNextChunk( channel_t* ch, sfx_t* s );

// VOX

extern char* rgpszrawsentence[CVOXFILESENTENCEMAX];
extern int cszrawsentences;

extern voxword_t rgrgvoxword[CBSENTENCENAME_MAX][CVOXWORDMAX];

void		S_InitSentences( void );
char*		VOX_GetDirectory( char* szpath, char* psz );
void		VOX_SetChanVol( channel_t* ch );
int			VOX_ParseWordParams( char* psz, voxword_t* pvoxword, int fFirst );
void		VOX_ReadSentenceFile( void );
sfxcache_t*	VOX_LoadSound( channel_t* pchan, char* pszin, int localClient );
int			VOX_BeginAsyncWord( channel_t* ch );
char*		VOX_LookupString( char* pszin, int* psentencenum );
void		VOX_MakeSingleWordSentence( channel_t* ch, int pitch );
void		VOX_TrimStartEndTimes( channel_t* ch, sfxcache_t* sc );
int			VOX_FPaintPitchChannelFrom8Offs( channel_t* ch, sfxcache_t* sc, int count, int pitch, int timecompress, int offset );

extern portable_samplepair_t paintbuffer[];

#ifdef __cplusplus
}
#endif

#endif // SOUND_H

// snd_dma.c -- main control for any streaming sound output device

typedef float vec3_t[3];
#include "const.h"
#include "sound.h"
#include "cl_input.h"
#include "client.h"
#include "cmd.h"
#include "common.h"
#include "console.h"
#include "cvar.h"
#include "host.h"
#include "mathlib.h"
#include "server.h"
#include "sys.h"
#include "../Gbx/FrontendSound.h"
#include "../Gbx/Kernel.h"
#include "../Gbx/Pad.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

int RandomLong( long low, long high );

void S_SoundReport( void );

extern int gHostSpawnCount;

// =======================================================================
// Internal sound data & structures
// =======================================================================

channel_t   channels[MAX_CHANNELS];
wavstream_t wavstreams[MAX_CHANNELS];

int			total_channels;

int				snd_blocked = 0;
static qboolean	snd_ambient = TRUE;
int				snd_initialized = FALSE;
int				snd_precaching;

// pointer should go away
volatile dma_t* shm = 0;
volatile dma_t sn;

vec3_t		listener_origin;
vec3_t		listener_forward;
vec3_t		listener_right;
vec3_t		listener_up;
float		sound_nominal_clip_dist = 1000.0f;

vec3_t		listener_origin_split[MAX_LOCAL_CLIENTS];
vec3_t		listener_forward_split[MAX_LOCAL_CLIENTS];
vec3_t		listener_right_split[MAX_LOCAL_CLIENTS];
vec3_t		listener_up_split[MAX_LOCAL_CLIENTS];

int			soundtime;		// sample PAIRS
int   		paintedtime; 	// sample PAIRS

sfx_t*		known_sfx;		// hunk allocated [MAX_SFX]
int			num_sfx;

sfx_t*		global_sfx;
sfx_t*		game_sfx;
sfx_t*		level_sfx;
int			num_global_sfx;
int			num_game_sfx;
int			num_level_sfx;
int			max_level_sfx;

sfx_t* ambient_sfx[NUM_AMBIENTS];

int			sound_started = 0;

cvar_t bgmvolume = { "bgmvolume", "0.6", FCVAR_SYSTEM };
cvar_t volume = { "volume", "0.7", FCVAR_SYSTEM };
cvar_t suitvolume = { "suitvolume", "0.25", FCVAR_SYSTEM };
cvar_t stereosound = { "stereosound", "0.0", FCVAR_SYSTEM };
cvar_t hisound = { "hisound", "1.0", FCVAR_ARCHIVE };

cvar_t nosound = { "nosound", "0" };
cvar_t precache = { "precache", "1" };
cvar_t loadas8bit = { "loadas8bit", "0" };
cvar_t bgmbuffer = { "bgmbuffer", "4096" };
cvar_t ambient_level = { "ambient_level", "0.3" };
cvar_t ambient_fade = { "ambient_fade", "100" };
cvar_t snd_noextraupdate = { "snd_noextraupdate", "0" };
cvar_t snd_show = { "snd_show", "0", FCVAR_SPONLY };
cvar_t _snd_mixahead = { "_snd_mixahead", "0.1", FCVAR_ARCHIVE };

// ====================================================================
// User-setable variables
// ====================================================================


/*
================
S_AmbientOff
================
*/
void S_AmbientOff( void )
{
	snd_ambient = FALSE;
}


/*
================
S_AmbientOn
================
*/
void S_AmbientOn( void )
{
	snd_ambient = TRUE;
}


/*
================
S_SoundInfo_f
================
*/
void S_SoundInfo_f( void )
{
	if (!sound_started || !shm)
	{
		Con_Printf("sound system not started\n");
		return;
	}

	Con_Printf("%5d stereo\n", shm->channels - 1);
	Con_Printf("%5d samples\n", shm->samples);
	Con_Printf("%5d samplepos\n", shm->samplepos);
	Con_Printf("%5d samplebits\n", shm->samplebits);
	Con_Printf("%5d submission_chunk\n", shm->submission_chunk);
	Con_Printf("%5d speed\n", shm->speed);
	Con_Printf("0x%x dma buffer\n", (unsigned int)(uintptr_t)shm->buffer);
	Con_Printf("%5d total_channels\n", total_channels);
}


/*
================
S_Startup
================
*/
void S_Startup( void )
{
	int		rc;

	if (!snd_initialized)
		return;

	rc = SNDDMA_Init();

	if (!rc)
	{
		sound_started = FALSE;
		return;
	}

	sound_started = TRUE;
}


/*
================
S_RegisterVolumeCvars
================
*/
void S_RegisterVolumeCvars( void )
{
	if (Cvar_FindVar(volume.name))
		return;

	Cvar_RegisterVariable(&volume);
	Cvar_RegisterVariable(&suitvolume);
	Cvar_RegisterVariable(&bgmvolume);
	Cvar_RegisterVariable(&stereosound);
}


/*
================
S_Init
================
*/
void S_Init( int localClient )
{
	Con_DPrintf("\nSound Initialization\n");

	S_InitSentences();

	if (COM_CheckParm("-nosound"))
		return;

	Cmd_AddCommand("play", S_Play);
	Cmd_AddCommand("playvol", S_PlayVol);
	Cmd_AddCommand("speak", S_Say);
	Cmd_AddCommand("stopsound", S_StopAllSoundsC);
	Cmd_AddCommand("soundreport", S_SoundReport);
	Cmd_AddCommand("soundinfo", S_SoundInfo_f);

	S_RegisterVolumeCvars();
	Cvar_RegisterVariable(&nosound);
	Cvar_RegisterVariable(&hisound);
	Cvar_RegisterVariable(&precache);
	Cvar_RegisterVariable(&loadas8bit);
	Cvar_RegisterVariable(&bgmbuffer);
	Cvar_RegisterVariable(&ambient_level);
	Cvar_RegisterVariable(&ambient_fade);
	Cvar_RegisterVariable(&snd_noextraupdate);
	Cvar_RegisterVariable(&snd_show);
	Cvar_RegisterVariable(&_snd_mixahead);

	snd_initialized = TRUE;

	S_Startup();

	if (!sound_started)
		return;

	SND_InitScaletable();

	known_sfx = (sfx_t*)malloc(MAX_SFX * sizeof(sfx_t));
	if (!known_sfx)
	{
		Sys_Error("S_Init: could not allocate sounds");
		return;
	}
	memset(known_sfx, 0, MAX_SFX * sizeof(sfx_t));
	num_sfx = 0;

	global_sfx = known_sfx;
	game_sfx = NULL;
	level_sfx = NULL;
	num_global_sfx = 0;
	num_game_sfx = 0;
	num_level_sfx = 0;

	Con_DPrintf("Sound sampling rate: %i\n", shm->speed);

	S_StopAllSounds(TRUE, localClient);

	SX_Init();

	Wavstream_Init();

	FrontendSound_SetBGMVolume(bgmvolume.value);
}


/*
================
S_Shutdown

Shutdown sound engine
================
*/
void S_Shutdown( void )
{
	if (!sound_started)
		return;

	if (shm)
		shm->gamealive = FALSE;

	shm = 0;
	sound_started = FALSE;

	SNDDMA_Shutdown();
}


/*
================
S_UpdateVolume
================
*/
void S_UpdateVolume( void )
{
	FrontendSound_SetEffectVolume(volume.value);
	FrontendSound_SetBGMVolume(bgmvolume.value);
}


/*
==================
S_AddGlobalSound
==================
*/
void S_AddGlobalSound( const char* name, void* data )
{
	sfx_t* sfx;

	if (COM_CheckParm("-nosound"))
		return;

	if (!global_sfx || num_sfx >= MAX_SFX)
		return;

	sfx = &global_sfx[num_global_sfx];
	num_global_sfx++;
	num_sfx++;

	strcpy(sfx->name, name);
	sfx->cache.data = data;
	sfx->source = SFX_GLOBAL;
	sfx->servercount = 0;
}

/*
==================
S_InitGameSounds
==================
*/
void S_InitGameSounds( void )
{
	if (global_sfx)
		game_sfx = &global_sfx[num_global_sfx];
}

/*
==================
S_AddGameSound
==================
*/
void S_AddGameSound( const char* name, void* data )
{
	sfx_t* sfx;

	if (COM_CheckParm("-nosound"))
		return;

	if (!game_sfx || num_sfx >= MAX_SFX)
		return;

	sfx = &game_sfx[num_game_sfx];
	num_game_sfx++;
	num_sfx++;

	strcpy(sfx->name, name);
	sfx->cache.data = data;
	sfx->source = SFX_GAME;
	sfx->servercount = 0;
}

/*
==================
S_ClearGameSounds
==================
*/
void S_ClearGameSounds( void )
{
	int		i;

	for (i = 0; i < num_level_sfx; i++)
	{
		if (Cache_Check(&level_sfx[i].cache))
			Cache_Free(&level_sfx[i].cache);
	}

	if (num_game_sfx)
		memset(game_sfx, 0, num_game_sfx * sizeof(sfx_t));
	if (num_level_sfx)
		memset(level_sfx, 0, num_level_sfx * sizeof(sfx_t));

	num_sfx -= num_level_sfx + num_game_sfx;
	num_game_sfx = 0;
	num_level_sfx = 0;
	level_sfx = NULL;
}

/*
==================
S_InitLevelSounds
==================
*/
void S_InitLevelSounds( void )
{
	max_level_sfx = MAX_SFX - (num_global_sfx + num_game_sfx);
	if (game_sfx)
		level_sfx = &game_sfx[num_game_sfx];
}

/*
==================
S_SoundReport
==================
*/
void S_SoundReport( void )
{
	int		i;
	void*	file;

	if (COM_CheckParm("-nosound"))
		return;

	file = FS_Open("Sound Report.txt", "w");

	FS_FPrintf(file, "Sounds Loaded: [%d]\r\n", num_sfx);
	FS_FPrintf(file, "       Global: [%d]\r\n", num_global_sfx);
	FS_FPrintf(file, "         Game: [%d]\r\n", num_game_sfx);
	FS_FPrintf(file, "        Level: [%d]\r\n", num_level_sfx);

	FS_FPrintf(file, "\r\n\tGlobal Sounds\r\n");
	for (i = 0; i < num_global_sfx; i++)
		FS_FPrintf(file, "[%s]\r\n", global_sfx[i].name);

	FS_FPrintf(file, "\r\n\tGame Sounds\r\n");
	for (i = 0; i < num_game_sfx; i++)
		FS_FPrintf(file, "[%s]\r\n", game_sfx[i].name);

	FS_FPrintf(file, "\r\n\tLevel Sounds\r\n");
	for (i = 0; i < num_level_sfx; i++)
		FS_FPrintf(file, "[%s]\r\n", level_sfx[i].name);

	FS_Close(file);
}

/*
==================
S_FindPrecachedSound
==================
*/
sfx_t* S_FindPrecachedSound( const char* name )
{
	int		i;

	for (i = 0; i < num_global_sfx; i++)
	{
		if (!strcasecmp(global_sfx[i].name, name))
			return &global_sfx[i];
	}

	for (i = 0; i < num_game_sfx; i++)
	{
		if (!strcasecmp(game_sfx[i].name, name))
			return &game_sfx[i];
	}

	return NULL;
}


// =======================================================================
// Load a sound
// =======================================================================

/*
==================
S_FindName

Return sfx and set pfInCache to 1 if
name is in name cache. Otherwise, alloc
a new spot in name cache and return 0
in pfInCache.
==================
*/
sfx_t* S_FindName( const char* name, int* pfInCache )
{
	int		i;
	sfx_t* sfx = NULL;

	if (Q_strlen(name) >= MAX_QPATH)
		return NULL;

	for (i = 0; i < num_global_sfx; i++)
	{
		if (!Q_strcasecmp(global_sfx[i].name, name))
		{
			if (pfInCache)
				*pfInCache = 1;

			return &global_sfx[i];
		}
	}

	for (i = 0; i < num_game_sfx; i++)
	{
		if (!Q_strcasecmp(game_sfx[i].name, name))
		{
			if (pfInCache)
				*pfInCache = 1;

			return &game_sfx[i];
		}
	}

// see if already loaded
	for (i = 0; i < num_level_sfx; i++)
	{
		if (!Q_strcasecmp(level_sfx[i].name, name))
		{
			if (pfInCache)
			{
				// indicate whether or not sound is currently in the cache.
				*pfInCache = Cache_Check(&level_sfx[i].cache) ? 1 : 0;
			}

			level_sfx[i].servercount = gHostSpawnCount;
			return &level_sfx[i];
		}

		if (level_sfx[i].servercount != gHostSpawnCount)
			sfx = &level_sfx[i];
	}

	if (!sfx)
	{
		if (!level_sfx || num_level_sfx >= max_level_sfx)
			return NULL;

		sfx = &level_sfx[num_level_sfx];
		memset(sfx, 0, sizeof(*sfx));
		num_level_sfx++;
		num_sfx++;
	}
	else
	{
		if (Cache_Check(&sfx->cache))
			Cache_Free(&sfx->cache);
	}

	strcpy(sfx->name, name);
	sfx->source = SFX_LEVEL;

	if (pfInCache)
	{
		*pfInCache = 0;
	}

	sfx->servercount = gHostSpawnCount;
	return sfx;
}

/*
==================
S_PrecacheSound

Reserve space for the name of the sound in a global array.
Load the data for the sound and assign a valid pointer,
unless the sound is a streaming or sentence type.  These
defer loading of data until just before playback.
==================
*/
sfx_t* S_PrecacheSound( const char* name )
{
	sfx_t* sfx;

	if (!sound_started || nosound.value)
		return NULL;

	if (name[0] == CHAR_STREAM || name[0] == CHAR_SENTENCE)
	{
		// This is a streaming sound or a sentence name.
		// don't actually precache data, just store name

		sfx = S_FindName(name, NULL);
		return sfx;
	}

	// Entity sound.
	sfx = S_FindName(name, NULL);

// cache it in
	if (sfx && precache.value)
		S_LoadSound(sfx, NULL);

	return sfx;
}

/*
=================
SND_FStreamIsPlaying
=================
*/
int SND_FStreamIsPlaying( sfx_t* sfx )
{
	int ch_idx;

	ch_idx = NUM_AMBIENTS;

	for (; ch_idx < total_channels; ch_idx++)
	{
		if (channels[ch_idx].sfx == sfx)
			return TRUE;
	}

	return FALSE;
}

/*
=================
SND_PickDynamicChannel

Select a channel from the dynamic channel allocation area.  For the given entity,
override any other sound playing on the same channel (see code comments below for
exceptions).
=================
*/
channel_t* SND_PickDynamicChannel( int entnum, int entchannel, sfx_t* sfx, int localClient )
{
	int ch_idx;
	int first_to_die;
	int life_left;

	if (entchannel == CHAN_STREAM && SND_FStreamIsPlaying(sfx))
		return NULL;

	// Check for replacement sound, or find the best one to replace
	first_to_die = -1;
	life_left = 0x7fffffff;

	ch_idx = NUM_AMBIENTS;

	for (; ch_idx < NUM_AMBIENTS + MAX_DYNAMIC_CHANNELS; ch_idx++)
	{
		// Never override a streaming sound that is currently playing or
		// voice over IP data that is playing or any sound on CHAN_VOICE( acting )
		if (channels[ch_idx].entchannel == CHAN_STREAM &&
			wavstreams[ch_idx].buffer)
		{
			if (entchannel == CHAN_VOICE)
				return NULL;

			continue;
		}

		if (entchannel != CHAN_AUTO		// channel 0 never overrides
			&& channels[ch_idx].entnum == entnum
			&& (channels[ch_idx].entchannel == entchannel || entchannel == -1))
		{
			// always override sound from same entity
			first_to_die = ch_idx;
			break;
		}

		// don't let monster sounds override player sounds
		if (channels[ch_idx].entnum == cl[localClient].viewentity && entnum != cl[localClient].viewentity && channels[ch_idx].sfx)
			continue;

		if (channels[ch_idx].stream_reading == 1)
			continue;

		if (channels[ch_idx].end - paintedtime < life_left)
		{
			life_left = channels[ch_idx].end - paintedtime;
			first_to_die = ch_idx;
		}
	}

	if (first_to_die == -1)
		return NULL;

	if (channels[first_to_die].sfx)
	{
		// be sure and release previous channel
		// if sentence.
		//Con_DPrintf("Stealing channel from %s\n", channels[first_to_die].sfx->name);
		S_FreeChannel(&channels[first_to_die], localClient);
		channels[first_to_die].sfx = NULL;
	}

	return &channels[first_to_die];
}


/*
=====================
SND_PickStaticChannel

Pick an empty channel from the static sound area, or allocate a new
channel.  Only fails if we're at max_channels (128!!!) or if
we're trying to allocate a channel for a stream sound that is
already playing.
=====================
*/
channel_t* SND_PickStaticChannel( int entnum, int entchannel, sfx_t* sfx )
{
	int i;
	channel_t* ch = NULL;

	if (sfx->name[0] == CHAR_STREAM && SND_FStreamIsPlaying(sfx))
		return NULL;

	for (i = NUM_AMBIENTS + MAX_DYNAMIC_CHANNELS; i < total_channels; i++)
		if (channels[i].sfx == sfx && channels[i].entnum == entnum)
			return &channels[i];

	// Check for replacement sound, or find the best one to replace
	for (i = NUM_AMBIENTS + MAX_DYNAMIC_CHANNELS; i < total_channels; i++)
		if (channels[i].sfx == NULL)
			break;


	if (i < total_channels)
	{
		// reuse an empty static sound channel
		ch = &channels[i];
	}
	else
	{
		// no empty slots, alloc a new static sound channel
		if (total_channels == MAX_CHANNELS)
		{
			Con_DPrintf("total_channels == MAX_CHANNELS\n");
			return NULL;
		}


		// get a channel for the static sound

		ch = &channels[total_channels];
		total_channels++;
	}

	return ch;
}

/*
=================
SND_Spatialize
=================
*/
void SND_Spatialize( channel_t* ch, int localClient )
{
	vec_t dot;
	vec_t dist;
	vec_t lscale, rscale;
	vec3_t source_vec;
	cl_entity_t* pent;

// anything coming from the view entity will always be full volume
	if (ch->entnum == cl[localClient].viewentity)
	{
		ch->leftvol = ch->master_vol;
		ch->rightvol = ch->master_vol;

		// set volume for the current word being spoken
		VOX_SetChanVol(ch);
		return;
	}

	// Make sure index is valid
	pent = SND_EntityForSound(ch->entnum, localClient);

	if (pent && pent->model)
	{
		VectorCopy(pent->origin, ch->origin);

		if (pent->model->type == mod_brush)
		{
			ch->origin[0] += (pent->model->mins[0] + pent->model->maxs[0]) * 0.5f;
			ch->origin[1] += (pent->model->mins[1] + pent->model->maxs[1]) * 0.5f;
			ch->origin[2] += (pent->model->mins[2] + pent->model->maxs[2]) * 0.5f;
		}
	}

// calculate stereo seperation and distance attenuation

	VectorSubtract(ch->origin, listener_origin, source_vec);

	dist = VectorNormalize(source_vec) * ch->dist_mult;

	dot = DotProduct(source_vec, listener_right);

	if (shm->channels == 1)
	{
		rscale = 1.0f;
		lscale = 1.0f;
	}
	else
	{
		rscale = 1.0f + dot;
		lscale = 1.0f - dot;
	}

	// add in distance effect
	rscale = (1.0f - dist) * rscale;
	lscale = (1.0f - dist) * lscale;

	if (stereosound.value != 1)
	{
		lscale = (lscale + rscale) * 0.5f;
		rscale = lscale;
	}

	ch->rightvol = (int)(ch->master_vol * rscale);
	ch->leftvol = (int)(ch->master_vol * lscale);

	// set the volume if playing a word
	VOX_SetChanVol(ch);

	if (ch->rightvol < 0)
		ch->rightvol = 0;
	if (ch->leftvol < 0)
		ch->leftvol = 0;
}

/*
=================
SND_SpatializeSplit
=================
*/
void SND_SpatializeSplit( channel_t* ch )
{
	int i;
	vec_t dot;
	vec_t dist;
	vec_t lscale[MAX_LOCAL_CLIENTS], rscale[MAX_LOCAL_CLIENTS];
	vec3_t source_vec;
	cl_entity_t* pent;

// anything coming from the view entity will always be full volume
	if (ch->entnum == cl[0].viewentity || ch->entnum == cl[1].viewentity)
	{
		ch->leftvol = ch->master_vol;
		ch->rightvol = ch->master_vol;

		// set volume for the current word being spoken
		VOX_SetChanVol(ch);
		return;
	}

	// Make sure index is valid
	pent = SND_EntityForSound(ch->entnum, 0);

	if (pent && pent->model)
	{
		VectorCopy(pent->origin, ch->origin);

		if (pent->model->type == mod_brush)
		{
			ch->origin[0] += (pent->model->mins[0] + pent->model->maxs[0]) * 0.5f;
			ch->origin[1] += (pent->model->mins[1] + pent->model->maxs[1]) * 0.5f;
			ch->origin[2] += (pent->model->mins[2] + pent->model->maxs[2]) * 0.5f;
		}
	}

// calculate stereo seperation and distance attenuation

	for (i = 0; i < MAX_LOCAL_CLIENTS; i++)
	{
		VectorSubtract(ch->origin, listener_origin_split[i], source_vec);

		dist = VectorNormalize(source_vec) * ch->dist_mult;

		dot = DotProduct(source_vec, listener_right);

		if (shm->channels == 1)
		{
			rscale[i] = 1.0f;
			lscale[i] = 1.0f;
		}
		else
		{
			rscale[i] = 1.0f + dot;
			lscale[i] = 1.0f - dot;
		}

		// add in distance effect
		rscale[i] = (1.0f - dist) * rscale[i];
		lscale[i] = (1.0f - dist) * lscale[i];
	}

	if (rscale[1] > rscale[0])
		rscale[0] = rscale[1];
	if (lscale[1] > lscale[0])
		lscale[0] = lscale[1];

	if (!stereosound.value)
	{
		lscale[0] = (lscale[0] + rscale[0]) * 0.5f;
		rscale[0] = lscale[0];
	}

	ch->rightvol = (int)(ch->master_vol * rscale[0]);
	ch->leftvol = (int)(ch->master_vol * lscale[0]);

	// set the volume if playing a word
	VOX_SetChanVol(ch);

	if (ch->rightvol < 0)
		ch->rightvol = 0;
	if (ch->leftvol < 0)
		ch->leftvol = 0;
}


/*
=================
S_AlterChannel

search through all channels for a channel that matches this
entnum, entchannel and sfx, and perform alteration on channel
as indicated by 'flags' parameter. If shut down request and
sfx contains a sentence name, shut off the sentence.
returns TRUE if sound was altered,
returns FALSE if sound was not found (sound is not playing)
=================
*/
int S_AlterChannel( int entnum, int entchannel, sfx_t* sfx, int vol, int pitch, int flags, int localClient )
{
	int ch_idx;

	if (sfx->name[0] == CHAR_SENTENCE)
	{
		// This is a sentence name.
		// For sentences: assume that the entity is only playing one sentence
		// at a time, so we can just shut off
		// any channel that has ch->isentence >= 0 and matches the
		// entnum.

		for (ch_idx = NUM_AMBIENTS; ch_idx < total_channels; ch_idx++)
		{
			if (channels[ch_idx].entnum == entnum
				&& channels[ch_idx].entchannel == entchannel
				&& channels[ch_idx].sfx != NULL
				&& channels[ch_idx].isentence >= 0)
			{

				if (flags & SND_CHANGE_PITCH)
					channels[ch_idx].pitch = pitch;

				if (flags & SND_CHANGE_VOL)
					channels[ch_idx].master_vol = vol;

				if (flags & SND_STOP)
				{
					S_FreeChannel(&channels[ch_idx], localClient);
				}

				return TRUE;
			}
		}
		// channel not found
		return FALSE;
	}

	// regular sound or streaming sound

	for (ch_idx = NUM_AMBIENTS; ch_idx < total_channels; ch_idx++)
	{
		if (channels[ch_idx].entnum == entnum
			&& channels[ch_idx].entchannel == entchannel
			&& channels[ch_idx].sfx == sfx)
		{
			if (flags & SND_CHANGE_PITCH)
				channels[ch_idx].pitch = pitch;

			if (flags & SND_CHANGE_VOL)
				channels[ch_idx].master_vol = vol;

			if (flags & SND_STOP)
			{
				S_FreeChannel(&channels[ch_idx], localClient);
			}

			return TRUE;
		}
	}

	return FALSE;
}

// =======================================================================
// S_StartDynamicSound
// =======================================================================
// Start a sound effect for the given entity on the given channel (ie; voice, weapon etc).
// Try to grab a channel out of the 8 dynamic spots available.
// Currently used for looping sounds, streaming sounds, sentences, and regular entity sounds.
// NOTE: volume is 0.0 - 1.0 and attenuation is 0.0 - 1.0 when passed in.
// Pitch changes playback pitch of wave by % above or below 100.  Ignored if pitch == 100

// NOTE: it's not a good idea to play looping sounds through StartDynamicSound, because
// if the looping sound starts out of range, or is bumped from the buffer by another sound
// it will never be restarted.  Use S_StartStaticSound (pass CHAN_STATIC to EMIT_SOUND or
// SV_StartSound.


/*
=================
S_StartDynamicSound
=================
*/
void S_StartDynamicSound( int entnum, int entchannel, sfx_t* sfx, const float* origin, float fvol, float attenuation, int flags, int pitch, int localClient )
{
	channel_t* target_chan, * check;
	sfxcache_t* sc;
	sfx_t*	resident;
	int		vol;
	int		ch_idx;
	int		skip;
	int		fsentence = 0;

	if (!sound_started)
		return;

	if (!sfx)
		return;

	if (nosound.value)
		return;

	//Con_Printf("Start sound %s\n", sfx->name);
	// override the entchannel to CHAN_STREAM if this is a
	// stream sound.
	if (sfx->name[0] == CHAR_STREAM)
	{
		resident = S_FindPrecachedSound(sfx->name + 1);
		if (resident)
			sfx = resident;
		else
			entchannel = CHAN_STREAM;
	}

	if (entchannel == CHAN_STREAM && pitch != PITCH_NORM)
	{
		Con_DPrintf("Warning: pitch shift ignored on stream sound %s\n", sfx->name);
		pitch = PITCH_NORM;
	}

	vol = fvol * 255;

	if (vol > 255)
	{
		Con_DPrintf("S_StartDynamicSound: %s volume > 255", sfx->name);
		vol = 255;
	}

	if (flags & (SND_STOP | SND_CHANGE_VOL | SND_CHANGE_PITCH))
	{
		if (S_AlterChannel(entnum, entchannel, sfx, vol, pitch, flags, localClient))
			return;
		if (flags & SND_STOP)
			return;
		// fall through - if we're not trying to stop the sound,
		// and we didn't find it (it's not playing), go ahead and start it up
	}

	if (pitch == 0)
	{
		Con_DPrintf("Warning: S_StartDynamicSound Ignored, called with pitch 0");
		return;
	}

	target_chan = SND_PickDynamicChannel(entnum, entchannel, sfx, localClient);

	if (!target_chan)
		return;

	if (sfx->name[0] == CHAR_SENTENCE)
		fsentence = 1;

// spatialize
	memset(target_chan, 0, sizeof(*target_chan));
	VectorCopy(origin, target_chan->origin);

	// reference_dist / (reference_power_level / actual_power_level)
	target_chan->dist_mult = attenuation / sound_nominal_clip_dist;
	target_chan->master_vol = vol;
	target_chan->entnum = entnum;
	target_chan->entchannel = entchannel;
	target_chan->pitch = pitch;
	target_chan->isentence = -1;

	if (host_numclients < 2)
		SND_Spatialize(target_chan, localClient);
	else
		SND_SpatializeSplit(target_chan);

	// If a client can't hear a sound when they FIRST receive the StartSound message,
	// the client will never be able to hear that sound. This is so that out of
	// range sounds don't fill the playback buffer.  For streaming sounds, we bypass this optimization.

	if (!target_chan->leftvol && !target_chan->rightvol)
	{
		// if this is a streaming sound, play
		// the whole thing.

		if (entchannel != CHAN_STREAM)
		{
			target_chan->sfx = NULL;
			return;		// not audible at all
		}
	}

	if (fsentence)
	{
		// this is a sentence
		// link all words and load the first word

		// NOTE: sentence names stored in the cache lookup are
		// prepended with a '!'.  Sentence names stored in the
		// sentence file do not have a leading '!'.

		char name[MAX_QPATH];
		Q_strcpy(name, sfx->name + 1); // skip sentence char

		VOX_LoadSound(target_chan, name, localClient);
		target_chan->is_static = FALSE;
		return;
	}

	// regular or streamed sound fx
	sc = S_LoadSound(sfx, target_chan);
	target_chan->sfx = sfx;

	if (!sc)
	{
		target_chan->sfx = NULL;
		return;		// couldn't load the sound's data
	}

	target_chan->pos = 0;
	target_chan->end = sc->length + paintedtime;

	if (target_chan->pitch != PITCH_NORM)
		VOX_MakeSingleWordSentence(target_chan, target_chan->pitch);

	VOX_TrimStartEndTimes(target_chan, sc);

	// Init client entity mouth movement vars
	SND_InitMouth(entnum, entchannel, localClient);

// if an identical sound has also been started this frame, offset the pos
// a bit to keep it from just making the first one louder

// UNDONE: this should be implemented using a start delay timer in the
// mixer, instead of skipping forward in the wave.  Either method also cause
// phasing problems for skip times of < 10 milliseconds. KB


	check = &channels[NUM_AMBIENTS];
	for (ch_idx = NUM_AMBIENTS; ch_idx < NUM_AMBIENTS + MAX_DYNAMIC_CHANNELS; ch_idx++, check++)
	{
		if (check == target_chan)
			continue;
		if (check->sfx == sfx && !check->pos)
		{
			skip = RandomLong(0, (long)(0.1f * shm->speed));		// skip up to 0.1 seconds of audio
			if (skip >= target_chan->end)
				skip = target_chan->end - 1;
			target_chan->pos += skip;
			target_chan->end -= skip;
			break;
		}

	}
}


/*
=================
S_StartStaticSound

Start playback of a sound, loaded into the static portion of the channel array.
Currently, this should be used for looping ambient sounds, looping sounds
that should not be interrupted until complete, non-creature sentences,
and one-shot ambient streaming sounds.  Can also play 'regular' sounds one-shot,
in case designers want to trigger regular game sounds.
Pitch changes playback pitch of wave by % above or below 100.  Ignored if pitch == 100

  NOTE: volume is 0.0 - 1.0 and attenuation is 0.0 - 1.0 when passed in.
=================
*/
void S_StartStaticSound( int entnum, int entchannel, sfx_t* sfxin, const float* origin, float fvol, float attenuation, int flags, int pitch, int localClient )
{
	channel_t* ch;
	sfxcache_t* sc;
	sfx_t* sfx = sfxin;
	int vol;

	if (!sfx)
		return;

	// override the entchannel to CHAN_STREAM if this is a stream sound
	if (sfx->name[0] == CHAR_STREAM)
		entchannel = CHAN_STREAM;

	if (entchannel == CHAN_STREAM && pitch != PITCH_NORM)
	{
		Con_DPrintf("Warning: pitch shift ignored on stream sound %s\n", sfx->name);
		pitch = PITCH_NORM;
	}

//	Con_Printf("Start static sound %s\n", sfx->name);
	vol = fvol * 255;

	if (vol > 255)
	{
		Con_DPrintf("S_StartStaticSound: %s volume > 255", sfx->name);
		vol = 255;
	}

	if ((flags & SND_STOP) || (flags & SND_CHANGE_VOL) || (flags & SND_CHANGE_PITCH))
	{
		if (S_AlterChannel(entnum, entchannel, sfx, vol, pitch, flags, localClient) || (flags & SND_STOP))
			return;
	}

	if (pitch == 0)
	{
		Con_DPrintf("Warning: S_StartStaticSound Ignored, called with pitch 0");
		return;
	}

	ch = SND_PickStaticChannel(entnum, entchannel, sfx); // Autolooping sounds are always fixed origin(?)

	if (!ch)
		return;

	if (sfx->name[0] == CHAR_SENTENCE)
	{
		// this is a sentence. link words to play in sequence.

		// NOTE: sentence names stored in the cache lookup are
		// prepended with a '!'.  Sentence names stored in the
		// sentence file do not have a leading '!'.

		char name[MAX_QPATH];
		Q_strcpy(name, sfx->name + 1); // skip sentence char

		// link all words and load the first word
		VOX_LoadSound(ch, name, localClient);
		ch->is_static = TRUE;

		VectorCopy(origin, ch->origin);

		ch->pos = 0;

		ch->master_vol = vol;
		ch->dist_mult = attenuation / sound_nominal_clip_dist;

		ch->entnum = entnum;
		ch->pitch = pitch;
		ch->entchannel = entchannel;
		return;
	}

	// load regular or stream sound

	sc = S_LoadSound(sfx, ch);
	ch->sfx = sfx;
	ch->isentence = -1;

	if (!sc)
	{
		ch->sfx = NULL;
		return;
	}

// spatialize

	VectorCopy(origin, ch->origin);

	ch->pos = 0;

	ch->master_vol = vol;
	ch->dist_mult = attenuation / sound_nominal_clip_dist;

	ch->end = sc->length + paintedtime;
	ch->entnum = entnum;
	ch->pitch = pitch;
	ch->entchannel = entchannel;

	if (ch->pitch != PITCH_NORM)
		VOX_MakeSingleWordSentence(ch, ch->pitch);

	VOX_TrimStartEndTimes(ch, sc);

	if (host_numclients < 2)
		SND_Spatialize(ch, localClient);
	else
		SND_SpatializeSplit(ch);
}

/*
=================
S_StopSound

Stop all sounds for entity on a channel.
=================
*/
void S_StopSound( int entnum, int entchannel, int localClient )
{
	int i;

	for (i = NUM_AMBIENTS; i < total_channels; i++)
	{
		if (channels[i].entnum == entnum && channels[i].entchannel == entchannel)
		{
			S_FreeChannel(&channels[i], localClient);
		}
	}
}

/*
=================
S_StopAllSounds
=================
*/
void S_StopAllSounds( int clear, int localClient )
{
	int		i;

	if (!sound_started)
		return;

	total_channels = MAX_DYNAMIC_CHANNELS + NUM_AMBIENTS;	// no statics

	for (i = 0; i < MAX_CHANNELS; i++)
	{
		if (channels[i].sfx)
			S_FreeChannel(&channels[i], localClient);
	}

	Q_memset(channels, 0, sizeof(channels));
	Wavstream_Init();

	if (clear)
		S_ClearBuffer();
}

/*
=================
S_StopAllSoundsC
=================
*/
void S_StopAllSoundsC( void )
{
	int		i;

	for (i = 0; i < host_numclients; i++)
		S_StopAllSounds(TRUE, i);
}

/*
=================
S_ClearBuffer
=================
*/
void S_ClearBuffer( void )
{
	int		clear;

	if (!sound_started || !shm)
		return;

	if (!shm->buffer)
		return;

	if (shm->samplebits == 8)
		clear = 0x80;
	else
		clear = 0;

	Q_memset(shm->buffer, clear, shm->samples * shm->samplebits / 8);

	SNDDMA_ClearBuffer();
}

//=============================================================================

/*
===================
S_UpdateAmbientSounds
===================
*/
void S_UpdateAmbientSounds( int localClient )
{
	mleaf_t* l;
	float		vol;
	int			ambient_channel;
	channel_t* chan;

	if (!snd_ambient)
		return;

	// calc ambient sound levels
	if (!cl[localClient].worldmodel)
		return;

	l = Mod_PointInLeaf(listener_origin, cl[localClient].worldmodel);
	if (!l || !ambient_level.value)
	{
		for (ambient_channel = 0; ambient_channel < NUM_AMBIENTS; ambient_channel++)
			channels[ambient_channel].sfx = NULL;
		return;
	}

	for (ambient_channel = 0; ambient_channel < NUM_AMBIENTS; ambient_channel++)
	{
		chan = &channels[ambient_channel];
		chan->sfx = ambient_sfx[ambient_channel];

		vol = 0;

	// don't adjust volume too fast
		if (chan->master_vol < vol)
		{
			chan->master_vol += host_frametime * ambient_fade.value;
			if (chan->master_vol > vol)
				chan->master_vol = vol;
		}
		else if (chan->master_vol > vol)
		{
			chan->master_vol -= host_frametime * ambient_fade.value;
			if (chan->master_vol < vol)
				chan->master_vol = vol;
		}

		chan->leftvol = chan->rightvol = chan->master_vol;
	}
}

/*
============
S_StoreListener
============
*/
void S_StoreListener( const float* origin, const float* forward, const float* right, const float* up, int localClient )
{
	VectorCopy(origin, listener_origin_split[localClient]);
	VectorCopy(forward, listener_forward_split[localClient]);
	VectorCopy(right, listener_right_split[localClient]);
	VectorCopy(up, listener_up_split[localClient]);
}

/*
============
S_Update

Called once each time through the main loop
============
*/
void S_Update( const float* origin, const float* forward, const float* right, const float* up, int localClient )
{
	int			i;
	channel_t* ch;

	if (localClient == 1)
		return;

	if (!sound_started || (snd_blocked > 0))
		return;

	VectorCopy(origin, listener_origin);
	VectorCopy(forward, listener_forward);
	VectorCopy(right, listener_right);
	VectorCopy(up, listener_up);

// update general area ambient sound sources
	S_UpdateAmbientSounds(localClient);

// update spatialization for static and dynamic sounds
	ch = channels + NUM_AMBIENTS;
	for (i = NUM_AMBIENTS; i < total_channels; i++, ch++)
	{
		if (!ch->sfx)
			continue;
		SND_Spatialize(ch, localClient);         // respatialize channel
	}

// mix some sound
	S_Update_(localClient);
}

/*
============
S_UpdateSplit
============
*/
void S_UpdateSplit( void )
{
	int			i;
	channel_t* ch;

	if (!sound_started || (snd_blocked > 0))
		return;

	VectorCopy(listener_origin_split[0], listener_origin);
	VectorCopy(listener_forward_split[0], listener_forward);
	VectorCopy(listener_right_split[0], listener_right);
	VectorCopy(listener_up_split[0], listener_up);

// update general area ambient sound sources
	S_UpdateAmbientSounds(0);

// update spatialization for static and dynamic sounds
	ch = channels + NUM_AMBIENTS;
	for (i = NUM_AMBIENTS; i < total_channels; i++, ch++)
	{
		if (!ch->sfx)
			continue;
		SND_SpatializeSplit(ch);         // respatialize channel
	}

// mix some sound
	S_Update_(0);
}

/*
============
GetSoundtime
============
*/
void GetSoundtime( void )
{
	int		i;
	int		samplepos;
	static	int		buffers;
	static	int		oldsamplepos;
	int		fullsamples;

	fullsamples = shm->samples / shm->channels;

// it is possible to miscount buffers if it has wrapped twice between
// calls to S_Update.  Oh well.
	samplepos = SNDDMA_GetDMAPos();


	if (samplepos < oldsamplepos)
	{
		buffers++;					// buffer wrapped

		if (paintedtime > 0x40000000)
		{	// time to chop things off to avoid 32 bit limits
			buffers = 0;
			paintedtime = fullsamples;
			for (i = 0; i < host_numclients; i++)
				S_StopAllSounds(TRUE, i);
		}
	}
	oldsamplepos = samplepos;

	soundtime = buffers * fullsamples + samplepos / shm->channels;
}

/*
============
S_ExtraUpdate
============
*/
void S_ExtraUpdate( int localClient )
{
	IN_Accumulate();
	Pad_UpdateActuators();

	if (snd_noextraupdate.value)
		return;		// don't pollute timings
	S_Update_(localClient);
}

/*
============
S_Update_
============
*/
void S_Update_( int localClient )
{
	unsigned        endtime;
	int				samps;

	if (!sound_started || (snd_blocked > 0))
		return;

	if (localClient == 1)
		localClient = 0;

// Get soundtime, which tells how many samples have
// been played out of the dma buffer since sound system startup.

	GetSoundtime();

// paintedtime indicates how many samples we've actually mixed
// and sent to the dma buffer since sound system startup.

	// mix ahead of current position
	endtime = soundtime + _snd_mixahead.value * shm->dmaspeed;
	samps = shm->samples >> (shm->channels - 1);

	if ((int)(endtime - soundtime) > samps)
		endtime = soundtime + samps;

	S_PaintChannels(endtime >> 1, localClient);

	SNDDMA_Submit();
}

/*
===============================================================================

console functions

===============================================================================
*/

/*
============
S_WaveName
============
*/
static qboolean S_WaveName( char* name, int size, const char* arg )
{
	if (Q_strlen(arg) + sizeof(".wav") > size)
		return FALSE;

	Q_strcpy(name, arg);
	if (!Q_strrchr(arg, '.'))
		Q_strcat(name, ".wav");

	return TRUE;
}

/*
============
S_Play
============
*/
void S_Play( void )
{
	static int hash = 345;
	int 	i;
	char name[256];
	sfx_t* sfx;

	i = 1;
	while (i < Cmd_Argc())
	{
		if (S_WaveName(name, sizeof(name), Cmd_Argv(i)))
		{
			sfx = S_PrecacheSound(name);
			S_StartDynamicSound(hash++, CHAN_AUTO, sfx, listener_origin, VOL_NORM, 1.0f, 0, PITCH_NORM, 0);
		}
		i++;
	}
}

/*
============
S_PlayVol
============
*/
void S_PlayVol( void )
{
	static int hash = 543;
	int i;
	float vol;
	char name[256];
	sfx_t* sfx;

	i = 1;
	while (i < Cmd_Argc())
	{
		if (S_WaveName(name, sizeof(name), Cmd_Argv(i)))
		{
			sfx = S_PrecacheSound(name);
			vol = Q_atof(Cmd_Argv(i + 1));
			S_StartDynamicSound(hash++, CHAN_AUTO, sfx, listener_origin, vol, 1.0f, 0, PITCH_NORM, 0);
		}
		i += 2;
	}
}

/*
============
S_LocalSound
============
*/
void S_LocalSound( const char* sound )
{
	sfx_t* sfx;

	if (nosound.value)
		return;
	if (!sound_started)
		return;

	sfx = S_PrecacheSound(sound);
	if (!sfx)
	{
		Con_Printf("S_LocalSound: can't cache %s\n", sound);
		return;
	}
	S_StartDynamicSound(cl[0].viewentity, -1, sfx, vec3_origin, VOL_NORM, 1.0f, 0, PITCH_NORM, 0);
}

/*
============
S_Say

speak a sentence from console; works by passing in "!sentencename"
or "sentence"
============
*/
void S_Say( void )
{
	sfx_t* sfx;
	char sound[256];

	if (nosound.value)
		return;

	if (!sound_started)
		return;

	if (Q_strlen(Cmd_Argv(1)) + sizeof("xxtestxx ") > sizeof(sound))
		return;

	Q_strcpy(sound, Cmd_Argv(1));

	// DEBUG - test performance of dsp code
	if (!Q_strcmp(sound, "dsp"))
	{
		unsigned time;
		int i;
		int count = 10000;

		for (i = 0; i < PAINTBUFFER_SIZE; i++)
		{
			paintbuffer[i].left = RandomLong(0, 2999);
			paintbuffer[i].right = RandomLong(0, 2999);
		}

		Con_Printf("Start profiling 10,000 calls to DSP\n");

		// get system time

		time = Sys_Milliseconds();

		for (i = 0; i < count; i++)
		{
			SX_RoomFX(PAINTBUFFER_SIZE, TRUE, TRUE, 0);
		}
		// display system time delta
		Con_Printf("%d milliseconds \n", (unsigned)Sys_Milliseconds() - time);
		return;
	}
	else if (!Q_strcmp(sound, "paint"))
	{
		unsigned time;
		int count = 10000;
		static int hash = 543;
		sfx_t* sfx;
		int psav = paintedtime;

		Con_Printf("Start profiling S_PaintChannels\n");

		sfx = S_PrecacheSound("ambience/labdrone1.wav");
		S_StartDynamicSound(hash++, CHAN_AUTO, sfx, listener_origin, VOL_NORM, 1.0f, 0, PITCH_NORM, 0);

		// get system time
		time = Sys_Milliseconds();

		// paint a boatload of sound

		S_PaintChannels(paintedtime + 512 * count, 0);

		// display system time delta
		Con_Printf("%d milliseconds \n", (unsigned)Sys_Milliseconds() - time);
		paintedtime = psav;
		return;
	}
	// DEBUG

	if (sound[0] != CHAR_SENTENCE)
	{
		if (cszrawsentences >= CVOXFILESENTENCEMAX)
		{
			Con_Printf("S_Say: can't cache %s\n", sound);
			return;
		}

		// build a fake sentence name, then play the sentence text

		Q_strcpy(sound, "xxtestxx ");
		Q_strcat(sound, Cmd_Argv(1));

		// insert null terminator after sentence name
		sound[8] = 0;

		rgpszrawsentence[cszrawsentences] = sound;
		cszrawsentences++;

		sfx = S_PrecacheSound("!xxtestxx");
		if (sfx)
			S_StartDynamicSound(cl[0].viewentity, -1, sfx, vec3_origin, VOL_NORM, 1.0f, 0, PITCH_NORM, 0);
		else
			Con_Printf("S_Say: can't cache %s\n", sound);

		// remove last
		rgpszrawsentence[--cszrawsentences] = NULL;
	}
	else
	{
		sfx = S_FindName(sound, NULL);
		if (!sfx)
		{
			Con_Printf("S_Say: can't find sentence name %s\n", sound);
			return;
		}

		S_StartDynamicSound(cl[0].viewentity, -1, sfx, vec3_origin, VOL_NORM, 1.0f, 0, PITCH_NORM, 0);
	}
}

/*
============
S_BeginPrecaching
============
*/
void S_BeginPrecaching( void )
{
	snd_precaching = 1;
}

/*
============
S_EndPrecaching
============
*/
void S_EndPrecaching( void )
{
	snd_precaching = 0;
}

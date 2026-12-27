// snd_mem.c: sound caching

#include "sound.h"
#include "common.h"
#include "console.h"
#include "sys.h"
#include "../Gbx/CDSound.h"
#include <limits.h>
#include <malloc.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

typedef float vec3_t[3];
#include "const.h"
#include "../Gbx/Jade/Memory.h"

#define WAVSTREAM_DATA_OFFSET		64
#define WAVSTREAM_ALLOC_OVERHEAD	88

/*
================
ResampleSfx
================
*/
void ResampleSfx( sfx_t* sfx, int inrate, int inwidth, byte* data )
{
	int		outcount;
	int		srcsample;
	float	stepscale;
	int		i;
	int		sample, samplefrac, fracstep;
	sfxcache_t* sc;

	if (sfx->stream == 1)
		sc = (sfxcache_t*)sfx->cache.data;
	else
		sc = (sfxcache_t*)Cache_Check(&sfx->cache);
	if (!sc)
		return;

	stepscale = (float)inrate / (float)shm->speed;	// this is usually 0.5, 1, or 2

	if (stepscale == 2 && hisound.value)
	{
		outcount = sc->length;
		stepscale = 1;
	}
	else
	{
		outcount = sc->length / stepscale;
		sc->length = outcount;
		if (sc->loopstart != -1)
			sc->loopstart = sc->loopstart / stepscale;

		sc->speed = shm->speed;
	}

	if (loadas8bit.value)
		sc->width = 1;
	else
		sc->width = inwidth;
	sc->stereo = 0;

// resample / decimate to the current source rate

	if (stepscale == 1 && inwidth == 1 && sc->width == 1)
	{
// fast special case
		for (i = 0; i < outcount; i++)
			((signed char*)sc->data)[i] = (int)((unsigned char)(data[i]) - 128);
	}
	else
	{
// general case
		if (stepscale != 1 && stepscale != 2)
			Con_DPrintf("WARNING! %s is causing runtime sample conversion!\n", sfx->name);

		samplefrac = 0;
		fracstep = stepscale * 256;

		for (i = 0; i < outcount; i++)
		{
			srcsample = samplefrac >> 8;
			samplefrac += fracstep;

			if (inwidth == 2)
				sample = (short)(data[srcsample * 2] | (data[srcsample * 2 + 1] << 8));
			else
				sample = (int)((unsigned char)(data[srcsample]) - 128) << 8;

			if (sc->width == 2)
				((short*)sc->data)[i] = sample;
			else
				((signed char*)sc->data)[i] = sample >> 8;
		}
	}
}

//=============================================================================

/*
==============
S_LoadSound
==============
*/
sfxcache_t* S_LoadSound( sfx_t* s, channel_t* ch )
{
	char	namebuffer[256];
	byte* data;
	sfxcache_t* sc;
	byte	stackbuf[1 * 1024];		// avoid dirtying the cache heap

	if (s->name[0] == CHAR_STREAM)
		return S_LoadStreamSound(s, ch);

// see if still in memory
	if (s->source < SFX_LEVEL)
		sc = (sfxcache_t*)s->cache.data;		// resident
	else
		sc = (sfxcache_t*)Cache_Check(&s->cache);
	if (sc)
		return sc;

//Con_Printf("S_LoadSound: %x\n", (int)stackbuf);
// load it in
	Q_strcpy(namebuffer, "sound");

	if (s->name[0] != '/')
		Q_strcat(namebuffer, "/");
	Q_strcat(namebuffer, s->name);

//	Con_Printf("loading %s\n",namebuffer);

	data = COM_LoadStackFile(namebuffer, stackbuf, sizeof(stackbuf));
	if (!data)
	{
		Con_DPrintf("Couldn't load %s\n", namebuffer);
		return NULL;
	}

	return S_LoadSoundFromMemory(s, ch, data, com_filesize);
}

/*
==============
S_LoadSoundFromMemory
==============
*/
sfxcache_t* S_LoadSoundFromMemory( sfx_t* s, channel_t* ch, byte* data, int length )
{
	wavinfo_t	info;
	int		len;
	float	stepscale;
	sfxcache_t* sc;

// see if still in memory
	sc = (sfxcache_t*)Cache_Check(&s->cache);
	if (sc)
		return sc;

	info = GetWavinfo(s->name, data, length);
	if (info.channels != 1)
	{
		Con_DPrintf("%s is a stereo sample\n", s->name);
		return NULL;
	}

	if (info.width != 1)
	{
		Con_DPrintf("%s is a 16 bit sample\n", s->name);
		return NULL;
	}

	if (!info.dataofs || info.rate <= 0 || info.samples <= 0 || info.samples > length - info.dataofs)
		return NULL;

	if (!shm || shm->speed <= 0)
		return NULL;

	if (info.rate == shm->speed || (info.rate == 2 * shm->speed && hisound.value > 0.0f))
	{
		stepscale = 1;
	}
	else
	{
		stepscale = (float)info.rate / (float)shm->speed;
	}

	if (info.samples / stepscale >= INT_MAX - sizeof(sfxcache_t))
		return NULL;

	len = info.samples / stepscale;

	len = len * info.width * info.channels;

	sc = (sfxcache_t*)Cache_Alloc(&s->cache, len + sizeof(sfxcache_t), s->name);
	if (!sc)
		return NULL;

	sc->length = info.samples;
	sc->loopstart = info.loopstart;
	sc->speed = info.rate;
	sc->width = info.width;
	sc->stereo = info.channels;

	ResampleSfx(s, sc->speed, sc->width, data + info.dataofs);

	return sc;
}

/*
==============
S_FinishStreamSound
==============
*/
int S_FinishStreamSound( sfx_t* s, channel_t* ch )
{
	wavinfo_t	info;
	sfxcache_t* sc;
	int		i;

	// channel index
	i = (ch - channels);

	sc = (sfxcache_t*)s->cache.data;

	info = GetWavinfo(s->name, sc->data, wavstreams[i].bytesread);
	wavstreams[i].info = info;

	if (info.dataofs <= 0 || info.dataofs >= wavstreams[i].bytesread)
		return FALSE;

	if (info.rate < shm->speed || info.channels != 1 || info.width != 1)
		return FALSE;

	wavstreams[i].csamplesinmem = wavstreams[i].bytesread - info.dataofs;
	if (wavstreams[i].csamplesinmem > info.samples - wavstreams[i].csamplesplayed)
		wavstreams[i].csamplesinmem = info.samples - wavstreams[i].csamplesplayed;

	if (wavstreams[i].csamplesinmem <= 0)
		return FALSE;

	sc->length = wavstreams[i].csamplesinmem;
	sc->loopstart = info.loopstart;
	sc->speed = info.rate;
	sc->width = info.width;
	sc->stereo = info.channels;

	ResampleSfx(s, sc->speed, sc->width, sc->data + info.dataofs);

	return TRUE;
}

/*
==============
S_LoadStreamSound
==============
*/
sfxcache_t* S_LoadStreamSound( sfx_t* s, channel_t* ch )
{
	char	namebuffer[256];
	char	wavname[MAX_QPATH];
	sfxcache_t* sc;
	int		cbread;
	int		sectors;
	int		request;
	int		i;

	if (snd_precaching || !ch)
		return NULL;

	Q_strcpy(wavname, s->name + 1);

	// channel index
	i = (ch - channels);

// see if still in memory
	if (wavstreams[i].buffer)
		return (sfxcache_t*)s->cache.data;

// load it in
	Q_strcpy(namebuffer, "sound");

	if (wavname[0] != '/')
		Q_strcat(namebuffer, "/");
	Q_strcat(namebuffer, wavname);

	if (!COM_FindPackedFile(namebuffer, &wavstreams[i].length, &wavstreams[i].sector, &wavstreams[i].sectors))
		return NULL;

	if (wavstreams[i].sectors <= 0 || wavstreams[i].length <= 0)
		return NULL;

	if (wavstreams[i].sectors > WAVSTREAM_SECTORS)
	{
		sectors = WAVSTREAM_SECTORS;
		cbread = WAVSTREAM_SECTORS * CD_SECTOR_SIZE;
	}
	else
	{
		sectors = wavstreams[i].sectors;
		cbread = wavstreams[i].length;
	}

	wavstreams[i].buffer = (byte*)memalign(64, sectors * CD_SECTOR_SIZE + WAVSTREAM_ALLOC_OVERHEAD);
	if (!wavstreams[i].buffer)
		return NULL;

	sc = (sfxcache_t*)(wavstreams[i].buffer + WAVSTREAM_DATA_OFFSET - offsetof(sfxcache_t, data));

	request = CD_ReadAudioStream(wavstreams[i].sector, sectors, sc->data, wavstreams[i].buffer);
	if (request < 0)
	{
		Jade_AlignedFree(wavstreams[i].buffer);
		wavstreams[i].buffer = NULL;
		return NULL;
	}

	s->stream = TRUE;
	s->cache.data = sc;

	ch->stream_request = request;
	ch->stream_state = 1;
	ch->stream_reading = 1;

	wavstreams[i].sectorsread = sectors;
	wavstreams[i].bytesread = cbread;

	return sc;
}


/*
===============================================================================

WAV loading

===============================================================================
*/


byte* data_p;
byte* iff_end;
byte* last_chunk;
byte* iff_data;
int 	iff_chunk_len;


/*
==============
GetLittleShort
==============
*/
short GetLittleShort( void )
{
	short val = 0;

	val = *data_p;
	val = val + (*(data_p + 1) << 8);
	data_p += 2;
	return val;
}

/*
=============
GetLittleLong
=============
*/
int GetLittleLong( void )
{
	int val = 0;

	val = *data_p;
	val = val + (*(data_p + 1) << 8);
	val = val + (*(data_p + 2) << 16);
	val = val + ((unsigned int)*(data_p + 3) << 24);
	data_p += 4;
	return val;
}

/*
=============
FindNextChunk
=============
*/
void FindNextChunk( const char* name )
{
	while (1)
	{
		data_p = last_chunk;

		if (iff_end - last_chunk < 8)
		{	// didn't find the chunk
			data_p = NULL;
			return;
		}

		data_p += 4;
		iff_chunk_len = GetLittleLong();
		if (iff_chunk_len < 0)
		{
			data_p = NULL;
			return;
		}
//		if (iff_chunk_len > 1024*1024)
//			Sys_Error("FindNextChunk: %i length is past the 1 meg sanity limit", iff_chunk_len);
		data_p -= 8;
		if (iff_chunk_len >= iff_end - data_p - 8)
			last_chunk = iff_end;
		else
			last_chunk = data_p + 8 + ((iff_chunk_len + 1) & ~1);
		if (!Q_strncmp((char*)data_p, name, 4))
			return;
	}
}

/*
============
FindChunk
============
*/
void FindChunk( const char* name )
{
	last_chunk = iff_data;
	FindNextChunk(name);
}

/*
============
DumpChunks
============
*/
void DumpChunks( void )
{
	char	str[5];

	str[4] = 0;
	data_p = iff_data;
	do
	{
		memcpy(str, data_p, 4);
		data_p += 4;
		iff_chunk_len = GetLittleLong();
		Con_Printf("0x%x : %s (%d)\n", (int)(uintptr_t)(data_p - 4), str, iff_chunk_len);
		data_p += (iff_chunk_len + 1) & ~1;
	} while (data_p < iff_end);
}

/*
============
GetWavinfo
============
*/
wavinfo_t GetWavinfo( const char* name, byte* wav, int wavlength )
{
	wavinfo_t	info;
	int     i;
	int     format;
	int		samples;

	memset(&info, 0, sizeof(info));

	if (!wav || wavlength <= 0)
		return info;

	iff_data = wav;
	iff_end = wav + wavlength;

// find "RIFF" chunk
	FindChunk("RIFF");
	if (!data_p || iff_chunk_len < 4 || iff_end - data_p < 12 || Q_strncmp((char*)data_p + 8, "WAVE", 4))
	{
		Con_Printf("Missing RIFF/WAVE chunks\n");
		return info;
	}

// get "fmt " chunk
	iff_data = data_p + 12;

	FindChunk("fmt ");
	if (!data_p || iff_chunk_len < 16 || iff_end - data_p < 24)
	{
		Con_Printf("Missing fmt chunk\n");
		return info;
	}
	data_p += 8;
	format = GetLittleShort();
	if (format != 1)
	{
		Con_Printf("Microsoft PCM format only\n");
		return info;
	}

	info.channels = GetLittleShort();
	info.rate = GetLittleLong();
	data_p += 4 + 2;
	info.width = GetLittleShort() / 8;

// get cue chunk
	FindChunk("cue ");
	if (data_p && iff_chunk_len >= 28 && iff_end - data_p >= 36)
	{
		data_p += 32;
		info.loopstart = GetLittleLong();
//		Con_Printf("loopstart=%d\n", sfx->loopstart);

	// if the next chunk is a LIST chunk, look for a cue length marker
		FindNextChunk("LIST");
		if (data_p && iff_chunk_len >= 24 && iff_end - data_p >= 32)
		{
			if (!Q_strncmp((char*)data_p + 28, "mark", 4))
			{	// this is not a proper parse, but it works with cooledit...
				data_p += 24;
				i = GetLittleLong();	// samples in loop
				if (i > 0 && info.loopstart >= 0 && info.loopstart <= INT_MAX - i)
					info.samples = info.loopstart + i;
//				Con_Printf("looped length: %i\n", i);
			}
		}
	}
	else
		info.loopstart = -1;

// find data chunk
	FindChunk("data");
	if (!data_p)
	{
		Con_Printf("Missing data chunk\n");
		return info;
	}

	if (info.width <= 0)
		return info;

	data_p += 4;
	samples = GetLittleLong() / info.width;

	if (info.samples)
	{
		if (samples < info.samples)
		{
			Sys_Error("Sound %s has a bad loop length", name);
			return info;
		}
	}
	else
		info.samples = samples;

	info.dataofs = data_p - wav;

	return info;
}

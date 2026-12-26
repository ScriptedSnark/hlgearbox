// snd_mix.c -- portable code to mix sounds for snd_dma.c

typedef float vec3_t[3];
#include "const.h"
#include "sound.h"
#include "client.h"
#include "common.h"
#include "console.h"
#include "cvar.h"
#include "host.h"
#include "mathlib.h"
#include "server.h"
#include "../Gbx/CDSound.h"
#include <ctype.h>
#include <limits.h>
#include <malloc.h>
#include <stdlib.h>
#include <string.h>
#include "../Gbx/Jade/Memory.h"

#ifndef min
#define min(a, b)	(((a) < (b)) ? (a) : (b))
#endif

#ifdef __cplusplus
extern "C" int RandomLong( long low, long high );
#else
int RandomLong( long low, long high );
#endif

void SENTENCEG_Reset( void );

// hard clip input value to -32767 <= y <= 32767
#define CLIP(x) ((x) > 32767 ? 32767 : ((x) < -32768 ? -32768 : (x)))

portable_samplepair_t paintbuffer[(PAINTBUFFER_SIZE + 1) * 2];

int			snd_scaletable[32][256];
int* snd_p, snd_linear_count, snd_vol;
short* snd_out;

cvar_t pause_sound = { "pause_sound", "0" };

/*
========================
Snd_WriteLinearBlastStereo16
========================
*/
void Snd_WriteLinearBlastStereo16( void )
{
	int		i;
	int		val;

	for (i = 0; i < snd_linear_count; i += 2)
	{
		val = (snd_p[i] * snd_vol) >> 8;
		if (val > 0x7fff)
			snd_out[i] = 0x7fff;
		else if (val < (short)0x8000)
			snd_out[i] = (short)0x8000;
		else
			snd_out[i] = val;

		val = (snd_p[i + 1] * snd_vol) >> 8;
		if (val > 0x7fff)
			snd_out[i + 1] = 0x7fff;
		else if (val < (short)0x8000)
			snd_out[i + 1] = (short)0x8000;
		else
			snd_out[i + 1] = val;
	}
}

// Transfer paintbuffer into dma buffer

/*
==================
S_TransferStereo16
==================
*/
void S_TransferStereo16( int end )
{
	int		lpos;
	int		lpaintedtime;
	unsigned char*	pbuf;
	int		endtime;

	snd_vol = volume.value * 256;

	snd_p = (int*)paintbuffer;
	lpaintedtime = paintedtime << 1;
	endtime = end << 1;

	pbuf = shm->buffer;

	while (lpaintedtime < endtime)
	{
															// pbuf can hold 16384, 16 bit L/R samplepairs.
		// handle recirculating buffer issues				// lpaintedtime - where to start painting into dma buffer.
															//		(modulo size of dma buffer for current position).
		lpos = lpaintedtime & ((shm->samples >> 1) - 1);	// lpos - samplepair index into dma buffer. First samplepair from paintbuffer to be xfered here.

		snd_out = (short*)pbuf + (lpos << 1);				// snd_out - L/R sample index into dma buffer.  First L sample from paintbuffer goes here.

		snd_linear_count = ((shm->samples >> 1) - lpos);	// snd_linear_count - number of samplepairs between end of dma buffer and xfer start index.
		if (lpaintedtime + snd_linear_count > endtime)		// make sure we write at most snd_linear_count, and at least as many samplepairs as we've premixed
			snd_linear_count = endtime - lpaintedtime;		// endtime - lpaintedtime = number of premixed sample pairs ready for xfer.

		snd_linear_count <<= 1;								// snd_linear_count is now number of 16 bit samples (L or R) to xfer.

	// write a linear blast of samples
		Snd_WriteLinearBlastStereo16();						// transfer 16bit samples from snd_p into snd_out, multiplying each sample by volume.

		snd_p += snd_linear_count;							// advance paintbuffer pointer
		lpaintedtime += (snd_linear_count >> 1);			// advance lpaintedtime by number of samplepairs just xfered.
	}
}

// Transfer contents of main paintbuffer out to
// device.  Perform volume multiply on each sample.

/*
=====================
S_TransferPaintBuffer
=====================
*/
void S_TransferPaintBuffer( int endtime )
{
	int 	out_idx;
	int 	count;
	int 	out_mask;
	int* p;
	int 	step;
	int		val;
	int		snd_vol;
	unsigned char* pbuf;

	if (shm->samplebits == 16 && shm->channels == 2)
	{
		S_TransferStereo16(endtime);
		return;
	}

	p = (int*)paintbuffer;
	count = (endtime - paintedtime) * shm->channels * 2;
	out_mask = shm->samples - 1;
	out_idx = ((paintedtime << 1) * shm->channels) & out_mask;
	step = 3 - shm->channels;
	snd_vol = volume.value * 256;

	pbuf = shm->buffer;

	if (shm->samplebits == 16)
	{
		short* out = (short*)pbuf;

		while (count--)
		{
			val = (*p * snd_vol) >> 8;
			p += step;
			if (val > 0x7fff)
				val = 0x7fff;
			else if (val < (short)0x8000)
				val = (short)0x8000;
			out[out_idx] = val;
			out_idx = (out_idx + 1) & out_mask;
		}
	}
	else if (shm->samplebits == 8)
	{
		unsigned char* out = (unsigned char*)pbuf;

		while (count--)
		{
			val = (*p * snd_vol) >> 8;
			p += step;
			if (val > 0x7fff)
				val = 0x7fff;
			else if (val < (short)0x8000)
				val = (short)0x8000;
			out[out_idx] = (val >> 8) + 128;
			out_idx = (out_idx + 1) & out_mask;
		}
	}
}


/*
===============================================================================

CHANNEL MIXING

===============================================================================
*/

/*
================
S_FreeChannel

free channel so that it may be allocated by the
next request to play a sound.  If sound is a
word in a sentence, release the sentence.
Works for static, dynamic, sentence and stream sounds
================
*/
void S_FreeChannel( channel_t* ch, int localClient )
{
	int i;

	i = ch - channels;

	if (ch->stream_reading == 1)
	{
		CD_CancelAudioStream(ch->stream_request, TRUE);
		ch->stream_reading = 0;
	}
	else if (ch->entchannel == CHAN_STREAM)
	{
		Jade_AlignedFree(wavstreams[i].buffer);
	}

	if (ch->entchannel == CHAN_STREAM)
	{
		if (ch->sfx)
		{
			ch->sfx->stream = FALSE;
			ch->sfx->cache.data = NULL;
		}

		Wavstream_Close(i);
	}

	if (ch->isentence >= 0)
	{
		rgrgvoxword[ch->isentence][0].sfx = NULL;
	}

	ch->isentence = -1;
//	Con_Printf("End sound %s\n", ch->sfx->name);

	ch->sfx = NULL;

	SND_CloseMouth(ch, localClient);
}

/*
================
S_CheckWavEnd

check the status of a sound channel.
Determine if we need to update the positions
for stream sounds, release the VOX sfx cache
if needed and reload the sentence sound itself
================
*/
int S_CheckWavEnd( channel_t* ch, sfxcache_t** psc, int ltime, int ichan, int localClient )
{
	sfxcache_t* sc;

	sc = (*psc);

	// Check if the sound is looped and set the position and end accordingly
	if (sc->loopstart >= 0)
	{
		ch->pos = sc->loopstart;
		ch->end = sc->length + ltime - ch->pos;

		if (ch->isentence >= 0)
		{
			rgrgvoxword[ch->isentence][ch->iword].samplefrac = 0;
		}

		return FALSE;
	}

	if (ch->entchannel == CHAN_STREAM)
	{
		if (wavstreams[ichan].csamplesplayed < wavstreams[ichan].info.samples
			&& wavstreams[ichan].sectorsread != wavstreams[ichan].sectors)
		{
			if (Wavstream_GetNextChunk(ch, ch->sfx))
			{
				ch->pos = 0;
				ch->end = sc->length + ltime;
				return FALSE;
			}
		}

		S_FreeChannel(ch, localClient);
		return TRUE;
	}

	if (ch->isentence >= 0)
	{
		sfx_t* sfx;

		sfx = rgrgvoxword[ch->isentence][ch->iword].sfx;
		if (!rgrgvoxword[ch->isentence][ch->iword].fKeepCached)
		{
			Cache_Free(&sfx->cache);
		}

		ch->sfx = rgrgvoxword[ch->isentence][ch->iword + 1].sfx;
		if (ch->sfx)
		{
			if (ch->sfx->source == SFX_LEVEL)
			{
				if (VOX_BeginAsyncWord(ch))
				{
					ch->pos = 0;
					ch->iword++;
					return FALSE;
				}
			}
			else
			{
				sc = S_LoadSound(ch->sfx, ch);
				(*psc) = sc;

				if (sc)
				{
					ch->pos = 0;
					ch->end = ltime + sc->length;
					ch->iword++;
					VOX_TrimStartEndTimes(ch, sc);
					return FALSE;
				}
			}
		}
	}

	S_FreeChannel(ch, localClient);
	return TRUE;
}

/*
================
S_FinishChannelRead
================
*/
static int S_FinishChannelRead( channel_t* ch, int localClient )
{
	sfxcache_t* sc;

	if (!CD_AudioStreamReady(ch->stream_request))
		return FALSE;

	CD_FinishAudioStream(ch->stream_request);
	ch->stream_reading = 0;

	if (ch->entchannel == CHAN_STREAM)
	{
		sc = (sfxcache_t*)ch->sfx->cache.data;

		if (ch->stream_state == 1)
		{
			if (!S_FinishStreamSound(ch->sfx, ch))
			{
				S_FreeChannel(ch, localClient);
				return FALSE;
			}

			ch->stream_state = 0;
		}
		else
		{
			ResampleSfx(ch->sfx, sc->speed, sc->width, sc->data);
		}

		ch->end = paintedtime + sc->length;
		return TRUE;
	}

	sc = S_LoadSoundFromMemory(ch->sfx, ch, ch->stream_data, ch->stream_length);
	Jade_AlignedFree(ch->stream_data);

	if (!sc)
	{
		S_FreeChannel(ch, localClient);
		return FALSE;
	}

	ch->end = paintedtime + sc->length;

	if (ch->is_static == 1)
	{
		VOX_TrimStartEndTimes(ch, sc);
		SND_Spatialize(ch, localClient);
	}
	else
	{
		ch->pos = 0;
		VOX_TrimStartEndTimes(ch, sc);
		SND_InitMouth(ch->entnum, ch->entchannel, localClient);
	}

	return TRUE;
}

/*
================
S_MixChannelsToPaintbuffer

Mix all channels into active paintbuffers until paintbuffer is full or 'end' is reached.
end: time in 22khz samples to mix
fPaintHiresSounds: set to true if we are operating with highres sounds
================
*/
void S_MixChannelsToPaintbuffer( int end, int fPaintHiresSounds, int localClient )
{
	int			i;
	channel_t* ch;
	sfxcache_t* sc = NULL;
	int			ltime, count;
	int			pitch;
	int			timecompress;
	int			fhitend = FALSE;
	int			hires = FALSE;
	int			offset;
	int			chend;

	// mix each channel into paintbuffer
	ch = channels;

	hires = fPaintHiresSounds != 0 ? TRUE : FALSE;

	for (i = 0; i < total_channels; i++, ch++)
	{

		if (!ch->sfx)
		{
			continue;
		}

		if (sv_paused || pause_sound.value == 1)
		{
			sc = S_LoadSound(ch->sfx, ch);
			if (!sc)
				continue;

			if (fPaintHiresSounds)
			{
				if (sc->speed <= shm->speed)
					continue;
			}
			else
			{
				if (sc->speed != shm->speed)
					continue;
			}

			ch->end += end - paintedtime;
			continue;
		}

		if (ch->stream_reading == 1)
		{
			if (!S_FinishChannelRead(ch, localClient))
				continue;
		}

		// UNDONE: Can get away with not filling the cache until
		// we decide it should be mixed

		sc = S_LoadSound(ch->sfx, ch);

		if (!sc)
			continue;

		// Don't mix sound data for sounds with zero volume. If it's a non-looping sound,
		// just remove the sound when its volume goes to zero.

		if (!ch->leftvol && !ch->rightvol)
		{
			// NOTE: Since we've loaded the sound, check to see if it's a sentence.  Play them at zero anyway
			// to keep the character's lips moving and the captions happening.
			if (sc->loopstart < 0) // non-looped sound, we can free it.
			{
				S_FreeChannel(ch, localClient);
			}

			continue; // don't mix it
		}

		if (fPaintHiresSounds)
		{
			if (sc->speed <= shm->speed)
				continue;
		}
		else
		{
			if (sc->speed != shm->speed)
				continue;
		}

		ltime = paintedtime;

		// get playback pitch
		pitch = ch->pitch;

		if (ch->isentence < 0)
		{
			timecompress = 0;
		}
		else
		{
			if (rgrgvoxword[ch->isentence][ch->iword].pitch > 0)
			{
				pitch += rgrgvoxword[ch->isentence][ch->iword].pitch - PITCH_NORM;
			}

			timecompress = rgrgvoxword[ch->isentence][ch->iword].timecompress;
		}

		// do this until we reach the end
		fhitend = FALSE;
		while (ltime < end)
		{
			// See if painting highres sounds
			if (hires)
				chend = (sc->length >> 1) + ch->end - sc->length;
			else
				chend = ch->end;

			if (chend < end)
				count = chend - ltime;
			else
				count = end - ltime;

			if (hires)
				count <<= 1;

			offset = (ltime - paintedtime);

			if (hires)
				offset <<= 1;

			if (count > 0)
			{
				if (sc->width == 1 && ch->entnum > 0)
				{
					if (ch->entchannel == CHAN_VOICE || ch->entchannel == CHAN_STREAM)
					{
						SND_MoveMouth(ch, sc, count, localClient);
					}
				}

				if (sc->width == 1)
				{
					if ((pitch == PITCH_NORM && !timecompress) || ch->isentence < 0)
					{
						if (paintedtime == ltime)
						{
							SND_PaintChannelFrom8(ch, sc, count);
						}
						else
						{
							SND_PaintChannelFrom8Offs(ch, sc, count, offset);
						}
					}
					else
					{
						fhitend = VOX_FPaintPitchChannelFrom8Offs(ch, sc, count, pitch, timecompress, offset);
					}
				}
				else
				{
					SND_PaintChannelFrom16Offs(ch, sc, count, offset);
				}

				if (hires)
					ltime += count >> 1;
				else
					ltime += count;

				if (ch->entchannel == CHAN_STREAM)
				{
					wavstreams[i].csamplesplayed += count;
				}
			}

			if (fhitend || ltime >= chend)
			{
				fhitend = FALSE;
				if (S_CheckWavEnd(ch, &sc, ltime, i, localClient))
				{
					break;
				}

				if (ch->stream_reading == 1)
				{
					break;
				}
			}
		}
	}
}

#define AVG(a,b) (((a) + (b)) >> 1)

/*
===============
S_PaintChannels
===============
*/
void S_PaintChannels( int endtime, int localClient )
{
	int		end;
	int		count;
	static portable_samplepair_t paintprev = { 0, 0 };


	while (paintedtime < endtime)
	{
		int i, j;
		int count2x;
		// mix a full 'paintbuffer' of sound

		// clamp at paintbuffer size

		end = endtime;
		if (end - paintedtime > PAINTBUFFER_SIZE)
			end = paintedtime + PAINTBUFFER_SIZE;

		// number of 11khz samples to mix into paintbuffer, up to paintbuffer size

		count = end - paintedtime;

		// clear all mix buffers

		Q_memset(paintbuffer, 0, sizeof(portable_samplepair_t) * count);


		// upsample all mix buffers
		// results in 11khz versions of:

		S_MixChannelsToPaintbuffer(end, FALSE, localClient);

		// upsample by 2x, optionally using interpolation

		count2x = count << 1;

		if (!hisound.value)
			SX_RoomFX(count, TRUE, TRUE, localClient);

		// reverse through buffer, duplicating contents for 'count' samples

		for (i = count2x - 1, j = count - 1; j > 0; i -= 2, j--)
		{
			// use linear interpolation for upsampling

			paintbuffer[i].left = paintbuffer[j].left;
			paintbuffer[i].right = paintbuffer[j].right;

			paintbuffer[i - 1].left = AVG(paintbuffer[j].left, paintbuffer[j - 1].left);
			paintbuffer[i - 1].right = AVG(paintbuffer[j].right, paintbuffer[j - 1].right);
		}

		paintbuffer[1].left = paintbuffer[0].left;
		paintbuffer[1].right = paintbuffer[0].right;

		// use interpolation value from previous mix

		paintbuffer[0].left = AVG(paintbuffer[0].left, paintprev.left);
		paintbuffer[0].right = AVG(paintbuffer[0].right, paintprev.right);

		// save last value to be played out in buffer
		paintprev.left = paintbuffer[count2x - 1].left;
		paintprev.right = paintbuffer[count2x - 1].right;

		if (hisound.value > 0.0f)
		{
			S_MixChannelsToPaintbuffer(end, TRUE, localClient); // mix hires
			SX_RoomFX(count2x, TRUE, TRUE, localClient);
		}

		// transfer out according to DMA format
		S_TransferPaintBuffer(end);
		paintedtime = end;
	}
}

/*
==================
SND_InitScaletable
==================
*/
void SND_InitScaletable( void )
{
	int i, j;

	for (i = 0; i < 32; i++)
		for (j = 0; j < 256; j++)
			snd_scaletable[i][j] = ((signed char)j) * i * 8;
}


/*
=====================
SND_PaintChannelFrom8

8-bit sound-mixing code
=====================
*/
void SND_PaintChannelFrom8( channel_t* ch, sfxcache_t* sc, int count )
{
	int		data;
	int* lscale, * rscale;
	unsigned char* sfx;
	int		i;

	if (ch->leftvol > 255)
		ch->leftvol = 255;
	if (ch->rightvol > 255)
		ch->rightvol = 255;

	lscale = snd_scaletable[ch->leftvol >> 3];
	rscale = snd_scaletable[ch->rightvol >> 3];
	sfx = sc->data + ch->pos;

	for (i = 0; i < count; i++)
	{
		data = sfx[i];
		paintbuffer[i].left += lscale[data];
		paintbuffer[i].right += rscale[data];
	}

	ch->pos += count;
}


/*
========================
SND_PaintChannelFrom8Offs
========================
*/
void SND_PaintChannelFrom8Offs( channel_t* ch, sfxcache_t* sc, int count, int offset )
{
	int		data;
	int* lscale, * rscale;
	unsigned char* sfx;
	int		i;
	portable_samplepair_t* pbuffer;

	pbuffer = &paintbuffer[offset];

	if (ch->leftvol > 255)
		ch->leftvol = 255;
	if (ch->rightvol > 255)
		ch->rightvol = 255;

	lscale = snd_scaletable[ch->leftvol >> 3];
	rscale = snd_scaletable[ch->rightvol >> 3];
	sfx = sc->data + ch->pos;

	for (i = 0; i < count; i++)
	{
		data = sfx[i];
		pbuffer[i].left += lscale[data];
		pbuffer[i].right += rscale[data];
	}

	ch->pos += count;
}

/*
========================
SND_PaintChannelFrom16Offs
========================
*/
void SND_PaintChannelFrom16Offs( channel_t* ch, sfxcache_t* sc, int count, int offset )
{
	int		data;
	int		left, right;
	int		leftvol, rightvol;
	short* sfx;
	int		i;
	portable_samplepair_t* pbuffer;

	pbuffer = &paintbuffer[offset];

	leftvol = ch->leftvol;
	rightvol = ch->rightvol;
	sfx = (short*)&sc->data[ch->pos * 2];

	for (i = 0; i < count; i++)
	{
		data = sfx[i];
		left = leftvol * data;
		right = rightvol * data;
		pbuffer[i].left += left >> 8;
		pbuffer[i].right += right >> 8;
	}

	ch->pos += count;
}

//===============================================================================
//
// Digital Signal Processing algorithms for audio FX.
//
// KellyB 1/24/97
//===============================================================================


#define SXDLY_MAX		0.400f							// max delay in seconds
#define SXRVB_MAX		0.100f							// max reverb reflection time
#define SXSTE_MAX		0.100f							// max stereo delay line time

typedef short sample_t;									// delay lines must be 32 bit, now that we have 16 bit samples

typedef struct dlyline_s {
	int cdelaysamplesmax;								// size of delay line in samples
	int lp;												// lowpass flag 0 = off, 1 = on

	int idelayinput;									// i/o indices into circular delay line
	int idelayoutput;

	int idelayoutputxf;									// crossfade output pointer
	int xfade;											// crossfade value

	int delaysamples;									// current delay setting
	int delayfeed;										// current feedback setting

	int lp0, lp1, lp2;									// lowpass filter buffer

	int mod;											// sample modulation count
	int modcur;

	void* hdelayline;									// handle to delay line buffer
	sample_t* lpdelayline;								// buffer
} dlyline_t;

#define CSXDLYMAX		4

#define ISXMONODLY		0								// mono delay line
#define ISXRVB			1								// first of the reverb delay lines
#define CSXRVBMAX		2
#define ISXSTEREODLY	3								// 50ms left side delay

dlyline_t rgsxdly[CSXDLYMAX];							// array of delay lines

#define gdly0 (rgsxdly[ISXMONODLY])
#define gdly1 (rgsxdly[ISXRVB])
#define gdly2 (rgsxdly[ISXRVB + 1])
#define gdly3 (rgsxdly[ISXSTEREODLY])

#define CSXLPMAX		10								// lowpass filter memory

int rgsxlp[CSXLPMAX];

int sxamodl, sxamodr;									// amplitude modulation values
int sxamodlt, sxamodrt;									// modulation targets
int sxmod1, sxmod2;
int sxmod1cur, sxmod2cur;

// Mono Delay parameters
cvar_t sxdly_delay = { "room_delay", "0" };				// current delay in seconds
cvar_t sxdly_feedback = { "room_feedback", "0.2" };		// cyles
cvar_t sxdly_lp = { "room_dlylp", "1.0" };				// lowpass filter

float sxdly_delayprev;									// previous delay setting value

// Mono Reverb parameters

cvar_t sxrvb_size = { "room_size", "0" };				// room size 0 (off) 0.1 small - 0.35 huge
cvar_t sxrvb_feedback = { "room_refl", "0.7" };			// reverb decay 0.1 short - 0.9 long
cvar_t sxrvb_lp = { "room_rvblp", "1.0" };				// lowpass filter

float sxrvb_sizeprev;

// Stereo delay (no feedback)

cvar_t sxste_delay = { "room_left", "0" };				// straight left delay
float sxste_delayprev;

// Underwater/special fx modulations

cvar_t sxmod_lowpass = { "room_lp", "0" };
cvar_t sxmod_mod = { "room_mod", "0" };

// Main interface

cvar_t sxroom_type = { "room_type", "0" };
cvar_t sxroomwater_type = { "waterroom_type", "14" };
float sxroom_typeprev;

cvar_t sxroom_off = { "room_off", "0" };

int sxhires = 0;
int sxhiresprev = 0;

qboolean SXDLY_Init( int idelay, float delay );
void SXDLY_Free( int idelay );
void SXDLY_DoDelay( int count );
void SXRVB_DoReverb( int count );
void SXDLY_DoStereoDelay( int count );
void SXRVB_DoAMod( int count );

//=====================================================================
// Init/release all structures for sound effects
//=====================================================================

/*
============
SX_Init
============
*/
void SX_Init( void )
{
	Q_memset(rgsxdly, 0, sizeof(dlyline_t) * CSXDLYMAX);
	Q_memset(rgsxlp, 0, sizeof(int) * CSXLPMAX);

	sxdly_delayprev = -1.0f;
	sxrvb_sizeprev = -1.0f;
	sxste_delayprev = -1.0f;
	sxroom_typeprev = -1.0f;

	// flag hires sound mode
	sxhires = (hisound.value == 0 ? 0 : 1);
	sxhiresprev = sxhires;

	// init amplitude modulation params

	sxamodl = sxamodr = 255;
	sxamodlt = sxamodrt = 255;

	sxmod1 = 350 * (shm->speed / SOUND_11k);	// 11k was the original sample rate all dsp was tuned at
	sxmod2 = 450 * (shm->speed / SOUND_11k);
	sxmod1cur = sxmod1;
	sxmod2cur = sxmod2;

	Con_DPrintf("\nFX Processor Initialization\n");

	Cvar_RegisterVariable(&pause_sound);

	Cvar_RegisterVariable(&sxdly_delay);
	Cvar_RegisterVariable(&sxdly_feedback);
	Cvar_RegisterVariable(&sxdly_lp);

	Cvar_RegisterVariable(&sxrvb_size);
	Cvar_RegisterVariable(&sxrvb_feedback);
	Cvar_RegisterVariable(&sxrvb_lp);

	Cvar_RegisterVariable(&sxste_delay);

	Cvar_RegisterVariable(&sxmod_lowpass);
	Cvar_RegisterVariable(&sxmod_mod);

	Cvar_RegisterVariable(&sxroom_type);
	Cvar_RegisterVariable(&sxroomwater_type);
	Cvar_RegisterVariable(&sxroom_off);
}

void SX_Free( void ) {
	int i;

	// release mono delay line

	SXDLY_Free(ISXMONODLY);

	// release reverb lines

	for (i = 0; i < CSXRVBMAX; i++)
		SXDLY_Free(i + ISXRVB);

	SXDLY_Free(ISXSTEREODLY);
}

// Set up a delay line buffer allowing a max delay of 'delay' seconds
// Frees current buffer if it already exists. idelay indicates which of
// the available delay lines to init.

qboolean SXDLY_Init( int idelay, float delay ) {
	int cbsamples;
	void*		hData;
	dlyline_t* pdly;

	pdly = &(rgsxdly[idelay]);

	if (delay > SXDLY_MAX)
		delay = SXDLY_MAX;

	if (pdly->lpdelayline) {
		free(pdly->hdelayline);
		pdly->hdelayline = NULL;
		pdly->lpdelayline = NULL;
	}

	if (delay == 0.0f)
		return TRUE;

	pdly->cdelaysamplesmax = (int)(shm->speed * delay)
		<< sxhires; // << 1 for hires
	pdly->cdelaysamplesmax += 1;

	cbsamples = pdly->cdelaysamplesmax * sizeof(sample_t);
	Jade_PushMemoryHint();
	Jade_SetMemoryHint(MEMORY_LONG_LIVED);
	hData = malloc(cbsamples);
	Jade_PopMemoryHint();
	if (!hData)
	{
		Con_Printf("Sound FX: Out of memory.\n");
		return FALSE;
	}

	memset(hData, 0, cbsamples);

	pdly->hdelayline = hData;
	pdly->lpdelayline = (sample_t*)hData;

	// init delay loop input and output counters.

	// NOTE: init of idelayoutput only valid if pdly->delaysamples is set
	// NOTE: before this call!

	pdly->idelayinput = 0;
	pdly->idelayoutput = pdly->cdelaysamplesmax - pdly->delaysamples;
	pdly->xfade = 0;
	pdly->lp = 1;
	pdly->mod = 0;
	pdly->modcur = 0;

	// init lowpass filter memory

	pdly->lp0 = pdly->lp1 = pdly->lp2 = 0;

	return TRUE;
}

// release delay buffer and deactivate delay

void SXDLY_Free( int idelay ) {
	dlyline_t* pdly = &(rgsxdly[idelay]);

	if (pdly->lpdelayline) {
		free(pdly->hdelayline);
		pdly->hdelayline = NULL;
		pdly->lpdelayline = NULL;				// this deactivates the delay
	}
}


// check for new stereo delay param

void SXDLY_CheckNewStereoDelayVal( void ) {
	dlyline_t* pdly = &(rgsxdly[ISXSTEREODLY]);
	int delaysamples;

	// set up stereo delay

	if (sxste_delay.value != sxste_delayprev) {
		if (sxste_delay.value == 0.0f) {

			// deactivate delay line

			SXDLY_Free(ISXSTEREODLY);
			sxste_delayprev = 0.0f;

		} else {

			delaysamples = (int)(min(sxste_delay.value, SXSTE_MAX) * shm->speed)
				<< sxhires; // << 1 for hires

			// init delay line if not active

			if (pdly->lpdelayline == NULL) {

				pdly->delaysamples = delaysamples;

				SXDLY_Init(ISXSTEREODLY, SXSTE_MAX);
			}

			// do crossfade to new delay if delay has changed

			if (delaysamples != pdly->delaysamples) {

				// set up crossfade from old pdly->delaysamples to new delaysamples

				pdly->idelayoutputxf = pdly->idelayinput - delaysamples;

				if (pdly->idelayoutputxf < 0)
					pdly->idelayoutputxf += pdly->cdelaysamplesmax;

				pdly->xfade = 128;
			}

			sxste_delayprev = sxste_delay.value;

			// UNDONE: modulation disabled
			//pdly->mod = 500 * (shm->speed / SOUND_11k);		// change delay every n samples
			pdly->mod = 0;
			pdly->modcur = pdly->mod;

			// deactivate line if rounded down to 0 delay

			if (pdly->delaysamples == 0)
				SXDLY_Free(ISXSTEREODLY);

		}
	}
}

// stereo delay, left channel only, no feedback

void SXDLY_DoStereoDelay( int count ) {
	int left;
	sample_t sampledly;
	sample_t samplexf;
	portable_samplepair_t* pbuf;
	int countr;

	// process delay line if active

	if (rgsxdly[ISXSTEREODLY].lpdelayline) {

		pbuf = paintbuffer;
		countr = count;

		// process each sample in the paintbuffer...

		while (countr--) {

			if (gdly3.mod && (--gdly3.modcur < 0))
				gdly3.modcur = gdly3.mod;

			// get delay line sample from left line

			sampledly = *(gdly3.lpdelayline + gdly3.idelayoutput);
			left = pbuf->left;

			// only process if left value or delayline value are non-zero or xfading

			if (gdly3.xfade || sampledly || left) {

				// if we're not crossfading, and we're not modulating, but we'd like to be modulating,
				// then setup a new crossfade.

				if (!gdly3.xfade && !gdly3.modcur && gdly3.mod) {

					// set up crossfade to new delay value, if we're not already doing an xfade

					//gdly3.idelayoutputxf = gdly3.idelayoutput +
					//		((RandomLong(0,0x7FFF) * gdly3.delaysamples) / (RAND_MAX * 2)); // 100 = ~ 9ms

					gdly3.idelayoutputxf = gdly3.idelayoutput +
						((RandomLong(0, 0xFF) * gdly3.delaysamples) >> 9); // 100 = ~ 9ms

					if (gdly3.idelayoutputxf >= gdly3.cdelaysamplesmax)
						gdly3.idelayoutputxf -= gdly3.cdelaysamplesmax;

					gdly3.xfade = 128;
				}

				// modify sampledly if crossfading to new delay value

				if (gdly3.xfade) {
					samplexf = (*(gdly3.lpdelayline + gdly3.idelayoutputxf) * (128 - gdly3.xfade)) >> 7;
					sampledly = ((sampledly * gdly3.xfade) >> 7) + samplexf;

					if (++gdly3.idelayoutputxf >= gdly3.cdelaysamplesmax)
						gdly3.idelayoutputxf = 0;

					if (--gdly3.xfade == 0)
						gdly3.idelayoutput = gdly3.idelayoutputxf;
				}

				// save output value into delay line

				left = CLIP(left);

				*(gdly3.lpdelayline + gdly3.idelayinput) = left;

				// save delay line sample into output buffer
				pbuf->left = sampledly;

			}
			else
			{
				// keep clearing out delay line, even if no signal in or out

				*(gdly3.lpdelayline + gdly3.idelayinput) = 0;
			}

			// update delay buffer pointers

			if (++gdly3.idelayinput >= gdly3.cdelaysamplesmax)
				gdly3.idelayinput = 0;

			if (++gdly3.idelayoutput >= gdly3.cdelaysamplesmax)
				gdly3.idelayoutput = 0;

			pbuf++;
		}

	}
}

// If sxdly_delay or sxdly_feedback have changed, update delaysamples
// and delayfeed values.  This applies only to delay 0, the main echo line.

void SXDLY_CheckNewDelayVal( void ) {
	dlyline_t* pdly = &(rgsxdly[ISXMONODLY]);

	if (sxdly_delay.value != sxdly_delayprev) {

		if (sxdly_delay.value == 0.0f) {

			// deactivate delay line

			SXDLY_Free(ISXMONODLY);
			sxdly_delayprev = sxdly_delay.value;

		} else {
			// init delay line if not active

			pdly->delaysamples = (int)(min(sxdly_delay.value, SXDLY_MAX) * shm->speed)
				<< sxhires; // << 1 for hires

			if (pdly->lpdelayline == NULL)
				SXDLY_Init(ISXMONODLY, SXDLY_MAX);

			// flush delay line and filters

			if (pdly->lpdelayline) {
				Q_memset(pdly->lpdelayline, 0, pdly->cdelaysamplesmax * sizeof(sample_t));
				pdly->lp0 = 0;
				pdly->lp1 = 0;
				pdly->lp2 = 0;
			}

			// init delay loop input and output counters

			pdly->idelayinput = 0;
			pdly->idelayoutput = pdly->cdelaysamplesmax - pdly->delaysamples;

			sxdly_delayprev = sxdly_delay.value;

			// deactivate line if rounded down to 0 delay

			if (pdly->delaysamples == 0)
				SXDLY_Free(ISXMONODLY);

		}
	}

	pdly->lp = (int)(sxdly_lp.value);
	pdly->delayfeed = sxdly_feedback.value * 255;
}


// This routine updates both left and right output with
// the mono delayed signal.  Delay is set through console vars room_delay
// and room_feedback.

#define RVB_XFADE	 32	// xfade time between new delays
#define RVB_MODRATE1 (500 * (shm->speed / SOUND_11k))	// how often, in samples, to change delay (1st rvb)
#define RVB_MODRATE2 (700 * (shm->speed / SOUND_11k))	// how often, in samples, to change delay (2nd rvb)

void SXDLY_DoDelay( int count ) {
	int val;
	int valt;
	int left;
	int right;
	sample_t sampledly;
	portable_samplepair_t* pbuf;
	int countr;


	// process mono delay line if active

	if (rgsxdly[ISXMONODLY].lpdelayline)
	{
		pbuf = paintbuffer;
		countr = count;

		// process each sample in the paintbuffer...

		while (countr--)
		{

			// get delay line sample

			sampledly = *(gdly0.lpdelayline + gdly0.idelayoutput);

			left = pbuf->left;
			right = pbuf->right;

			// only process if delay line and paintbuffer samples are non zero

			if (sampledly || left || right)
			{
				// get current sample from delay buffer

				// calculate delayed value from avg of left and right channels

				val = ((left + right) >> 1) + ((gdly0.delayfeed * sampledly) >> 8);

				// limit val to short
				val = CLIP(val);

				// lowpass

				if (gdly0.lp)
				{
					//valt = (gdly0.lp0 + gdly0.lp1 + val) / 3;  // performance
					valt = (gdly0.lp0 + gdly0.lp1 + (val << 1)) >> 2;

					gdly0.lp0 = gdly0.lp1;
					gdly0.lp1 = val;
				}
				else
				{
					valt = val;
				}

				// store delay output value into output buffer

				*(gdly0.lpdelayline + gdly0.idelayinput) = valt;

				// mono delay in left and right channels

				pbuf->left = CLIP((valt >> 2) + left);
				pbuf->right = CLIP((valt >> 2) + right);
			}
			else
			{
				// not playing samples, but must still flush lowpass buffer and delay line
				valt = gdly0.lp0 = gdly0.lp1 = 0;

				*(gdly0.lpdelayline + gdly0.idelayinput) = valt;

			}

			// update delay buffer pointers

			if (++gdly0.idelayinput >= gdly0.cdelaysamplesmax)
				gdly0.idelayinput = 0;

			if (++gdly0.idelayoutput >= gdly0.cdelaysamplesmax)
				gdly0.idelayoutput = 0;

			pbuf++;
		}
	}
}

// Check for a parameter change on the reverb processor

void SXRVB_CheckNewReverbVal( void ) {
	dlyline_t* pdly;
	int delaysamples;
	int i;
	int mod;

	if (sxrvb_size.value != sxrvb_sizeprev)
	{
		sxrvb_sizeprev = sxrvb_size.value;

		if (sxrvb_size.value == 0.0f)
		{
			// deactivate all delay lines

			SXDLY_Free(ISXRVB);
			SXDLY_Free(ISXRVB + 1);

		}
		else
		{

			for (i = ISXRVB; i < ISXRVB + CSXRVBMAX; i++)
			{
				// init delay line if not active

				pdly = &(rgsxdly[i]);

				switch (i) {
					case ISXRVB:
						delaysamples = (int)(min(sxrvb_size.value, SXRVB_MAX) * shm->speed) << sxhires; // << 1 for hires
						pdly->mod = RVB_MODRATE1 << sxhires; // << 1 for hires
						break;
					case ISXRVB + 1:
						delaysamples = (int)(min(sxrvb_size.value * 0.71f, SXRVB_MAX) * shm->speed) << sxhires; // << 1 for hires
						pdly->mod = RVB_MODRATE2 << sxhires; // << 1 for hires
						break;
					default:
						delaysamples = 0;
						break;
				}

				mod = pdly->mod;				// KB: bug, SXDLY_Init clears mod, modcur, xfade and lp - save mod before call

				if (!pdly->lpdelayline)
				{
					pdly->delaysamples = delaysamples;

					SXDLY_Init(i, SXRVB_MAX);
				}

				pdly->modcur = pdly->mod = mod;	// KB: bug, SXDLY_Init clears mod, modcur, xfade and lp - restore mod after call

				// do crossfade to new delay if delay has changed

				if (delaysamples != pdly->delaysamples)
				{
					// set up crossfade from old pdly->delaysamples to new delaysamples

					pdly->idelayoutputxf = pdly->idelayinput - delaysamples;

					if (pdly->idelayoutputxf < 0)
						pdly->idelayoutputxf += pdly->cdelaysamplesmax;

					pdly->xfade = RVB_XFADE;
				}

				// deactivate line if rounded down to 0 delay

				if (pdly->delaysamples == 0)
					SXDLY_Free(i);
			}
		}
	}

	rgsxdly[ISXRVB].delayfeed = (sxrvb_feedback.value) * 255;
	rgsxdly[ISXRVB].lp = sxrvb_lp.value;

	rgsxdly[ISXRVB + 1].delayfeed = (sxrvb_feedback.value) * 255;
	rgsxdly[ISXRVB + 1].lp = sxrvb_lp.value;

}


// main routine for updating the paintbuffer with new reverb values.
// This routine updates both left and right lines with
// the mono reverb signal.  Delay is set through console vars room_reverb
// and room_feedback.  2 reverbs operating in parallel.

void SXRVB_DoReverb( int count ) {
	int val;
	int valt;
	int left;
	int right;
	sample_t sampledly;
	sample_t samplexf;
	portable_samplepair_t* pbuf;
	int countr;
	int voutm;
	int vlr;

	// process reverb lines if active

	if (rgsxdly[ISXRVB].lpdelayline)
	{
		pbuf = paintbuffer;
		countr = count;

		// process each sample in the paintbuffer...

		while (countr--)
		{

			left = pbuf->left;
			right = pbuf->right;
			voutm = 0;
			vlr = (left + right) >> 1;

			// UNDONE: ignored
			if (--gdly1.modcur < 0)
				gdly1.modcur = gdly1.mod;

			// ========================== ISXRVB============================

			// get sample from delay line

			sampledly = *(gdly1.lpdelayline + gdly1.idelayoutput);

			// only process if something is non-zero

			if (gdly1.xfade || sampledly || left || right)
			{
				// modulate delay rate
				if (!gdly1.xfade && !gdly1.mod)
				{
					// set up crossfade to new delay value, if we're not already doing an xfade

					//gdly1.idelayoutputxf = gdly1.idelayoutput +
					//		((RandomLong(0, 0x7FFF) * gdly1.delaysamples) / (RAND_MAX * 2)); // performance

					gdly1.idelayoutputxf = gdly1.idelayoutput +
						((RandomLong(0, 0xFF) * gdly1.delaysamples) >> 9); // 100 = ~ 9ms

					if (gdly1.idelayoutputxf >= gdly1.cdelaysamplesmax)
						gdly1.idelayoutputxf -= gdly1.cdelaysamplesmax;

					gdly1.xfade = RVB_XFADE;
				}

				// modify sampledly if crossfading to new delay value

				if (gdly1.xfade)
				{
					samplexf = (*(gdly1.lpdelayline + gdly1.idelayoutputxf) * (RVB_XFADE - gdly1.xfade)) >> 5;
					sampledly = ((sampledly * gdly1.xfade) >> 5) + samplexf;

					if (++gdly1.idelayoutputxf >= gdly1.cdelaysamplesmax)
						gdly1.idelayoutputxf = 0;

					if (--gdly1.xfade == 0)
						gdly1.idelayoutput = gdly1.idelayoutputxf;
				}

				if (sampledly)
				{
					// get current sample from delay buffer

					// calculate delayed value from avg of left and right channels

					val = vlr + ((gdly1.delayfeed * sampledly) >> 8);

					// limit to short
					val = CLIP(val);

				}
				else
				{
					val = vlr;
				}

				// lowpass

				if (gdly1.lp)
				{
					valt = (val + gdly1.lp0) >> 1;
					gdly1.lp0 = val;
				}
				else
				{
					valt = val;
				}

				// store delay output value into output buffer

				*(gdly1.lpdelayline + gdly1.idelayinput) = valt;

				voutm = valt;
			}
			else
			{
				// not playing samples, but still must flush lowpass buffer & delay line

				gdly1.lp0 = gdly1.lp1 = 0;
				*(gdly1.lpdelayline + gdly1.idelayinput) = 0;

				voutm = 0;
			}

			// update delay buffer pointers

			if (++gdly1.idelayinput >= gdly1.cdelaysamplesmax)
				gdly1.idelayinput = 0;

			if (++gdly1.idelayoutput >= gdly1.cdelaysamplesmax)
				gdly1.idelayoutput = 0;

			// ========================== ISXRVB + 1========================

			// UNDONE: ignored
			if (--gdly2.modcur < 0)
				gdly2.modcur = gdly2.mod;

			if (gdly2.lpdelayline)
			{
				// get sample from delay line

				sampledly = *(gdly2.lpdelayline + gdly2.idelayoutput);

				// only process if something is non-zero

				if (gdly2.xfade || sampledly || left || right)
				{
					// modulate delay rate
					if (!gdly2.xfade && !gdly2.mod)
					{
						// set up crossfade to new delay value, if we're not already doing an xfade

						//gdly2.idelayoutputxf = gdly2.idelayoutput +
						//		((RandomLong(0, RAND_MAX) * gdly2.delaysamples) / (RAND_MAX * 2)); // performance

						gdly2.idelayoutputxf = gdly2.idelayoutput +
							((RandomLong(0, 0xFF) * gdly2.delaysamples) >> 9); // 100 = ~ 9ms


						if (gdly2.idelayoutputxf >= gdly2.cdelaysamplesmax)
							gdly2.idelayoutputxf -= gdly2.cdelaysamplesmax;

						gdly2.xfade = RVB_XFADE;
					}

					// modify sampledly if crossfading to new delay value

					if (gdly2.xfade)
					{
						samplexf = (*(gdly2.lpdelayline + gdly2.idelayoutputxf) * (RVB_XFADE - gdly2.xfade)) >> 5;
						sampledly = ((sampledly * gdly2.xfade) >> 5) + samplexf;

						if (++gdly2.idelayoutputxf >= gdly2.cdelaysamplesmax)
							gdly2.idelayoutputxf = 0;

						if (--gdly2.xfade == 0)
							gdly2.idelayoutput = gdly2.idelayoutputxf;
					}

					if (sampledly)
					{
						// get current sample from delay buffer

						// calculate delayed value from avg of left and right channels

						val = vlr + ((gdly2.delayfeed * sampledly) >> 8);

						// limit to short
						val = CLIP(val);
					}
					else
					{
						val = vlr;
					}

					// lowpass

					if (gdly2.lp)
					{
						valt = (val + gdly2.lp0) >> 1;
						gdly2.lp0 = val;
					}
					else
					{
						valt = val;
					}

					// store delay output value into output buffer

					*(gdly2.lpdelayline + gdly2.idelayinput) = valt;

					voutm += valt;
				}
				else
				{
					// not playing samples, but still must flush lowpass buffer

					gdly2.lp0 = gdly2.lp1 = 0;
					*(gdly2.lpdelayline + gdly2.idelayinput) = 0;
				}

				// update delay buffer pointers

				if (++gdly2.idelayinput >= gdly2.cdelaysamplesmax)
					gdly2.idelayinput = 0;

				if (++gdly2.idelayoutput >= gdly2.cdelaysamplesmax)
					gdly2.idelayoutput = 0;
			}

			// ============================ Mix================================

			// add mono delay to left and right channels

			// drop output by inverse of cascaded gain for both reverbs
			voutm = (11 * voutm) >> 6;

			left += voutm;
			right += voutm;

			pbuf->left = CLIP(left);
			pbuf->right = CLIP(right);

			pbuf++;
		}
	}
}

// amplitude modulator, low pass filter for underwater weirdness

void SXRVB_DoAMod( int count ) {

	int valtl, valtr;
	int left;
	int right;
	portable_samplepair_t* pbuf;
	int countr;
	int fLowpass;
	int fmod;

	// process reverb lines if active

	if (sxmod_lowpass.value != 0.0f || sxmod_mod.value != 0.0f)
	{
		pbuf = paintbuffer;
		countr = count;

		fLowpass = (sxmod_lowpass.value != 0.0f);
		fmod = (sxmod_mod.value != 0.0f);

		// process each sample in the paintbuffer...

		while (countr--) {

			left = pbuf->left;
			right = pbuf->right;

			// only process if non-zero

			if (fLowpass) {

				valtl = left;
				valtr = right;

				left = (rgsxlp[0] + rgsxlp[1] + rgsxlp[2] + rgsxlp[3] + rgsxlp[4] + left);
				right = (rgsxlp[5] + rgsxlp[6] + rgsxlp[7] + rgsxlp[8] + rgsxlp[9] + right);

				left = left >> 2;
				right = right >> 2;

				rgsxlp[4] = valtl;
				rgsxlp[9] = valtr;

				rgsxlp[0] = rgsxlp[1];
				rgsxlp[1] = rgsxlp[2];
				rgsxlp[2] = rgsxlp[3];
				rgsxlp[3] = rgsxlp[4];
				rgsxlp[4] = rgsxlp[5];
				rgsxlp[5] = rgsxlp[6];
				rgsxlp[6] = rgsxlp[7];
				rgsxlp[7] = rgsxlp[8];
				rgsxlp[8] = rgsxlp[9];

			}


			if (fmod) {
				if (--sxmod1cur < 0)
					sxmod1cur = sxmod1;

				if (!sxmod1)
					sxamodlt = RandomLong(32, 255);

				if (--sxmod2cur < 0)
					sxmod2cur = sxmod2;

				if (!sxmod2)
					sxamodlt = RandomLong(32, 255);

				left = (left * sxamodl) >> 8;
				right = (right * sxamodr) >> 8;

				if (sxamodl < sxamodlt)
					sxamodl++;
				else if (sxamodl > sxamodlt)
					sxamodl--;

				if (sxamodr < sxamodrt)
					sxamodr++;
				else if (sxamodr > sxamodrt)
					sxamodr--;
			}

			left = CLIP(left);
			right = CLIP(right);

			pbuf->left = left;
			pbuf->right = right;

			pbuf++;
		}
	}
}


typedef struct sx_preset_s {
	float room_lp;					// for water fx, lowpass for entire room
	float room_mod;					// stereo amplitude modulation for room

	float room_size;				// reverb: initial reflection size
	float room_refl;				// reverb: decay time
	float room_rvblp;				// reverb: low pass filtering level

	float room_delay;				// mono delay: delay time
	float room_feedback;			// mono delay: decay time
	float room_dlylp;				// mono delay: low pass filtering level

	float room_left;				// left channel delay time
} sx_preset_t;

sx_preset_t rgsxpre[CSXROOM] = {

// SXROOM_OFF					0

//	lp		mod		size	refl	rvblp	delay	feedbk	dlylp	left
	{0.0f,	0.0f,	0.0f,	0.0f,	1.0f,	0.0f,	0.0f,	2.0f,	0.0f},

// SXROOM_GENERIC				1		// general, low reflective, diffuse room

//	lp		mod		size	refl	rvblp	delay	feedbk	dlylp	left
	{0.0f,	0.0f,	0.0f,	0.0f,	1.0f,	0.065f,	0.1f,	0.0f,	0.01f},

// SXROOM_METALIC_S				2		// highly reflective, parallel surfaces
// SXROOM_METALIC_M				3
// SXROOM_METALIC_L				4

//	lp		mod		size	refl	rvblp	delay	feedbk	dlylp	left
	{0.0f,	0.0f,	0.0f,	0.0f,	1.0f,	0.02f,	0.75f,	0.0f,	0.01f}, // 0.001
	{0.0f,	0.0f,	0.0f,	0.0f,	1.0f,	0.03f,	0.78f,	0.0f,	0.02f}, // 0.002
	{0.0f,	0.0f,	0.0f,	0.0f,	1.0f,	0.06f,	0.77f,	0.0f,	0.03f}, // 0.003


// SXROOM_TUNNEL_S				5		// resonant reflective, long surfaces
// SXROOM_TUNNEL_M				6
// SXROOM_TUNNEL_L				7

//	lp		mod		size	refl	rvblp	delay	feedbk	dlylp	left
	{0.0f,	0.0f,	0.05f,	0.85f,	1.0f,	0.008f,	0.96f,	2.0f,	0.01f}, // 0.01
	{0.0f,	0.0f,	0.05f,	0.88f,	1.0f,	0.010f,	0.98f,	2.0f,	0.02f}, // 0.02
	{0.0f,	0.0f,	0.05f,	0.92f,	1.0f,	0.015f,	0.995f,	2.0f,	0.04f}, // 0.04

// SXROOM_CHAMBER_S				8		// diffuse, moderately reflective surfaces
// SXROOM_CHAMBER_M				9
// SXROOM_CHAMBER_L				10

//	lp		mod		size	refl	rvblp	delay	feedbk	dlylp	left
	{0.0f,	0.0f,	0.05f,	0.84f,	1.0f,	0.0f,	0.0f,	2.0f,	0.012f}, // 0.003
	{0.0f,	0.0f,	0.05f,	0.90f,	1.0f,	0.0f,	0.0f,	2.0f,	0.008f}, // 0.002
	{0.0f,	0.0f,	0.05f,	0.95f,	1.0f,	0.0f,	0.0f,	2.0f,	0.004f}, // 0.001

// SXROOM_BRITE_S				11		// diffuse, highly reflective
// SXROOM_BRITE_M				12
// SXROOM_BRITE_L				13

//	lp		mod		size	refl	rvblp	delay	feedbk	dlylp	left
	{0.0f,	0.0f,	0.05f,	0.7f,	0.0f,	0.0f,	0.0f,	2.0f,	0.012f}, // 0.003
	{0.0f,	0.0f,	0.055f,	0.78f,	0.0f,	0.0f,	0.0f,	2.0f,	0.008f}, // 0.002
	{0.0f,	0.0f,	0.05f,	0.86f,	0.0f,	0.0f,	0.0f,	2.0f,	0.002f}, // 0.001

// SXROOM_WATER1				14		// underwater fx
// SXROOM_WATER2				15
// SXROOM_WATER3				16

//	lp		mod		size	refl	rvblp	delay	feedbk	dlylp	left
	{1.0f,	0.0f,	0.0f,	0.0f,	1.0f,	0.0f,	0.0f,	2.0f,	0.01f},
	{1.0f,	0.0f,	0.0f,	0.0f,	1.0f,	0.06f,	0.85f,	2.0f,	0.02f},
	{1.0f,	0.0f,	0.0f,	0.0f,	1.0f,	0.2f,	0.6f,	2.0f,	0.05f},

// SXROOM_CONCRETE_S			17		// bare, reflective, parallel surfaces
// SXROOM_CONCRETE_M			18
// SXROOM_CONCRETE_L			19

//	lp		mod		size	refl	rvblp	delay	feedbk	dlylp	left
	{0.0f,	0.0f,	0.05f,	0.8f,	1.0f,	0.0f,	0.48f,	2.0f,	0.016f}, // 0.15 delay, 0.008 left
	{0.0f,	0.0f,	0.06f,	0.9f,	1.0f,	0.0f,	0.52f,	2.0f,	0.01f }, // 0.22 delay, 0.005 left
	{0.0f,	0.0f,	0.07f,	0.94f,	1.0f,	0.3f,	0.6f,	2.0f,	0.008f}, // 0.001

// SXROOM_OUTSIDE1				20		// echoing, moderately reflective
// SXROOM_OUTSIDE2				21		// echoing, dull
// SXROOM_OUTSIDE3				22		// echoing, very dull

//	lp		mod		size	refl	rvblp	delay	feedbk	dlylp	left
	{0.0f,	0.0f,	0.0f,	0.0f,	1.0f,	0.3f,	0.42f,	2.0f,	0.0f},
	{0.0f,	0.0f,	0.0f,	0.0f,	1.0f,	0.35f,	0.48f,	2.0f,	0.0f},
	{0.0f,	0.0f,	0.0f,	0.0f,	1.0f,	0.38f,	0.6f,	2.0f,	0.0f},

// SXROOM_CAVERN_S				23		// large, echoing area
// SXROOM_CAVERN_M				24
// SXROOM_CAVERN_L				25

//	lp		mod		size	refl	rvblp	delay	feedbk	dlylp	left
	{0.0f,	0.0f,	0.05f,	0.9f,	1.0f,	0.2f,	0.28f,	0.0f,	0.0f},
	{0.0f,	0.0f,	0.07f,	0.9f,	1.0f,	0.3f,	0.4f,	0.0f,	0.0f},
	{0.0f,	0.0f,	0.09f,	0.9f,	1.0f,	0.35f,	0.5f,	0.0f,	0.0f},

// SXROOM_WEIRDO1				26
// SXROOM_WEIRDO2				27
// SXROOM_WEIRDO3				28
// SXROOM_WEIRDO3				29

//	lp		mod		size	refl	rvblp	delay	feedbk	dlylp	left
	{0.0f,	1.0f,	0.01f,	0.9f,	0.0f,	0.0f,	0.0f,	2.0f,	0.05f},
	{0.0f,	0.0f,	0.0f,	0.0f,	1.0f,	0.009f,	0.999f,	2.0f,	0.04f},
	{0.0f,	0.0f,	0.001f,	0.999f,	0.0f,	0.2f,	0.8f,	2.0f,	0.05f}

};

// force next call to sx_roomfx to reload all room parameters.
// used when switching to/from hires sound mode.

/*
===============
SX_ReloadRoomFX
===============
*/
void SX_ReloadRoomFX( void )
{
	// reset all roomtype parms

	sxroom_typeprev = -1.0f;

	sxdly_delayprev = -1.0f;
	sxrvb_sizeprev = -1.0f;
	sxste_delayprev = -1.0f;
	sxroom_typeprev = -1.0f;

	// UNDONE: handle sxmod and mod parms?
}


// main routine for processing room sound fx
// if fFilter is TRUE, then run in-line filter (for underwater fx)
// if fTimefx is TRUE, then run reverb and delay fx
// NOTE: only processes preset room_types from 0-29 (CSXROOM)

/*
============
SX_RoomFX
============
*/
void SX_RoomFX( int count, int fFilter, int fTimefx, int localClient )
{
	int fReset;
	int i;
	float roomType;

	// return right away if fx processing is turned off

	if (sxroom_off.value != 0.0f)
		return;

	// detect changes in hires sound param

	sxhires = (hisound.value == 0 ? 0 : 1);

	if (sxhires != sxhiresprev)
	{
		SX_ReloadRoomFX();
		sxhiresprev = sxhires;
	}

	fReset = FALSE;
	if (cl[localClient].waterlevel > 2)
		roomType = sxroomwater_type.value;
	else
		roomType = sxroom_type.value;

	if (roomType != sxroom_typeprev)
	{

		//Con_Printf("Room_type: %2.1f\n", roomType);

		sxroom_typeprev = roomType;

		i = (int)(roomType);

		if (i < CSXROOM && i >= 0)
		{
			// Set hardcoded values from rgsxpre table
			Cvar_SetValue("room_lp", rgsxpre[i].room_lp);
			Cvar_SetValue("room_mod", rgsxpre[i].room_mod);
			Cvar_SetValue("room_size", rgsxpre[i].room_size);
			Cvar_SetValue("room_refl", rgsxpre[i].room_refl);
			Cvar_SetValue("room_rvblp", rgsxpre[i].room_rvblp);
			Cvar_SetValue("room_delay", rgsxpre[i].room_delay);
			Cvar_SetValue("room_feedback", rgsxpre[i].room_feedback);
			Cvar_SetValue("room_dlylp", rgsxpre[i].room_dlylp);
			Cvar_SetValue("room_left", rgsxpre[i].room_left);
		}

		SXRVB_CheckNewReverbVal();
		SXDLY_CheckNewDelayVal();
		SXDLY_CheckNewStereoDelayVal();

		fReset = TRUE;
	}

	if (fReset || roomType != 0.0f)
	{
		// debug code
		SXRVB_CheckNewReverbVal();
		SXDLY_CheckNewDelayVal();
		SXDLY_CheckNewStereoDelayVal();
		// debug code

		if (fFilter)
			SXRVB_DoAMod(count);

		if (fTimefx)
		{

			SXRVB_DoReverb(count);
			SXDLY_DoDelay(count);


			SXDLY_DoStereoDelay(count);
		}
	}
}

//===============================================================================
//
// WAVE Streams
//
// Routines for CHAN_STREAM sound channel (from static/dynamic areas)
//===============================================================================

/*
================
Wavstream_Init

Initialize wavestreams
================
*/
void Wavstream_Init( void )
{
	int i;

	for (i = 0; i < MAX_CHANNELS; i++)
	{
		Q_memset(&wavstreams[i], 0, sizeof(wavstreams[i]));
	}
}

/*
================
Wavstream_Close
================
*/
void Wavstream_Close( int i )
{
	Q_memset(&wavstreams[i], 0, sizeof(wavstreams[i]));
}

/*
================
Wavstream_GetNextChunk
================
*/
int Wavstream_GetNextChunk( channel_t* ch, sfx_t* s )
{
	sfxcache_t* sc;
	int cbread;
	int sectors;
	int request;
	int i = ch - channels;

	sc = (sfxcache_t*)s->cache.data;

	if (ch->stream_reading == 1)
	{
		CD_CancelAudioStream(ch->stream_request, FALSE);
		ch->stream_reading = 0;
	}

	wavstreams[i].lastposloaded = wavstreams[i].info.dataofs + wavstreams[i].csamplesplayed;

	sectors = wavstreams[i].sectors - wavstreams[i].sectorsread;
	if (sectors > WAVSTREAM_SECTORS)
		sectors = WAVSTREAM_SECTORS;

	cbread = wavstreams[i].length - wavstreams[i].bytesread;
	if (cbread > sectors * CD_SECTOR_SIZE)
		cbread = sectors * CD_SECTOR_SIZE;

	request = CD_ReadAudioStream(wavstreams[i].sector + wavstreams[i].sectorsread, sectors, sc->data, wavstreams[i].buffer);
	if (request < 0)
		return FALSE;

	ch->stream_request = request;
	ch->stream_reading = 1;

	wavstreams[i].sectorsread += sectors;
	wavstreams[i].bytesread += cbread;

	wavstreams[i].csamplesinmem = cbread;
	if (wavstreams[i].csamplesinmem > wavstreams[i].info.samples - wavstreams[i].csamplesplayed)
		wavstreams[i].csamplesinmem = wavstreams[i].info.samples - wavstreams[i].csamplesplayed;

	sc->length = wavstreams[i].csamplesinmem;

	return TRUE;
}

//===============================================================================
// Client entity mouth movement code.  Set entity mouthopen variable, based
// on the sound envelope of the voice channel playing.
// KellyB 10/22/97
//===============================================================================


/*
================
SND_EntityForSound
================
*/
cl_entity_t* SND_EntityForSound( int entnum, int localClient )
{
	if (entnum <= 0 || entnum >= sv.num_edicts || !cl_entities[localClient])
		return NULL;

	if (cl[localClient].num_entities && entnum >= cl[localClient].num_entities)
		return NULL;

	return (cl_entity_t*)cl_entities[localClient] + entnum;
}

/*
================
SND_InitMouth

called when voice channel is first opened on this entity
================
*/
void SND_InitMouth( int entnum, int entchannel, int localClient )
{
	if (entchannel == CHAN_VOICE || entchannel == CHAN_STREAM)
	{
		// init mouth movement vars
		cl_entity_t* pent = SND_EntityForSound(entnum, localClient);

		if (!pent)
			return;

		pent->mouthopen = 0;
		pent->mouthavg = 0;
		pent->mouthcount = 0;
	}
}

/*
================
SND_CloseMouth

called when channel stops
================
*/
void SND_CloseMouth( channel_t* ch, int localClient )
{
	if (ch->entchannel == CHAN_VOICE || ch->entchannel == CHAN_STREAM)
	{
		// shut mouth
		cl_entity_t* pent = SND_EntityForSound(ch->entnum, localClient);

		if (pent)
			pent->mouthopen = 0;
	}
}

#define CAVGSAMPLES 10

/*
================
SND_MoveMouth
================
*/
void SND_MoveMouth( channel_t* ch, sfxcache_t* sc, int count, int localClient )
{
	int		data;
	signed char* pdata = NULL;
	int		i;
	int		savg;
	int		scount;
	cl_entity_t* pent;

	pent = SND_EntityForSound(ch->entnum, localClient);
	if (!pent)
		return;

	i = 0;
	scount = pent->mouthcount;
	savg = 0;

	pdata = (signed char*)&sc->data[ch->pos];

	while (i < count && scount < CAVGSAMPLES)
	{
		data = pdata[i];
		savg += abs(data);

		i += 80 + ((byte)data & 0x1F);
		scount++;
	}

	pent->mouthavg += savg;
	pent->mouthcount = (byte)scount;

	if (pent->mouthcount >= CAVGSAMPLES)
	{
		pent->mouthopen = pent->mouthavg / CAVGSAMPLES;
		pent->mouthavg = 0;
		pent->mouthcount = 0;
	}

	if (host_numclients < 2)
		return;

	pent = SND_EntityForSound(ch->entnum, 1);
	if (!pent)
		return;

	pent->mouthavg += savg;
	pent->mouthcount = (byte)scount;

	if (pent->mouthcount >= CAVGSAMPLES)
	{
		pent->mouthopen = pent->mouthavg / CAVGSAMPLES;
		pent->mouthavg = 0;
		pent->mouthcount = 0;
	}
}

//===============================================================================
// VOX. Algorithms to load and play spoken text sentences from a file:
//
// In ambient sounds or entity sounds, precache the
// name of the sentence instead of the wave name, ie: !C1A2S4
//
// During sound system init, the 'sentences.txt' is read.
// This file has the format:
//
//		HG_ALERT0 hgrunt/(t30) squad!, we!(e80) got!(e80) freeman!(t20 p105), clik(p110)
//      HG_ALERT1 hgrunt/clik(p110) target! clik
//		...
//
//		There must be at least one space between the sentence name and the sentence.
//		Sentences may be separated by one or more lines
//		There may be tabs or spaces preceding the sentence name
//		The sentence must end in a /n or /r
//		Lines beginning with // are ignored as comments
//
//		Period or comma will insert a pause in the wave unless
//		the period or comma is the last character in the string.
//
//		If first 2 chars of a word are upper case, word volume increased by 25%
//
//		If last char of a word is a number from 0 to 9
//		then word will be pitch-shifted up by 0 to 9, where 0 is a small shift
//		and 9 is a very high pitch shift.
//
// We alloc heap space to contain this data, and track total
// sentences read.  A pointer to each sentence is maintained in rgpszrawsentence.
//
// When sound is played back in S_StartDynamicSound or s_startstaticsound, we detect the !name
// format and lookup the actual sentence in the sentences array
//
// To play, we parse each word in the sentence, chain the words, and play the sentence
// each word's data is loaded directy from disk and freed right after playback.
//===============================================================================

#define CVOXPATHMAX		32

// Module Locals
static char*	rgpparseword[CVOXWORDMAX];	// array of pointers to parsed words
static char		voxperiod[] = "_period";				// vocal pause
static char		voxcomma[] = "_comma";				// vocal pause

voxword_t rgrgvoxword[CBSENTENCENAME_MAX][CVOXWORDMAX];

/*
===============
S_InitSentences
===============
*/
void S_InitSentences( void )
{
	SENTENCEG_Reset();

	Q_memset(rgrgvoxword, 0, sizeof(rgrgvoxword));

	VOX_ReadSentenceFile();
}

// parse a null terminated string of text into component words, with
// pointers to each word stored in rgpparseword
// note: this code actually alters the passed in string!

/*
===============
VOX_ParseString
===============
*/
void VOX_ParseString( char* psz )
{
	int i;
	int fdone = 0;
	char* pszscan = psz;
	char c;

	Q_memset(rgpparseword, 0, sizeof(char*) * CVOXWORDMAX);

	if (!psz)
		return;

	i = 0;
	rgpparseword[i++] = psz;

	while (!fdone && i < CVOXWORDMAX)
	{
		// scan up to next word
		c = *pszscan;
		while (c && !(c == ' ' || c == '.' || c == ',' || c == '('))
			c = *(++pszscan);

		// if '(' then scan for matching ')'
		if (c == '(')
		{
			c = *(++pszscan);
			while (c)
			{
				if (c == ')')
				{
					c = *(++pszscan);
					break;
				}
				c = *(++pszscan);
			}
			if (!c)
				fdone = 1;
		}

		if (fdone || !c)
			fdone = 1;
		else
		{
			// if . or , insert pause into rgpparseword,
			// unless this is the last character
			if ((c == '.' || c == ',') && *(pszscan + 1) != '\n' && *(pszscan + 1) != '\r'
				&& *(pszscan + 1) != 0)
			{
				if (c == '.')
					rgpparseword[i++] = voxperiod;
				else
					rgpparseword[i++] = voxcomma;

				if (i >= CVOXWORDMAX)
					break;
			}

			// null terminate substring
			*pszscan++ = 0;

			// skip whitespace
			c = *pszscan;
			while (c && (c == ' ' || c == '.' || c == ','))
				c = *(++pszscan);

			if (!c)
				fdone = 1;
			else
				rgpparseword[i++] = pszscan;
		}
	}
}

// backwards scan psz for last '/'
// return substring in szpath null terminated
// if '/' not found, return 'vox/'

/*
================
VOX_GetDirectory
================
*/
char* VOX_GetDirectory( char* szpath, char* psz )
{
	char c;
	int cb = 0;
	char* pszscan = psz + Q_strlen(psz) - 1;

	// scan backwards until first '/' or start of string
	c = *pszscan;
	while (pszscan > psz && c != '/')
	{
		c = *(--pszscan);
		cb++;
	}

	if (c != '/')
	{
		// didn't find '/', return default directory
		Q_strcpy(szpath, "vox/");
		return psz;
	}

	cb = Q_strlen(psz) - cb;
	if (cb >= CVOXPATHMAX)
		return NULL;

	Q_memcpy(szpath, psz, cb);
	szpath[cb] = 0;
	return pszscan + 1;
}

// set channel volume based on volume of current word

/*
==============
VOX_SetChanVol
==============
*/
void VOX_SetChanVol( channel_t* ch )
{
	float scale;
	int vol;

	if (ch->isentence < 0)
		return;

	vol = rgrgvoxword[ch->isentence][ch->iword].volume;
	if (vol == 100)
		return;

	scale = vol * 0.01f;

	// Remains the same
	if (scale == 1.0f)
		return;

	ch->rightvol = (int)(ch->rightvol * scale);
	ch->leftvol = (int)(ch->leftvol * scale);
}

//===============================================================================
//  Get any pitch, volume, start, end params into voxword
//  and null out trailing format characters
//  Format:
//		someword(v100 p110 s10 e20)
//
//		v is volume, 0% to n%
//		p is pitch shift up 0% to n%
//		s is start wave offset %
//		e is end wave offset %
//		t is timecompression %
//
//	pass fFirst == 1 if this is the first string in sentence
//  returns 1 if valid string, 0 if parameter block only.
//
//  If a ( xxx ) parameter block does not directly follow a word,
//  then that 'default' parameter block will be used as the default value
//  for all following words.  Default parameter values are reset
//  by another 'default' parameter block.  Default parameter values
//  for a single word are overridden for that word if it has a parameter block.
//
//===============================================================================

/*
===================
VOX_ParseWordParams
===================
*/
int VOX_ParseWordParams( char* psz, voxword_t* pvoxword, int fFirst )
{
	char* pszsave = psz;
	char c;
	char ct;
	char sznum[8];
	int i;
	static voxword_t voxwordDefault;

	// init to defaults if this is the first word in string.
	if (fFirst)
	{
		voxwordDefault.pitch = -1;
		voxwordDefault.volume = 100;
		voxwordDefault.start = 0;
		voxwordDefault.end = 100;
		voxwordDefault.fKeepCached = 0;
		voxwordDefault.timecompress = 0;
	}

	*pvoxword = voxwordDefault;

	if (!psz[0])
		return 0;

	// look at next to last char to see if we have a
	// valid format:

	c = *(psz + Q_strlen(psz) - 1);

	if (c != ')')
		return 1;		// no formatting, return

	// scan forward to first '('

	c = *psz;
	while (!(c == '(' || c == ')'))
		c = *(++psz);

	if (c == ')')
		return 0;		// bogus formatting

	// null terminate

	*psz = 0;
	ct = *(++psz);

	while (1)
	{
		// scan until we hit a character in the commandSet

		while (ct && !(ct == 'v' || ct == 'p' || ct == 's' || ct == 'e' || ct == 't' || ct == ')'))
			ct = *(++psz);

		if (!ct || ct == ')')
			break;

		Q_memset(sznum, 0, sizeof(sznum));
		i = 0;

		c = *(++psz);

		if (!isdigit((byte)c))
			break;

		// read number
		while (isdigit((byte)c) && i < (int)sizeof(sznum) - 1)
		{
			sznum[i++] = c;
			c = *(++psz);
		}

		// get value of number
		i = Q_atoi(sznum);

		switch (ct)
		{
			case 'v': pvoxword->volume = i; break;
			case 'p': pvoxword->pitch = i; break;
			case 's': pvoxword->start = i; break;
			case 'e': pvoxword->end = i; break;
			case 't': pvoxword->timecompress = i; break;
		}

		ct = c;
	}

	// if the string has zero length, this was an isolated
	// parameter block.  Set default voxword to these
	// values

	if (Q_strlen(pszsave) == 0)
	{
		voxwordDefault = *pvoxword;
		return 0;
	}
	else
		return 1;
}

/*
======================
VOX_IFindEmptySentence
======================
*/
int VOX_IFindEmptySentence( void )
{
	int k;

	for (k = 0; k < CBSENTENCENAME_MAX; k++)
	{
		if (!rgrgvoxword[k][0].sfx)
			return k;
	}

	Con_DPrintf("Sentence or Pitch shift ignored. > 16 playing!\n");
	return -1;
}

/*
========================
VOX_MakeSingleWordSentence
========================
*/
void VOX_MakeSingleWordSentence( channel_t* ch, int pitch )
{
	// Create a sentence with a single word

	voxword_t voxword;
	int k;

	// Find empty sentence
	k = VOX_IFindEmptySentence();

	if (k < 0)
	{
		ch->pitch = PITCH_NORM;
		ch->isentence = -1;
		return;
	}

	voxword.volume = 100;
	voxword.pitch = PITCH_NORM;
	voxword.start = 0;
	voxword.end = 100;
	voxword.sfx = ch->sfx;
	voxword.samplefrac = 0;
	voxword.timecompress = 0;
	voxword.fKeepCached = 1;

	rgrgvoxword[k][0] = voxword;
	rgrgvoxword[k][1].sfx = NULL;

	ch->pitch = pitch;
	ch->isentence = k;
	ch->iword = 0;
}

/*
================
VOX_BeginAsyncWord
================
*/
int VOX_BeginAsyncWord( channel_t* ch )
{
	char	pathbuffer[MAX_QPATH + 8];
	int		length, sector, sectors;
	int		request;
	byte*	data;

	Q_strcpy(pathbuffer, "sound/");
	Q_strcat(pathbuffer, ch->sfx->name);

	if (!COM_FindPackedFile(pathbuffer, &length, &sector, &sectors))
		return FALSE;

	if (sectors <= 0 || sectors > INT_MAX / CD_SECTOR_SIZE)
		return FALSE;

	data = (byte*)memalign(64, sectors * CD_SECTOR_SIZE);
	if (!data)
		return FALSE;

	request = CD_ReadAudioStream(sector, sectors, data, data);
	if (request < 0)
	{
		Jade_AlignedFree(data);
		return FALSE;
	}

	ch->stream_reading = 1;
	ch->stream_request = request;
	ch->stream_length = length;
	ch->stream_data = data;
	return TRUE;
}

// link all sounds in sentence, start playing first word.

/*
=============
VOX_LoadSound
=============
*/
sfxcache_t* VOX_LoadSound( channel_t* pchan, char* pszin, int localClient )
{
	char buffer[512];
	int i, j, k, cword;
	char	pathbuffer[MAX_QPATH];
	char	szpath[CVOXPATHMAX];
	sfxcache_t* sc;
	voxword_t rgvoxword[CVOXWORDMAX];
	char* psz;

	if (!pszin)
		return NULL;

	Q_memset(rgvoxword, 0, sizeof(voxword_t) * CVOXWORDMAX);
	Q_memset(buffer, 0, sizeof(buffer));

	// lookup actual string in rgpszrawsentence,
	// set pointer to string data

	psz = VOX_LookupString(pszin, NULL);

	if (!psz)
	{
		Con_DPrintf("VOX_LoadSound: no sentence named %s\n", pszin);
		return NULL;
	}

	// get directory from string, advance psz
	psz = VOX_GetDirectory(szpath, psz);
	if (!psz)
		return NULL;

	if (Q_strlen(psz) > sizeof(buffer) - 1)
	{
		Con_DPrintf("VOX_LoadSound: sentence is too long %s\n", psz);
		return NULL;
	}

	// copy into buffer
	Q_strcpy(buffer, psz);
	psz = buffer;

	// parse sentence (also inserts null terminators between words)

	VOX_ParseString(psz);

	// for each word in the sentence, construct the filename,
	// lookup the sfx and save each pointer in a temp array

	i = 0;
	cword = 0;
	while (i < CVOXWORDMAX && rgpparseword[i] && cword < CVOXWORDMAX - 1)
	{
		// Get any pitch, volume, start, end params into voxword

		if (VOX_ParseWordParams(rgpparseword[i], &rgvoxword[cword], i == 0))
		{
			// this is a valid word (as opposed to a parameter block)
			if (Q_strlen(szpath) + Q_strlen(rgpparseword[i]) + sizeof(".wav") > sizeof(pathbuffer))
				break;

			Q_strcpy(pathbuffer, szpath);
			Q_strcat(pathbuffer, rgpparseword[i]);
			Q_strcat(pathbuffer, ".wav");

			// find name, if already in cache, mark voxword
			// so we don't discard when word is done playing
			rgvoxword[cword].sfx = S_FindName(pathbuffer,
					&(rgvoxword[cword].fKeepCached));
			if (!rgvoxword[cword].sfx)
				break;
			cword++;
		}
		i++;
	}

	if (!rgvoxword[0].sfx)
		return NULL;

	k = VOX_IFindEmptySentence();
	if (k < 0)
		return NULL;

	// copy each pointer in the sfx temp array into the
	// sentence array, and set the channel to point to the
	// sentence array
	j = 0;
	while (rgvoxword[j].sfx != NULL)
	{
		rgrgvoxword[k][j] = rgvoxword[j];
		j++;
	}

	rgrgvoxword[k][j].sfx = NULL;

	pchan->isentence = k;
	pchan->iword = 0;
	pchan->sfx = rgrgvoxword[k][0].sfx;

	if (pchan->sfx->source == SFX_LEVEL)
	{
		if (VOX_BeginAsyncWord(pchan))
			return NULL;

		S_FreeChannel(pchan, localClient);
		return NULL;
	}

	sc = S_LoadSound(rgvoxword[0].sfx, NULL);

	if (!sc)
	{
		S_FreeChannel(pchan, localClient);
		return NULL;
	}

	return sc;
}

/*
========================
VOX_FPaintPitchChannelFrom8Offs
========================
*/
int	VOX_FPaintPitchChannelFrom8Offs( channel_t* ch, sfxcache_t* sc, int count, int pitch, int timecompress, int offset )
{
	int		data;
	int* lscale, * rscale;
	unsigned char* sfx;
	int		i;
	int		posold;
	int		samplefrac, fracstep, srcsample;
	float	stepscale;
	int		cb;
	portable_samplepair_t* pbuffer;
	int chunksize;
	int skipbytes;
	int lowsample;
	int playcount;
	int cdata = 0;
	int j;

	pbuffer = &paintbuffer[offset];

	if (ch->isentence < 0)
		return 0;

	if (ch->leftvol > 255)
		ch->leftvol = 255;
	if (ch->rightvol > 255)
		ch->rightvol = 255;

	lscale = snd_scaletable[ch->leftvol >> 3];
	rscale = snd_scaletable[ch->rightvol >> 3];
	sfx = sc->data;

	samplefrac = rgrgvoxword[ch->isentence][ch->iword].samplefrac;
	cb = rgrgvoxword[ch->isentence][ch->iword].cbtrim;

	// Calculate the step scale and fraction step for pitch adjustment
	stepscale = pitch * 0.01f;
	fracstep = (stepscale * 256.0f);

	j = samplefrac >> 8;
	samplefrac += fracstep;

	if (timecompress == 0) // Process samples without time compression
	{
		i = 0;
		while (i < count && j < cb)
		{
			data = sfx[j];
			pbuffer[i].left += lscale[data];
			pbuffer[i].right += rscale[data];
			j = samplefrac >> 8;
			samplefrac += fracstep;
			i++;
		}
	}
	else // Time-compressed samples
	{
		chunksize = cb >> 3;
		skipbytes = chunksize * timecompress / 100;

		i = 0;
		while (i < count)
		{
			if (j >= cb)
				break;

			lowsample = (j % chunksize);
			if (j >= skipbytes && lowsample < skipbytes)
			{
				srcsample = 0;
				while (i < count && j < cb)
				{
					if (srcsample >= 255)
						break;

					data = sfx[j];
					if (data <= 2)
						break;

					pbuffer[i].left += lscale[data];
					pbuffer[i].right += rscale[data];
					j = samplefrac >> 8;
					samplefrac += fracstep;
					srcsample++;
					i++;
				}

				if (i > PAINTBUFFER_SIZE)
					Con_DPrintf("timecompress scan forward: overwrote paintbuffer!");

				if (j >= cb || i >= count)
					break;

				while (1)
				{
					lowsample = (j % chunksize);
					if (lowsample < skipbytes)
					{
						j += (skipbytes - lowsample);
						samplefrac += (skipbytes - lowsample) << 8;
					}

					srcsample = 0;
					while (j < cb)
					{
						if (srcsample >= 255)
							break;

						data = sfx[j];
						if (data <= 2)
							break;

						j = samplefrac >> 8;
						samplefrac += fracstep;
						srcsample++;
					}

					if (j >= cb)
						break;

					lowsample = (j % chunksize);
					if (lowsample >= skipbytes)
					{
						// The remaining chunk data for playback
						cdata = chunksize - lowsample;
						break;
					}
				}
			}
			else
			{
				cdata = chunksize - lowsample;
			}

			playcount = (cdata << 8) / fracstep;
			if (playcount + i > count)
				playcount = count - i;

			if (playcount == 0)
				playcount = 1;

			srcsample = 0;
			while (i < count)
			{
				if (srcsample >= playcount)
					break;

				if (j >= cb)
					break;

				data = sfx[j];
				pbuffer[i].left += lscale[data];
				pbuffer[i].right += rscale[data];
				j = samplefrac >> 8;
				samplefrac += fracstep;
				srcsample++;
				i++;
			}

			if (i >= count)
				break;
		}
	}

	rgrgvoxword[ch->isentence][ch->iword].samplefrac = samplefrac;

	posold = ch->pos - (samplefrac >> 8);
	ch->pos = samplefrac >> 8;
	ch->end += i + posold;

	return j >= cb;
}

char szsentences[] = "sound/sentences.txt"; // sentence file

char* rgpszrawsentence[CVOXFILESENTENCEMAX];
int cszrawsentences;

static char* pszSentenceBuffer;

// Load sentence file into memory, insert null terminators to
// delimit sentence name/sentence pairs.  Keep pointer to each
// sentence name so we can search later.

/*
====================
VOX_ReadSentenceFile
====================
*/
void VOX_ReadSentenceFile( void )
{
	char* pBuf;
	char* pch;
	char* pchlast;
	int nSentenceCount;
	int nFileLength;

	Q_memset(rgpszrawsentence, 0, sizeof(rgpszrawsentence));

	if (pszSentenceBuffer)
	{
		COM_FreeFile(pszSentenceBuffer);
		pszSentenceBuffer = NULL;
	}

	// load file
	pBuf = (char*)COM_LoadFileForMe(szsentences, NULL);
	if (!pBuf)
	{
		Con_DPrintf("Couldn't load %s\n", szsentences);
		return;
	}

	pszSentenceBuffer = pBuf;

	pch = pBuf;
	nFileLength = com_filesize;
	pchlast = pch + nFileLength;

	nSentenceCount = 0;

	while (pch < pchlast && nSentenceCount < CVOXFILESENTENCEMAX)
	{
		char c;

		// skip newline, cr, tab, space

		c = *pch;
		while (pch < pchlast && (c == '\n' || c == '\r' || c == '\t' || c == ' '))
			c = *(++pch);

		if (pch >= pchlast)
			break;

		// skip entire line if first char is /
		if (*pch != '/')
		{
			rgpszrawsentence[nSentenceCount] = pch;
			nSentenceCount++;

			// scan forward to first space, insert null terminator
			// after sentence name

			c = *pch;
			while (pch < pchlast && c != ' ')
				c = *(++pch);

			if (pch < pchlast)
				*pch++ = 0;
		}
		// scan forward to end of sentence or eof
		while (pch < pchlast && pch[0] != '\n' && pch[0] != '\r')
			pch++;

		// insert null terminator
		if (pch < pchlast)
			*pch++ = 0;
	}
	cszrawsentences = nSentenceCount;
}

// scan rgpszrawsentence, looking for pszin sentence name
// return pointer to sentence data if found, null if not
// CONSIDER: if we have a large number of sentences, should
// CONSIDER: sort strings in rgpszrawsentence and do binary search.

/*
================
VOX_LookupString
================
*/
char* VOX_LookupString( char* pszin, int* psentencenum )
{
	int i;
	char* cptr;

	for (i = 0; i < cszrawsentences; i++)
	{
		if (!Q_strcasecmp(pszin, rgpszrawsentence[i]))
		{
			if (psentencenum)
				*psentencenum = i;

			cptr = rgpszrawsentence[i] + Q_strlen(rgpszrawsentence[i]) + 1;
			return cptr; // return sentence value
		}
	}

	return NULL;
}

// trim the start and end times of a voice channel's audio data
// based on specified start and end points

/*
=====================
VOX_TrimStartEndTimes
=====================
*/
void VOX_TrimStartEndTimes( channel_t* ch, sfxcache_t* sc )
{
	float sstart;
	float send;
	int	length;
	int	i;
	int	srcsample;
	int	skiplen;
	voxword_t* pvoxword;
	signed char* pdata;

	if (ch->isentence < 0)
		return;

	length = sc->length;
	pvoxword = &rgrgvoxword[ch->isentence][ch->iword];
	pvoxword->cbtrim = sc->length;
	sstart = pvoxword->start;
	send = pvoxword->end;

	// Negative length
	if (sstart >= send)
		return;

	if (sstart > 0.0f && sstart < 100.0f)
	{
		skiplen = (int)(length * 0.01f * sstart);
		ch->pos += skiplen;

		srcsample = 0;
		i = ch->pos;
		while (i < length && srcsample < 255)
		{
			pdata = (signed char*)&sc->data[i];
			if (pdata[0] >= -2 && pdata[0] <= 2)
			{
				ch->pos = i;
				ch->end -= skiplen + srcsample;
				break;
			}

			i++;
			srcsample++;
		}

		if (pvoxword->pitch != PITCH_NORM)
		{
			pvoxword->samplefrac += ch->pos << 8;
		}
	}

	if (send > 0.0f && send < 100.0f)
	{
		skiplen = (int)(length * 0.01f * (100.0f - send));
		ch->end -= skiplen;

		i = length - skiplen;
		srcsample = 0;
		while (i > ch->pos && srcsample < 255)
		{
			pdata = (signed char*)&sc->data[i];
			if (pdata[0] >= -2 && pdata[0] <= 2)
			{
				ch->end -= srcsample;
				pvoxword->cbtrim = length - srcsample - skiplen;
				return;
			}

			i--;
			srcsample++;
		}
	}
}

#include "sound.h"
#include "common.h"
#include "console.h"
#include "sys.h"
#include "../Gbx/CDSound.h"
#include "../Gbx/FrontendSound.h"
#include <iopheap.h>
#include <malloc.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef float vec3_t[3];
#include "const.h"
#include "../Gbx/Jade/Memory.h"

// 64K is > 1 second at 16-bit, 22050 Hz
#define	WAV_BUFFERS				64
#define	WAV_MASK				(WAV_BUFFERS - 1)
#define	WAV_BUFFER_SIZE			0x0400
#define WAV_BLOCK_SAMPLES		(WAV_BUFFER_SIZE / 2)
#define WAV_MIX_AHEAD			16

#define DMA_IOP_BLOCKS			67
#define DMA_BATCHES				2
#define DMA_BATCH_BLOCKS		8
#define DMA_BATCH_HEADER		16
#define DMA_CHANNEL_BLOCK		512
#define DMA_CHANNEL_SAMPLES		(DMA_CHANNEL_BLOCK / 2)
#define DMA_MAX_VOLUME			0x3fff

#define SNDBLOCK_DONE			1

typedef struct
{
	unsigned char*	data;
	int				flags;
} soundblock_t;

typedef struct soundring_s
{
	unsigned int	playpos;
	int				relation;
	int				wrapped;
	unsigned int	begin;
	unsigned int	end;
	int				reserved;
	uint64_t		time;
	int				statistics[2];
	unsigned char	index;
	unsigned char	busy;
	unsigned char	status;
	struct soundring_s*	next;
	soundblock_t*	block;
	int				count;
} soundring_t;

typedef struct
{
	unsigned char*	data;
	unsigned char*	payload[DMA_BATCH_BLOCKS];
	unsigned char*	left[DMA_BATCH_BLOCKS][2];
	unsigned char*	right[DMA_BATCH_BLOCKS][2];
	unsigned char*	leftnext;
	unsigned char*	rightnext;
	int				samples;
	int				plane;
	int				halves;
	int				packets;
	unsigned char*	header[DMA_BATCH_BLOCKS];
} soundbatch_t;

static qboolean wav_init;
static qboolean snd_firsttime = TRUE, snd_isdirect, snd_iswave;

static int snd_buffer_count;

static int sample16;
static int snd_sent, snd_completed;


/*
*	Global variables. Must be visible to window-procedure function
*	so it can unlock and free the data block after it has been played.
*/

unsigned char* lpData;

soundblock_t* lpWaveHdr;

int		gSndBufSize;

soundring_t* dma_iop_blocks;
soundring_t* dma_iop_read;
soundring_t* dma_iop_write;
unsigned char* dma_iop_data;
soundbatch_t dma_batches[DMA_BATCHES];
soundbatch_t* dma_batch;
int		dma_batch_index;
int		dma_input_started;
unsigned short dma_left_samples;
unsigned short dma_right_samples;

qboolean SNDDMA_InitWav( void );

/*
==================
S_BlockSound
==================
*/
void S_BlockSound( void )
{
	if (snd_iswave)
	{
		snd_blocked++;
	}
}

/*
==================
S_UnblockSound
==================
*/
void S_UnblockSound( void )
{
	if (snd_iswave)
	{
		snd_blocked--;
	}
}

/*
==================
FreeSound
==================
*/
void FreeSound( void )
{
	if (wav_init)
	{
		free(lpWaveHdr);
		Jade_AlignedFree(lpData);
	}

	lpData = NULL;
	lpWaveHdr = NULL;
	wav_init = FALSE;
}

/*
==================
Snd_ReleaseBuffer
==================
*/
void Snd_ReleaseBuffer( void )
{
	if (snd_isdirect)
	{
		snd_buffer_count--;

		if (!snd_buffer_count)
		{
			S_ClearBuffer();
			S_Shutdown();
		}
	}
}

/*
==================
Snd_AcquireBuffer
==================
*/
void Snd_AcquireBuffer( void )
{
	if (snd_isdirect)
	{
		snd_buffer_count++;

		if (snd_buffer_count == 1)
			S_Startup();
	}
}

/*
==================
SNDDMA_InitRing
==================
*/
int SNDDMA_InitRing( void )
{
	unsigned int size = DMA_IOP_BLOCKS * CD_SECTOR_SIZE;
	unsigned int batchSize = DMA_BATCH_BLOCKS * (CD_SECTOR_SIZE + DMA_BATCH_HEADER);
	soundring_t* block;
	soundbatch_t* batch;
	int i, j;

	if (!FrontendSound_SetInputVolume(0))
		return 0;

	dma_iop_data = SifAllocIopHeap(size);
	if (!dma_iop_data)
		return 0;

	dma_iop_blocks = (soundring_t*)malloc(DMA_IOP_BLOCKS * sizeof(*dma_iop_blocks));
	if (!dma_iop_blocks)
	{
		SifFreeIopHeap(dma_iop_data);
		dma_iop_data = NULL;
		return 0;
	}

	for (i = 0; i < DMA_IOP_BLOCKS; i++)
	{
		block = &dma_iop_blocks[i];
		block->index = i;
		block->busy = 0;
		block->block = NULL;
		block->begin = (uintptr_t)dma_iop_data + i * CD_SECTOR_SIZE;
		block->end = block->begin + CD_SECTOR_SIZE;
		block->playpos = 0;
		block->next = &dma_iop_blocks[(i + 1) % DMA_IOP_BLOCKS];
	}

	dma_iop_read = dma_iop_blocks;
	dma_iop_write = dma_iop_blocks;

	for (i = 0; i < DMA_BATCHES; i++)
	{
		batch = &dma_batches[i];
		batch->data = (unsigned char*)memalign(64, batchSize);
		if (!batch->data)
			break;

		memset(batch->data, 0, batchSize);

		for (j = 0; j < DMA_BATCH_BLOCKS; j++)
		{
			batch->header[j] = batch->data + j * (CD_SECTOR_SIZE + DMA_BATCH_HEADER);
			batch->payload[j] = batch->header[j] + DMA_BATCH_HEADER;
			batch->left[j][0] = batch->payload[j];
			batch->left[j][1] = batch->payload[j] + 2 * DMA_CHANNEL_BLOCK;
			batch->right[j][0] = batch->payload[j] + DMA_CHANNEL_BLOCK;
			batch->right[j][1] = batch->payload[j] + 3 * DMA_CHANNEL_BLOCK;
		}

		batch->leftnext = batch->left[0][0];
		batch->rightnext = batch->right[0][0];
		batch->samples = 0;
		batch->plane = 0;
		batch->halves = 0;
		batch->packets = 0;
	}

	if (i < DMA_BATCHES || !CD_RegisterAudioRing(dma_iop_data, size))
	{
		while (i > 0)
			Jade_AlignedFree(dma_batches[--i].data);

		free(dma_iop_blocks);
		SifFreeIopHeap(dma_iop_data);
		dma_iop_read = dma_iop_write = dma_iop_blocks = NULL;
		dma_iop_data = NULL;
		return 0;
	}

	dma_batch_index = 0;
	dma_batch = dma_batches;
	return 1;
}

/*
==================
SNDDMA_Init

Try to find a sound device to mix for.
Returns false if nothing is found.
==================
*/
int SNDDMA_Init( void )
{
	wav_init = FALSE;

	if (snd_firsttime || snd_iswave)
	{
		if (shm == &sn && dma_iop_data)
			snd_iswave = wav_init = TRUE;
		else
			snd_iswave = SNDDMA_InitWav();

		if (snd_iswave)
		{
			if (snd_firsttime)
				Con_DPrintf("Wave sound initialized\n");
		}
		else
		{
			Con_DPrintf("Wave sound failed to init\n");
		}
	}

	snd_firsttime = FALSE;
	snd_buffer_count = 1;

	if (!wav_init)
	{
		return FALSE;
	}

	return TRUE;
}

/*
==============
SNDDMA_GetDMAPos

return the current sample position (in mono samples read)
inside the recirculating dma buffer, so the mixing code will know
how many sample are required to fill it up.
===============
*/
int SNDDMA_GetDMAPos( void )
{
	int		s = 0;

	if (!shm)
		return s;

	if (wav_init)
	{
		s = snd_sent * WAV_BUFFER_SIZE;
	}

	s >>= sample16;

	s &= (shm->samples - 1);

	return s;
}

/*
==============
SNDDMA_ClearBuffer
===============
*/
void SNDDMA_ClearBuffer( void )
{
	if (COM_CheckParm("-nosound"))
		return;
}

/*
==============
SNDDMA_RingPosition
==============
*/
int SNDDMA_RingPosition( soundring_t* block, unsigned int pos )
{
	if (pos <= block->begin)
		return 0;

	return pos < block->end ? 2 : 1;
}

/*
==============
SNDDMA_BlockPlayed
==============
*/
int SNDDMA_BlockPlayed( soundring_t* block, unsigned int pos )
{
	int relation = SNDDMA_RingPosition(block, pos);

	if (block->relation == 1)
		return relation == 1 && block->wrapped == 1;
	if (block->relation == 0)
		return relation == 1 || (relation == 0 && block->wrapped == 1);

	return 0;
}

/*
==============
SNDDMA_UpdateRing
==============
*/
void SNDDMA_UpdateRing( unsigned int pos )
{
	soundring_t* block;
	int i;

	for (i = 0, block = dma_iop_read; i < DMA_IOP_BLOCKS && block->busy == 1; i++, block = block->next)
	{
		if (pos < block->playpos)
			block->wrapped = 1;
	}

	//
	// find which sound blocks have completed
	//
	for (block = dma_iop_read; block->busy == 1; block = block->next)
	{
		if (!SNDDMA_BlockPlayed(block, pos) && (block->next->busy != 1 || !SNDDMA_BlockPlayed(block->next, pos)))
			break;

		block->block->flags |= SNDBLOCK_DONE;
		block->block = NULL;
		block->busy = 0;
		Sys_Milliseconds();
	}

	dma_iop_read = block;
}

/*
==============
SNDDMA_SubmitBatch
==============
*/
int SNDDMA_SubmitBatch( void )
{
	soundbatch_t* batch = dma_batch;
	soundbatch_t* next;
	unsigned int* header;
	int index, previous;

	if (batch->packets <= 0)
		return 1;

	header = (unsigned int*)batch->header[batch->packets - 1];
	header[3] = 1;

	if (!CD_SubmitAudioRing(batch->data, batch->packets * (CD_SECTOR_SIZE + DMA_BATCH_HEADER)))
		return 0;

	dma_batch_index = (dma_batch_index + 1) % DMA_BATCHES;
	next = &dma_batches[dma_batch_index];

	if (batch->halves > 0)
	{
		previous = batch->plane - 1;
		index = next->plane;
		memcpy(next->left[index / 2][index % 2], batch->left[previous / 2][previous % 2], DMA_CHANNEL_BLOCK);
		memcpy(next->right[index / 2][index % 2], batch->right[previous / 2][previous % 2], DMA_CHANNEL_BLOCK);
		next->plane++;
	}

	next->halves = batch->halves;
	index = next->plane;
	next->leftnext = next->left[index / 2][index % 2];
	next->rightnext = next->right[index / 2][index % 2];

	if (batch->samples > 0)
	{
		previous = batch->plane;
		memcpy(next->leftnext, batch->left[previous / 2][previous % 2], batch->samples * sizeof(short));
		memcpy(next->rightnext, batch->right[previous / 2][previous % 2], batch->samples * sizeof(short));
		next->samples = batch->samples;
		next->leftnext += next->samples * sizeof(short);
		next->rightnext += next->samples * sizeof(short);
	}

	batch->leftnext = batch->left[0][0];
	batch->rightnext = batch->right[0][0];
	batch->halves = 0;
	batch->plane = 0;
	batch->samples = 0;
	batch->packets = 0;

	dma_batch = next;
	return 1;
}

/*
==============
SNDDMA_FillPacket
==============
*/
void SNDDMA_FillPacket( soundblock_t* block, int index, unsigned int pos, uint64_t time )
{
	soundbatch_t* batch = dma_batch;
	soundring_t* ring = dma_iop_write;
	unsigned int* header = (unsigned int*)batch->header[batch->packets];

	header[1] = index;
	header[2] = CD_SECTOR_SIZE;

	if (ring->busy)
	{
		// overrun
		header[0] = 0;
		memset(batch->payload[batch->packets], 0, CD_SECTOR_SIZE);
	}
	else
	{
		header[0] = ring->begin;
		header[3] = 0;

		ring->busy = 1;
		ring->block = block;
		ring->time = time;
		ring->playpos = pos;
		ring->relation = SNDDMA_RingPosition(ring, pos);
		if (ring->relation == 2)
			ring->relation = 0;

		ring->wrapped = 0;
		dma_iop_write = ring->next;
	}

	batch->packets++;
}

/*
==============
SNDDMA_ConvertBlock
==============
*/
int SNDDMA_ConvertBlock( const short* samples, short* left, short* right )
{
	int i;
	int count = 0;
	int a, b;
	int nextA, nextB;
	int dleft, dright;
	float step = 0.17687f;
	float fraction = 0;

	for (i = 0; i < WAV_BLOCK_SAMPLES - 2; i += 2)
	{
		a = samples[i];
		b = samples[i + 1];
		nextA = samples[i + 2];
		nextB = samples[i + 3];

		left[count] = a;
		right[count++] = b;

		fraction += step;
		if (fraction < 1)
		{
			left[count] = (a + nextA) / 2;
			right[count++] = (b + nextB) / 2;
		}
		else
		{
			dleft = (nextA - a) / 3;
			dright = (nextB - b) / 3;
			fraction = fraction - 1 + step;

			left[count] = a + dleft;
			right[count++] = b + dright;
			left[count] = a + 2 * dleft;
			right[count++] = b + 2 * dright;
		}
	}

	left[count] = left[count + 1] = samples[i];
	right[count] = right[count + 1] = samples[i + 1];
	return count + 2;
}

/*
==============
SNDDMA_Submit

Send sound to device if buffer isn't really the dma buffer
===============
*/
void SNDDMA_Submit( void )
{
	short left[600], right[600];
	soundblock_t* block;
	soundbatch_t* batch;
	unsigned int pos;
	uint64_t time;
	int blocks, samples;
	int index, plane;
	int i, j;

	if (!wav_init)
		return;

	if (dma_batch->packets == DMA_BATCH_BLOCKS && !SNDDMA_SubmitBatch())
		return;

	if (dma_input_started == 1)
	{
		pos = FrontendSound_InputPosition();
		if (pos)
			SNDDMA_UpdateRing(pos);
		else
			pos = dma_iop_read->playpos;
	}
	else
		pos = dma_iop_blocks->begin;

	//
	// find which sound blocks have completed
	//
	while (snd_completed != snd_sent && (lpWaveHdr[snd_completed & WAV_MASK].flags & SNDBLOCK_DONE))
		snd_completed++;	// this buffer has been played

	//
	// submit two new sound blocks
	//
	blocks = snd_completed - (snd_sent - WAV_MIX_AHEAD);
	for (i = 0; i < blocks; i++)
	{
		index = snd_sent++ & WAV_MASK;
		block = &lpWaveHdr[index];
		block->flags = 0;

		samples = SNDDMA_ConvertBlock((short*)block->data, left, right);
		time = Sys_Milliseconds();

		for (j = 0; j < samples; j++)
		{
			batch = dma_batch;
			*(short*)batch->leftnext = left[j];
			*(short*)batch->rightnext = right[j];
			batch->leftnext += sizeof(short);
			batch->rightnext += sizeof(short);
			dma_left_samples++;
			dma_right_samples++;

			if (++batch->samples != DMA_CHANNEL_SAMPLES)
				continue;

			batch->samples = 0;
			if (++batch->halves == 2)
			{
				batch->halves = 0;
				SNDDMA_FillPacket(block, index, pos, time);
				if (batch->packets == DMA_BATCH_BLOCKS)
				{
					if (!SNDDMA_SubmitBatch())
						return;
					continue;
				}
			}

			plane = ++batch->plane;
			batch->leftnext = batch->left[plane / 2][plane % 2];
			batch->rightnext = batch->right[plane / 2][plane % 2];
		}
	}

	if (SNDDMA_SubmitBatch() && !dma_input_started)
	{
		if (FrontendSound_SetInputVolume(DMA_MAX_VOLUME))
			dma_input_started = FrontendSound_StartInput(dma_iop_data, DMA_IOP_BLOCKS * CD_SECTOR_SIZE);
	}
}

/*
==================
SNDDMA_InitWav
==================
*/
qboolean SNDDMA_InitWav( void )
{
	int				i;

	snd_sent = 0;
	snd_completed = 0;

	/*
	*	Allocate and lock memory for the waveform data. The memory
	*	for waveform data must be globally allocated with
	*	GMEM_MOVEABLE and GMEM_SHARE flags.
	*/
	gSndBufSize = WAV_BUFFERS * WAV_BUFFER_SIZE;
	lpData = (unsigned char*)memalign(64, gSndBufSize);
	lpWaveHdr = (soundblock_t*)malloc(sizeof(soundblock_t) * WAV_BUFFERS);

	if (!lpData || !lpWaveHdr || !SNDDMA_InitRing())
	{
		Jade_AlignedFree(lpData);
		free(lpWaveHdr);
		lpData = NULL;
		lpWaveHdr = NULL;
		return FALSE;
	}

	memset(lpData, 0, gSndBufSize);

	/* After allocation, set up and prepare headers. */
	for (i = 0; i < WAV_BUFFERS; i++)
	{
		lpWaveHdr[i].data = lpData + i * WAV_BUFFER_SIZE;
		lpWaveHdr[i].flags = 0;
	}

	shm = &sn;

	shm->channels = 2;
	shm->samplebits = 16;
	shm->speed = 11025;
	shm->dmaspeed = SOUND_DMA_SPEED;

	shm->soundalive = TRUE;
	shm->splitbuffer = FALSE;
	shm->samples = gSndBufSize / (shm->samplebits / 8);
	shm->samplepos = 0;
	shm->submission_chunk = 1;
	shm->buffer = lpData;
	sample16 = (shm->samplebits / 8) - 1;

	wav_init = TRUE;

	return TRUE;
}

/*
==============
SNDDMA_Shutdown

Reset the sound device for exiting
===============
*/
void SNDDMA_Shutdown( void )
{
	FreeSound();
}

#include <limits.h>
#include <kernel.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "CDRead.h"
#include "CDSound.h"
#include "Kernel.h"
#include "common.h"
#include "Jade/Memory.h"

#define GBXCD_AUDIO_SERVICE	9422
#define GBXCD_AUDIO_DONE	0
#define GBXCD_DISC_FAILURE	100
#define GBXCD_READ_AUDIO	200
#define GBXCD_REGISTER_AUDIO	500
#define GBXCD_SUBMIT_AUDIO	501
#define CD_AUDIO_REQUESTS	8
#define CD_AUDIO_IN_FLIGHT	4
#define CD_AUDIO_FIRST_ID	100

enum
{
	CD_AUDIO_FREE,
	CD_AUDIO_ALLOCATED,
	CD_AUDIO_READING,
	CD_AUDIO_READY,
	CD_AUDIO_CANCELLED
};

struct cdsound_read_t
{
	int id;
	int sema;
	int busy;
	int state;
	void* buffer;
	void* allocation;
	int freeBuffer;
};

cdsound_read_t g_CDAudioReads[CD_AUDIO_REQUESTS];
int g_CDAudioLock;
int g_CDAudioPending;
int g_CDAudioThread = -1;
unsigned char g_CDAudioStack[25600] __attribute__((aligned(64)));
unsigned char g_CDAudioServerBuffer[64] __attribute__((aligned(64)));
SifRpcDataQueue_t g_CDAudioQueue;
SifRpcServerData_t g_CDAudioServer;
int g_CDAudioReply;

/*
======================
CD_CompleteAudioStream
======================
*/
void CD_CompleteAudioStream( int id )
{
	int index = id - CD_AUDIO_FIRST_ID;

	if (index < 0 || index >= CD_AUDIO_REQUESTS)
		return;

	WaitSema(g_CDAudioLock);
	cdsound_read_t* read = &g_CDAudioReads[index];

	if (read->state == CD_AUDIO_READING)
	{
		g_CDAudioPending--;
		read->state = CD_AUDIO_READY;
		SignalSema(read->sema);
	}
	else if (read->state == CD_AUDIO_CANCELLED)
	{
		g_CDAudioPending--;

		if (read->freeBuffer)
			Jade_AlignedFree(read->allocation);

		read->state = CD_AUDIO_FREE;
		read->busy = 0;
		read->buffer = NULL;
	}

	SignalSema(g_CDAudioLock);
}

/*
============
CD_AudioRPC
============
*/
void* CD_AudioRPC( int function, void* buffer, int length )
{
	g_CDAudioReply = 0;

	if (function == GBXCD_AUDIO_DONE && length >= (int)sizeof(int))
		CD_CompleteAudioStream(*(int*)buffer);
	else if (function == GBXCD_DISC_FAILURE)
		CD_HandleDiscFailure();

	return &g_CDAudioReply;
}

/*
==============
CD_AudioServer
==============
*/
void CD_AudioServer( void* )
{
	SifSetRpcQueue(&g_CDAudioQueue, GetThreadId());
	SifRegisterRpc(&g_CDAudioServer, GBXCD_AUDIO_SERVICE, CD_AudioRPC,
		g_CDAudioServerBuffer, NULL, NULL, &g_CDAudioQueue);
	SifRpcLoop(&g_CDAudioQueue);
}

/*
===============
CD_InitSoundRPC
===============
*/
int CD_InitSoundRPC( void )
{
	if (g_CDAudioThread >= 0)
		return 1;

	if (!CD_InitDiscFailure())
		return 0;

	ee_sema_t sema = { 0, 1, 1, 0, 0, 0 };
	g_CDAudioLock = CreateSema(&sema);
	if (g_CDAudioLock < 0)
		return 0;

	sema.init_count = 0;
	int count = 0;

	for (; count < CD_AUDIO_REQUESTS; count++)
	{
		cdsound_read_t* read = &g_CDAudioReads[count];

		read->id = CD_AUDIO_FIRST_ID + count;
		read->sema = CreateSema(&sema);
		if (read->sema < 0)
			break;

		read->state = CD_AUDIO_FREE;
		read->busy = 0;
		read->buffer = NULL;
		read->allocation = NULL;
		read->freeBuffer = 1;
	}

	g_CDAudioPending = 0;

	if (count == CD_AUDIO_REQUESTS)
	{
		ee_thread_t thread;

		memset(&thread, 0, sizeof(thread));
		thread.func = (void*)CD_AudioServer;
		thread.stack = g_CDAudioStack;
		thread.stack_size = sizeof(g_CDAudioStack);
		thread.gp_reg = &_gp;
		thread.initial_priority = 1;

		g_CDAudioThread = CreateThread(&thread);
		if (g_CDAudioThread >= 0)
		{
			if (StartThread(g_CDAudioThread, NULL) >= 0)
				return 1;

			DeleteThread(g_CDAudioThread);
			g_CDAudioThread = -1;
		}
	}

	while (count > 0)
		DeleteSema(g_CDAudioReads[--count].sema);

	DeleteSema(g_CDAudioLock);
	return 0;
}

/*
==================
CD_ReadAudioStream
==================
*/
int CD_ReadAudioStream( int sector, int sectors, void* buffer, void* allocation )
{
	if (!CD_UsingRPC() || g_CDAudioThread < 0 || sector < 0 || sectors <= 0
		|| sectors > INT_MAX / CD_SECTOR_SIZE || !buffer)
		return -1;

	for (;;)
	{
		WaitSema(g_CDAudioLock);

		if (g_CDAudioPending < CD_AUDIO_IN_FLIGHT)
		{
			for (int i = 0; i < CD_AUDIO_REQUESTS; i++)
			{
				cdsound_read_t* read = &g_CDAudioReads[i];

				if (read->busy)
					continue;

				read->busy = 1;
				read->state = CD_AUDIO_ALLOCATED;
				read->buffer = buffer;
				read->allocation = allocation;
				read->freeBuffer = 0;
				PollSema(read->sema);
				read->state = CD_AUDIO_READING;
				g_CDAudioPending++;

				unsigned int packet[4] __attribute__((aligned(64)));
				packet[0] = sector;
				packet[1] = sectors;
				packet[2] = read->id;
				packet[3] = (uintptr_t)buffer;
				InvalidDCache(buffer, (unsigned char*)buffer + sectors * CD_SECTOR_SIZE - 1);

				while (SifCheckStatRpc(&g_CDClient))
					;

				int result = SifCallRpc(&g_CDClient, GBXCD_READ_AUDIO, 0, packet, sizeof(packet), NULL, 0, NULL, NULL);

				if (result < 0)
				{
					g_CDAudioPending--;
					read->state = CD_AUDIO_FREE;
					read->busy = 0;
					read->buffer = NULL;
				}

				SignalSema(g_CDAudioLock);
				return result < 0 ? -1 : read->id;
			}
		}

		SignalSema(g_CDAudioLock);
		Sys_Delay(100);
	}
}

/*
===================
CD_AudioStreamReady
===================
*/
int CD_AudioStreamReady( int id )
{
	int index = id - CD_AUDIO_FIRST_ID;

	if (index < 0 || index >= CD_AUDIO_REQUESTS)
		return 0;

	WaitSema(g_CDAudioLock);
	int ready = g_CDAudioReads[index].state == CD_AUDIO_READY;
	SignalSema(g_CDAudioLock);
	return ready;
}

/*
==================
CD_WaitAudioStream
==================
*/
void CD_WaitAudioStream( int id )
{
	int index = id - CD_AUDIO_FIRST_ID;

	if (index < 0 || index >= CD_AUDIO_REQUESTS)
		return;

	while (!CD_AudioStreamReady(id))
		WaitSema(g_CDAudioReads[index].sema);
}

/*
====================
CD_FinishAudioStream
====================
*/
void CD_FinishAudioStream( int id )
{
	int index = id - CD_AUDIO_FIRST_ID;

	if (index < 0 || index >= CD_AUDIO_REQUESTS)
		return;

	WaitSema(g_CDAudioLock);
	cdsound_read_t* read = &g_CDAudioReads[index];

	if (read->state == CD_AUDIO_READY)
	{
		read->busy = 0;
		read->buffer = NULL;
		read->state = CD_AUDIO_FREE;
	}

	SignalSema(g_CDAudioLock);
}

/*
====================
CD_CancelAudioStream
====================
*/
void CD_CancelAudioStream( int id, int freeBuffer )
{
	int index = id - CD_AUDIO_FIRST_ID;

	if (index < 0 || index >= CD_AUDIO_REQUESTS)
		return;

	WaitSema(g_CDAudioLock);
	cdsound_read_t* read = &g_CDAudioReads[index];

	if (read->state == CD_AUDIO_READING)
	{
		read->state = CD_AUDIO_CANCELLED;
		read->freeBuffer = freeBuffer == 1;
	}
	else if (read->state == CD_AUDIO_READY)
	{
		if (freeBuffer == 1)
			Jade_AlignedFree(read->allocation);

		read->buffer = NULL;
		read->state = CD_AUDIO_FREE;
		read->busy = 0;
	}

	SignalSema(g_CDAudioLock);
}

/*
===================
CD_WaitAudioStreams
===================
*/
void CD_WaitAudioStreams( void )
{
	for (int i = 0; i < CD_AUDIO_REQUESTS; i++)
	{
		int fWait = 0;
		int id = -1;

		WaitSema(g_CDAudioLock);
		cdsound_read_t* read = &g_CDAudioReads[i];

		if (read->busy == 1 && (read->state == CD_AUDIO_READING || read->state == CD_AUDIO_CANCELLED))
		{
			id = read->id;
			fWait = 1;
		}

		SignalSema(g_CDAudioLock);

		if (fWait == 1)
			CD_WaitAudioStream(id);
	}
}

/*
====================
CD_RegisterAudioRing
====================
*/
int CD_RegisterAudioRing( void* ring, int size )
{
	unsigned int packet[4] __attribute__((aligned(64))) = { 0, 0, 0, 0 };

	packet[0] = (uintptr_t)ring;
	packet[1] = size;
	FlushCache(WRITEBACK_DCACHE);

	while (SifCheckStatRpc(&g_CDClient))
		;

	return SifCallRpc(&g_CDClient, GBXCD_REGISTER_AUDIO, 0, packet, sizeof(packet), NULL, 0, NULL, NULL) >= 0;
}

/*
==================
CD_SubmitAudioRing
==================
*/
int CD_SubmitAudioRing( void* packet, int size )
{
	FlushCache(WRITEBACK_DCACHE);

	while (SifCheckStatRpc(&g_CDClient))
		;

	return SifCallRpc(&g_CDClient, GBXCD_SUBMIT_AUDIO, SIF_RPC_M_NOWAIT,
		packet, size, NULL, 0, NULL, NULL) >= 0;
}

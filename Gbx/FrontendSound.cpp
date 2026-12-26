#include <iopheap.h>
#include <kernel.h>
#include <libsd-common.h>
#include <sifrpc.h>
#include <string.h>
#include <strings.h>
#include "FrontendSound.h"
#include "HLPak.h"
#include "SPUMemory.h"
#include "Jade/Memory.h"

#define SDRDRV_RPC_ID		0x80000701
#define SDRDRV_BIND_ATTEMPTS	32
#define SDR_INIT		0x8000
#define SDR_SET_PARAM		0x8010
#define SDR_SET_SWITCH		0x8030
#define SDR_SET_ADDR		0x8050
#define SDR_VOICE_TRANS		0x80d0
#define SDR_BLOCK_TRANS		0x80e0
#define SDR_VOICE_TRANS_STATUS	0x80f0
#define SDR_BLOCK_TRANS_STATUS	0x8100

#define SPU_CORE_VOICES		24
#define SPU_FRONTEND_VOICES	47
#define SPU_MAX_VOLUME		0x3fff
#define SPU_SAMPLE_VOLUME	0x1eff
#define SPU_SAMPLE_RATE		44100
#define SPU_BASE_RATE		48000
#define SPU_SAMPLE_HEADER_SIZE	48

struct FrontendSample
{
	int fFree;
	int voice;
	int core;
	char szName[12];
	SPUMemoryAddress address;
	int size;
	unsigned int rate;
};

SifRpcClientData_t g_SoundClient __attribute__((aligned(64)));
unsigned int g_SoundPacket[16] __attribute__((aligned(64)));
FrontendSample g_FrontendSamples[SPU_FRONTEND_VOICES];
int g_fSPUInitialized;

/*
=====================
FrontendSound_Command
=====================
*/
int FrontendSound_Command( int command, unsigned int arg0, unsigned int arg1 = 0,
	unsigned int arg2 = 0, unsigned int arg3 = 0, unsigned int arg4 = 0, int mode = 0 )
{
	if (!g_SoundClient.server)
		return -1;

	while (SifCheckStatRpc(&g_SoundClient))
		;

	g_SoundPacket[0] = (unsigned long)g_SoundPacket;
	g_SoundPacket[1] = arg0;
	g_SoundPacket[2] = arg1;
	g_SoundPacket[3] = arg2;
	g_SoundPacket[4] = arg3;
	g_SoundPacket[5] = arg4;
	g_SoundPacket[6] = 0;

	return SifCallRpc(&g_SoundClient, command, mode,
		g_SoundPacket, sizeof(g_SoundPacket), g_SoundPacket, 16, NULL, NULL);
}

/*
========================
FrontendSound_StartInput
========================
*/
int FrontendSound_StartInput( void* buffer, int size )
{
	if (!g_fSPUInitialized)
		return 0;

	FlushCache(WRITEBACK_DCACHE);
	return FrontendSound_Command(SDR_BLOCK_TRANS, 0, SD_TRANS_WRITE | SD_TRANS_LOOP,
		(unsigned long)buffer, size, 0, SIF_RPC_M_NOWAIT) >= 0;
}

/*
========================
FrontendSound_InputPosition
========================
*/
unsigned int FrontendSound_InputPosition( void )
{
	if (!g_fSPUInitialized || FrontendSound_Command(SDR_BLOCK_TRANS_STATUS, 0) < 0)
		return 0;

	return g_SoundPacket[0] & 0xffffff;
}

/*
========================
FrontendSound_SetInputVolume
========================
*/
int FrontendSound_SetInputVolume( unsigned short volume )
{
	if (!g_fSPUInitialized)
		return 0;

	int left = FrontendSound_Command(SDR_SET_PARAM, SD_PARAM_BVOLL, volume);
	int right = FrontendSound_Command(SDR_SET_PARAM, SD_PARAM_BVOLR, volume);

	return left >= 0 && right >= 0;
}

/*
==================
FrontendSound_Init
==================
*/
int FrontendSound_Init( void )
{
	if (g_fSPUInitialized)
		return 1;

	for (int attempt = 0; attempt < SDRDRV_BIND_ATTEMPTS; attempt++)
	{
		if (SifBindRpc(&g_SoundClient, SDRDRV_RPC_ID, 0) < 0)
			return 0;

		if (g_SoundClient.server)
			break;

		nopdelay();
	}

	if (!g_SoundClient.server)
		return 0;

	FlushCache(WRITEBACK_DCACHE);

	if (FrontendSound_Command(SDR_INIT, 0) < 0)
		return 0;

	for (int core = 0; core < 2; core++)
	{
		FrontendSound_Command(SDR_SET_PARAM, SD_PARAM_MVOLL | core, SPU_MAX_VOLUME);
		FrontendSound_Command(SDR_SET_PARAM, SD_PARAM_MVOLR | core, SPU_MAX_VOLUME);
	}

	FrontendSound_Command(SDR_SET_PARAM, SD_PARAM_BVOLL, 0);
	FrontendSound_Command(SDR_SET_PARAM, SD_PARAM_BVOLR, 0);

	if (SifInitIopHeap() < 0)
		return 0;

	for (int i = 0; i < SPU_FRONTEND_VOICES; i++)
	{
		FrontendSample* pSample = &g_FrontendSamples[i];

		pSample->fFree = 1;

		if (i < SPU_CORE_VOICES)
		{
			pSample->voice = i;
			pSample->core = 0;
		}
		else
		{
			pSample->voice = i - SPU_CORE_VOICES;
			pSample->core = 1;
		}
	}

	g_fSPUInitialized = 1;
	return 1;
}

/*
========================
FrontendSound_FindFreeSample
========================
*/
int FrontendSound_FindFreeSample( void )
{
	for (int i = 0; i < SPU_FRONTEND_VOICES; i++)
	{
		if (g_FrontendSamples[i].fFree == 1)
			return i;
	}

	return -1;
}

/*
========================
FrontendSound_UploadSample
========================
*/
int FrontendSound_UploadSample( void* pData, unsigned int address, int size )
{
	FlushCache(WRITEBACK_DCACHE);
	void* pIOP = SifAllocIopHeap(size);

	if (!pIOP)
		return 0;

	SifDmaTransfer_t transfer = { pData, pIOP, size, 0 };
	int id = SifSetDma(&transfer, 1);

	if (id)
	{
		while (SifDmaStat(id) >= 0)
			;

		if (FrontendSound_Command(SDR_VOICE_TRANS, 1, SD_TRANS_WRITE, (unsigned long)pIOP, address, size) < 0
			|| FrontendSound_Command(SDR_VOICE_TRANS_STATUS, 1, 1) < 0)
			id = 0;
	}

	SifFreeIopHeap(pIOP);
	return id != 0;
}

/*
========================
FrontendSound_SetSampleParameters
========================
*/
void FrontendSound_SetSampleParameters( int iSample )
{
	FrontendSample* pSample = &g_FrontendSamples[iSample];
	int voice = SD_VOICE(pSample->core, pSample->voice);

	FrontendSound_Command(SDR_SET_PARAM, SD_VPARAM_VOLL | voice, SPU_SAMPLE_VOLUME);
	FrontendSound_Command(SDR_SET_PARAM, SD_VPARAM_VOLR | voice, SPU_SAMPLE_VOLUME);
	FrontendSound_Command(SDR_SET_PARAM, SD_VPARAM_PITCH | voice, (pSample->rate << 12) / SPU_BASE_RATE);
	FrontendSound_Command(SDR_SET_ADDR, SD_VADDR_SSA | 0x40 | voice, pSample->address.iAddress);
	FrontendSound_Command(SDR_SET_PARAM, SD_VPARAM_ADSR1 | voice, 0xf);
	FrontendSound_Command(SDR_SET_PARAM, SD_VPARAM_ADSR2 | voice, 0x1fc0);
}

/*
========================
FrontendSound_LoadSample
========================
*/
int FrontendSound_LoadSample( const char* pszName, unsigned int rate, int size, unsigned char* pData )
{
	int iSample = FrontendSound_FindFreeSample();

	if (iSample < 0 || size <= SPU_SAMPLE_HEADER_SIZE)
		return -1;

	FrontendSample* pSample = &g_FrontendSamples[iSample];

	if (pszName && strlen(pszName) >= sizeof(pSample->szName))
		return -1;

	if (pszName)
		strcpy(pSample->szName, pszName);
	else
		pSample->szName[0] = '\0';

	pSample->rate = rate;
	pSample->size = size - SPU_SAMPLE_HEADER_SIZE;
	pSample->fFree = 0;
	pSample->address = SPUMemory_Alloc(pSample->size);

	if (!pSample->address.iAddress
		|| !FrontendSound_UploadSample(pData + SPU_SAMPLE_HEADER_SIZE, pSample->address.iAddress, pSample->size))
	{
		SPUMemory_Free(&pSample->address);
		pSample->fFree = 1;
		return -1;
	}

	FrontendSound_SetSampleParameters(iSample);
	return iSample;
}

/*
==================
FrontendSound_Load
==================
*/
void FrontendSound_Load( void )
{
	if (!g_fSPUInitialized)
		return;

	hlpak_t pak;
	HLPak_Init(&pak);
	pak.mode = HLPAK_HEAP;

	Jade_PushMemoryHint();
	Jade_SetMemoryHint(MEMORY_SHORT_LIVED);
	int loaded = HLPak_Load(&pak, "GUIDATA\\GUISOUND.PAK;1");
	Jade_PopMemoryHint();

	if (loaded)
	{
		for (int i = 0; i < pak.numfiles; i++)
		{
			hlpakfile_t* pFile = &pak.files[i];

			FrontendSound_LoadSample(pFile->name, SPU_SAMPLE_RATE, pFile->filelen, pak.data + pFile->filepos);
		}

		HLPak_Close(&pak);
	}
}

/*
========================
FrontendSound_FreeSample
========================
*/
void FrontendSound_FreeSample( int iSample )
{
	FrontendSample* pSample = &g_FrontendSamples[iSample];

	if (!pSample->fFree)
	{
		SPUMemory_Free(&pSample->address);
		pSample->fFree = 1;
	}
}

/*
========================
FrontendSound_PlaySample
========================
*/
void FrontendSound_PlaySample( int iSample )
{
	FrontendSample* pSample = &g_FrontendSamples[iSample];

	FrontendSound_Command(SDR_SET_SWITCH, SD_SWITCH_KON | pSample->core, 1 << pSample->voice);
}

/*
==================
FrontendSound_Play
==================
*/
void FrontendSound_Play( const char* pszName, float, float )
{
	if (!g_fSPUInitialized)
		return;

	for (int i = 0; i < SPU_FRONTEND_VOICES; i++)
	{
		if (!g_FrontendSamples[i].fFree && !strcasecmp(g_FrontendSamples[i].szName, pszName))
		{
			FrontendSound_PlaySample(i);
			break;
		}
	}
}

/*
========================
FrontendSound_SetEffectVolume
========================
*/
void FrontendSound_SetEffectVolume( float volume )
{
	if (!g_fSPUInitialized)
		return;

	int value = volume * SPU_MAX_VOLUME;

	for (int i = 0; i < SPU_FRONTEND_VOICES; i++)
	{
		FrontendSample* pSample = &g_FrontendSamples[i];

		if (!pSample->fFree)
		{
			int voice = SD_VOICE(pSample->core, pSample->voice);

			FrontendSound_Command(SDR_SET_PARAM, SD_VPARAM_VOLL | voice, value);
			FrontendSound_Command(SDR_SET_PARAM, SD_VPARAM_VOLR | voice, value);
		}
	}
}

/*
========================
FrontendSound_SetBGMVolume
========================
*/
void FrontendSound_SetBGMVolume( float volume )
{
	if (!g_fSPUInitialized)
		return;

	int value = volume * SPU_MAX_VOLUME;
	int voice = SD_VOICE(1, SPU_CORE_VOICES - 1);

	FrontendSound_Command(SDR_SET_PARAM, SD_VPARAM_VOLL | voice, value);
	FrontendSound_Command(SDR_SET_PARAM, SD_VPARAM_VOLR | voice, value);
}

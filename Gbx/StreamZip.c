#include <limits.h>
#include <malloc.h>
#include <stdlib.h>
#include <string.h>
#include <kernel.h>
#include <sifcmd.h>
#include "common.h"
#include "CDRead.h"
#include "StreamZip.h"
#include "Zutil.h"
#include "Jade/Memory.h"

#define STREAMZIP_BLOCK_SIZE 0x8000
#define STREAMZIP_HEADER_SIZE 4
#define STREAMZIP_RPC_START 100
#define STREAMZIP_RPC_SECOND 101
#define STREAMZIP_RPC_FIRST 102

typedef struct
{
	int sector;
	int sectors;
	unsigned char* first;
	unsigned char* second;
} streamzip_request_t;

extern int hunk_low_used;

streamzip_request_t g_StreamZipRequest __attribute__((aligned(64)));
int g_StreamZipFirstSema;
int g_StreamZipSecondSema;
volatile int g_StreamZipFirstLength;
volatile int g_StreamZipSecondLength;

/*
====================
StreamZip_FirstBlock
====================
*/
void StreamZip_FirstBlock( void* packet, void* arg )
{
	g_StreamZipFirstLength = ((int*)packet)[3];
	iSignalSema(g_StreamZipFirstSema);
}

/*
=====================
StreamZip_SecondBlock
=====================
*/
void StreamZip_SecondBlock( void* packet, void* arg )
{
	g_StreamZipSecondLength = ((int*)packet)[3];
	iSignalSema(g_StreamZipSecondSema);
}

/*
==============
StreamZip_Init
==============
*/
void StreamZip_Init( void )
{
	SifAddCmdHandler(0, StreamZip_FirstBlock, NULL);
	SifAddCmdHandler(1, StreamZip_SecondBlock, NULL);
}

/*
==================
StreamZip_LoadFile
==================
*/
void* StreamZip_LoadFile( const char* path, int* outLength, int mode, void* buffer )
{
	int length, sector, sectors;

	if (CD_FindFile(path, &length, &sector, &sectors) != 1)
		return NULL;

	return StreamZip_LoadSectors(sector, sectors, mode, length, outLength, buffer);
}

/*
=====================
StreamZip_LoadSectors
=====================
*/
void* StreamZip_LoadSectors( int sector, int sectors, int mode, int compressedLength, int* outLength, void* buffer )
{
	unsigned char* input, *block, *data, scratch;
	unsigned int length;
	int bytes, blocks, mark, result, rpc, command, status;
	ee_sema_t sema = { 0, 1, 0, 0, 0, 0 };
	z_stream stream;

	if (!outLength || mode < STREAMZIP_HEAP || mode > STREAMZIP_FIXED
		|| (mode == STREAMZIP_FIXED && !buffer) || sector < 0 || sectors <= 0
		|| sectors > INT_MAX - sector || compressedLength <= STREAMZIP_HEADER_SIZE
		|| CD_ByteSectors(compressedLength) > sectors)
		return NULL;

	rpc = CD_UsingRPC();
	input = memalign(64, rpc ? STREAMZIP_BLOCK_SIZE * 2 : STREAMZIP_BLOCK_SIZE);
	if (!input)
		return NULL;

	memset(&stream, 0, sizeof(stream));
	stream.zalloc = GbxZAlloc;
	stream.zfree = GbxZFree;
	result = inflateInit(&stream);
	if (result != Z_OK)
	{
		Jade_AlignedFree(input);
		return NULL;
	}

	data = NULL;
	length = 0;
	mark = hunk_low_used;
	command = STREAMZIP_RPC_START;

	if (rpc)
	{
		FlushCache(WRITEBACK_DCACHE);
		g_StreamZipFirstSema = CreateSema(&sema);
		g_StreamZipSecondSema = CreateSema(&sema);

		if (g_StreamZipFirstSema < 0 || g_StreamZipSecondSema < 0)
			result = Z_MEM_ERROR;

		g_StreamZipRequest.sector = sector;
		g_StreamZipRequest.sectors = sectors;
		g_StreamZipRequest.first = input;
		g_StreamZipRequest.second = input + STREAMZIP_BLOCK_SIZE;
		g_StreamZipFirstLength = 0;
	}

	while (result == Z_OK && compressedLength > 0)
	{
		if (rpc)
		{
			while (SifCheckStatRpc(&g_CDClient))
				;

			if (command == STREAMZIP_RPC_START)
				status = SifCallRpc(&g_CDClient, command, 0, &g_StreamZipRequest, sizeof(g_StreamZipRequest), NULL, 0, NULL, NULL);
			else
				status = SifCallRpc(&g_CDClient, command, 0, NULL, 0, NULL, 0, NULL, NULL);

			if (status < 0)
				break;

			if (command == STREAMZIP_RPC_SECOND)
			{
				if (WaitSema(g_StreamZipSecondSema) < 0)
					break;

				bytes = g_StreamZipSecondLength;
				block = g_StreamZipRequest.second;
				command = STREAMZIP_RPC_FIRST;
			}
			else
			{
				if (WaitSema(g_StreamZipFirstSema) < 0)
					break;

				bytes = g_StreamZipFirstLength;
				block = g_StreamZipRequest.first;
				command = STREAMZIP_RPC_SECOND;
			}

			if (bytes <= 0 || bytes > STREAMZIP_BLOCK_SIZE || (!data && bytes <= STREAMZIP_HEADER_SIZE))
				break;

			if (bytes > compressedLength)
				bytes = compressedLength;

			InvalidDCache(block, block + STREAMZIP_BLOCK_SIZE - 1);
		}
		else
		{
			bytes = compressedLength;
			if (bytes > STREAMZIP_BLOCK_SIZE)
				bytes = STREAMZIP_BLOCK_SIZE;

			blocks = CD_ByteSectors(bytes);

			if (!CD_TryReadSectors(sector, blocks, input))
				break;

			sector += blocks;
			block = input;
		}

		compressedLength -= bytes;
		stream.next_in = block;
		stream.avail_in = bytes;

		if (!data)
		{
			length = CD_ReadWord(block);
			if (length > INT_MAX)
				break;

			if (mode == STREAMZIP_HEAP)
				data = memalign(64, length ? length : 1);
			else if (mode == STREAMZIP_HUNK)
				data = Hunk_AllocName(length, "ZipFile");
			else
				data = buffer;

			if (!data)
				break;

			stream.next_in += STREAMZIP_HEADER_SIZE;
			stream.avail_in -= STREAMZIP_HEADER_SIZE;
			stream.next_out = data;
			stream.avail_out = length;
		}

		do
		{
			if (!stream.avail_out)
			{
				stream.next_out = &scratch;
				stream.avail_out = sizeof(scratch);
			}

			result = inflate(&stream, Z_SYNC_FLUSH);

			if (stream.total_out > length)
			{
				result = Z_DATA_ERROR;
				break;
			}
		}

		while (result == Z_OK && stream.avail_in);
	}

	if (result == Z_STREAM_END && stream.total_out == length)
		*outLength = length;
	else
	{
		if (mode == STREAMZIP_HEAP)
			Jade_AlignedFree(data);
		else if (mode == STREAMZIP_HUNK && data)
			Hunk_FreeToLowMark(mark);

		data = NULL;
	}

	inflateEnd(&stream);
	Jade_AlignedFree(input);

	if (rpc)
	{
		if (g_StreamZipFirstSema >= 0)
			DeleteSema(g_StreamZipFirstSema);

		if (g_StreamZipSecondSema >= 0)
			DeleteSema(g_StreamZipSecondSema);
	}

	return data;
}

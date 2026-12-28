#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <zlib.h>
#include "../engine/common.h"
#include "../engine/sys.h"
#include "Jade/Buffer.h"
#include "Kernel.h"
#include "MemFileSystem.h"
#include "MemoryCard.h"
#include "Zutil.h"
#include "Jade/Memory.h"

#define MEMFS_MAX_FILES 50
#define MEMFS_MAX_FINDS 10
#define MEMFS_GROW_SIZE 1024

enum
{
	MEMFS_READ = 1,
	MEMFS_WRITE,
	MEMFS_APPEND,
	MEMFS_READ_WRITE,
	MEMFS_WRITE_READ,
	MEMFS_APPEND_READ
};

enum
{
	MEMFS_TEXT = 1,
	MEMFS_BINARY
};

struct MemFile
{
	int inUse;
	char name[MEMFS_MAX_PATH];
	int closed;
	int allocated;
	unsigned char* data;
	int position;
	int capacity;
	int length;
	float time;
	int access;
	int type;
};

struct MemFileFind
{
	int available;
	char pattern[MEMFS_MAX_PATH];
	int index;
};

MemFile* g_pMemFiles;
MemFileFind g_MemFileFinds[MEMFS_MAX_FINDS];

int MemFS_ParseMode( const char* mode, int* access, int* type );
int MemFS_MatchName( const char* pattern, const char* name );
int MemFS_FindIndex( int index, const char* pattern );
MemFile* MemFS_FindFile( const char* name );
void MemFS_GrowCompressed( z_stream* stream, unsigned char** data, int* capacity );

/*
============
MemFS_Init
============
*/
void MemFS_Init( void )
{
	int i;

	g_pMemFiles = (MemFile*)malloc(MEMFS_MAX_FILES * sizeof(MemFile));

	for (i = MEMFS_MAX_FILES - 1; i >= 0; i--)
		g_pMemFiles[i].inUse = 0;

	for (i = MEMFS_MAX_FINDS - 1; i >= 0; i--)
		g_MemFileFinds[i].available = 1;
}

/*
==============
MemFS_Shutdown
==============
*/
void MemFS_Shutdown( void )
{
	for (int i = 0; i < MEMFS_MAX_FILES; i++)
	{
		if (g_pMemFiles[i].inUse == 1)
			free(g_pMemFiles[i].data);
	}

	free(g_pMemFiles);
}

/*
================
MemFS_ImportDisc
================
*/
void MemFS_ImportDisc( const char* path, const char* name )
{
	int length, sector, sectors;

	CD_FindFile(path, &length, &sector, &sectors);
	MemFS_Create(name, sectors * CD_SECTOR_SIZE);
	MemFile* file = MemFS_Open(name, "wb");

	if (file)
	{
		CD_ReadSectors(sector, sectors, MemFS_Buffer(file));
		MemFS_AddWrittenBytes(file, length);
		MemFS_Close(file);
	}
}

/*
============
MemFS_Create
============
*/
void MemFS_Create( const char* name, int capacity )
{
	for (int i = 0; i < MEMFS_MAX_FILES; i++)
	{
		MemFile* file = &g_pMemFiles[i];

		if (!file->inUse)
		{
			file->inUse = 1;
			strcpy(file->name, name);
			file->allocated = 1;
			file->closed = 1;
			file->data = (unsigned char*)malloc(capacity);
			file->capacity = capacity;
			file->length = 0;
			file->time = Sys_FloatTime();
			return;
		}
	}
}

/*
=============
MemFS_AddFile
=============
*/
void MemFS_AddFile( const char* name, void* data, int length )
{
	for (int i = 0; i < MEMFS_MAX_FILES; i++)
	{
		MemFile* file = &g_pMemFiles[i];

		if (!file->inUse)
		{
			file->inUse = 1;
			strcpy(file->name, name);
			file->closed = 1;
			file->data = (unsigned char*)data;
			file->length = length;
			file->allocated = 0;
			file->capacity = length;
			file->time = Sys_FloatTime();
			return;
		}
	}
}

/*
============
MemFS_Open
============
*/
MemFile* MemFS_Open( const char* name, const char* mode )
{
	int access, type;
	MemFile* file;

	if (!MemFS_ParseMode(mode, &access, &type))
		return NULL;

	switch (access)
	{
	case MEMFS_READ:
	case MEMFS_READ_WRITE:
		file = MemFS_FindFile(name);
		if (!file || file->closed != 1)
			return NULL;

		break;

	case MEMFS_WRITE:
	case MEMFS_WRITE_READ:
		file = MemFS_FindFile(name);
		MemFS_TouchFile(name);

		if (file)
		{
			if (file->closed != 1)
				return NULL;

			file->length = 0;
		}
		else
		{
			file = MemFS_FindFile(name);
			if (!file)
				return NULL;
		}

		break;

	default:
		return NULL;
	}

	file->closed = 0;
	file->position = 0;
	file->access = access;
	file->type = type;
	return file;
}

/*
============
MemFS_Close
============
*/
int MemFS_Close( MemFile* file )
{
	file->closed = 1;
	return 1;
}

/*
============
MemFS_Remove
============
*/
void MemFS_Remove( const char* name )
{
	MemFile* file = MemFS_FindFile(name);

	if (file && file->closed == 1)
	{
		file->inUse = 0;
		strcpy(file->name, "Deleted");

		if (file->allocated == 1)
			free(file->data);
	}
}

/*
============
MemFS_Rename
============
*/
void MemFS_Rename( const char* name, const char* newName )
{
	MemFile* file = MemFS_FindFile(name);

	if (file && file->closed == 1 && !MemFS_Exists(newName))
		strcpy(file->name, newName);
}

/*
==============
MemFS_Compress
==============
*/
void MemFS_Compress( const char* name, int level )
{
	if (!MemFS_Exists(name))
		return;

	MemFS_Rename(name, "MemFSCompress.tmp");
	MemFile* source = MemFS_FindFile("MemFSCompress.tmp");
	MemFile* input = MemFS_Open("MemFSCompress.tmp", "rb");

	if (!input || !source)
		return;

	unsigned char* compressed = NULL;
	int capacity = 0;

	Jade_PushMemoryHint();
	Jade_SetMemoryHint(MEMORY_SHORT_LIVED);
	z_stream* stream = (z_stream*)malloc(sizeof(z_stream));

	stream->zalloc = GbxZAlloc;
	stream->zfree = GbxZFree;

	if (deflateInit(stream, level) == Z_OK)
	{
		MemFS_GrowCompressed(stream, &compressed, &capacity);
		stream->next_in = source->data;
		stream->avail_in = source->length;

		int result;

		do
		{
			result = deflate(stream, Z_NO_FLUSH);

			if (stream->avail_out)
				break;

			MemFS_GrowCompressed(stream, &compressed, &capacity);
		} while (1);

		if (result == Z_OK)
		{
			do
			{
				result = deflate(stream, Z_FINISH);

				if (stream->avail_out)
					break;

				MemFS_GrowCompressed(stream, &compressed, &capacity);
			} while (1);

			if (result == Z_STREAM_END)
			{
				int length = source->length;

				Jade_PushMemoryHint();
				Jade_SetMemoryHint(MEMORY_LONG_LIVED);
				MemFS_Create(name, stream->total_out + sizeof(length));
				MemFile* dest = MemFS_Open(name, "wb");

				if (dest)
				{
					MemFS_Write(&length, sizeof(length), 1, dest);
					MemFS_Write(compressed, 1, stream->total_out, dest);
					MemFS_Close(dest);
				}

				Jade_PopMemoryHint();

				if (dest)
				{
					MemFS_Close(input);
					MemFS_Remove("MemFSCompress.tmp");
				}

				free(compressed);
			}
		}
	}

	deflateEnd(stream);
	free(stream);
	Jade_PopMemoryHint();
}

/*
================
MemFS_Decompress
================
*/
int MemFS_Decompress( const char* source, const char* dest )
{
	int result = 0;
	MemFile* compressed = MemFS_FindFile(source);
	MemFile* input = MemFS_Open(source, "rb");

	if (!input || !compressed)
		return 0;

	z_stream* stream = (z_stream*)malloc(sizeof(z_stream));
	stream->zalloc = GbxZAlloc;
	stream->zfree = GbxZFree;

	if (inflateInit(stream) == Z_OK)
	{
		int length;
		result = 1;

		if (MemFS_Read(&length, sizeof(length), 1, input) == sizeof(length))
		{
			MemFS_Create(dest, length);
			MemFile* file = MemFS_FindFile(dest);

			if (file)
			{
				stream->avail_in = compressed->length - compressed->position;
				stream->next_in = compressed->data + compressed->position;
				stream->next_out = file->data;
				stream->avail_out = length;
				inflate(stream, Z_SYNC_FLUSH);
				file->length = length;
			}
		}
	}

	inflateEnd(stream);
	free(stream);
	MemFS_Close(input);

	return result;
}

/*
============
MemFS_Exists
============
*/
int MemFS_Exists( const char* name )
{
	return MemFS_FindFile(name) != NULL;
}

/*
===============
MemFS_FindFirst
===============
*/
int MemFS_FindFirst( const char* pattern, char* name )
{
	int index = MemFS_FindIndex(0, pattern);

	if (index >= MEMFS_MAX_FILES)
		return -1;

	for (int i = 0; i < MEMFS_MAX_FINDS; i++)
	{
		MemFileFind* find = &g_MemFileFinds[i];

		if (find->available == 1)
		{
			find->available = 0;
			strcpy(find->pattern, pattern);
			find->index = index;
			strcpy(name, g_pMemFiles[index].name);
			return i;
		}
	}

	return -1;
}

/*
==============
MemFS_FindNext
==============
*/
int MemFS_FindNext( int handle, char* name )
{
	MemFileFind* find = &g_MemFileFinds[handle];

	find->index = MemFS_FindIndex(find->index + 1, find->pattern);
	if (find->index >= MEMFS_MAX_FILES)
		return 0;

	strcpy(name, g_pMemFiles[find->index].name);
	return 1;
}

/*
===============
MemFS_FindClose
===============
*/
void MemFS_FindClose( int handle )
{
	g_MemFileFinds[handle].available = 1;
}

/*
============
MemFS_Size
============
*/
int MemFS_Size( const char* name )
{
	return MemFS_FindFile(name)->length;
}

/*
============
MemFS_Time
============
*/
float MemFS_Time( const char* name )
{
	return MemFS_FindFile(name)->time;
}

/*
================
MemFS_SaveToHost
================
*/
void MemFS_SaveToHost( const char* name, const char* path )
{
	MemFile* file = MemFS_FindFile(name);

	if (file)
	{
		void* fp = FS_Open(path, "wb");

		FS_Write(file->data, 1, file->length, fp);
		FS_Close(fp);
	}
}

/*
================
MemFS_SaveToCard
================
*/
int MemFS_SaveToCard( const char* name, const char* path, int slot )
{
	MemFile* file = MemFS_FindFile(name);

	if (!file)
		return 0;

	return MemoryCard_WriteFile(slot, path, file->length, file->data);
}

/*
==================
MemFS_ReadFromCard
==================
*/
int MemFS_ReadFromCard( MemFile* file, int cardFile, int bytes )
{
	int bytesRead;

	if (file->capacity < file->position + bytes)
	{
		file->capacity = file->position + bytes;
		file->data = (unsigned char*)realloc(file->data, file->capacity);
	}

	if (MemoryCard_Read(cardFile, MemFS_Buffer(file), bytes, &bytesRead))
		return 0;

	MemFS_AddWrittenBytes(file, bytesRead);
	return bytesRead == bytes;
}

/*
========================
MemFS_MoveMatchesToLongTerm
========================
*/
void MemFS_MoveMatchesToLongTerm( const char* pattern )
{
	char name[MEMFS_MAX_PATH];
	int find = MemFS_FindFirst(pattern, name);

	if (find == -1)
		return;

	do
	{
		MemFile* file = MemFS_FindFile(name);

		if (file->closed == 1)
		{
			int length = file->length;

			Jade_PushMemoryHint();
			Jade_SetMemoryHint(MEMORY_SHORT_LIVED);
			void* buffer = Jade_CloneBuffer(file->data, length);
			Jade_PopMemoryHint();

			free(file->data);
			file->data = NULL;

			Jade_PushMemoryHint();
			Jade_SetMemoryHint(MEMORY_LONG_LIVED);
			file->data = (unsigned char*)malloc(length);
			Jade_PopMemoryHint();

			file->capacity = length;
			Jade_CopyBuffer(file->data, buffer, length);
			free(buffer);
		}
	} while (MemFS_FindNext(find, name) == 1);

	MemFS_FindClose(find);
}

/*
========================
MemFS_MoveFileToLongTerm
========================
*/
void MemFS_MoveFileToLongTerm( const char* name )
{
	MemFile* source = MemFS_FindFile(name);

	MemFS_Rename(name, "ShortToLong.tmp");

	Jade_PushMemoryHint();
	Jade_SetMemoryHint(MEMORY_LONG_LIVED);
	MemFS_Create(name, source->length);
	Jade_PopMemoryHint();

	MemFile* dest = MemFS_FindFile(name);
	Jade_CopyBuffer(dest->data, source->data, source->length);
	dest->length = source->length;
	MemFS_Remove("ShortToLong.tmp");
}

/*
===============
MemFS_TouchFile
===============
*/
void MemFS_TouchFile( const char* name )
{
	MemFile* file = MemFS_FindFile(name);

	if (file)
		file->time = Sys_FloatTime();
	else
		MemFS_Create(name, MEMFS_GROW_SIZE);
}

/*
=============
MemFS_Compare
=============
*/
int MemFS_Compare( const char* left, const char* right )
{
	MemFile* file = MemFS_FindFile(left);
	MemFile* other = MemFS_FindFile(right);

	if (!file || !other || file->length != other->length)
		return 0;

	return strncasecmp((char*)file->data, (char*)other->data, file->length) == 0;
}

/*
============
MemFS_Printf
============
*/
int MemFS_Printf( MemFile* file, const char* format, ... )
{
	char buffer[2048];
	va_list args;

	va_start(args, format);
	vsprintf(buffer, format, args);
	va_end(args);
	return MemFS_Write(buffer, 1, strlen(buffer), file);
}

/*
============
MemFS_Write
============
*/
int MemFS_Write( const void* data, int size, int count, MemFile* file )
{
	int bytes = size * count;

	if (file->capacity < file->position + bytes)
	{
		int grow = MEMFS_GROW_SIZE;

		if (bytes > grow)
			grow = bytes;

		file->data = (unsigned char*)realloc(file->data, file->capacity + grow);
		file->capacity += grow;
	}

	Jade_CopyBuffer(file->data + file->position, data, bytes);
	file->length += bytes;
	file->position += bytes;
	return bytes;
}

/*
============
MemFS_Read
============
*/
int MemFS_Read( void* data, int size, int count, MemFile* file )
{
	int bytes = size * count;

	if (file->length < file->position + bytes)
		bytes = file->length - file->position;

	Jade_CopyBuffer(data, file->data + file->position, bytes);
	file->position += bytes;
	return bytes;
}

/*
============
MemFS_Seek
============
*/
int MemFS_Seek( MemFile* file, int offset, int origin )
{
	switch (origin)
	{
	case SEEK_SET:
		break;
	case SEEK_CUR:
		offset += file->position;
		break;
	case SEEK_END:
		offset = file->length - offset;
		break;
	default:
		offset = 0;
		break;
	}

	if (offset < 0 || offset > file->length)
		return 1;

	file->position = offset;
	return 0;
}

/*
============
MemFS_Tell
============
*/
int MemFS_Tell( MemFile* file )
{
	return file->position;
}

/*
============
MemFS_Size
============
*/
int MemFS_Size( MemFile* file )
{
	return file->length;
}

/*
============
MemFS_Buffer
============
*/
void* MemFS_Buffer( MemFile* file )
{
	return file->data + file->position;
}

/*
=====================
MemFS_AddWrittenBytes
=====================
*/
int MemFS_AddWrittenBytes( MemFile* file, int bytes )
{
	file->length += bytes;
	file->position += bytes;
	return file->length;
}

/*
=============
MemFS_Advance
=============
*/
int MemFS_Advance( MemFile* file, int bytes )
{
	file->position += bytes;
	return file->position;
}

/*
============
MemFS_Copy
============
*/
int MemFS_Copy( MemFile* source, MemFile* dest, int bytes )
{
	MemFS_Write(MemFS_Buffer(source), bytes, 1, dest);
	return MemFS_Advance(source, bytes);
}

/*
==============
MemFS_FindFile
==============
*/
MemFile* MemFS_FindFile( const char* name )
{
	for (int i = 0; i < MEMFS_MAX_FILES; i++)
	{
		MemFile* file = &g_pMemFiles[i];

		if (file->inUse == 1 && !strcasecmp(file->name, name))
			return file;
	}

	return NULL;
}

/*
===============
MemFS_FindIndex
===============
*/
int MemFS_FindIndex( int index, const char* pattern )
{
	for (; index < MEMFS_MAX_FILES; index++)
	{
		MemFile* file = &g_pMemFiles[index];

		if (file->inUse == 1 && MemFS_MatchName(pattern, file->name) == 1)
			break;
	}

	return index;
}

/*
===============
MemFS_MatchName
===============
*/
int MemFS_MatchName( const char* pattern, const char* name )
{
	while (*pattern)
	{
		if (*pattern == '*')
		{
			pattern++;

			if (!*pattern)
				return 1;

			while (*name)
			{
				if (MemFS_MatchName(pattern, name))
					return 1;

				name++;
			}
		}
		else
		{
			if (*pattern == '?')
			{
				if (!*name)
					return 0;
			}
			else if (*pattern != *name)
				return 0;

			pattern++;
			name++;
		}
	}

	return !*name;
}

/*
===============
MemFS_ParseMode
===============
*/
int MemFS_ParseMode( const char* mode, int* access, int* type )
{
	int update = 0;
	int error = 0;

	if (strlen(mode) >= 4)
		return 0;

	*access = 0;
	*type = 0;

	for (; *mode; mode++)
	{
		switch (*mode)
		{
		case 'r':
		case 'R':
			if (*access)
				error = 1;
			else
				*access = MEMFS_READ;

			break;
		case 'w':
		case 'W':
			if (*access)
				error = 1;
			else
				*access = MEMFS_WRITE;

			break;
		case 'a':
		case 'A':
			if (*access)
				error = 1;
			else
				*access = MEMFS_APPEND;

			break;
		case '+':
			if (update)
				error = 1;
			else
				update = 1;

			break;
		case 'b':
		case 'B':
			if (*type)
				error = 1;
			else
				*type = MEMFS_BINARY;

			break;
		case 't':
		case 'T':
			if (*type)
				error = 1;
			else
				*type = MEMFS_TEXT;

			break;
		default:
			error = 1;
			break;
		}
	}

	if (!*access)
		error = 1;

	if (!*type)
		*type = MEMFS_TEXT;

	if (update && *access)
		*access += MEMFS_READ_WRITE - MEMFS_READ;

	return !error;
}

/*
====================
MemFS_GrowCompressed
====================
*/
void MemFS_GrowCompressed( z_stream* stream, unsigned char** data, int* capacity )
{
	*data = (unsigned char*)realloc(*data, *capacity + MEMFS_GROW_SIZE);
	*capacity += MEMFS_GROW_SIZE;
	stream->next_out = *data + stream->total_out;
	stream->avail_out = *capacity - stream->total_out;
}

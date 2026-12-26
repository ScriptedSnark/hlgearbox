#include <limits.h>
#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "HL1Compress.h"
#include "HLPak.h"
#include "MemFileSystem.h"
#include "common.h"
#include "Jade/Memory.h"

hlpak_t g_HL1DictionaryPak;

const char* g_HL1SymbolFields[HL1_SYMBOL_FIELD_COUNT] = {
	"id", "location", "size", "flags", "classname", "skillLevel", "entityCount",
	"connectionCount", "lightStyleCount", "time", "mapName", "skyName",
	"skyColor_r", "skyColor_g", "skyColor_b", "skyVec_x", "skyVec_y", "skyVec_z",
	"mapName", "landmarkName", "pentLandmark", "vecLandmarkOrigin", "index", "style"
};

short g_HL1SymbolIndices[HL1_SYMBOL_FIELD_COUNT];

/*
====================
HL1_InitDictionaries
====================
*/
void HL1_InitDictionaries( void )
{
	HLPak_LoadIndex(&g_HL1DictionaryPak, "PAKS\\DICTS.PAK;1");
}

/*
======================
HL1_ReloadDictionaries
======================
*/
void HL1_ReloadDictionaries( void )
{
	HLPak_FreeIndex(&g_HL1DictionaryPak);
	HL1_InitDictionaries();
}

/*
=================
HL1_NormalizePath
=================
*/
void HL1_NormalizePath( char* name )
{
	for (; *name; name++)
		if (*name == '\\')
			*name = '/';
}

/*
==================
HL1_LoadDictionary
==================
*/
unsigned char* HL1_LoadDictionary( const char* name )
{
	const hlpakfile_t* file;
	unsigned char* data;
	int index, sector, sectors;

	index = HLPak_FindFile(&g_HL1DictionaryPak, name);
	if (index < 0 || MemFS_Exists(name))
		return NULL;

	file = &g_HL1DictionaryPak.files[index];

	if (file->filepos < 0 || file->filelen <= 0 || file->filepos > g_HL1DictionaryPak.length
		|| file->filelen > g_HL1DictionaryPak.length - file->filepos)
		return NULL;

	sector = file->filepos / CD_SECTOR_SIZE;
	sectors = CD_ByteSectors(file->filelen);
	if (sectors > INT_MAX / CD_SECTOR_SIZE || sectors > g_HL1DictionaryPak.sectors - sector)
		return NULL;

	data = (unsigned char*)memalign(64, sectors * CD_SECTOR_SIZE);
	if (!data)
		return NULL;

	if (!CD_TryReadSectors(g_HL1DictionaryPak.sector + sector, sectors, data))
	{
		Jade_AlignedFree(data);
		return NULL;
	}

	MemFS_AddFile(name, data, sectors * CD_SECTOR_SIZE);

	if (!MemFS_Exists(name))
	{
		Jade_AlignedFree(data);
		return NULL;
	}

	return data;
}

/*
==================
HL1_FreeDictionary
==================
*/
void HL1_FreeDictionary( const char* name, unsigned char* data )
{
	MemFS_Remove(name);
	Jade_AlignedFree(data);
}

/*
============
HL1_Compress
============
*/
void HL1_Compress( const char* directory, const char* map )
{
	char saveName[MEMFS_MAX_PATH], deltaName[MEMFS_MAX_PATH], dictionaryName[16];
	hl1read_t save, dictionary;
	unsigned char* data;

	if (strlen(directory) + strlen(map) + sizeof(".HL1") > sizeof(saveName)
		|| strlen(map) + sizeof(".hl1") > sizeof(dictionaryName))
		return;

	sprintf(saveName, "%s%s.HL1", directory, map);
	sprintf(dictionaryName, "%s.hl1", map);
	sprintf(deltaName, "%s%s.HL4", directory, map);
	HL1_NormalizePath(saveName);
	HL1_NormalizePath(deltaName);

	data = HL1_LoadDictionary(dictionaryName);
	if (data)
	{
		if (HL1Read_Read(dictionaryName, &dictionary))
		{
			if (HL1Read_Read(saveName, &save))
			{
				HL1_CompressFile(save, dictionary, deltaName);
				HL1Read_Free(&save);
			}

			HL1Read_Free(&dictionary);
		}

		HL1_FreeDictionary(dictionaryName, data);
	}
}

/*
==============
HL1_Decompress
==============
*/
void HL1_Decompress( const char* directory, const char* map )
{
	char saveName[MEMFS_MAX_PATH], deltaName[MEMFS_MAX_PATH], dictionaryName[16];
	hl1read_t dictionary;
	unsigned char* data;

	if (strlen(directory) + strlen(map) + sizeof(".HL1") > sizeof(saveName)
		|| strlen(map) + sizeof(".hl1") > sizeof(dictionaryName))
		return;

	sprintf(saveName, "%s%s.HL1", directory, map);
	sprintf(dictionaryName, "%s.hl1", map);
	sprintf(deltaName, "%s%s.HL4", directory, map);
	HL1_NormalizePath(saveName);
	HL1_NormalizePath(deltaName);

	if (!MemFS_Exists(deltaName))
		return;

	data = HL1_LoadDictionary(dictionaryName);
	if (data)
	{
		if (HL1Read_Read(dictionaryName, &dictionary))
		{
			HL1_DecompressFile(deltaName, dictionary, saveName);
			HL1Read_Free(&dictionary);
		}

		HL1_FreeDictionary(dictionaryName, data);
	}
}

/*
======================
HL1_ResetSymbolIndices
======================
*/
void HL1_ResetSymbolIndices( void )
{
	int i;

	for (i = 0; i < HL1_SYMBOL_FIELD_COUNT; i++)
		g_HL1SymbolIndices[i] = -1;
}

/*
===================
HL1_FindSymbolIndex
===================
*/
void HL1_FindSymbolIndex( short index, const char* symbol )
{
	int i;

	if (!*symbol)
		return;

	for (i = 0; i < HL1_SYMBOL_FIELD_COUNT; i++)
		if (g_HL1SymbolIndices[i] == -1 && !strcmp(g_HL1SymbolFields[i], symbol))
			g_HL1SymbolIndices[i] = index;
}

/*
=====================
HL1_DecompressSymbols
=====================
*/
int HL1_DecompressSymbols( MemFile* delta, MemFile* file, int count, int dictionaryCount,
	const char* const* dictionary )
{
	char symbol[HL1_SYMBOL_LENGTH];
	short changed, index, length;
	int i, j, bytes;

	if (!delta || !file || count < 0 || count > SHRT_MAX || dictionaryCount < 0 || (dictionaryCount && !dictionary)
		|| MemFS_Read(&changed, sizeof(changed), 1, delta) != sizeof(changed)
		|| changed < 0 || changed > count)
		return -1;

	j = 0;

	for (i = 0; i < changed; i++)
	{
		if (MemFS_Read(&index, sizeof(index), 1, delta) != sizeof(index)
			|| MemFS_Read(&length, sizeof(length), 1, delta) != sizeof(length)
			|| index < j || index >= count || length < 0 || length >= HL1_SYMBOL_LENGTH)
			return -1;

		for (; j < index; j++)
		{
			if (j >= dictionaryCount || !dictionary[j])
				return -1;

			bytes = strlen(dictionary[j]) + 1;

			if (MemFS_Write(dictionary[j], 1, bytes, file) != bytes)
				return -1;

			HL1_FindSymbolIndex(j, dictionary[j]);
		}

		if (length && MemFS_Read(symbol, 1, length, delta) != length)
			return -1;

		symbol[length] = 0;

		if (MemFS_Write(symbol, 1, length + 1, file) != length + 1)
			return -1;

		HL1_FindSymbolIndex(j, symbol);
		j++;
	}

	for (; j < count; j++)
	{
		if (j >= dictionaryCount || !dictionary[j])
			return -1;

		bytes = strlen(dictionary[j]) + 1;

		if (MemFS_Write(dictionary[j], 1, bytes, file) != bytes)
			return -1;

		HL1_FindSymbolIndex(j, dictionary[j]);
	}

	return j;
}

/*
======================
HL1_DecompressEntities
======================
*/
int HL1_DecompressEntities( MemFile* delta, MemFile* file, int count, int dictionaryCount,
	const hl1readentity_t* dictionary, unsigned short entityToken )
{
	unsigned char flags;
	unsigned short fieldSize;
	short length;
	char symbol[HL1_SYMBOL_LENGTH];
	int values[HL1_ENTITY_NUMERIC_FIELDS];
	int i, j, fields;

	if (!delta || !file || count < 0 || dictionaryCount < 0 || (dictionaryCount && !dictionary))
		return 0;

	for (i = 0; i < count; i++)
	{
		const hl1readentity_t* base = i < dictionaryCount ? &dictionary[i] : NULL;
		const char* name;

		if (MemFS_Read(&flags, 1, 1, delta) != 1)
			return 0;

		if (base)
		{
			values[0] = base->id;
			values[1] = base->location;
			values[2] = base->size;
			values[3] = base->flags;
			name = base->classname;
		}
		else
		{
			if ((flags & 31) != 31)
				return 0;

			name = "";
		}

		for (j = 0; j < HL1_ENTITY_NUMERIC_FIELDS; j++)
			if ((flags & (1 << j)) && MemFS_Read(&values[j], sizeof(values[j]), 1, delta) != sizeof(values[j]))
				return 0;

		if (flags & HL1_ENTITY_CLASSNAME)
		{
			if (MemFS_Read(&length, sizeof(length), 1, delta) != sizeof(length)
				|| length < 0 || length >= HL1_SYMBOL_LENGTH || MemFS_Read(symbol, 1, length, delta) != length)
				return 0;
			symbol[length] = 0;
			name = symbol;
		}

		fields = *name ? 1 : 0;

		for (j = 0; j < HL1_ENTITY_NUMERIC_FIELDS; j++)
			if (values[j])
				fields++;

		fieldSize = sizeof(fields);

		if (MemFS_Write(&fieldSize, sizeof(fieldSize), 1, file) != sizeof(fieldSize)
			|| MemFS_Write(&entityToken, sizeof(entityToken), 1, file) != sizeof(entityToken)
			|| MemFS_Write(&fields, sizeof(fields), 1, file) != sizeof(fields))
			return 0;

		for (j = 0; j < HL1_ENTITY_NUMERIC_FIELDS; j++)
		{
			if (!values[j])
				continue;

			if (MemFS_Write(&fieldSize, sizeof(fieldSize), 1, file) != sizeof(fieldSize)
				|| MemFS_Write(&g_HL1SymbolIndices[j], sizeof(g_HL1SymbolIndices[j]), 1, file) != sizeof(g_HL1SymbolIndices[j])
				|| MemFS_Write(&values[j], sizeof(values[j]), 1, file) != sizeof(values[j]))
				return 0;
		}

		if (*name)
		{
			fieldSize = strlen(name) + 1;

			if (MemFS_Write(&fieldSize, sizeof(fieldSize), 1, file) != sizeof(fieldSize)
				|| MemFS_Write(&g_HL1SymbolIndices[HL1_ENTITY_NUMERIC_FIELDS], sizeof(short), 1, file) != sizeof(short)
				|| MemFS_Write(name, 1, fieldSize, file) != fieldSize)
				return 0;
		}
	}

	return 1;
}

/*
========================
HL1_DecompressConnections
========================
*/
int HL1_DecompressConnections( MemFile* delta, MemFile* file )
{
	int bytes, position;

	if (!delta || !file || MemFS_Read(&bytes, sizeof(bytes), 1, delta) != sizeof(bytes) || bytes < 0)
		return 0;

	position = MemFS_Tell(delta);

	if (bytes > MemFS_Size(delta) - position)
		return 0;

	return !bytes || MemFS_Copy(delta, file, bytes) == position + bytes;
}

/*
================
HL1_FieldIsEmpty
================
*/
int HL1_FieldIsEmpty( const void* field, int bytes )
{
	const unsigned char* data = (const unsigned char*)field;
	int i;

	for (i = 0; i < bytes; i++)
		if (data[i])
			return 0;

	return 1;
}

/*
==============
HL1_WriteField
==============
*/
int HL1_WriteField( MemFile* file, unsigned short token, unsigned short size, const void* field )
{
	return MemFS_Write(&size, sizeof(size), 1, file) == sizeof(size)
		&& MemFS_Write(&token, sizeof(token), 1, file) == sizeof(token)
		&& MemFS_Write(field, 1, size, file) == size;
}

/*
========================
HL1_DecompressSaveHeader
========================
*/
int HL1_DecompressSaveHeader( MemFile* delta, MemFile* file, unsigned short headerToken,
	const hl1readheader_t& dictionary )
{
	hl1readheader_t header = dictionary;
	void* fields[HL1_HEADER_FIELDS] = {

		&header.skillLevel, &header.entityCount, &header.connectionCount, &header.lightStyleCount,
		&header.time, header.mapName, header.skyName, &header.skyColor[0], &header.skyColor[1],
		&header.skyColor[2], &header.skyVec[0], &header.skyVec[1], &header.skyVec[2]
	};

	unsigned short flags, size;
	short length;
	int i, count = 0;

	if (MemFS_Read(&flags, sizeof(flags), 1, delta) != sizeof(flags))
		return 0;

	for (i = 0; i < HL1_HEADER_FIELDS; i++)
	{
		if (i == HL1_HEADER_MAP_NAME || i == HL1_HEADER_SKY_NAME)
		{
			size = sizeof(header.mapName);

			if (flags & (1 << i))
			{
				memset(fields[i], 0, size);

				if (MemFS_Read(&length, sizeof(length), 1, delta) != sizeof(length)
					|| length <= 0 || length > size || MemFS_Read(fields[i], 1, length, delta) != length
					|| ((char*)fields[i])[length - 1])
					return 0;
			}
			else
			{
				if (!memchr(fields[i], 0, size))
					return 0;

				length = strlen((const char*)fields[i]) + 1;
				memset((char*)fields[i] + length, 0, size - length);
			}
		}
		else
		{
			size = 4;

			if ((flags & (1 << i)) && MemFS_Read(fields[i], size, 1, delta) != size)
				return 0;
		}

		if (!HL1_FieldIsEmpty(fields[i], size))
			count++;
	}

	if (!HL1_WriteField(file, headerToken, sizeof(count), &count))
		return 0;

	for (i = 0; i < HL1_HEADER_FIELDS; i++)
	{
		size = (i == HL1_HEADER_MAP_NAME || i == HL1_HEADER_SKY_NAME) ? sizeof(header.mapName) : 4;

		if (!HL1_FieldIsEmpty(fields[i], size)
			&& !HL1_WriteField(file, g_HL1SymbolIndices[HL1_HEADER_FIRST_SYMBOL + i], size, fields[i]))
			return 0;
	}

	return 1;
}

/*
========================
HL1_DecompressLightStyles
========================
*/
int HL1_DecompressLightStyles( MemFile* delta, MemFile* file, unsigned short lightToken,
	int dictionaryCount, const hl1readlight_t* dictionary )
{
	unsigned char flags, length;
	short count;
	int i, fields;

	if (dictionaryCount < 0 || (dictionaryCount && !dictionary)
		|| MemFS_Read(&count, sizeof(count), 1, delta) != sizeof(count) || count < 0)
		return 0;

	for (i = 0; i < count; i++)
	{
		hl1readlight_t light;

		if (MemFS_Read(&flags, 1, 1, delta) != 1)
			return 0;

		if (i < dictionaryCount)
			light = dictionary[i];
		else if ((flags & (HL1_LIGHT_INDEX | HL1_LIGHT_STYLE)) != (HL1_LIGHT_INDEX | HL1_LIGHT_STYLE))
			return 0;

		if ((flags & HL1_LIGHT_INDEX) && MemFS_Read(&light.index, 4, 1, delta) != 4)
			return 0;

		if (flags & HL1_LIGHT_STYLE)
		{
			memset(light.style, 0, sizeof(light.style));

			if (MemFS_Read(&length, 1, 1, delta) != 1 || !length || length > sizeof(light.style)
				|| MemFS_Read(light.style, 1, length, delta) != length || light.style[length - 1])
				return 0;
		}

		fields = 0;

		if (light.index)
			fields++;

		if (!HL1_FieldIsEmpty(light.style, sizeof(light.style)))
			fields++;

		if (!HL1_WriteField(file, lightToken, sizeof(fields), &fields))
			return 0;

		if (light.index && !HL1_WriteField(file, g_HL1SymbolIndices[HL1_LIGHT_FIRST_SYMBOL], 4, &light.index))
			return 0;

		if (!HL1_FieldIsEmpty(light.style, sizeof(light.style))
			&& !HL1_WriteField(file, g_HL1SymbolIndices[HL1_LIGHT_FIRST_SYMBOL + 1], sizeof(light.style), light.style))
			return 0;
	}

	return 1;
}

/*
=====================
HL1_DecompressRecords
=====================
*/
int HL1_DecompressRecords( MemFile* delta, MemFile* file, int dictionaryCount,
	const hl1readrecord_t* dictionary )
{
	unsigned char operation;
	unsigned short token;
	short baseIndex;
	hl1readfield_t fields[HL1_RECORD_FIELDS];
	hl1readfield_t field;
	int i, count, index;

	if (dictionaryCount < 0 || (dictionaryCount && !dictionary)
		|| MemFS_Read(&operation, 1, 1, delta) != 1)
		return 0;

	while (operation == HL1_DELTA_RECORD)
	{
		if (MemFS_Read(&baseIndex, 2, 1, delta) != 2 || baseIndex < -1 || baseIndex >= dictionaryCount)
			return 0;

		if (baseIndex == -1)
		{
			if (MemFS_Read(&token, 2, 1, delta) != 2)
				return 0;

			count = 0;
		}
		else
		{
			const hl1readrecord_t &base = dictionary[baseIndex];

			token = base.token;
			count = base.count;
			if (count)
				memcpy(fields, base.fields, count * sizeof(*fields));
		}

		while (1)
		{
			if (MemFS_Read(&operation, 1, 1, delta) != 1)
				return 0;

			if (operation >= HL1_DELTA_RECORD)
				break;

			if (!operation)
				continue;

			if (MemFS_Read(&field.token, 2, 1, delta) != 2)
				return 0;

			if (operation == HL1_DELTA_REMOVE)
			{
				index = HL1_FindRecordField(fields, count, field.token);
				if (index >= 0)
				{
					count--;
					memmove(&fields[index], &fields[index + 1], (count - index) * sizeof(*fields));
				}

				continue;
			}

			if (MemFS_Read(&field.size, 2, 1, delta) != 2 || field.size > SHRT_MAX
				|| field.size > MemFS_Size(delta) - MemFS_Tell(delta))
				return 0;
			field.data = (const unsigned char*)MemFS_Buffer(delta);
			field.reserved = 0;
			MemFS_Advance(delta, field.size);

			if (operation == HL1_DELTA_ADD)
			{
				if (count >= HL1_RECORD_FIELDS - 1)
					return 0;

				index = count++;
			}
			else
				index = HL1_FindRecordField(fields, count, field.token);

			if (index != -1)
				fields[index] = field;
		}

		if (!HL1_WriteField(file, token, sizeof(count), &count))
			return 0;

		for (i = 0; i < count; i++)
			if (!HL1_WriteField(file, fields[i].token, fields[i].size, fields[i].data))
				return 0;
	}

	return operation == HL1_DELTA_END;
}

/*
==================
HL1_DecompressFile
==================
*/
int HL1_DecompressFile( const char* name, const hl1read_t& dictionary, const char* dest )
{
	MemFile* delta, *file;
	int dataSize, tableCount, symbolCount, symbolSize, result;

	MemFS_Decompress(name, "UnzipTmp.sdj");
	delta = MemFS_Open("UnzipTmp.sdj", "rb");
	if (!delta)
		return 0;

	result = 0;
	file = MemFS_Open(dest, "wb");
	if (file)
	{
		HL1_ResetSymbolIndices();
		result = MemFS_Read(&dataSize, 4, 1, delta) == 4 && dataSize > 0
			&& MemFS_Read(&tableCount, 4, 1, delta) == 4 && tableCount >= 0
			&& MemFS_Read(&symbolCount, 4, 1, delta) == 4 && symbolCount >= 0
			&& MemFS_Read(&symbolSize, 4, 1, delta) == 4 && symbolSize >= symbolCount
			&& MemFS_Write(&dictionary.ident, 4, 1, file) == 4
			&& MemFS_Write(&dictionary.version, 4, 1, file) == 4
			&& MemFS_Write(&dataSize, 4, 1, file) == 4
			&& MemFS_Write(&tableCount, 4, 1, file) == 4
			&& MemFS_Write(&symbolCount, 4, 1, file) == 4
			&& MemFS_Write(&symbolSize, 4, 1, file) == 4
			&& HL1_DecompressSymbols(delta, file, symbolCount, dictionary.symbolCount, dictionary.symbols) == symbolCount
			&& HL1_DecompressEntities(delta, file, tableCount, dictionary.tableCount,
				dictionary.entities, dictionary.entityToken)
			&& HL1_DecompressSaveHeader(delta, file, dictionary.headerToken, dictionary.header)
			&& HL1_DecompressConnections(delta, file)
			&& HL1_DecompressLightStyles(delta, file, dictionary.lightToken,
				dictionary.header.lightStyleCount, dictionary.lights)
			&& HL1_DecompressRecords(delta, file, dictionary.recordCount, dictionary.records);
		MemFS_Close(file);

		if (!result)
			MemFS_Remove(dest);
	}

	MemFS_Close(delta);
	MemFS_Remove("UnzipTmp.sdj");

	if (result)
		MemFS_Compress(dest, 5);

	return result && MemFS_Exists(dest);
}

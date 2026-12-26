#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include "HL1Compress.h"
#include "MemFileSystem.h"
#include "Jade/Memory.h"

/*
===================
HL1_CompressSymbols
===================
*/
int HL1_CompressSymbols( MemFile* file, int count, const char* const* symbols,
	int dictionaryCount, const char* const* dictionary )
{
	int i, total;
	int* matches;
	short changed, index, length;

	if (!file || count < 0 || count > SHRT_MAX || (count && !symbols) || dictionaryCount < 0
		|| (dictionaryCount && !dictionary))
		return 0;

	matches = (int*)calloc(count, sizeof(*matches));

	if (count && !matches)
		return 0;

	changed = 0;

	for (i = 0; i < count; i++)
	{
		if (!symbols[i] || strlen(symbols[i]) >= HL1_SYMBOL_LENGTH)
		{
			free(matches);
			return 0;
		}

		if (i < dictionaryCount && dictionary[i] && !strcmp(dictionary[i], symbols[i]))
			matches[i] = 1;
		else
			changed++;
	}

	if (MemFS_Write(&changed, sizeof(changed), 1, file) != sizeof(changed))
	{
		free(matches);
		return 0;
	}

	total = sizeof(changed);

	for (i = 0; i < count; i++)
	{
		if (matches[i])
			continue;

		index = i;
		length = strlen(symbols[i]);

		if (MemFS_Write(&index, sizeof(index), 1, file) != sizeof(index)
			|| MemFS_Write(&length, sizeof(length), 1, file) != sizeof(length)
			|| (length && MemFS_Write(symbols[i], 1, length, file) != length))
		{
			free(matches);
			return 0;
		}

		total += sizeof(index) + sizeof(length) + length;
	}

	free(matches);
	return total;
}

/*
====================
HL1_CompressEntities
====================
*/
int HL1_CompressEntities( MemFile* file, int count, const hl1readentity_t* entities,
	int dictionaryCount, const hl1readentity_t* dictionary )
{
	unsigned char flags;
	short length;
	int i, j, total;

	if (!file || count < 0 || (count && !entities) || dictionaryCount < 0
		|| (dictionaryCount && !dictionary))
		return 0;

	total = 0;

	for (i = 0; i < count; i++)
	{
		const hl1readentity_t &entity = entities[i];
		const hl1readentity_t* base = i < dictionaryCount ? &dictionary[i] : NULL;
		int values[HL1_ENTITY_NUMERIC_FIELDS] = {entity.id, entity.location, entity.size, entity.flags};

		if (base)
		{
			flags = 0;

			if (entity.id != base->id)
				flags |= 1;

			if (entity.location != base->location)
				flags |= 2;

			if (entity.size != base->size)
				flags |= 4;

			if (entity.flags != base->flags)
				flags |= 8;

			if (strcmp(entity.classname, base->classname))
				flags |= HL1_ENTITY_CLASSNAME;
		}
		else
			flags = 0xff;

		if (MemFS_Write(&flags, 1, 1, file) != 1)
			return 0;

		total++;

		for (j = 0; j < HL1_ENTITY_NUMERIC_FIELDS; j++)
		{
			if (flags & (1 << j))
			{
				if (MemFS_Write(&values[j], sizeof(values[j]), 1, file) != sizeof(values[j]))
					return 0;

				total += sizeof(values[j]);
			}
		}

		if (flags & HL1_ENTITY_CLASSNAME)
		{
			if (strlen(entity.classname) >= HL1_SYMBOL_LENGTH)
				return 0;

			length = strlen(entity.classname);

			if (MemFS_Write(&length, sizeof(length), 1, file) != sizeof(length)
				|| MemFS_Write(entity.classname, 1, length, file) != length)
				return 0;
			total += 3;
		}
	}

	return total;
}

/*
=======================
HL1_CompressConnections
=======================
*/
int HL1_CompressConnections( MemFile* file, int bytes, const void* data )
{
	if (!file || bytes < 0 || (bytes && !data))
		return 0;

	if (MemFS_Write(&bytes, sizeof(bytes), 1, file) != sizeof(bytes))
		return 0;

	return !bytes || MemFS_Write(data, bytes, 1, file) == bytes;
}

/*
======================
HL1_CompressSaveHeader
======================
*/
int HL1_CompressSaveHeader( MemFile* file, const hl1readheader_t& header, const hl1readheader_t& dictionary )
{
	unsigned short flags = 0;
	short length;
	int i;
	const void* fields[HL1_HEADER_FIELDS] = {

		&header.skillLevel, &header.entityCount, &header.connectionCount, &header.lightStyleCount,
		&header.time, header.mapName, header.skyName, &header.skyColor[0], &header.skyColor[1],
		&header.skyColor[2], &header.skyVec[0], &header.skyVec[1], &header.skyVec[2]
	};

	const void* base[HL1_HEADER_FIELDS] = {
		&dictionary.skillLevel, &dictionary.entityCount, &dictionary.connectionCount, &dictionary.lightStyleCount,
		&dictionary.time, dictionary.mapName, dictionary.skyName, &dictionary.skyColor[0], &dictionary.skyColor[1],
		&dictionary.skyColor[2], &dictionary.skyVec[0], &dictionary.skyVec[1], &dictionary.skyVec[2]
	};

	if (!memchr(header.mapName, 0, sizeof(header.mapName))
		|| !memchr(header.skyName, 0, sizeof(header.skyName))
		|| !memchr(dictionary.mapName, 0, sizeof(dictionary.mapName))
		|| !memchr(dictionary.skyName, 0, sizeof(dictionary.skyName)))
		return 0;

	for (i = 0; i < HL1_HEADER_FIELDS; i++)
	{
		if (i == HL1_HEADER_MAP_NAME || i == HL1_HEADER_SKY_NAME)
		{
			if (strcmp((const char*)fields[i], (const char*)base[i]))
				flags |= 1 << i;
		}
		else if (memcmp(fields[i], base[i], 4))
			flags |= 1 << i;
	}

	if (MemFS_Write(&flags, sizeof(flags), 1, file) != sizeof(flags))
		return 0;

	for (i = 0; i < HL1_HEADER_FIELDS; i++)
	{
		if (!(flags & (1 << i)))
			continue;

		if (i == HL1_HEADER_MAP_NAME || i == HL1_HEADER_SKY_NAME)
		{
			length = strlen((const char*)fields[i]) + 1;

			if (MemFS_Write(&length, sizeof(length), 1, file) != sizeof(length)
				|| MemFS_Write(fields[i], 1, length, file) != length)
				return 0;
		}
		else if (MemFS_Write(fields[i], 4, 1, file) != 4)
			return 0;
	}

	return 1;
}

/*
=======================
HL1_CompressLightStyles
=======================
*/
int HL1_CompressLightStyles( MemFile* file, int count, const hl1readlight_t* lights,
	int dictionaryCount, const hl1readlight_t* dictionary )
{
	unsigned char flags, length;
	short lightCount;
	int i;

	if (count < 0 || count > SHRT_MAX || (count && !lights) || dictionaryCount < 0
		|| (dictionaryCount && !dictionary))
		return 0;

	lightCount = count;

	if (MemFS_Write(&lightCount, sizeof(lightCount), 1, file) != sizeof(lightCount))
		return 0;

	for (i = 0; i < count; i++)
	{
		if (!memchr(lights[i].style, 0, sizeof(lights[i].style))
			|| (i < dictionaryCount && !memchr(dictionary[i].style, 0, sizeof(dictionary[i].style))))
			return 0;

		flags = 0;

		if (i >= dictionaryCount || lights[i].index != dictionary[i].index)
			flags |= HL1_LIGHT_INDEX;

		if (i >= dictionaryCount || strcmp(lights[i].style, dictionary[i].style))
			flags |= HL1_LIGHT_STYLE;

		if (MemFS_Write(&flags, 1, 1, file) != 1)
			return 0;

		if ((flags & HL1_LIGHT_INDEX) && MemFS_Write(&lights[i].index, 4, 1, file) != 4)
			return 0;

		if (flags & HL1_LIGHT_STYLE)
		{
			length = strlen(lights[i].style) + 1;

			if (MemFS_Write(&length, 1, 1, file) != 1
				|| MemFS_Write(lights[i].style, 1, length, file) != length)
				return 0;
		}
	}

	return 1;
}

/*
===================
HL1_FindRecordField
===================
*/
int HL1_FindRecordField( const hl1readfield_t* fields, int count, unsigned short token )
{
	int i;

	for (i = 0; i < count; i++)
		if (fields[i].token == token)
			return i;

	return -1;
}

/*
===================
HL1_RecordDeltaSize
===================
*/
int HL1_RecordDeltaSize( const hl1readrecord_t& record, const hl1readrecord_t& dictionary )
{
	unsigned char matched[HL1_RECORD_FIELDS];
	const hl1readfield_t* field;
	int i, index, size;

	size = 0;
	memset(matched, 0, record.count);

	for (i = 0; i < dictionary.count; i++)
	{
		index = HL1_FindRecordField(record.fields, record.count, dictionary.fields[i].token);
		if (index == -1)
		{
			size += 3;
			continue;
		}

		matched[index] = 1;
		field = &record.fields[index];
		if (field->size == dictionary.fields[i].size && field->size
			&& memcmp(field->data, dictionary.fields[i].data, field->size))
			size += 5 + field->size;
	}

	for (i = 0; i < record.count; i++)
		if (!matched[i])
			size += 5 + record.fields[i].size;

	return size;
}

/*
========================
HL1_FindDictionaryRecord
========================
*/
int HL1_FindDictionaryRecord( const hl1readrecord_t& record, int current,
	int dictionaryCount, const hl1readrecord_t* dictionary )
{
	int first, index, best, bestSize, size;

	if (!dictionaryCount || record.token == HL1_RECORD_EXPLICIT_TOKEN)
		return -1;

	first = current < dictionaryCount ? current : 0;
	index = first;
	best = -1;
	bestSize = INT_MAX;

	do
	{
		if (dictionary[index].token == record.token && (!record.classname
			|| (dictionary[index].classname && !strcmp(record.classname, dictionary[index].classname))))
		{
			size = HL1_RecordDeltaSize(record, dictionary[index]);
			if (size < bestSize)
			{
				best = index;
				bestSize = size;

				if (size < 4)
					break;
			}
		}

		index++;

		if (index == dictionaryCount)
			index = 0;
	} while (index != first);

	return best;
}

/*
====================
HL1_WriteRecordDelta
====================
*/
int HL1_WriteRecordDelta( MemFile* file, unsigned char operation, const hl1readfield_t& field )
{
	if (MemFS_Write(&operation, 1, 1, file) != 1 || MemFS_Write(&field.token, 2, 1, file) != 2)
		return 0;

	if (operation == HL1_DELTA_REMOVE)
		return 3;

	if (MemFS_Write(&field.size, 2, 1, file) != 2
		|| (field.size && MemFS_Write(field.data, 1, field.size, file) != field.size))
		return 0;
	return 5 + field.size;
}

/*
===================
HL1_CompressRecords
===================
*/
int HL1_CompressRecords( MemFile* file, int count, const hl1readrecord_t* records,
	int dictionaryCount, const hl1readrecord_t* dictionary )
{
	unsigned char operation;
	unsigned char matched[HL1_RECORD_FIELDS];
	short baseIndex;
	int i, j, index, bytes, total;

	if (count < 0 || (count && !records) || dictionaryCount < 0 || dictionaryCount > SHRT_MAX
		|| (dictionaryCount && !dictionary))
		return 0;

	total = 0;

	for (i = 0; i < count; i++)
	{
		const hl1readrecord_t &record = records[i];

		baseIndex = HL1_FindDictionaryRecord(record, i, dictionaryCount, dictionary);
		operation = HL1_DELTA_RECORD;

		if (MemFS_Write(&operation, 1, 1, file) != 1 || MemFS_Write(&baseIndex, 2, 1, file) != 2)
			return 0;

		total += 3;
		memset(matched, 0, record.count);

		if (baseIndex == -1)
		{
			if (MemFS_Write(&record.token, 2, 1, file) != 2)
				return 0;

			total += 2;
		}
		else
		{
			const hl1readrecord_t &base = dictionary[baseIndex];

			for (j = 0; j < base.count; j++)
			{
				const hl1readfield_t &field = base.fields[j];

				index = HL1_FindRecordField(record.fields, record.count, field.token);
				if (index == -1)
					bytes = HL1_WriteRecordDelta(file, HL1_DELTA_REMOVE, field);
				else
				{
					const hl1readfield_t &current = record.fields[index];

					matched[index] = 1;

					if (current.size == field.size && (!current.size
						|| !memcmp(current.data, field.data, field.size)))
						continue;
					bytes = HL1_WriteRecordDelta(file, HL1_DELTA_REPLACE, current);
				}

				if (!bytes)
					return 0;

				total += bytes;
			}
		}

		for (j = 0; j < record.count; j++)
		{
			if (matched[j])
				continue;

			bytes = HL1_WriteRecordDelta(file, HL1_DELTA_ADD, record.fields[j]);
			if (!bytes)
				return 0;

			total += bytes;
		}
	}

	operation = HL1_DELTA_END;
	return MemFS_Write(&operation, 1, 1, file) == 1 ? total + 1 : 0;
}

/*
================
HL1_CompressFile
================
*/
int HL1_CompressFile( const hl1read_t& save, const hl1read_t& dictionary, const char* name )
{
	MemFile* file;
	int result;

	if (save.ident != dictionary.ident || save.version != dictionary.version)
		return 0;

	file = MemFS_Open(name, "wb");
	if (!file)
		return 0;

	result = MemFS_Write(&save.dataSize, 4, 1, file) == 4
		&& MemFS_Write(&save.tableCount, 4, 1, file) == 4
		&& MemFS_Write(&save.symbolCount, 4, 1, file) == 4
		&& MemFS_Write(&save.symbolSize, 4, 1, file) == 4
		&& HL1_CompressSymbols(file, save.symbolCount, save.symbols, dictionary.symbolCount, dictionary.symbols)
		&& (!save.tableCount || HL1_CompressEntities(file, save.tableCount, save.entities,
			dictionary.tableCount, dictionary.entities))
		&& HL1_CompressSaveHeader(file, save.header, dictionary.header)
		&& HL1_CompressConnections(file, save.connectionSize, save.connectionData)
		&& HL1_CompressLightStyles(file, save.header.lightStyleCount, save.lights,
			dictionary.header.lightStyleCount, dictionary.lights)
		&& HL1_CompressRecords(file, save.recordCount, save.records, dictionary.recordCount, dictionary.records);
	MemFS_Close(file);

	if (result)
		MemFS_Compress(name, 9);
	else
		MemFS_Remove(name);

	return result && MemFS_Exists(name);
}

#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include "HL1Read.h"
#include "MemFileSystem.h"
#include "common.h"
#include "Jade/Memory.h"

#define HL1READ_IDENT ('V' | ('A' << 8) | ('L' << 16) | ('V' << 24))

typedef struct
{
	unsigned char* position;
	unsigned char* end;

	char** symbols;
	int symbolCount;
} hl1readcursor_t;

typedef struct
{
	unsigned short token;
	unsigned short size;
	unsigned char* data;
	const char* name;
} hl1wirefield_t;

/*
===============
HL1Read_ReadInt
===============
*/
int HL1Read_ReadInt( MemFile* file, int* value )
{
	unsigned char data[4];

	if (MemFS_Read(data, sizeof(data), 1, file) != sizeof(data))
		return 0;

	*value = CD_ReadWord(data);
	return 1;
}

/*
===============
HL1Read_Symbols
===============
*/
int HL1Read_Symbols( hl1read_t* save )
{
	char* p = save->symbolData;
	int remaining = save->symbolSize;
	int i;

	for (i = 0; i < save->symbolCount; i++)
	{
		char* end = (char*)memchr(p, 0, remaining);

		if (!end)
			return 0;

		save->symbols[i] = p;
		remaining -= end + 1 - p;
		p = end + 1;
	}

	return 1;
}

/*
=============
HL1Read_Field
=============
*/
int HL1Read_Field( hl1readcursor_t* cursor, hl1wirefield_t* field )
{
	unsigned char* p = cursor->position;

	if (cursor->end - p < 4)
		return 0;

	field->size = p[0] | p[1] << 8;
	field->token = p[2] | p[3] << 8;
	p += 4;

	if (cursor->end - p < field->size || field->token >= cursor->symbolCount)
		return 0;

	field->data = p;
	field->name = cursor->symbols[field->token];
	cursor->position = p + field->size;
	return 1;
}

/*
=============
HL1Read_Group
=============
*/
int HL1Read_Group( hl1readcursor_t* cursor, unsigned short* token, int* count )
{
	hl1wirefield_t field;
	unsigned int length;

	if (!HL1Read_Field(cursor, &field) || field.size != 4)
		return 0;

	length = CD_ReadWord(field.data);
	if (length > (unsigned int)((cursor->end - cursor->position) / 4))
		return 0;

	*token = field.token;
	*count = length;
	return 1;
}

/*
============
HL1Read_Copy
============
*/
void HL1Read_Copy( void* dest, int capacity, const hl1wirefield_t& field )
{
	if (field.size <= capacity)
		memcpy(dest, field.data, field.size);
}

/*
================
HL1Read_Entities
================
*/
int HL1Read_Entities( hl1readcursor_t* cursor, hl1read_t* save )
{
	unsigned char* start = cursor->position;
	hl1wirefield_t field;
	int i, j, count;

	for (i = 0; i < save->tableCount; i++)
	{
		hl1readentity_t* entity = &save->entities[i];

		if (!HL1Read_Group(cursor, &save->entityToken, &count))
			return 0;

		memset(entity, 0, sizeof(*entity));
		entity->classname = "";

		for (j = 0; j < count; j++)
		{
			if (!HL1Read_Field(cursor, &field))
				return 0;

			switch (*field.name)
			{
			case 'i': HL1Read_Copy(&entity->id, sizeof(entity->id), field); break;
			case 'l': HL1Read_Copy(&entity->location, sizeof(entity->location), field); break;
			case 's': HL1Read_Copy(&entity->size, sizeof(entity->size), field); break;
			case 'f': HL1Read_Copy(&entity->flags, sizeof(entity->flags), field); break;
			case 'c': entity->classname = (const char*)field.data; break;
			}
		}
	}

	save->tableSize = cursor->position - start;
	return 1;
}

/*
==============
HL1Read_Header
==============
*/
int HL1Read_Header( hl1readcursor_t* cursor, hl1read_t* save )
{
	hl1readheader_t* header = &save->header;
	unsigned char* start = cursor->position;
	hl1wirefield_t field;
	int i, count;

	if (!HL1Read_Group(cursor, &save->headerToken, &count))
		return 0;

	memset(header, 0, sizeof(*header));

	for (i = 0; i < count; i++)
	{
		if (!HL1Read_Field(cursor, &field))
			return 0;

		if (strlen(field.name) < 3)
			continue;

		switch (field.name[2])
		{
		case 'v': HL1Read_Copy(&header->saveId, sizeof(header->saveId), field); break;
		case 'r': HL1Read_Copy(&header->version, sizeof(header->version), field); break;
		case 'i': HL1Read_Copy(&header->skillLevel, sizeof(header->skillLevel), field); break;
		case 't': HL1Read_Copy(&header->entityCount, sizeof(header->entityCount), field); break;
		case 'n': HL1Read_Copy(&header->connectionCount, sizeof(header->connectionCount), field); break;
		case 'g': HL1Read_Copy(&header->lightStyleCount, sizeof(header->lightStyleCount), field); break;
		case 'm': HL1Read_Copy(&header->time, sizeof(header->time), field); break;
		case 'p': HL1Read_Copy(header->mapName, sizeof(header->mapName), field); break;
		case 'y':
			if (field.name[3] == 'N')
				HL1Read_Copy(header->skyName, sizeof(header->skyName), field);
			else if (field.name[3] == 'C' && strlen(field.name) > 9)
			{
				switch (field.name[9])
				{
				case 'r': HL1Read_Copy(&header->skyColor[0], sizeof(float), field); break;
				case 'g': HL1Read_Copy(&header->skyColor[1], sizeof(float), field); break;
				case 'b': HL1Read_Copy(&header->skyColor[2], sizeof(float), field); break;
				}
			}
			else if (field.name[3] == 'V' && strlen(field.name) > 7)
			{
				switch (field.name[7])
				{
				case 'x': HL1Read_Copy(&header->skyVec[0], sizeof(float), field); break;
				case 'y': HL1Read_Copy(&header->skyVec[1], sizeof(float), field); break;
				case 'z': HL1Read_Copy(&header->skyVec[2], sizeof(float), field); break;
				}
			}

			break;
		}
	}

	save->headerSize = cursor->position - start;
	return 1;
}

/*
===================
HL1Read_Connections
===================
*/
int HL1Read_Connections( hl1readcursor_t* cursor, hl1read_t* save )
{
	hl1wirefield_t field;
	int i, j, count;

	save->connectionData = cursor->position;

	for (i = 0; i < save->header.connectionCount; i++)
	{
		hl1readconnection_t* connection = &save->connections[i];

		if (!HL1Read_Group(cursor, &save->connectionToken, &count))
			return 0;

		memset(connection, 0, sizeof(*connection));

		for (j = 0; j < count; j++)
		{
			if (!HL1Read_Field(cursor, &field))
				return 0;

			switch (*field.name)
			{
			case 'm': HL1Read_Copy(connection->mapName, sizeof(connection->mapName), field); break;
			case 'l': HL1Read_Copy(connection->landmarkName, sizeof(connection->landmarkName), field); break;
			case 'p': HL1Read_Copy(&connection->pentLandmark, sizeof(connection->pentLandmark), field); break;
			case 'v': HL1Read_Copy(connection->vecLandmarkOrigin, sizeof(connection->vecLandmarkOrigin), field); break;
			}
		}
	}

	save->connectionSize = cursor->position - save->connectionData;
	return 1;
}

/*
==============
HL1Read_Lights
==============
*/
int HL1Read_Lights( hl1readcursor_t* cursor, hl1read_t* save )
{
	unsigned char* start = cursor->position;
	hl1wirefield_t field;
	int i, j, count;

	for (i = 0; i < save->header.lightStyleCount; i++)
	{
		hl1readlight_t* light = &save->lights[i];

		if (!HL1Read_Group(cursor, &save->lightToken, &count))
			return 0;

		memset(light, 0, sizeof(*light));

		for (j = 0; j < count; j++)
		{
			if (!HL1Read_Field(cursor, &field))
				return 0;

			if (*field.name == 'i')
				HL1Read_Copy(&light->index, sizeof(light->index), field);
			else if (*field.name == 's')
				HL1Read_Copy(light->style, sizeof(light->style), field);
		}
	}

	save->lightSize = cursor->position - start;
	return 1;
}

/*
=================
HL1Read_SkipGroup
=================
*/
int HL1Read_SkipGroup( hl1readcursor_t* cursor, int* count )
{
	unsigned short token;
	hl1wirefield_t field;
	int i;

	if (!HL1Read_Group(cursor, &token, count))
		return 0;

	for (i = 0; i < *count; i++)
	{
		if (!HL1Read_Field(cursor, &field))
			return 0;
	}

	return 1;
}

/*
===============
HL1Read_Records
===============
*/
int HL1Read_Records( hl1readcursor_t* cursor, hl1read_t* save )
{
	unsigned char* start = cursor->position;
	hl1wirefield_t field;
	int i, j, count, used;

	used = 0;

	for (i = 0; i < save->recordCount; i++)
	{
		hl1readrecord_t* record = &save->records[i];

		if (!HL1Read_Group(cursor, &record->token, &count))
			return 0;

		record->count = count;
		record->classname = NULL;
		record->fields = save->fields ? save->fields + used : NULL;

		for (j = 0; j < count; j++)
		{
			if (!HL1Read_Field(cursor, &field))
				return 0;

			record->fields[j].token = field.token;
			record->fields[j].size = field.size;
			record->fields[j].data = field.data;

			if (!strcmp(field.name, "classname"))
				record->classname = (const char*)field.data;
		}

		used += count;
	}

	save->recordSize = cursor->position - start;
	return 1;
}

/*
=============
HL1Read_Array
=============
*/
void* HL1Read_Array( int count, unsigned int size )
{
	if (count <= 0 || (unsigned int)count > INT_MAX / size)
		return NULL;

	return malloc(count * size);
}

/*
============
HL1Read_Data
============
*/
int HL1Read_Data( hl1read_t* save )
{
	hl1readcursor_t cursor, scan;
	int fields, count;

	cursor.position = save->data;
	cursor.end = save->data + save->dataSize;
	cursor.symbols = save->symbols;
	cursor.symbolCount = save->symbolCount;

	if (save->tableCount < 0 || save->tableCount > save->dataSize / 8)
		return 0;

	save->entities = (hl1readentity_t*)HL1Read_Array(save->tableCount, sizeof(*save->entities));

	if ((save->tableCount && !save->entities) || !HL1Read_Entities(&cursor, save) || !HL1Read_Header(&cursor, save))
		return 0;

	if (save->header.connectionCount < 0 || save->header.lightStyleCount < 0
		|| save->header.connectionCount > (cursor.end - cursor.position) / 8
		|| save->header.lightStyleCount > (cursor.end - cursor.position) / 8 - save->header.connectionCount)
		return 0;
	save->connections = (hl1readconnection_t*)HL1Read_Array(save->header.connectionCount, sizeof(*save->connections));
	save->lights = (hl1readlight_t*)HL1Read_Array(save->header.lightStyleCount, sizeof(*save->lights));

	if ((save->header.connectionCount && !save->connections) || (save->header.lightStyleCount && !save->lights)
		|| !HL1Read_Connections(&cursor, save) || !HL1Read_Lights(&cursor, save))
		return 0;

	fields = 0;
	scan = cursor;

	while (scan.position < scan.end)
	{
		if (!HL1Read_SkipGroup(&scan, &count))
			return 0;

		save->recordCount++;
		fields += count;
	}

	save->records = (hl1readrecord_t*)HL1Read_Array(save->recordCount, sizeof(*save->records));
	save->fields = (hl1readfield_t*)HL1Read_Array(fields, sizeof(*save->fields));

	if ((save->recordCount && !save->records) || (fields && !save->fields))
		return 0;

	return HL1Read_Records(&cursor, save);
}

/*
============
HL1Read_Read
============
*/
int HL1Read_Read( const char* name, hl1read_t* save )
{
	MemFile* file;
	int ident, result;

	memset(save, 0, sizeof(*save));
	file = MemFS_Open(name, "rb");
	if (!file)
		return 0;

	result = 0;

	if (HL1Read_ReadInt(file, &ident) && ident == HL1READ_IDENT
		&& HL1Read_ReadInt(file, &save->version) && HL1Read_ReadInt(file, &save->dataSize)
		&& HL1Read_ReadInt(file, &save->tableCount) && HL1Read_ReadInt(file, &save->symbolCount)
		&& HL1Read_ReadInt(file, &save->symbolSize)
		&& save->symbolSize >= 0 && save->symbolSize <= MemFS_Size(file) - MemFS_Tell(file)
		&& save->symbolCount >= 0 && save->symbolCount <= save->symbolSize
		&& save->dataSize > 0 && save->dataSize <= MemFS_Size(file) - MemFS_Tell(file) - save->symbolSize)
	{
		save->ident = ident;
		save->symbolData = (char*)HL1Read_Array(save->symbolSize, 1);
		save->symbols = (char**)HL1Read_Array(save->symbolCount, sizeof(*save->symbols));

		if ((!save->symbolSize || (save->symbolData && MemFS_Read(save->symbolData, save->symbolSize, 1, file) == save->symbolSize))
			&& (!save->symbolCount || (save->symbols && HL1Read_Symbols(save))))
		{
			save->data = (unsigned char*)MemFS_Buffer(file);
			result = HL1Read_Data(save);
		}
	}

	MemFS_Close(file);

	if (!result)
	{
		HL1Read_Free(save);
		memset(save, 0, sizeof(*save));
	}

	return result;
}

/*
============
HL1Read_Free
============
*/
void HL1Read_Free( hl1read_t* save )
{
	free(save->symbolData);
	free(save->symbols);
	free(save->entities);
	free(save->connections);
	free(save->lights);
	free(save->fields);
	free(save->records);
}

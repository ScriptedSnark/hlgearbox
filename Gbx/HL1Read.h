#ifndef HL1READ_H
#define HL1READ_H

typedef struct
{
	int id;
	int location;
	int size;
	int flags;
	const char* classname;
} hl1readentity_t;

typedef struct
{
	int saveId;
	int version;
	int skillLevel;
	int entityCount;
	int connectionCount;
	int lightStyleCount;
	float time;
	char mapName[32];
	char skyName[32];
	float skyColor[3];
	float skyVec[3];
} hl1readheader_t;

typedef struct
{
	char mapName[32];
	char landmarkName[32];
	int pentLandmark;
	float vecLandmarkOrigin[3];
} hl1readconnection_t;

typedef struct
{
	int index;
	char style[64];
} hl1readlight_t;

typedef struct
{
	unsigned short token;
	unsigned short size;
	const unsigned char* data;
	int reserved;
} hl1readfield_t;

typedef struct
{
	unsigned short token;
	const char* classname;
	unsigned char count;
	hl1readfield_t* fields;
} hl1readrecord_t;

typedef struct
{
	unsigned int ident;
	int version;
	unsigned short entityToken;
	int tableCount;
	int tableSize;
	hl1readentity_t* entities;
	char* symbolData;
	char** symbols;
	int symbolCount;
	int symbolSize;
	unsigned char* data;
	int dataSize;
	unsigned short headerToken;
	hl1readheader_t header;
	int headerSize;
	unsigned short connectionToken;
	hl1readconnection_t* connections;
	int connectionSize;
	unsigned char* connectionData;
	unsigned short lightToken;
	hl1readlight_t* lights;
	int lightSize;
	int recordCount;
	hl1readfield_t* fields;
	hl1readrecord_t* records;
	int recordSize;
} hl1read_t;

int HL1Read_Read( const char* name, hl1read_t* save );
void HL1Read_Free( hl1read_t* save );

#endif

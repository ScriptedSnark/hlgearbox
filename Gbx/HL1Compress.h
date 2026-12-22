#ifndef HL1COMPRESS_H
#define HL1COMPRESS_H

#ifdef __cplusplus
extern "C" {
#endif

void HL1_Compress( const char* directory, const char* map );
void HL1_Decompress( const char* directory, const char* map );

#ifdef __cplusplus
}

#define HL1_SYMBOL_FIELD_COUNT 24
#define HL1_SYMBOL_LENGTH 256
#define HL1_ENTITY_NUMERIC_FIELDS 4
#define HL1_ENTITY_CLASSNAME (1 << 4)
#define HL1_HEADER_FIELDS 13
#define HL1_HEADER_FIRST_SYMBOL 5
#define HL1_HEADER_MAP_NAME 5
#define HL1_HEADER_SKY_NAME 6
#define HL1_LIGHT_INDEX (1 << 0)
#define HL1_LIGHT_STYLE (1 << 1)
#define HL1_LIGHT_FIRST_SYMBOL 22
#define HL1_RECORD_FIELDS 256
#define HL1_RECORD_EXPLICIT_TOKEN 2598

enum
{
	HL1_DELTA_REPLACE = 1,
	HL1_DELTA_REMOVE,
	HL1_DELTA_ADD,
	HL1_DELTA_RECORD,
	HL1_DELTA_END
};

#include "HL1Read.h"

struct MemFile;

extern short g_HL1SymbolIndices[HL1_SYMBOL_FIELD_COUNT];

void HL1_InitDictionaries( void );
void HL1_ReloadDictionaries( void );
int HL1_CompressFile( const hl1read_t &save, const hl1read_t &dictionary, const char* name );
int HL1_DecompressFile( const char* name, const hl1read_t &dictionary, const char* dest );
void HL1_ResetSymbolIndices( void );
void HL1_FindSymbolIndex( short index, const char* symbol );
int HL1_CompressSymbols( MemFile* file, int count, const char* const* symbols,
	int dictionaryCount, const char* const* dictionary );
int HL1_DecompressSymbols( MemFile* delta, MemFile* file, int count, int dictionaryCount,
	const char* const* dictionary );

int HL1_CompressEntities( MemFile* file, int count, const hl1readentity_t* entities,
	int dictionaryCount, const hl1readentity_t* dictionary );
int HL1_DecompressEntities( MemFile* delta, MemFile* file, int count, int dictionaryCount,
	const hl1readentity_t* dictionary, unsigned short entityToken );

int HL1_CompressConnections( MemFile* file, int bytes, const void* data );
int HL1_DecompressConnections( MemFile* delta, MemFile* file );

int HL1_CompressSaveHeader( MemFile* file, const hl1readheader_t &header, const hl1readheader_t &dictionary );
int HL1_DecompressSaveHeader( MemFile* delta, MemFile* file, unsigned short headerToken,
	const hl1readheader_t &dictionary );
int HL1_CompressLightStyles( MemFile* file, int count, const hl1readlight_t* lights,
	int dictionaryCount, const hl1readlight_t* dictionary );
int HL1_DecompressLightStyles( MemFile* delta, MemFile* file, unsigned short lightToken,
	int dictionaryCount, const hl1readlight_t* dictionary );

int HL1_FindRecordField( const hl1readfield_t* fields, int count, unsigned short token );
int HL1_CompressRecords( MemFile* file, int count, const hl1readrecord_t* records,
	int dictionaryCount, const hl1readrecord_t* dictionary );
int HL1_DecompressRecords( MemFile* delta, MemFile* file, int dictionaryCount,
	const hl1readrecord_t* dictionary );

#endif // __cplusplus

#endif

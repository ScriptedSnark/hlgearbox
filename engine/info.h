// info.h - Handles info key buffer keyvalues
#ifndef INFO_H
#define INFO_H

#define	MAX_SERVERINFO_STRING	512

#ifdef __cplusplus
extern "C" {
#endif

char* Info_Serverinfo( void );

void Info_SetValueForStarKey( char* s, const char* key, const char* value, int maxsize );
// userinfo functions
const char* Info_ValueForKey( const char* s, const char* key );
void Info_RemoveKey( char* s, const char* key );
void Info_RemovePrefixedKeys( char* start, char prefix );
void Info_SetValueForKey( char* s, const char* key, const char* value, int maxsize );
void Info_Print( const char* s );

int Info_IsKeyImportant( const char* key );
char* Info_FindLargestKey( const char* s, int maxsize );

#ifdef __cplusplus
}
#endif

#endif // INFO_H

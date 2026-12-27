#ifndef JADE_STRING_H
#define JADE_STRING_H

#ifdef __cplusplus
extern "C" {
#endif

const char* Jade_InternString( const char* text );
void Jade_ClearStrings( void );
int Jade_StringsEqual( const char* first, const char* second );
int Jade_StringsEqualNoCase( const char* first, const char* second );
char* Jade_CopyString( char* dest, const char* source );
char* Jade_CopyStringLength( char* dest, const char* source, unsigned int length );
char* Jade_CloneString( const char* text );
char* Jade_AppendString( char* dest, const char* source );
char* Jade_AppendStringLength( char* dest, const char* source, unsigned int length );
unsigned int Jade_StringLength( const char* text );
char* Jade_LowerString( char* text );
int Jade_CompareStrings( const char* first, const char* second );
int Jade_CompareStringsLength( const char* first, const char* second, unsigned int length );
int Jade_CompareStringsLengthNoCase( const char* first, const char* second, unsigned int length );
int Jade_CompareStringsNoCase( const char* first, const char* second );
const char* Jade_FindCharacter( const char* text, int c );
const char* Jade_FindLastCharacter( const char* text, int c );
const char* Jade_FindString( const char* text, const char* search );
int Jade_FormatString( char* text, const char* fmt, ... );
char* Jade_JoinStrings( const char* first, const char* second );
char* Jade_IntToString( int value, char* text, int base );
int Jade_StringToInt( const char* text );
float Jade_StringToFloat( const char* text );

#ifdef __cplusplus
}
#endif

#endif

#ifndef JADE_STRING_H
#define JADE_STRING_H

#ifdef __cplusplus
extern "C" {
#endif

const char* Jade_InternString( const char* text );
void Jade_ClearStrings( void );
char* Jade_CloneString( const char* text );
char* Jade_JoinStrings( const char* first, const char* second );
char* Jade_IntToString( int value, char* text, int base );

#ifdef __cplusplus
}
#endif

#endif

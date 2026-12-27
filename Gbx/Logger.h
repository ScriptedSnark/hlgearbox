#ifndef GBX_LOGGER_H
#define GBX_LOGGER_H

void Logger_Enter( const char* fmt, ... );
void Logger_Leave( const char* fmt, ... );
void Logger_Printf( const char* fmt, ... );
void Logger_Close( void );

#endif

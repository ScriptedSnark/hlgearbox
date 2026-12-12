#ifndef TMESSAGE_H
#define TMESSAGE_H

#define NETWORK_MESSAGE1 "__NETMESSAGE__1"
#define NETWORK_MESSAGE2 "__NETMESSAGE__2"
#define NETWORK_MESSAGE3 "__NETMESSAGE__3"
#define NETWORK_MESSAGE4 "__NETMESSAGE__4"

#define MAX_NETMESSAGE			4
#define NETMESSAGE_TEXT_LENGTH	512

#ifdef __cplusplus
extern "C" {
#endif

extern client_textmessage_t* gMessageTable;
extern int gMessageTableCount;

extern client_textmessage_t gNetworkTextMessage[MAX_NETMESSAGE];
extern char gNetworkTextMessageBuffer[MAX_NETMESSAGE][NETMESSAGE_TEXT_LENGTH];
extern const char* gNetworkMessageNames[MAX_NETMESSAGE];

char* memfgets( unsigned char* pMemFile, int fileSize, int* pFilePos, char* pBuffer, int bufferSize );

// text message system
void TextMessageInit( void );
client_textmessage_t* TextMessageGet( const char* pName );
int TextMessageDrawCharacter( int x, int y, int number, int r, int g, int b );

void TrimSpace( const char* source, char* dest );

#ifdef __cplusplus
}
#endif

#endif		//TMESSAGE_H

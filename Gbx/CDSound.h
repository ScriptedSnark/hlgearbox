#ifndef CDSOUND_H
#define CDSOUND_H

#ifdef __cplusplus
extern "C" {
#endif

int CD_InitSoundRPC( void );
int CD_ReadAudioStream( int sector, int sectors, void* buffer, void* allocation );
int CD_AudioStreamReady( int id );
void CD_WaitAudioStream( int id );
void CD_FinishAudioStream( int id );
void CD_CancelAudioStream( int id, int freeBuffer );
void CD_WaitAudioStreams( void );
int CD_RegisterAudioRing( void* ring, int size );
int CD_SubmitAudioRing( void* packet, int size );
int CD_InitDiscFailure( void );
void CD_HandleDiscFailure( void );
void CD_WaitDiscFailure( void );

#ifdef __cplusplus
}
#endif

#endif

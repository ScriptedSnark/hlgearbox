#ifndef GBX_USBMOUSE_H
#define GBX_USBMOUSE_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

extern int g_fMouseConnected;

int USBMouse_Init( void );
void USBMouse_Update( int refresh );
void USBMouse_Dispatch( void );
void USBMouse_GetMovement( signed char* x, signed char* y );
uint64_t USBMouse_LastInput( void );

#ifdef __cplusplus
}
#endif

#endif

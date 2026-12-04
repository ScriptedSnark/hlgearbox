#ifndef GBX_USBKEYBOARD_H
#define GBX_USBKEYBOARD_H

#include <stdint.h>

extern "C" int g_fKeyboardConnected;

int USBKeyboard_Init( void );
void USBKeyboard_Update( int refresh );
uint64_t USBKeyboard_LastInput( void );

#endif

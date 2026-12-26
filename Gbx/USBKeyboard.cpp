#include "USBKeyboard.h"
#include "KeyStateManager.h"
#include "../engine/keys.h"
#include "../engine/sys.h"
#include <sifrpc.h>
#include <stddef.h>
#include "Jade/Memory.h"

#define KEYBOARD_RPC_ID 0x80000211
#define KEYBOARD_REPORT_SIZE 32
#define KEYBOARD_KEY_COUNT 235
#define KEYBOARD_BIND_DELAY 0x10000
#define KEYBOARD_BIND_ATTEMPTS 32

enum
{
	KEYBOARD_DEVICE_INFO = 1,
	KEYBOARD_READ_REPORT
};

enum
{
	KEYBOARD_ALT = 232,
	KEYBOARD_CONTROL,
	KEYBOARD_SHIFT
};

extern "C" {
int g_fKeyboardConnected;
}

CKeyStateManager* g_pKeyboardKeys;
uint64_t g_iKeyboardLastInput;

SifRpcClientData_t g_KeyboardClient __attribute__((aligned(64)));
int g_iKeyboardRequest[KEYBOARD_REPORT_SIZE / sizeof(int)] __attribute__((aligned(64)));
unsigned char g_KeyboardDevices[KEYBOARD_REPORT_SIZE] __attribute__((aligned(64)));
unsigned char g_KeyboardReport[KEYBOARD_REPORT_SIZE] __attribute__((aligned(64)));

/*
====================
USBKeyboard_InitKeys
====================
*/
void USBKeyboard_InitKeys( void )
{
	g_pKeyboardKeys->SetKey(0, 0);
	g_pKeyboardKeys->SetKey(1, 0);
	g_pKeyboardKeys->SetKey(2, 0);
	g_pKeyboardKeys->SetKey(3, 0);
	g_pKeyboardKeys->SetKey(4, 'a');
	g_pKeyboardKeys->SetKey(5, 'b');
	g_pKeyboardKeys->SetKey(6, 'c');
	g_pKeyboardKeys->SetKey(7, 'd');
	g_pKeyboardKeys->SetKey(8, 'e');
	g_pKeyboardKeys->SetKey(9, 'f');
	g_pKeyboardKeys->SetKey(10, 'g');
	g_pKeyboardKeys->SetKey(11, 'h');
	g_pKeyboardKeys->SetKey(12, 'i');
	g_pKeyboardKeys->SetKey(13, 'j');
	g_pKeyboardKeys->SetKey(14, 'k');
	g_pKeyboardKeys->SetKey(15, 'l');
	g_pKeyboardKeys->SetKey(16, 'm');
	g_pKeyboardKeys->SetKey(17, 'n');
	g_pKeyboardKeys->SetKey(18, 'o');
	g_pKeyboardKeys->SetKey(19, 'p');
	g_pKeyboardKeys->SetKey(20, 'q');
	g_pKeyboardKeys->SetKey(21, 'r');
	g_pKeyboardKeys->SetKey(22, 's');
	g_pKeyboardKeys->SetKey(23, 't');
	g_pKeyboardKeys->SetKey(24, 'u');
	g_pKeyboardKeys->SetKey(25, 'v');
	g_pKeyboardKeys->SetKey(26, 'w');
	g_pKeyboardKeys->SetKey(27, 'x');
	g_pKeyboardKeys->SetKey(28, 'y');
	g_pKeyboardKeys->SetKey(29, 'z');
	g_pKeyboardKeys->SetKey(30, '1');
	g_pKeyboardKeys->SetKey(31, '2');
	g_pKeyboardKeys->SetKey(32, '3');
	g_pKeyboardKeys->SetKey(33, '4');
	g_pKeyboardKeys->SetKey(34, '5');
	g_pKeyboardKeys->SetKey(35, '6');
	g_pKeyboardKeys->SetKey(36, '7');
	g_pKeyboardKeys->SetKey(37, '8');
	g_pKeyboardKeys->SetKey(38, '9');
	g_pKeyboardKeys->SetKey(39, '0');
	g_pKeyboardKeys->SetKey(40, K_ENTER);
	g_pKeyboardKeys->SetKey(41, K_ESCAPE);
	g_pKeyboardKeys->SetKey(42, K_BACKSPACE);
	g_pKeyboardKeys->SetKey(43, K_TAB);
	g_pKeyboardKeys->SetKey(44, K_SPACE);
	g_pKeyboardKeys->SetKey(45, '-');
	g_pKeyboardKeys->SetKey(46, '=');
	g_pKeyboardKeys->SetKey(47, '[');
	g_pKeyboardKeys->SetKey(48, ']');
	g_pKeyboardKeys->SetKey(49, '\\');
	g_pKeyboardKeys->SetKey(50, 0);
	g_pKeyboardKeys->SetKey(51, ';');
	g_pKeyboardKeys->SetKey(52, '\'');
	g_pKeyboardKeys->SetKey(53, '`');
	g_pKeyboardKeys->SetKey(54, ',');
	g_pKeyboardKeys->SetKey(55, '.');
	g_pKeyboardKeys->SetKey(56, '/');
	g_pKeyboardKeys->SetKey(57, 0);
	g_pKeyboardKeys->SetKey(58, K_F1);
	g_pKeyboardKeys->SetKey(59, 136);
	g_pKeyboardKeys->SetKey(60, 137);
	g_pKeyboardKeys->SetKey(61, 138);
	g_pKeyboardKeys->SetKey(62, 139);
	g_pKeyboardKeys->SetKey(63, 140);
	g_pKeyboardKeys->SetKey(64, 141);
	g_pKeyboardKeys->SetKey(65, 142);
	g_pKeyboardKeys->SetKey(66, 143);
	g_pKeyboardKeys->SetKey(67, 144);
#if HLGBX_DEBUG
	// no tilde in PCSX2
	g_pKeyboardKeys->SetKey(68, '`');
#else
	g_pKeyboardKeys->SetKey(68, 145);
#endif
	g_pKeyboardKeys->SetKey(69, K_F12);
	g_pKeyboardKeys->SetKey(70, 0);
	g_pKeyboardKeys->SetKey(71, 0);
	g_pKeyboardKeys->SetKey(72, K_PAUSE);
	g_pKeyboardKeys->SetKey(73, 147);
	g_pKeyboardKeys->SetKey(74, K_HOME);
	g_pKeyboardKeys->SetKey(75, K_PGUP);
	g_pKeyboardKeys->SetKey(76, 148);
	g_pKeyboardKeys->SetKey(77, K_END);
	g_pKeyboardKeys->SetKey(78, K_PGDN);
	g_pKeyboardKeys->SetKey(79, K_RIGHTARROW);
	g_pKeyboardKeys->SetKey(80, K_LEFTARROW);
	g_pKeyboardKeys->SetKey(81, K_DOWNARROW);
	g_pKeyboardKeys->SetKey(82, K_UPARROW);
	g_pKeyboardKeys->SetKey(83, 0);
	g_pKeyboardKeys->SetKey(84, '/');
	g_pKeyboardKeys->SetKey(85, '*');
	g_pKeyboardKeys->SetKey(86, '-');
	g_pKeyboardKeys->SetKey(87, '+');
	g_pKeyboardKeys->SetKey(88, K_ENTER);
	g_pKeyboardKeys->SetKey(89, K_END);
	g_pKeyboardKeys->SetKey(90, K_DOWNARROW);
	g_pKeyboardKeys->SetKey(91, K_PGDN);
	g_pKeyboardKeys->SetKey(92, K_LEFTARROW);
	g_pKeyboardKeys->SetKey(93, '5');
	g_pKeyboardKeys->SetKey(94, K_RIGHTARROW);
	g_pKeyboardKeys->SetKey(95, K_HOME);
	g_pKeyboardKeys->SetKey(96, K_UPARROW);
	g_pKeyboardKeys->SetKey(97, K_PGUP);
	g_pKeyboardKeys->SetKey(98, 147);
	g_pKeyboardKeys->SetKey(99, 148);
	g_pKeyboardKeys->SetKey(233, K_CTRL);
	g_pKeyboardKeys->SetKey(234, K_SHIFT);
	g_pKeyboardKeys->SetKey(232, K_ALT);
}

/*
================
USBKeyboard_Init
================
*/
int USBKeyboard_Init( void )
{
	if (g_pKeyboardKeys)
		return 1;

	SifInitRpc(0);

	for (int attempt = 0; attempt < KEYBOARD_BIND_ATTEMPTS; attempt++)
	{
		if (SifBindRpc(&g_KeyboardClient, KEYBOARD_RPC_ID, 0) < 0)
			return 0;

		if (g_KeyboardClient.server)
			break;

		for (volatile int retry = 0; retry < KEYBOARD_BIND_DELAY; retry++)
			;
	}

	if (!g_KeyboardClient.server)
		return 0;

	Jade_PushMemoryHint();
	Jade_SetMemoryHint(MEMORY_LONG_LIVED);
	g_pKeyboardKeys = new CKeyStateManager;

	if (!g_pKeyboardKeys->Initialize(KEYBOARD_KEY_COUNT))
	{
		delete g_pKeyboardKeys;

		g_pKeyboardKeys = NULL;
		Jade_PopMemoryHint();
		return 0;
	}

	Jade_PopMemoryHint();
	USBKeyboard_InitKeys();
	return 1;
}

/*
===================
USBKeyboard_Request
===================
*/
int USBKeyboard_Request( int command, unsigned char* response )
{
	if (SifCallRpc(&g_KeyboardClient, command, SIF_RPC_M_NOWAIT,
		g_iKeyboardRequest, sizeof(g_iKeyboardRequest), response, KEYBOARD_REPORT_SIZE, NULL, NULL) != 0)
		return 0;

	while (SifCheckStatRpc(&g_KeyboardClient))
		;

	return 1;
}

/*
==================
USBKeyboard_Update
==================
*/
void USBKeyboard_Update( int refresh )
{
	int device, key, length, i;

	if (!g_pKeyboardKeys)
		return;

	if (refresh == 1)
		USBKeyboard_Request(KEYBOARD_DEVICE_INFO, g_KeyboardDevices);

	g_fKeyboardConnected = 0;

	for (device = 0; device < g_KeyboardDevices[0] && device < KEYBOARD_REPORT_SIZE - 2; device++)
	{
		if (!g_KeyboardDevices[device + 2])
			continue;

		g_fKeyboardConnected = 1;
		g_iKeyboardRequest[0] = device;

		if (!USBKeyboard_Request(KEYBOARD_READ_REPORT, g_KeyboardReport))
			continue;

		length = g_KeyboardReport[1];
		if (!length)
			continue;

		if (g_KeyboardReport[2] & 0x11)
			g_pKeyboardKeys->Press(KEYBOARD_CONTROL);

		if (g_KeyboardReport[2] & 0x22)
			g_pKeyboardKeys->Press(KEYBOARD_SHIFT);

		if (g_KeyboardReport[2] & 0x44)
			g_pKeyboardKeys->Press(KEYBOARD_ALT);

		for (i = 2; i < length && i < KEYBOARD_REPORT_SIZE - 2; i++)
		{
			key = g_KeyboardReport[i + 2];
			if (key >= 4 && key < KEYBOARD_KEY_COUNT)
				g_pKeyboardKeys->Press(key);
		}

		g_pKeyboardKeys->Dispatch();
	}

	if (g_pKeyboardKeys->IsAnyPressed())
		g_iKeyboardLastInput = Sys_Milliseconds();
}

/*
=====================
USBKeyboard_LastInput
=====================
*/
uint64_t USBKeyboard_LastInput( void )
{
	return g_iKeyboardLastInput;
}

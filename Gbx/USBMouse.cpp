#include "USBMouse.h"
#include "KeyStateManager.h"
#include "../engine/cvar.h"
#include "../engine/keys.h"
#include "../engine/server.h"
#include "../engine/sys.h"
#include <sifrpc.h>
#include <stddef.h>
#include "Jade/Memory.h"

#define MOUSE_RPC_ID 0x80000210
#define MOUSE_REPORT_SIZE 32
#define MOUSE_DEVICES 8
#define MOUSE_KEY_STATES 5
#define MOUSE_BUTTONS 3
#define MOUSE_BIND_DELAY 0x10000
#define MOUSE_BIND_ATTEMPTS 32

enum
{
	MOUSE_DEVICE_LIST = 1,
	MOUSE_READ_REPORT,
	MOUSE_DEVICE_INFO
};

enum
{
	MOUSE_KEY_BUTTON1 = 200,
	MOUSE_KEY_WHEEL_DOWN = 207,
	MOUSE_KEY_WHEEL_UP
};

struct USBMouse
{
	signed char report[128];
	float x;
	float y;
	int connected;
	signed char wheel;
	uint64_t lastInput;
	CKeyStateManager* keys;
} __attribute__((aligned(64)));

extern "C" {
int g_fMouseConnected;
}

int g_fUSBMouseInitialized;
cvar_t show_raw_mouse_data = { "show_raw_mouse_data", "0", 0, 0, NULL };
USBMouse g_USBMouse[MOUSE_DEVICES];
unsigned char g_MouseDevices[MOUSE_REPORT_SIZE] __attribute__((aligned(64)));
unsigned char g_MouseDeviceInfo[MOUSE_REPORT_SIZE] __attribute__((aligned(64)));

SifRpcClientData_t g_MouseClient __attribute__((aligned(64)));
int g_iMouseRequest[MOUSE_REPORT_SIZE / sizeof(int)] __attribute__((aligned(64)));

/*
=============
USBMouse_Init
=============
*/
int USBMouse_Init( void )
{
	int i;

	if (g_fUSBMouseInitialized)
		return 1;

	SifInitRpc(0);

	for (int attempt = 0; attempt < MOUSE_BIND_ATTEMPTS; attempt++)
	{
		if (SifBindRpc(&g_MouseClient, MOUSE_RPC_ID, 0) < 0)
			return 0;

		if (g_MouseClient.server)
			break;

		for (volatile int retry = 0; retry < MOUSE_BIND_DELAY; retry++)
			;
	}

	if (!g_MouseClient.server)
		return 0;

	for (i = 0; i < MOUSE_DEVICES; i++)
	{
		g_USBMouse[i].connected = 0;
		g_USBMouse[i].x = 0;
		g_USBMouse[i].y = 0;
		g_USBMouse[i].keys = NULL;
		g_USBMouse[i].lastInput = 0;
	}

	g_fUSBMouseInitialized = 1;
	Cvar_RegisterVariable(&show_raw_mouse_data);
	return 1;
}

/*
================
USBMouse_Request
================
*/
int USBMouse_Request( int command, void* response )
{
	if (SifCallRpc(&g_MouseClient, command, SIF_RPC_M_NOWAIT,
		g_iMouseRequest, sizeof(g_iMouseRequest), response, MOUSE_REPORT_SIZE, NULL, NULL) != 0)
		return 0;

	while (SifCheckStatRpc(&g_MouseClient))
		;

	return 1;
}

/*
====================
USBMouse_ShowRawData
====================
*/
void USBMouse_ShowRawData( int, const unsigned char* device, const signed char* report )
{
	int i;

	for (i = 0; i < 7 && device[i]; i++)
		;

	for (i = 4; i < report[0]; i++)
		;
}

/*
=================
USBMouse_InitKeys
=================
*/
int USBMouse_InitKeys( USBMouse& mouse )
{
	int button;

	Jade_PushMemoryHint();
	Jade_SetMemoryHint(MEMORY_LONG_LIVED);
	mouse.keys = new CKeyStateManager;

	if (!mouse.keys->Initialize(MOUSE_KEY_STATES))
	{
		delete mouse.keys;

		mouse.keys = NULL;
		Jade_PopMemoryHint();
		return 0;
	}

	for (button = 0; button < MOUSE_BUTTONS; button++)
		mouse.keys->SetKey(1 << button, MOUSE_KEY_BUTTON1 + button);

	Jade_PopMemoryHint();
	return 1;
}

/*
===============
USBMouse_Update
===============
*/
void USBMouse_Update( int refresh )
{
	int device, button;

	if (!g_fUSBMouseInitialized)
		return;

	if (refresh == 1)
		USBMouse_Request(MOUSE_DEVICE_LIST, g_MouseDevices);

	for (device = 0; device < g_MouseDevices[0] && device < MOUSE_DEVICES; device++)
	{
		USBMouse &mouse = g_USBMouse[device];

		if (!g_MouseDevices[device + 2])
		{
			if (mouse.keys)
				mouse.keys->ReleaseAll();

			mouse.x = 0;
			mouse.y = 0;
			mouse.connected = 0;
			continue;
		}

		mouse.connected = 1;

		if (!mouse.keys && !USBMouse_InitKeys(mouse))
			continue;

		g_iMouseRequest[0] = device;

		if (refresh == 1 && !USBMouse_Request(MOUSE_DEVICE_INFO, g_MouseDeviceInfo))
			continue;

		while (USBMouse_Request(MOUSE_READ_REPORT, mouse.report) && mouse.report[0])
		{
			mouse.lastInput = Sys_Milliseconds();

			if (show_raw_mouse_data.value)
				USBMouse_ShowRawData(device, g_MouseDeviceInfo, mouse.report);

			int x = mouse.report[2];
			int y = mouse.report[3];

			if (x < -30 || x > 30)
				x = (int)(x * 1.1f);

			if (y < -20 || y > 20)
				y = (int)(y * 1.1f);

			mouse.x += x;
			mouse.y += y;

			for (button = 0; button < MOUSE_BUTTONS; button++)
			{
				int mask = 1 << button;

				if (mouse.report[1] & mask)
					mouse.keys->Press(mask);
				else
					mouse.keys->Release(mask);
			}

			if (mouse.report[0] >= 4)
				mouse.wheel = mouse.report[4];
		}
	}
}

/*
=================
USBMouse_Dispatch
=================
*/
void USBMouse_Dispatch( void )
{
	int device;

	g_fMouseConnected = 0;

	if (!g_fUSBMouseInitialized)
		return;

	for (device = 0; device < MOUSE_DEVICES; device++)
	{
		USBMouse &mouse = g_USBMouse[device];

		if (mouse.connected != 1)
			continue;

		g_fMouseConnected = 1;

		if (mouse.keys)
		{
			mouse.keys->DispatchTransitions();

			if (mouse.keys->IsAnyPressed())
				mouse.lastInput = Sys_Milliseconds();
		}

		if (mouse.wheel > 0)
		{
			Key_Event(MOUSE_KEY_WHEEL_UP, 1);
			Key_Event(MOUSE_KEY_WHEEL_UP, 0);
		}

		if (mouse.wheel < 0)
		{
			Key_Event(MOUSE_KEY_WHEEL_DOWN, 1);
			Key_Event(MOUSE_KEY_WHEEL_DOWN, 0);
		}

		mouse.wheel = 0;
	}
}

/*
====================
USBMouse_GetMovement
====================
*/
void USBMouse_GetMovement( signed char* x, signed char* y )
{
	int device;

	*x = 0;
	*y = 0;

	for (device = 0; device < MOUSE_DEVICES; device++)
	{
		USBMouse &mouse = g_USBMouse[device];

		if (mouse.connected != 1)
			continue;

		if (!sv_paused)
		{
			*x += (int)mouse.x;
			*y += (int)mouse.y;
		}

		mouse.x = 0;
		mouse.y = 0;
	}
}

/*
==================
USBMouse_LastInput
==================
*/
uint64_t USBMouse_LastInput( void )
{
	uint64_t lastInput = 0;
	int device;

	for (device = 0; device < MOUSE_DEVICES; device++)
	{
		USBMouse &mouse = g_USBMouse[device];

		if (mouse.connected == 1 && mouse.lastInput > lastInput)
			lastInput = mouse.lastInput;
	}

	return lastInput;
}

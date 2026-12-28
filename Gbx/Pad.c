#include "Pad.h"
#include "../engine/client.h"
#include "../engine/cl_input.h"
#include "../engine/host.h"
#include "../engine/keys.h"
#include "../engine/server.h"
#include "../engine/sys.h"
#include "../engine/view.h"
#include <libpad.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "Jade/Memory.h"

#define PAD_BUFFER_SIZE 256
#define PAD_ANALOG_ID 7
#define PAD_ACTUATOR_BYTES 6
#define PAD_REPORT_HISTORY 30
#define PAD_KEY_ENTRIES 54
#define PAD_PRESS_THRESHOLD 0.2f
#define PAD_STICK_THRESHOLD 0.5f

enum
{
	PAD_SETUP_DETECT,
	PAD_SETUP_ALIGN,
	PAD_SETUP_READY
};

enum
{
	PAD_LEFTSTICK_UP = 16,
	PAD_LEFTSTICK_DOWN,
	PAD_LEFTSTICK_LEFT,
	PAD_LEFTSTICK_RIGHT,
	PAD_RIGHTSTICK_UP,
	PAD_RIGHTSTICK_DOWN,
	PAD_RIGHTSTICK_LEFT,
	PAD_RIGHTSTICK_RIGHT,
	PAD_LEFTSTICK_SMALL_MOVE,
	PAD_RIGHTSTICK_SMALL_MOVE,
	PAD_NUM_KEYS
};

typedef enum
{
	ACTUATOR_PENDING,
	ACTUATOR_PLAYING,
	ACTUATOR_PAUSED,
	ACTUATOR_FREE
} actuator_state_t;

typedef struct
{
	unsigned char port;
	unsigned char slot;
	unsigned char small;
	unsigned char large;
	float duration;
	actuator_state_t state;
	float endtime;
} actuator_effect_t;

typedef struct
{
	float unused;
	float triangle, circle, cross, square;
	float l1, r1, l2, r2;
	float left, right, up, down;
	float l3, r3;
	float leftX, leftY, rightX, rightY;
	float start, select;
} pad_input_t;

typedef struct
{
	int open;
	int slot;
	int port;
	int unused;
	uint64_t lastInput;
	int actuators;
	unsigned char small;
	unsigned char large;
	pad_input_t input;
	int setup;
	int nextReport;
	int reportCount;
	pad_input_t reports[PAD_REPORT_HISTORY];

	unsigned char buffer[PAD_BUFFER_SIZE] __attribute__((aligned(64)));
} pad_port_t;

enum
{
	PAD_KEY_UP,
	PAD_KEY_PRESSED,
	PAD_KEY_HELD,
	PAD_KEY_REPEAT
};

typedef struct
{
	int state;
	int key;
} pad_key_t;

typedef struct
{
	int setup;
	int handle;
	pad_key_t* keys;
	unsigned int numKeys;
	unsigned char keysInitialized;
	float lookX, lookY;
} pad_slot_t;

typedef struct
{
	int function;
	int subfunction;
	int size;
} actuator_info_t;

cvar_t joyyawthreshold = { "joyyawthreshold", "0" };
cvar_t joypitchthreshold = { "joypitchthreshold", "0" };

float padYawScale[PAD_PORTS] = { 1.0f, 1.0f };
float padPitchScale[PAD_PORTS] = { -1.0f, -1.0f };
float padSideMove[PAD_PORTS], padForwardMove[PAD_PORTS];

actuator_effect_t padActuatorEffects[PAD_ACTUATOR_EFFECTS];
pad_port_t ps2Pads[PAD_PORTS];
pad_slot_t padSlots[PAD_PORTS][PAD_SLOTS];
int padInitialized;
int padReady[PAD_PORTS];
int padGameNotice[PAD_PORTS];
int padFrontendNotice[PAD_PORTS];

actuator_info_t padActuatorInfo[] =
{
	{ 1, 2, 0 },
	{ 1, 1, 1 }
};

char padActuatorAlign[PAD_ACTUATOR_BYTES] = { 0, 1, -1, -1, -1, -1 };
char padActuatorStop[PAD_ACTUATOR_BYTES];
char padActuatorValues[PAD_ACTUATOR_BYTES];

pad_input_t* Pad_LastReport( pad_port_t* pad );

/*
================
Pad_SetActuators
================
*/
void Pad_SetActuators( int handle, int small, int large )
{
	pad_port_t* pad;

	if (handle < 0 || handle >= PAD_PORTS)
		return;

	pad = &ps2Pads[handle];

	if (large >= 255)
		large = 254;

	small = small > 0;

	if (pad->actuators && (pad->small != small || pad->large != large))
	{
		padActuatorValues[0] = small;
		padActuatorValues[1] = large;
		pad->small = small;
		pad->large = large;
		padSetActDirect(pad->port, pad->slot, padActuatorValues);
	}
}

/*
==================
Pad_AlignActuators
==================
*/
int Pad_AlignActuators( pad_port_t* pad )
{
	int port = pad->port;
	int slot = pad->slot;
	int motor, state;
	int function, subfunction, size;

	pad->actuators = 0;

	if (padInfoAct(port, slot, -1, 0) != 2)
		return 0;

	pad->small = 0;
	pad->large = 0;

	for (motor = 0; motor < 2; motor++)
	{
		function = padInfoAct(port, slot, motor, PAD_ACTFUNC - 1);
		subfunction = padInfoAct(port, slot, motor, PAD_ACTSUB - 1);
		size = padInfoAct(port, slot, motor, PAD_ACTSIZE - 1);

		if (function != padActuatorInfo[motor].function ||
			subfunction != padActuatorInfo[motor].subfunction ||
			size != padActuatorInfo[motor].size)
			return 0;
	}

	pad->actuators = 1;

	if (padSetActAlign(port, slot, padActuatorAlign) != 1)
		return 0;

	do
	{
		state = padGetState(port, slot);
		if (state == PAD_STATE_STABLE)
			return padSetActDirect(port, slot, padActuatorStop) == 1;
	}

	while (state != PAD_STATE_DISCONN && state != PAD_STATE_ERROR);
	return 0;
}

/*
==============
Pad_UpdatePort
==============
*/
int Pad_UpdatePort( pad_port_t* pad )
{
	int state = padGetState(pad->port, pad->slot);
	int count, mode;

	if (pad->setup == PAD_SETUP_ALIGN)
	{
		if (state == PAD_STATE_STABLE)
			pad->setup = Pad_AlignActuators(pad) ? PAD_SETUP_READY : PAD_SETUP_DETECT;
		else if (state == PAD_STATE_DISCONN || state == PAD_STATE_ERROR)
			pad->setup = PAD_SETUP_DETECT;
	}
	else if (pad->setup == PAD_SETUP_DETECT && state == PAD_STATE_STABLE)
	{
		count = padInfoMode(pad->port, pad->slot, PAD_MODETABLE, -1);

		for (mode = 0; mode < count; mode++)
		{
			if (padInfoMode(pad->port, pad->slot, PAD_MODETABLE, mode) == PAD_ANALOG_ID)
			{
				while (padGetState(pad->port, pad->slot) != PAD_STATE_STABLE)
					;

				padSetMainMode(pad->port, pad->slot, mode, PAD_MMODE_LOCK);
				pad->setup = PAD_SETUP_ALIGN;
				break;
			}
		}
	}

	return pad->setup;
}

/*
============
Pad_Open
============
*/
void Pad_Open( int port, int slot )
{
	pad_port_t* pad;
	pad_slot_t* current;
	int i, handle;

	if (port < 0 || port >= PAD_PORTS || slot < 0 || slot >= PAD_SLOTS)
		return;

	current = &padSlots[port][slot];

	if (current->handle != -1)
		return;

	for (handle = 0; handle < PAD_PORTS; handle++)
	{
		pad = &ps2Pads[handle];

		if (!pad->open || (pad->port == port && pad->slot == slot))
			break;
	}

	if (handle == PAD_PORTS)
		return;

	if (!pad->open)
	{
		pad->open = 1;
		pad->port = port;
		pad->slot = slot;
		pad->nextReport = 0;
		pad->reportCount = 0;
		memset(&pad->input, 0, sizeof(pad->input));
		padPortOpen(port, slot, pad->buffer);
		pad->setup = PAD_SETUP_DETECT;
	}

	current->handle = handle;
	current->setup = Pad_UpdatePort(pad);

	if (!current->keysInitialized)
	{
		current->numKeys = PAD_KEY_ENTRIES;
		current->keys = malloc(current->numKeys * sizeof(*current->keys));
#if HLGBX_FIXES
		if (!current->keys)
			Sys_Error("Pad_Open: couldn't allocate input states");
#endif

		current->keysInitialized = 1;
	}

	memset(current->keys, 0, current->numKeys * sizeof(*current->keys));

	for (i = 0; i < PAD_NUM_KEYS; i++)
	{
		current->keys[i].key = 210 + i;
		current->keys[PAD_NUM_KEYS + i].key = 310 + i;
	}

	current->lookX = current->lookY = 0;
}

/*
=============
Pad_ClosePort
=============
*/
void Pad_ClosePort( pad_port_t* pad )
{
	padPortClose(pad->port, pad->slot);
	pad->open = 0;
	pad->port = -1;
	pad->slot = -1;
}

/*
============
Pad_Close
============
*/
void Pad_Close( int port, int slot )
{
	pad_slot_t* current;

	if (port < 0 || port >= PAD_PORTS || slot < 0 || slot >= PAD_SLOTS)
		return;

	current = &padSlots[port][slot];

	if (current->handle != -1)
		Pad_ClosePort(&ps2Pads[current->handle]);

	current->handle = -1;
}

/*
============
Pad_IsOpen
============
*/
int Pad_IsOpen( int port, int slot )
{
	if (port < 0 || port >= PAD_PORTS || slot < 0 || slot >= PAD_SLOTS)
		return 0;

	return padSlots[port][slot].handle != -1;
}

/*
============
Pad_Shutdown
============
*/
void Pad_Shutdown( void )
{
	int port, slot, i;

	padInitialized = 0;

	for (i = 0; i < PAD_PORTS; i++)
	{
		if (ps2Pads[i].open)
			Pad_ClosePort(&ps2Pads[i]);
	}

	padEnd();

	for (port = 0; port < PAD_PORTS; port++)
	{
		for (slot = 0; slot < PAD_SLOTS; slot++)
		{
			pad_slot_t* current = &padSlots[port][slot];

			if (current->keysInitialized)
				free(current->keys);

			current->keysInitialized = 0;
		}
	}
}

/*
============
Pad_Init
============
*/
void Pad_Init( void )
{
	int port, slot, i;

	for (port = 0; port < PAD_PORTS; port++)
	{
		for (slot = 0; slot < PAD_SLOTS; slot++)
			padSlots[port][slot].handle = -1;
	}

	for (i = 0; i < PAD_ACTUATOR_EFFECTS; i++)
		padActuatorEffects[i].state = ACTUATOR_FREE;

	padInit(0);

	for (i = 0; i < PAD_PORTS; i++)
	{
		ps2Pads[i].open = 0;
		ps2Pads[i].port = -1;
		ps2Pads[i].slot = -1;
		ps2Pads[i].actuators = 0;
	}

	padInitialized = 1;
	Pad_Open(0, 0);
	Pad_Open(1, 0);
}

/*
==================
Pad_QueueActuators
==================
*/
void Pad_QueueActuators( int localClient, unsigned char small, unsigned char large, float duration )
{
	actuator_effect_t* effect;
	int i;

	if (localClient < 0 || localClient >= PAD_PORTS || vibratePlayer[localClient].value != 1.0f)
		return;

	for (i = 0; i < PAD_ACTUATOR_EFFECTS; i++)
	{
		effect = &padActuatorEffects[i];

		if (effect->state == ACTUATOR_FREE)
		{
			effect->port = localClient;
			effect->slot = 0;
			effect->small = small;
			effect->large = large;
			effect->duration = duration;
			effect->state = ACTUATOR_PENDING;
			return;
		}
	}
}

/*
===================
MsgFunc_SetActuator
===================
*/
int MsgFunc_SetActuator( int localClient, const char* name, int size, void* buffer )
{
	unsigned char* data = buffer;
	unsigned int duration;

	if (!data || size != 4)
		return 0;

	duration = data[2] | (data[3] << 8);
	Pad_QueueActuators(localClient, data[0], data[1], duration * 0.001f);
	return 1;
}

/*
==================
Pad_ClearActuators
==================
*/
void Pad_ClearActuators( void )
{
	int i;

	for (i = 0; i < PAD_ACTUATOR_EFFECTS; i++)
		padActuatorEffects[i].state = ACTUATOR_FREE;

	Pad_SetActuators(padSlots[0][0].handle, 0, 0);
	Pad_SetActuators(padSlots[1][0].handle, 0, 0);
}

/*
==================
Pad_PauseActuators
==================
*/
void Pad_PauseActuators( void )
{
	actuator_effect_t* effect;
	float time;
	int i;

	for (i = 0; i < PAD_ACTUATOR_EFFECTS; i++)
	{
		effect = &padActuatorEffects[i];

		if (effect->state == ACTUATOR_PLAYING)
		{
			time = Sys_FloatTime();

			if (effect->endtime <= time)
				effect->state = ACTUATOR_FREE;
			else
			{
				effect->state = ACTUATOR_PAUSED;
				effect->duration = effect->endtime - time;
			}
		}
		else if (effect->state == ACTUATOR_PENDING)
			effect->state = ACTUATOR_PAUSED;
	}

	Pad_SetActuators(padSlots[0][0].handle, 0, 0);
	Pad_SetActuators(padSlots[1][0].handle, 0, 0);
}

/*
===================
Pad_ResumeActuators
===================
*/
void Pad_ResumeActuators( void )
{
	actuator_effect_t* effect;
	float time;
	int i;

	for (i = 0; i < PAD_ACTUATOR_EFFECTS; i++)
	{
		effect = &padActuatorEffects[i];

		if (effect->state == ACTUATOR_PAUSED)
		{
			time = Sys_FloatTime();
			effect->state = ACTUATOR_PENDING;
			effect->endtime = effect->duration + time;
		}
	}
}

/*
===================
Pad_UpdateActuators
===================
*/
void Pad_UpdateActuators( void )
{
	int small[PAD_PORTS][PAD_SLOTS] = { { 0 } };
	int large[PAD_PORTS][PAD_SLOTS] = { { 0 } };
	float time = Sys_FloatTime();
	actuator_effect_t* effect;
	int i;

	for (i = 0; i < PAD_ACTUATOR_EFFECTS; i++)
	{
		effect = &padActuatorEffects[i];

		if (effect->state == ACTUATOR_PLAYING && effect->endtime <= time)
			effect->state = ACTUATOR_FREE;
		else if (effect->state == ACTUATOR_PLAYING || effect->state == ACTUATOR_PENDING)
		{
			if (effect->state == ACTUATOR_PENDING)
			{
				effect->state = ACTUATOR_PLAYING;
				effect->endtime = time + effect->duration;
			}

			small[effect->port][effect->slot] += effect->small;
			large[effect->port][effect->slot] += effect->large;
		}
	}

	for (i = 0; i < PAD_PORTS; i++)
	{
		if (vibratePlayer[i].value != 1.0f)
		{
			small[i][0] = 0;
			large[i][0] = 0;
		}

		Pad_SetActuators(padSlots[i][0].handle, small[i][0], large[i][0]);
	}
}

/*
=============
Pad_StickAxis
=============
*/
float Pad_StickAxis( unsigned char value )
{
	return (value - 127.0f) * 0.0078740157f;
}

/*
=================
Pad_StickDeadZone
=================
*/
float Pad_StickDeadZone( float axis )
{
	if (axis > -0.33f && axis < 0.33f)
		axis = 0;

	return axis;
}

/*
================
Pad_DecodeReport
================
*/
void Pad_DecodeReport( pad_input_t* input, struct padButtonStatus* buttons )
{
	unsigned short pressed = ~buttons->btns;

	input->unused = 0;
	input->triangle = (pressed & PAD_TRIANGLE) != 0;
	input->circle = (pressed & PAD_CIRCLE) != 0;
	input->cross = (pressed & PAD_CROSS) != 0;
	input->square = (pressed & PAD_SQUARE) != 0;
	input->l1 = (pressed & PAD_L1) != 0;
	input->r1 = (pressed & PAD_R1) != 0;
	input->l2 = (pressed & PAD_L2) != 0;
	input->r2 = (pressed & PAD_R2) != 0;
	input->left = (pressed & PAD_LEFT) != 0;
	input->right = (pressed & PAD_RIGHT) != 0;
	input->up = (pressed & PAD_UP) != 0;
	input->down = (pressed & PAD_DOWN) != 0;
	input->l3 = (pressed & PAD_L3) != 0;
	input->r3 = (pressed & PAD_R3) != 0;
	input->leftX = Pad_StickAxis(buttons->ljoy_h);
	input->leftY = Pad_StickAxis(buttons->ljoy_v);
	input->rightX = Pad_StickAxis(buttons->rjoy_h);
	input->rightY = Pad_StickAxis(buttons->rjoy_v);
	input->start = (pressed & PAD_START) != 0;
	input->select = (pressed & PAD_SELECT) != 0;
}

/*
===============
Pad_InputActive
===============
*/
int Pad_InputActive( pad_input_t* input )
{
	float activity;

	activity = input->triangle + input->circle + input->cross + input->square +
		input->l1 + input->r1 + input->l2 + input->r2 + input->left + input->right +
		input->up + input->down + input->l3 + input->r3;
	if (input->leftX < -0.33f || input->leftX > 0.33f)
		activity += 1;

	if (input->leftY < -0.33f || input->leftY > 0.33f)
		activity += 1;

	if (input->rightX < -0.33f || input->rightX > 0.33f)
		activity += 1;

	if (input->rightY < -0.33f || input->rightY > 0.33f)
		activity += 1;

	return activity + input->start + input->select != 0;
}

/*
==============
Pad_ReadReport
==============
*/
int Pad_ReadReport( pad_port_t* pad )
{
	struct padButtonStatus buttons;
	int setup = PAD_SETUP_DETECT;

	if (padInfoMode(pad->port, pad->slot, PAD_MODECURID, -1) == PAD_ANALOG_ID &&
		padRead(pad->port, pad->slot, &buttons))
	{
		setup = PAD_SETUP_READY;
		pad->reports[pad->nextReport] = pad->input;
		pad->nextReport = (pad->nextReport + 1) % PAD_REPORT_HISTORY;

		if (pad->reportCount < PAD_REPORT_HISTORY)
			pad->reportCount++;

		Pad_DecodeReport(&pad->input, &buttons);

		if (Pad_InputActive(&pad->input))
			pad->lastInput = Sys_Milliseconds();
	}

	pad->setup = setup;
	return setup;
}

/*
=============
Pad_LastInput
=============
*/
uint64_t Pad_LastInput( void )
{
	uint64_t lastInput = 0;
	int port, slot, handle;

	for (port = 0; port < PAD_PORTS; port++)
	{
		for (slot = 0; slot < PAD_SLOTS; slot++)
		{
			handle = padSlots[port][slot].handle;
			if (handle != -1 && lastInput < ps2Pads[handle].lastInput)
				lastInput = ps2Pads[handle].lastInput;
		}
	}

	return lastInput;
}

/*
=================
Pad_ResetIdleTime
=================
*/
void Pad_ResetIdleTime( void )
{
	uint64_t now = Sys_Milliseconds();
	int i;

	for (i = 0; i < PAD_PORTS; i++)
	{
		if (ps2Pads[i].open)
			ps2Pads[i].lastInput = now;
	}
}

/*
==================
Pad_HasRecentInput
==================
*/
int Pad_HasRecentInput( uint64_t milliseconds )
{
	uint64_t now = Sys_Milliseconds();
	uint64_t elapsed = 0;
	int foundPad = 0;
	int i;

	for (i = 0; i < PAD_PORTS; i++)
	{
		uint64_t lastInput;
		uint64_t difference;

		if (!ps2Pads[i].open)
			continue;

		lastInput = ps2Pads[i].lastInput;

		if (now < lastInput)
			difference = now + 0xffffffffU - lastInput;
		else
			difference = now - lastInput;

		if (!foundPad || difference < elapsed)
			elapsed = difference;

		foundPad = 1;
	}

	return elapsed <= milliseconds;
}

/*
===================
Pad_TrianglePressed
===================
*/
float Pad_TrianglePressed( int handle, int refresh )
{
	pad_input_t* last = Pad_LastReport(&ps2Pads[handle]);

	if (last && last->triangle <= PAD_PRESS_THRESHOLD && Pad_Triangle(handle, refresh) > PAD_PRESS_THRESHOLD)
		return 1.0f;

	return 0.0f;
}

/*
=================
Pad_CirclePressed
=================
*/
float Pad_CirclePressed( int handle, int refresh )
{
	pad_input_t* last = Pad_LastReport(&ps2Pads[handle]);

	if (last && last->circle <= PAD_PRESS_THRESHOLD && Pad_Circle(handle, refresh) > PAD_PRESS_THRESHOLD)
		return 1.0f;

	return 0.0f;
}

/*
================
Pad_CrossPressed
================
*/
float Pad_CrossPressed( int handle, int refresh )
{
	pad_input_t* last = Pad_LastReport(&ps2Pads[handle]);

	if (last && last->cross <= PAD_PRESS_THRESHOLD && Pad_Cross(handle, refresh) > PAD_PRESS_THRESHOLD)
		return 1.0f;

	return 0.0f;
}

/*
=================
Pad_SquarePressed
=================
*/
float Pad_SquarePressed( int handle, int refresh )
{
	pad_input_t* last = Pad_LastReport(&ps2Pads[handle]);

	if (last && last->square <= PAD_PRESS_THRESHOLD && Pad_Square(handle, refresh) > PAD_PRESS_THRESHOLD)
		return 1.0f;

	return 0.0f;
}

/*
=============
Pad_L1Pressed
=============
*/
float Pad_L1Pressed( int handle, int refresh )
{
	pad_input_t* last = Pad_LastReport(&ps2Pads[handle]);

	if (last && last->l1 <= PAD_PRESS_THRESHOLD && Pad_L1(handle, refresh) > PAD_PRESS_THRESHOLD)
		return 1.0f;

	return 0.0f;
}

/*
=============
Pad_R1Pressed
=============
*/
float Pad_R1Pressed( int handle, int refresh )
{
	pad_input_t* last = Pad_LastReport(&ps2Pads[handle]);

	if (last && last->r1 <= PAD_PRESS_THRESHOLD && Pad_R1(handle, refresh) > PAD_PRESS_THRESHOLD)
		return 1.0f;

	return 0.0f;
}

/*
=============
Pad_L2Pressed
=============
*/
float Pad_L2Pressed( int handle, int refresh )
{
	pad_input_t* last = Pad_LastReport(&ps2Pads[handle]);

	if (last && last->l2 <= PAD_PRESS_THRESHOLD && Pad_L2(handle, refresh) > PAD_PRESS_THRESHOLD)
		return 1.0f;

	return 0.0f;
}

/*
=============
Pad_R2Pressed
=============
*/
float Pad_R2Pressed( int handle, int refresh )
{
	pad_input_t* last = Pad_LastReport(&ps2Pads[handle]);

	if (last && last->r2 <= PAD_PRESS_THRESHOLD && Pad_R2(handle, refresh) > PAD_PRESS_THRESHOLD)
		return 1.0f;

	return 0.0f;
}

/*
===============
Pad_LeftPressed
===============
*/
float Pad_LeftPressed( int handle, int refresh )
{
	pad_input_t* last = Pad_LastReport(&ps2Pads[handle]);
	int held = 0;

	if (last && (last->left > PAD_PRESS_THRESHOLD || last->leftX < -PAD_STICK_THRESHOLD))
		held = 1;

	if (!held && (Pad_Left(handle, refresh) > PAD_PRESS_THRESHOLD || Pad_LeftStickX(handle, refresh) < -PAD_STICK_THRESHOLD))
		return 1.0f;

	return 0.0f;
}

/*
================
Pad_RightPressed
================
*/
float Pad_RightPressed( int handle, int refresh )
{
	pad_input_t* last = Pad_LastReport(&ps2Pads[handle]);
	int held = 0;

	if (last && (last->right > PAD_PRESS_THRESHOLD || last->leftX > PAD_STICK_THRESHOLD))
		held = 1;

	if (!held && (Pad_Right(handle, refresh) > PAD_PRESS_THRESHOLD || Pad_LeftStickX(handle, refresh) > PAD_STICK_THRESHOLD))
		return 1.0f;

	return 0.0f;
}

/*
===============
Pad_DownPressed
===============
*/
float Pad_DownPressed( int handle, int refresh )
{
	pad_input_t* last = Pad_LastReport(&ps2Pads[handle]);
	int held = 0;

	if (last && (last->down > PAD_PRESS_THRESHOLD || last->leftY > PAD_STICK_THRESHOLD))
		held = 1;

	if (!held && (Pad_Down(handle, refresh) > PAD_PRESS_THRESHOLD || Pad_LeftStickY(handle, refresh) > PAD_STICK_THRESHOLD))
		return 1.0f;

	return 0.0f;
}

/*
=============
Pad_UpPressed
=============
*/
float Pad_UpPressed( int handle, int refresh )
{
	pad_input_t* last = Pad_LastReport(&ps2Pads[handle]);
	int held = 0;

	if (last && (last->up > PAD_PRESS_THRESHOLD || last->leftY < -PAD_STICK_THRESHOLD))
		held = 1;

	if (!held && (Pad_Up(handle, refresh) > PAD_PRESS_THRESHOLD || Pad_LeftStickY(handle, refresh) < -PAD_STICK_THRESHOLD))
		return 1.0f;

	return 0.0f;
}

/*
=============
Pad_L3Pressed
=============
*/
float Pad_L3Pressed( int handle, int refresh )
{
	pad_input_t* last = Pad_LastReport(&ps2Pads[handle]);

	if (last && last->l3 <= PAD_PRESS_THRESHOLD && Pad_L3(handle, refresh) > PAD_PRESS_THRESHOLD)
		return 1.0f;

	return 0.0f;
}

/*
=============
Pad_R3Pressed
=============
*/
float Pad_R3Pressed( int handle, int refresh )
{
	pad_input_t* last = Pad_LastReport(&ps2Pads[handle]);

	if (last && last->r3 <= PAD_PRESS_THRESHOLD && Pad_R3(handle, refresh) > PAD_PRESS_THRESHOLD)
		return 1.0f;

	return 0.0f;
}

/*
================
Pad_StartPressed
================
*/
float Pad_StartPressed( int handle, int refresh )
{
	pad_input_t* last = Pad_LastReport(&ps2Pads[handle]);

	if (last && last->start <= PAD_PRESS_THRESHOLD && Pad_Start(handle, refresh) > PAD_PRESS_THRESHOLD)
		return 1.0f;

	return 0.0f;
}

/*
=================
Pad_SelectPressed
=================
*/
float Pad_SelectPressed( int handle, int refresh )
{
	pad_input_t* last = Pad_LastReport(&ps2Pads[handle]);

	if (last && last->select <= PAD_PRESS_THRESHOLD && Pad_Select(handle, refresh) > PAD_PRESS_THRESHOLD)
		return 1.0f;

	return 0.0f;
}

/*
============
Pad_Triangle
============
*/
float Pad_Triangle( int handle, int refresh )
{
	if (refresh == 1)
		Pad_ReadReport(&ps2Pads[handle]);

	return ps2Pads[handle].input.triangle;
}

/*
==========
Pad_Circle
==========
*/
float Pad_Circle( int handle, int refresh )
{
	if (refresh == 1)
		Pad_ReadReport(&ps2Pads[handle]);

	return ps2Pads[handle].input.circle;
}

/*
=========
Pad_Cross
=========
*/
float Pad_Cross( int handle, int refresh )
{
	if (refresh == 1)
		Pad_ReadReport(&ps2Pads[handle]);

	return ps2Pads[handle].input.cross;
}

/*
==========
Pad_Square
==========
*/
float Pad_Square( int handle, int refresh )
{
	if (refresh == 1)
		Pad_ReadReport(&ps2Pads[handle]);

	return ps2Pads[handle].input.square;
}

/*
======
Pad_L1
======
*/
float Pad_L1( int handle, int refresh )
{
	if (refresh == 1)
		Pad_ReadReport(&ps2Pads[handle]);

	return ps2Pads[handle].input.l1;
}

/*
======
Pad_R1
======
*/
float Pad_R1( int handle, int refresh )
{
	if (refresh == 1)
		Pad_ReadReport(&ps2Pads[handle]);

	return ps2Pads[handle].input.r1;
}

/*
======
Pad_L2
======
*/
float Pad_L2( int handle, int refresh )
{
	if (refresh == 1)
		Pad_ReadReport(&ps2Pads[handle]);

	return ps2Pads[handle].input.l2;
}

/*
======
Pad_R2
======
*/
float Pad_R2( int handle, int refresh )
{
	if (refresh == 1)
		Pad_ReadReport(&ps2Pads[handle]);

	return ps2Pads[handle].input.r2;
}

/*
========
Pad_Left
========
*/
float Pad_Left( int handle, int refresh )
{
	if (refresh == 1)
		Pad_ReadReport(&ps2Pads[handle]);

	return ps2Pads[handle].input.left;
}

/*
=========
Pad_Right
=========
*/
float Pad_Right( int handle, int refresh )
{
	if (refresh == 1)
		Pad_ReadReport(&ps2Pads[handle]);

	return ps2Pads[handle].input.right;
}

/*
======
Pad_Up
======
*/
float Pad_Up( int handle, int refresh )
{
	if (refresh == 1)
		Pad_ReadReport(&ps2Pads[handle]);

	return ps2Pads[handle].input.up;
}

/*
========
Pad_Down
========
*/
float Pad_Down( int handle, int refresh )
{
	if (refresh == 1)
		Pad_ReadReport(&ps2Pads[handle]);

	return ps2Pads[handle].input.down;
}

/*
======
Pad_L3
======
*/
float Pad_L3( int handle, int refresh )
{
	if (refresh == 1)
		Pad_ReadReport(&ps2Pads[handle]);

	return ps2Pads[handle].input.l3;
}

/*
======
Pad_R3
======
*/
float Pad_R3( int handle, int refresh )
{
	if (refresh == 1)
		Pad_ReadReport(&ps2Pads[handle]);

	return ps2Pads[handle].input.r3;
}

/*
==============
Pad_LeftStickX
==============
*/
float Pad_LeftStickX( int handle, int refresh )
{
	if (refresh == 1)
		Pad_ReadReport(&ps2Pads[handle]);

	return ps2Pads[handle].input.leftX;
}

/*
==============
Pad_LeftStickY
==============
*/
float Pad_LeftStickY( int handle, int refresh )
{
	if (refresh == 1)
		Pad_ReadReport(&ps2Pads[handle]);

	return ps2Pads[handle].input.leftY;
}

/*
===============
Pad_RightStickX
===============
*/
float Pad_RightStickX( int handle, int refresh )
{
	if (refresh == 1)
		Pad_ReadReport(&ps2Pads[handle]);

	return ps2Pads[handle].input.rightX;
}

/*
===============
Pad_RightStickY
===============
*/
float Pad_RightStickY( int handle, int refresh )
{
	if (refresh == 1)
		Pad_ReadReport(&ps2Pads[handle]);

	return ps2Pads[handle].input.rightY;
}

/*
=========
Pad_Start
=========
*/
float Pad_Start( int handle, int refresh )
{
	if (refresh == 1)
		Pad_ReadReport(&ps2Pads[handle]);

	return ps2Pads[handle].input.start;
}

/*
==========
Pad_Select
==========
*/
float Pad_Select( int handle, int refresh )
{
	if (refresh == 1)
		Pad_ReadReport(&ps2Pads[handle]);

	return ps2Pads[handle].input.select;
}

/*
===============
Pad_ValidHandle
===============
*/
int Pad_ValidHandle( unsigned int handle )
{
	return handle < PAD_PORTS;
}

/*
==============
Pad_LastReport
==============
*/
pad_input_t* Pad_LastReport( pad_port_t* pad )
{
	int report;

	if (!pad->reportCount)
		return NULL;

	report = pad->nextReport - 1;
	if (report < 0)
		report = PAD_REPORT_HISTORY - 1;

	return &pad->reports[report];
}

/*
============
Pad_ReadKeys
============
*/
unsigned int Pad_ReadKeys( pad_slot_t* slot, pad_input_t* input, int port )
{
	unsigned int keys = 0;
	float x, y, radius;

	if (input->up)
		keys |= 1U << 0;

	if (input->down)
		keys |= 1U << 1;

	if (input->left)
		keys |= 1U << 2;

	if (input->right)
		keys |= 1U << 3;

	if (input->triangle)
		keys |= 1U << 4;

	if (input->cross)
		keys |= 1U << 5;

	if (input->square)
		keys |= 1U << 6;

	if (input->circle)
		keys |= 1U << 7;

	if (input->l1)
		keys |= 1U << 8;

	if (input->l2)
		keys |= 1U << 9;

	if (input->l3)
		keys |= 1U << 10;

	if (input->r1)
		keys |= 1U << 11;

	if (input->r2)
		keys |= 1U << 12;

	if (input->r3)
		keys |= 1U << 13;

	if (input->select)
		keys |= 1U << 14;

	if (input->start)
		keys |= 1U << 15;

	if (cl[0].intermission)
		return keys;

	x = Pad_StickDeadZone(input->leftX);
	y = Pad_StickDeadZone(input->leftY);
	radius = x * x + y * y;
	if (radius > 0.0f && radius < smallAnalogZone[port].value)
		keys |= 1U << PAD_LEFTSTICK_SMALL_MOVE;

	if (in_leftStickXLook[port].state & KB_DOWN)
		slot->lookX = x;

	if (in_leftStickYLook[port].state & KB_DOWN)
		slot->lookY = y;

	if (in_leftStickForwardMove[port].state & KB_DOWN)
		padForwardMove[port] = fabsf(y) * fabsf(y);

	if (in_leftStickSideMove[port].state & KB_DOWN)
		padSideMove[port] = fabsf(x) * fabsf(x);

	if (x > 0.0f)
		keys |= 1U << PAD_LEFTSTICK_RIGHT;

	if (x < 0.0f)
		keys |= 1U << PAD_LEFTSTICK_LEFT;

	if (y > 0.0f)
		keys |= 1U << PAD_LEFTSTICK_DOWN;

	if (y < 0.0f)
		keys |= 1U << PAD_LEFTSTICK_UP;

	x = Pad_StickDeadZone(input->rightX);
	y = Pad_StickDeadZone(input->rightY);
	radius = x * x + y * y;
	if (radius > 0.0f && radius < smallAnalogZone[port].value)
		keys |= 1U << PAD_RIGHTSTICK_SMALL_MOVE;

	if (in_rightStickXLook[port].state & KB_DOWN)
		slot->lookX = x;

	if (in_rightStickYLook[port].state & KB_DOWN)
		slot->lookY = y;

	if (in_rightStickForwardMove[port].state & KB_DOWN)
		padForwardMove[port] = fabsf(y) * fabsf(y);

	if (in_rightStickSideMove[port].state & KB_DOWN)
		padSideMove[port] = fabsf(x) * fabsf(x);

	if (x > 0.0f)
		keys |= 1U << PAD_RIGHTSTICK_RIGHT;

	if (x < 0.0f)
		keys |= 1U << PAD_RIGHTSTICK_LEFT;

	if (y > 0.0f)
		keys |= 1U << PAD_RIGHTSTICK_DOWN;

	if (y < 0.0f)
		keys |= 1U << PAD_RIGHTSTICK_UP;

	return keys;
}

/*
==============
Pad_UpdateKeys
==============
*/
void Pad_UpdateKeys( pad_slot_t* slot, int port, unsigned int keys )
{
	pad_key_t* key;
	unsigned int i;

	key = slot->keys + (port * PAD_NUM_KEYS);

	for (i = 0; i < PAD_NUM_KEYS; i++, key++)
	{
		if (keys & (1U << i))
		{
			if (key->state == PAD_KEY_UP)
				key->state = PAD_KEY_PRESSED;
			else if (key->state == PAD_KEY_HELD)
				key->state = PAD_KEY_REPEAT;
		}
	}

	for (i = 0; i < slot->numKeys; i++)
	{
		key = &slot->keys[i];

		if (key->state == PAD_KEY_PRESSED || key->state == PAD_KEY_REPEAT)
		{
			key->state = PAD_KEY_HELD;
			Key_Event(key->key, 1);
		}
		else if (key->state == PAD_KEY_HELD)
		{
			key->state = PAD_KEY_UP;
			Key_Event(key->key, 0);
		}
	}
}

/*
================
Pad_Disconnected
================
*/
void Pad_Disconnected( int port, int inputMode )
{
	if (port != 1 || host_numclients < 2)
		return;

	if (inputMode == 1)
		padGameNotice[port] = 2;
	else if (inputMode > 0 && inputMode < 5 && padFrontendNotice[port] != 3)
		padFrontendNotice[port] = 2;
}

/*
=============
Pad_Connected
=============
*/
void Pad_Connected( int port, int inputMode )
{
	if (port != 1 || host_numclients < 2)
		return;

	if (inputMode == 1)
		padGameNotice[port] = 1;
	else if (inputMode > 0 && inputMode < 5 && padFrontendNotice[port] == 2)
		padFrontendNotice[port] = 1;
}

/*
============
Pad_Update
============
*/
void Pad_Update( int inputMode )
{
	pad_slot_t* current;
	pad_port_t* pad;
	unsigned int keys;
	int port, slot;

	for (port = 0; port < PAD_PORTS; port++)
	{
		for (slot = 0; slot < PAD_SLOTS; slot++)
		{
			current = &padSlots[port][slot];

			if (current->handle == -1 || !current->keysInitialized)
				continue;

			pad = &ps2Pads[current->handle];

			if (current->setup == PAD_SETUP_READY)
			{
				current->lookX = current->lookY = 0;
				padSideMove[port] = padForwardMove[port] = 1;
				current->setup = Pad_ReadReport(pad);
				keys = 0;

				if (current->setup == PAD_SETUP_READY &&
					!(inputMode == 2 && port == 1) &&
					!(inputMode == 3 && port == 0) &&
					!(inputMode == 4 && port == 1 && host_numclients == 1))
					keys = Pad_ReadKeys(current, &pad->input, port);
				Pad_UpdateKeys(current, port, keys);

				if (current->setup != PAD_SETUP_READY)
					Pad_Disconnected(port, inputMode);
			}
			else
			{
				current->setup = Pad_UpdatePort(pad);
				if (current->setup == PAD_SETUP_READY)
					Pad_Connected(port, inputMode);
			}
		}
	}

	for (port = 0; port < PAD_PORTS; port++)
		padReady[port] = padSlots[port][0].setup == PAD_SETUP_READY;

	Pad_UpdateActuators();
}

/*
============
Pad_Move
============
*/
void Pad_Move( int localClient )
{
	float x = 0.0f, y = 0.0f;
	float speed = host_frametime;
	float scale;
	float* angles;
	pad_slot_t* slot;

	if (sv.paused || (unsigned int)localClient >= PAD_PORTS)
		return;

	angles = cl[localClient].viewangles;
	slot = &padSlots[localClient][0];
	x = slot->lookX;
	y = slot->lookY;

	if (joyyawthreshold.value < fabsf(x))
		angles[YAW] += ((x * x) * x) * ((padYawScale[localClient] * speed) * cl_yawspeed.value);

	if (joypitchthreshold.value < fabsf(y))
	{
		scale = ((y * y) * y) * ((padPitchScale[localClient] * speed) * cl_pitchspeed.value);

		if (m_pitch[localClient].value >= 0.0f)
			angles[PITCH] += scale;
		else
			angles[PITCH] -= scale;

		V_StopPitchDrift(localClient);
	}
	else if (!lookspring.value)
		V_StopPitchDrift(localClient);

	if (angles[PITCH] > cl_pitchdown.value)
		angles[PITCH] = cl_pitchdown.value;

	if (angles[PITCH] < -cl_pitchup.value)
		angles[PITCH] = -cl_pitchup.value;
}

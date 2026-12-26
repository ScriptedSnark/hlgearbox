// ui.c

#include <stdlib.h>
#include <string.h>

#include "console.h"
#include "../Gbx/Jade/Memory.h"

#define UI_EVENT_KEY		(1 << 0)
#define UI_EVENT_MOUSE		(1 << 1)

typedef struct uievent_s
{
	int			flags;
	int			x, y;
	int			key;
	struct uievent_s* next;
} uievent_t;

uievent_t* ui_events;

/*
================
UI_LinkEvent
================
*/
void UI_LinkEvent( uievent_t* pevent )
{
	uievent_t* p;

	if (!ui_events)
	{
		ui_events = pevent;
		return;
	}

	for (p = ui_events; p->next; p = p->next)
		;

	p->next = pevent;
}

/*
================
UI_AddMouseEvent
================
*/
void UI_AddMouseEvent( int x, int y )
{
	uievent_t* pevent;

	pevent = (uievent_t*)malloc(sizeof(uievent_t));
	memset(pevent, 0, sizeof(uievent_t));

	pevent->flags |= UI_EVENT_MOUSE;
	pevent->x = x;
	pevent->y = y;

	UI_LinkEvent(pevent);
}

/*
================
UI_Disabled
================
*/
void UI_Disabled( void )
{
	Con_Printf("UI disabled\n");
}

/*
================
UI_GetEvent
================
*/
uievent_t* UI_GetEvent( void )
{
	uievent_t* pevent;

	pevent = ui_events;
	if (!pevent)
		return NULL;

	ui_events = pevent->next;
	return pevent;
}

/*
================
UI_FreeEvent
================
*/
void UI_FreeEvent( uievent_t* pevent )
{
	free(pevent);
}

/*
================
UI_AddKeyEvent
================
*/
void UI_AddKeyEvent( int key )
{
	uievent_t* pevent;

	pevent = (uievent_t*)malloc(sizeof(uievent_t));
	memset(pevent, 0, sizeof(uievent_t));

	pevent->flags |= UI_EVENT_KEY;
	pevent->key = key;

	UI_LinkEvent(pevent);
}

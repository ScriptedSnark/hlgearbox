#include <kernel.h>
#include <libcdvd.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>
#include "GUIRuntime.h"
#include "HalfLife.h"
#include "../Gbx/CDSound.h"
#include "../engine/common.h"

#define DISC_VOLUME_SECTOR 16

int g_iDiscFailureLock = -1;
int g_iDiscFailureStateLock;
int g_iDiscFailureDone;
int g_fDiscFailureActive;
unsigned char g_DiscFailureSector[CD_SECTOR_SIZE] __attribute__((aligned(64)));

/*
====================
CD_DiscFailurePrintf
====================
*/
void CD_DiscFailurePrintf( const char* pszFormat, ... )
{
	char szText[1024];
	va_list args;

	va_start(args, pszFormat);
	vsprintf(szText, pszFormat, args);
	va_end(args);

	printf("%s", szText);
}

/*
==================
CD_InitDiscFailure
==================
*/
int CD_InitDiscFailure( void )
{
	if (g_iDiscFailureLock >= 0)
		return 1;

	ee_sema_t sema = { 0, 1, 1, 0, 0, 0 };
	g_iDiscFailureLock = CreateSema(&sema);
	if (g_iDiscFailureLock < 0)
		return 0;

	g_iDiscFailureStateLock = CreateSema(&sema);
	if (g_iDiscFailureStateLock >= 0)
	{
		sema.init_count = 0;
		g_iDiscFailureDone = CreateSema(&sema);
		if (g_iDiscFailureDone >= 0)
			return 1;

		DeleteSema(g_iDiscFailureStateLock);
	}

	DeleteSema(g_iDiscFailureLock);
	g_iDiscFailureLock = -1;
	return 0;
}

/*
====================
CD_DiscFailureActive
====================
*/
int CD_DiscFailureActive( void )
{
	WaitSema(g_iDiscFailureStateLock);

	int active = g_fDiscFailureActive;
	SignalSema(g_iDiscFailureStateLock);
	return active;
}

/*
==================
CD_WaitDiscFailure
==================
*/
void CD_WaitDiscFailure( void )
{
	if (CD_DiscFailureActive() == 1)
		WaitSema(g_iDiscFailureDone);
}

/*
============
CD_TestDisc
============
*/
int CD_TestDisc( void )
{
	if (sceCdDiskReady(1) != SCECdComplete)
		return 0;

	sceCdRMode mode = { 5, SCECdSpinNom, SCECdSecS2048, 0 };

	if (sceCdRead(DISC_VOLUME_SECTOR, 1, g_DiscFailureSector, &mode) == 1)
		return sceCdSync(0) == 0;

	return 0;
}

/*
====================
CD_HandleDiscFailure
====================
*/
void CD_HandleDiscFailure( void )
{
	WaitSema(g_iDiscFailureLock);
	void* data = NULL;
	int length;

	SystemPak_GetFile("GUIs/DiscFail.pak", &data, &length);

	if (data)
	{
		hlpak_t pak;

		HLPak_Init(&pak);

		if (HLPak_Attach(&pak, data, length) && HLPak_FindFile(&pak, "DiscFail.txt") >= 0)
		{
			CGUI gui;

			WaitSema(g_iDiscFailureStateLock);
			PollSema(g_iDiscFailureDone);
			g_fDiscFailureActive = 1;
			SignalSema(g_iDiscFailureStateLock);

			HalfLife_PushInputMode();
			HalfLife_SetInputMode(FRONTEND_INPUT_MODE);

			gui.Initialize(&pak, "DiscFail.txt", 0);

			HalfLife_PushInputGUI();
			HalfLife_SetInputGUI(&gui);

			do
			{
				HalfLife_UpdateInput(FRONTEND_INPUT_MODE);
				gui.DrawBegin();
				gui.Update();
				gui.DrawEnd();
			} while (!gui.GetExit() && !CD_TestDisc());

			HalfLife_PopInputGUI();
			HLPak_Close(&pak);
			HalfLife_PopInputMode();

			WaitSema(g_iDiscFailureStateLock);
			g_fDiscFailureActive = 0;

			SignalSema(g_iDiscFailureDone);
			SignalSema(g_iDiscFailureStateLock);
		}
	}
	SignalSema(g_iDiscFailureLock);
}

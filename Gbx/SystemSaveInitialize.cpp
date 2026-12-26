#include "SystemSaveInitialize.h"
#include "GameSave.h"
#include "HLPak.h"
#include "MemFileSystem.h"
#include "MemoryCard.h"
#include "../engine/cl_input.h"
#include "../engine/cmd.h"
#include "../engine/cvar.h"
#include "../engine/keys.h"
#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>
#include "Jade/Memory.h"

#define SYSTEMSAVE_ICON_BYTES 964
#define SYSTEMSAVE_FREE_BYTES (50 * 1024)
#define SYSTEMSAVE_CARD_TRIES 5
#define SYSTEMSAVE_CHECK_INTERVAL 10

extern kbutton_t in_mlook[MAX_LOCAL_CLIENTS], in_jlook[MAX_LOCAL_CLIENTS];
extern "C" void S_UpdateVolume( void );

int g_iSystemSaveFormatRetries;
unsigned int g_iSystemSaveFrames;
int g_iSystemSaveFirstSlot;

/*
=================
SystemSave_Format
=================
*/
int SystemSave_Format( int iSlot )
{
	if (MemoryCard_Format(iSlot) == MEMORYCARD_SUCCESS)
	{
		g_iSystemSaveFormatRetries = 0;
		return 0;
	}

	g_iSystemSaveFormatRetries++;
	return g_iSystemSaveFormatRetries >= SYSTEMSAVE_CARD_TRIES ? 2 : 1;
}

/*
========================
SystemSave_WriteVariables
========================
*/
void SystemSave_WriteVariables( MemFile* pFile, int flags )
{
	for (cvar_t* pVar = cvar_vars; pVar; pVar = pVar->next)
	{
		if ((pVar->flags & flags) == flags)
			MemFS_Printf(pFile, "%s \"%s\"\r\n", pVar->name, pVar->string);
	}
}

void SystemSave_WriteConfig( MemFile* pFile );

/*
========================
SystemSave_WriteSnapshot
========================
*/
int SystemSave_WriteSnapshot( const char* pszName )
{
	MemFile* pFile = MemFS_Open(pszName, "w");

	if (!pFile)
		return 0;

	for (cvar_t* pVar = cvar_vars; pVar; pVar = pVar->next)
	{
		if (pVar->flags & FCVAR_SYSTEM)
			MemFS_Printf(pFile, "%s", pVar->string);
	}

	SystemSave_WriteConfig(pFile);
	MemFS_Close(pFile);
	return 1;
}

/*
========================
SystemSave_WriteSettings
========================
*/
int SystemSave_WriteSettings( int iSlot )
{
	char szPath[80];

	sprintf(szPath, "%sSYSTEM/system.cfg", g_szMemoryCardDirectory);

	MemFile* pFile = MemFS_Open("system.cfg", "w");

	if (!pFile)
		return 0;

	SystemSave_WriteVariables(pFile, FCVAR_SYSTEM);
	SystemSave_WriteConfig(pFile);
	MemFS_Close(pFile);

	int fWritten = MemFS_SaveToCard("system.cfg", szPath, iSlot) == 1;
	MemFS_Remove("system.cfg");
	return fWritten;
}

/*
=====================
SystemSave_WriteIcons
=====================
*/
int SystemSave_WriteIcons( int iSlot )
{
	hlpak_t pak;

	HLPak_Init(&pak);
	pak.mode = HLPAK_HEAP;

	int fWritten = HLPak_Load(&pak, "ICONS\\SYSSAVE.PAK;1");

	if (fWritten)
	{
		for (int i = 0; i < pak.numfiles; i++)
		{
			char szPath[80];
			hlpakfile_t* pFile = &pak.files[i];

			sprintf(szPath, "%sSYSTEM/%s", g_szMemoryCardDirectory, pFile->name);

			if (!MemoryCard_WriteFile(iSlot, szPath, pFile->filelen, pak.data + pFile->filepos))
			{
				fWritten = 0;
				break;
			}
		}
	}

	HLPak_Close(&pak);
	return fWritten;
}

/*
=================
SystemSave_Create
=================
*/
int SystemSave_Create( int iSlot )
{
	char szDirectory[32], szName[32];

	sprintf(szDirectory, "%sSYSTEM", g_szMemoryCardDirectory);

	int iSearch;
	int iResult = MemoryCard_FindFirst(iSlot, szDirectory, &iSearch, szName);

	if (iResult)
		return 0;

	if (iSearch == -1)
		iResult = MemoryCard_MakeDirectory(iSlot, szDirectory);
	else
		MemoryCard_FindClose(iSearch);

	if (iResult)
		return 0;

	if (GameSave_WriteMarker(iSlot, szDirectory) != 1)
		return 0;

	if (SystemSave_WriteSettings(iSlot) != 1)
		return 0;

	return SystemSave_WriteIcons(iSlot) == 1;
}

/*
======================
SystemSave_ChooseSlots
======================
*/
int SystemSave_ChooseSlots( int iFirst, int iSecond )
{
	switch (iFirst)
	{
	case SYSTEMSAVE_UNAVAILABLE:
		if (iSecond == SYSTEMSAVE_UNFORMATTED)
			return 6;

		if (iSecond == SYSTEMSAVE_CAN_CREATE)
			return 14;

		if (iSecond == SYSTEMSAVE_NO_SPACE)
			return 12;

		return 4;

	case SYSTEMSAVE_UNFORMATTED:
		return iSecond == SYSTEMSAVE_CAN_CREATE ? 14 : 5;

	case SYSTEMSAVE_CAN_CREATE:
		return 13;

	case SYSTEMSAVE_NO_SPACE:
		if (iSecond == SYSTEMSAVE_UNFORMATTED)
			return 6;

		return iSecond == SYSTEMSAVE_CAN_CREATE ? 14 : 11;
	}

	return 2;
}

/*
===================
SystemSave_RunState
===================
*/
int SystemSave_RunState( int iState )
{
	int fChanged = 0;

	if (!(g_iSystemSaveFrames % SYSTEMSAVE_CHECK_INTERVAL))
	{
		switch (iState)
		{
		case 2:
		case 3:
		case 4:
		case 5:
		case 6:
		case 11:
		case 12:
		case 26:
			fChanged = MemoryCard_CardChanged(0) == 1 || MemoryCard_CardChanged(1) == 1;
			break;

		case 9:
		case 13:
		case 17:
		case 19:
			fChanged = MemoryCard_CardChanged(0) == 1;
			break;

		case 10:
		case 14:
		case 18:
		case 20:
			fChanged = MemoryCard_CardChanged(1) == 1;
			break;
		}
	}

	g_iSystemSaveFrames++;

	if (fChanged)
		return 1;

	switch (iState)
	{
	case 1:
		return 2;

	case 2:
		g_iSystemSaveFirstSlot = SystemSave_ProbeSlot(0);
		return g_iSystemSaveFirstSlot == SYSTEMSAVE_VALID ? 19 : 3;

	case 3:
		{
			int iSecond = SystemSave_ProbeSlot(1);

			if (iSecond == SYSTEMSAVE_VALID)
				return 20;

			return SystemSave_ChooseSlots(g_iSystemSaveFirstSlot, iSecond);
		}

	case 7:
		return 9;
	case 8:
		return 10;

	case 9:
		switch (SystemSave_Format(0))
		{
		case 0: return 15;
		case 1: return 9;
		case 2: return 25;
		}

		break;

	case 10:
		switch (SystemSave_Format(1))
		{
		case 0: return 16;
		case 1: return 10;
		case 2: return 37;
		}

		break;

	case 15:
		return 17;
	case 16:
		return 18;
	case 17:
		return SystemSave_Create(0) == 1 ? 21 : 23;
	case 18:
		return SystemSave_Create(1) == 1 ? 22 : 35;

	case 19:
		if (SystemSave_LoadSettings(0) != 1)
			return 24;

		S_UpdateVolume();
		return 28;

	case 20:
		if (SystemSave_LoadSettings(1) != 1)
			return 36;

		S_UpdateVolume();
		return 28;

	case 21:
	case 22:
		return 28;
	case 29:
		return 31;
	case 30:
		return 32;
	case 31:
		return MemoryCard_Unformat(0) == MEMORYCARD_SUCCESS ? 1 : 25;
	case 32:
		return MemoryCard_Unformat(1) == MEMORYCARD_SUCCESS ? 1 : 37;
	case 33:
		return 19;
	case 34:
		return 20;

	case 4:
	case 5:
	case 6:
	case 11:
	case 12:
	case 13:
	case 14:
	case 23:
	case 24:
	case 25:
	case 26:
	case 27:
	case 28:
	case 35:
	case 36:
	case 37:
		return iState;
	}

	return 0;
}

/*
====================
SystemSave_CheckIcon
====================
*/
int SystemSave_CheckIcon( int iSlot, int* pResult )
{
	char szPath[80];

	sprintf(szPath, "%sSYSTEM/icon.sys", g_szMemoryCardDirectory);

	int iLength;
	*pResult = MemoryCard_GetFileSize(iSlot, szPath, &iLength);
	return !*pResult && iLength == SYSTEMSAVE_ICON_BYTES;
}

/*
====================
SystemSave_ProbeSlot
====================
*/
int SystemSave_ProbeSlot( int iSlot )
{
	int iState = SYSTEMSAVE_UNAVAILABLE;

	for (int iTry = 0; iTry < SYSTEMSAVE_CARD_TRIES; iTry++)
	{
		MemoryCard_UpdateSlot(iSlot);

		if (!MemoryCard_IsPS2Card(iSlot))
			iState = SYSTEMSAVE_UNAVAILABLE;
		else if (MemoryCard_GetFormat(iSlot) != MEMORYCARD_FORMATTED)
			iState = SYSTEMSAVE_UNFORMATTED;
		else
		{
			int iResult;

			if (SystemSave_CheckIcon(iSlot, &iResult))
				return SYSTEMSAVE_VALID;

			if (iResult == MEMORYCARD_SUCCESS)
				return SYSTEMSAVE_CAN_CREATE;

			if (iResult == MEMORYCARD_NOT_FOUND)
				return MemoryCard_FreeSpace(iSlot) >= SYSTEMSAVE_FREE_BYTES ? SYSTEMSAVE_CAN_CREATE : SYSTEMSAVE_NO_SPACE;

			iState = iResult == MEMORYCARD_NOT_FORMATTED ? SYSTEMSAVE_UNFORMATTED : SYSTEMSAVE_UNAVAILABLE;
		}
	}

	return iState;
}

/*
========================
SystemSave_CheckLoadSlot
========================
*/
int SystemSave_CheckLoadSlot( int iSlot )
{
	iSlot--;
	int iState = 2;

	for (int iTry = 0; iTry < SYSTEMSAVE_CARD_TRIES; iTry++)
	{
		MemoryCard_UpdateSlot(iSlot);

		if (!MemoryCard_IsPS2Card(iSlot))
			iState = 2;
		else if (MemoryCard_GetFormat(iSlot) != MEMORYCARD_FORMATTED)
			iState = 1;
		else
		{
			int iResult;

			if (SystemSave_CheckIcon(iSlot, &iResult))
				return 3;

			if (iResult == MEMORYCARD_SUCCESS || iResult == MEMORYCARD_NOT_FOUND)
				return 4;

			iState = iResult == MEMORYCARD_NOT_FORMATTED ? 1 : 2;
		}
	}

	return iState;
}

/*
========================
SystemSave_CheckWriteSlot
========================
*/
int SystemSave_CheckWriteSlot( int iSlot )
{
	iSlot--;
	int iState = 2;

	for (int iTry = 0; iTry < SYSTEMSAVE_CARD_TRIES; iTry++)
	{
		MemoryCard_UpdateSlot(iSlot);

		if (!MemoryCard_IsPS2Card(iSlot))
			iState = 2;
		else if (MemoryCard_GetFormat(iSlot) != MEMORYCARD_FORMATTED)
			iState = 1;
		else
		{
			int iResult;

			if (SystemSave_CheckIcon(iSlot, &iResult))
				return 5;

			if (iResult == MEMORYCARD_SUCCESS || iResult == MEMORYCARD_NOT_FOUND)
				return MemoryCard_FreeSpace(iSlot) >= SYSTEMSAVE_FREE_BYTES ? 4 : 3;

			iState = iResult == MEMORYCARD_NOT_FORMATTED ? 1 : 2;
		}
	}

	return iState;
}

/*
=======================
SystemSave_LoadSettings
=======================
*/
int SystemSave_LoadSettings( int iSlot )
{
	char szPath[80];

	sprintf(szPath, "%sSYSTEM/system.cfg", g_szMemoryCardDirectory);

	int iLength, iFile;

	if (MemoryCard_GetFileSize(iSlot, szPath, &iLength))
		return 0;

	if (MemoryCard_Open(iSlot, szPath, 0, MEMORYCARD_READ, &iFile))
		return 0;

	Jade_PushMemoryHint();
	Jade_SetMemoryHint(MEMORY_SHORT_LIVED);
	char* pszSettings = (char*)memalign(64, iLength + 1);
	Jade_PopMemoryHint();
	int fLoaded = 0;
	int iRead;

	if (pszSettings && !MemoryCard_Read(iFile, pszSettings, iLength, &iRead) && iRead == iLength)
	{
		pszSettings[iRead] = 0;
		Cbuf_AddText(pszSettings);
		Cbuf_Execute();
		fLoaded = 1;
	}

	Jade_AlignedFree(pszSettings);
	MemoryCard_Close(iFile);
	return fLoaded;
}

/*
===================
SystemSave_LoadSlot
===================
*/
int SystemSave_LoadSlot( int iSlot )
{
	int fLoaded = SystemSave_LoadSettings(iSlot - 1);

	S_UpdateVolume();
	return fLoaded;
}

/*
=====================
SystemSave_CreateSlot
=====================
*/
int SystemSave_CreateSlot( int iSlot )
{
	return SystemSave_Create(iSlot - 1);
}

/*
=====================
SystemSave_UpdateSlot
=====================
*/
int SystemSave_UpdateSlot( int iSlot )
{
	return SystemSave_WriteSettings(iSlot - 1);
}

/*
=====================
SystemSave_FormatSlot
=====================
*/
int SystemSave_FormatSlot( int iSlot )
{
	for (int iTry = 0; iTry < SYSTEMSAVE_CARD_TRIES; iTry++)
	{
		if (MemoryCard_Format(iSlot - 1) == MEMORYCARD_SUCCESS)
			return 1;
	}

	return 0;
}

/*
=====================
SystemSave_VerifyCard
=====================
*/
int SystemSave_VerifyCard( int iSlot )
{
	return MemoryCard_CardChanged(iSlot - 1) != 1;
}

void SystemSave_WriteBindings( MemFile* pFile );

/*
======================
SystemSave_WriteConfig
======================
*/
void SystemSave_WriteConfig( MemFile* pFile )
{
	MemFS_Printf(pFile, "unbindall\n");
	SystemSave_WriteBindings(pFile);
	SystemSave_WriteVariables(pFile, FCVAR_CONFIG);

	for (int i = 0; i < MAX_LOCAL_CLIENTS; i++)
	{
		if (in_mlook[i].state & KB_DOWN)
			MemFS_Printf(pFile, "+mlook %d\r\n", i);
		else
			MemFS_Printf(pFile, "-mlook %d\r\n", i);

		if (in_jlook[i].state & KB_DOWN)
			MemFS_Printf(pFile, "+jlook %d\r\n", i);
		else
			MemFS_Printf(pFile, "-jlook %d\r\n", i);

		if (in_leftStickXLook[i].state & KB_DOWN)
			MemFS_Printf(pFile, "+leftStickXLook %d\r\n", i);
		else
			MemFS_Printf(pFile, "-leftStickXLook %d\r\n", i);

		if (in_leftStickYLook[i].state & KB_DOWN)
			MemFS_Printf(pFile, "+leftStickYLook %d\r\n", i);
		else
			MemFS_Printf(pFile, "-leftStickYLook %d\r\n", i);

		if (in_rightStickXLook[i].state & KB_DOWN)
			MemFS_Printf(pFile, "+rightStickXLook %d\r\n", i);
		else
			MemFS_Printf(pFile, "-rightStickXLook %d\r\n", i);

		if (in_rightStickYLook[i].state & KB_DOWN)
			MemFS_Printf(pFile, "+rightStickYLook %d\r\n", i);
		else
			MemFS_Printf(pFile, "-rightStickYLook %d\r\n", i);

		if (in_leftStickForwardMove[i].state & KB_DOWN)
			MemFS_Printf(pFile, "+leftStickForwardMove %d\r\n", i);
		else
			MemFS_Printf(pFile, "-leftStickForwardMove %d\r\n", i);

		if (in_leftStickSideMove[i].state & KB_DOWN)
			MemFS_Printf(pFile, "+leftStickSideMove %d\r\n", i);
		else
			MemFS_Printf(pFile, "-leftStickSideMove %d\r\n", i);

		if (in_rightStickForwardMove[i].state & KB_DOWN)
			MemFS_Printf(pFile, "+rightStickForwardMove %d\r\n", i);
		else
			MemFS_Printf(pFile, "-rightStickForwardMove %d\r\n", i);

		if (in_rightStickSideMove[i].state & KB_DOWN)
			MemFS_Printf(pFile, "+rightStickSideMove %d\r\n", i);
		else
			MemFS_Printf(pFile, "-rightStickSideMove %d\r\n", i);
	}
}

/*
========================
SystemSave_WriteBindings
========================
*/
void SystemSave_WriteBindings( MemFile* pFile )
{
	for (int i = 0; i < MAX_KEYS; i++)
	{
		if (keybindings[i] && keybindings[i][0])
			MemFS_Printf(pFile, "bind \"%s\" \"%s\"\r\n", Key_KeynumToString(i), keybindings[i]);
	}
}

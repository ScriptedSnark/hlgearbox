#include "GUIElementInput.h"
#include "GUI.h"
#include "GUIRuntime.h"
#include "GUIScreen.h"
#include "../engine/keys.h"
#include <stdlib.h>
#include <string.h>
#include "../Gbx/Jade/Memory.h"

#define GUI_INPUT_KEY_NAMES		50
#define GUI_INPUT_KEY_LENGTH	20
#define GUI_INPUT_BINDING_KEYS	10
#define GUI_INPUT_ANY_KEY		-1

struct GUIInputKey
{
	char szName[GUI_INPUT_KEY_LENGTH];
	int iCount;
	int* pKeys;
};

struct GUIInputCommand
{
	int iKeyCount;
	int iKeys[GUI_INPUT_BINDING_KEYS];
	CGUICommand* pCommand;
};

int g_fFirstGUIInput = 1;
int g_iGUIInputKeyCount;
GUIInputKey g_GUIInputKeys[GUI_INPUT_KEY_NAMES];

/*
===============
GUI_AddInputKey
===============
*/
void GUI_AddInputKey( GUIInputKey* pInputKey, const char* pName, int key )
{
	int* pKeys = (int*)malloc((pInputKey->iCount + 1) * sizeof(int));

	if (pInputKey->pKeys)
	{
		memcpy(pKeys, pInputKey->pKeys, pInputKey->iCount * sizeof(int));
		free(pInputKey->pKeys);
	}

	pInputKey->pKeys = pKeys;
	pInputKey->pKeys[pInputKey->iCount++] = key;

	if (!pInputKey->szName[0])
	{
		strcpy(pInputKey->szName, pName);
		g_iGUIInputKeyCount++;
	}
}

/*
==================================
CGUIElementInput::CGUIElementInput
==================================
*/
CGUIElementInput::CGUIElementInput( CGUIScreen* pScreen )
{
	m_fInitialized = 0;
	m_pScreen = pScreen;
}

/*
===================================
CGUIElementInput::~CGUIElementInput
===================================
*/
CGUIElementInput::~CGUIElementInput()
{
	if (!m_fInitialized)
		return;

	for (int i = 0; i < m_iCapacity; i++)
	{
		delete m_ppCommands[i]->pCommand;

		m_ppCommands[i]->pCommand = 0;
		free(m_ppCommands[i]);
		m_ppCommands[i] = 0;
	}

	free(m_ppCommands);
	m_ppCommands = 0;
	m_fInitialized = 0;
}

/*
==================================
CGUIElementInput::CGUIElementInput
==================================
*/
CGUIElementInput::CGUIElementInput( const CGUIElementInput& input )
{
	m_fInitialized = 1;
	m_pScreen = input.m_pScreen;
	m_iCount = input.m_iCount;
	m_iCapacity = input.m_iCapacity;
	m_ppCommands = (GUIInputCommand**)malloc(m_iCapacity * sizeof(GUIInputCommand*));

	for (int i = 0; i < m_iCapacity; i++)
	{
		m_ppCommands[i] = (GUIInputCommand*)malloc(sizeof(GUIInputCommand));
		m_ppCommands[i]->iKeyCount = 0;
		m_ppCommands[i]->pCommand = 0;
	}

	for (int i = 0; i < m_iCount; i++)
	{
		GUIInputCommand* pCommand = m_ppCommands[i];
		GUIInputCommand* pSource = input.m_ppCommands[i];

		pCommand->iKeyCount = pSource->iKeyCount;
		if (pCommand->iKeyCount > 0)
			memcpy(pCommand->iKeys, pSource->iKeys, pCommand->iKeyCount * sizeof(int));

		pCommand->pCommand = new CGUICommand(*pSource->pCommand);
		pCommand->pCommand->m_iComparison = pSource->pCommand->m_iComparison;
	}
}

void GUI_InitializeInputKeys( void );

/*
============================
CGUIElementInput::Initialize
============================
*/
int CGUIElementInput::Initialize( void )
{
	if (g_fFirstGUIInput == 1)
	{
		g_fFirstGUIInput = 0;
		Jade_PushMemoryHint();
		Jade_SetMemoryHint(MEMORY_LONG_LIVED);
		GUI_InitializeInputKeys();
		Jade_PopMemoryHint();
	}

	if (m_fInitialized)
		return 1;

	m_iCount = 0;
	m_iCapacity = 0;
	m_ppCommands = 0;

	CGUIParser* pParser = m_pScreen->GetGUI()->GetParser();
	int iKeyCount = 0;
	int keys[GUI_INPUT_BINDING_KEYS];

	char* pToken;

	while ((pToken = pParser->GetToken()) != 0 && strcmp(pToken, "END"))
	{
		if (!strcmp(pToken, "ANY"))
		{
			iKeyCount = GUI_INPUT_ANY_KEY;
			memset(keys, 0, sizeof(keys));
		}

		int i;

		for (i = 0; i < g_iGUIInputKeyCount; i++)
		{
			if (!strcmp(pToken, g_GUIInputKeys[i].szName))
			{
				iKeyCount = g_GUIInputKeys[i].iCount;
				memcpy(keys, g_GUIInputKeys[i].pKeys, iKeyCount * sizeof(int));
				break;
			}
		}

		int fCommand;

		if (i == g_iGUIInputKeyCount && !strcmp(pToken, "ANY"))
			fCommand = !strcmp(pToken, "GUI_COMMAND");

		fCommand = !strcmp(pToken, "GUI_COMMAND");
		if (fCommand)
		{
			AddCommand(iKeyCount, keys);
			iKeyCount = 0;
		}
	}

	m_fInitialized = 1;
	return 1;
}

/*
=======================
GUI_InitializeInputKeys
=======================
*/
void GUI_InitializeInputKeys( void )
{
	for (int i = 0; i < GUI_INPUT_KEY_NAMES; i++)
	{
		g_GUIInputKeys[i].iCount = 0;
		g_GUIInputKeys[i].pKeys = 0;
		g_GUIInputKeys[i].szName[0] = 0;
	}

	g_iGUIInputKeyCount = 0;

	GUI_AddInputKey(&g_GUIInputKeys[0], "UP", 210);
	GUI_AddInputKey(&g_GUIInputKeys[0], "UP", 226);
	GUI_AddInputKey(&g_GUIInputKeys[0], "UP", 310);
	GUI_AddInputKey(&g_GUIInputKeys[0], "UP", 326);
	GUI_AddInputKey(&g_GUIInputKeys[0], "UP", K_UPARROW);
	GUI_AddInputKey(&g_GUIInputKeys[0], "UP", 208);

	GUI_AddInputKey(&g_GUIInputKeys[1], "DOWN", 211);
	GUI_AddInputKey(&g_GUIInputKeys[1], "DOWN", 227);
	GUI_AddInputKey(&g_GUIInputKeys[1], "DOWN", 311);
	GUI_AddInputKey(&g_GUIInputKeys[1], "DOWN", 327);
	GUI_AddInputKey(&g_GUIInputKeys[1], "DOWN", K_DOWNARROW);
	GUI_AddInputKey(&g_GUIInputKeys[1], "DOWN", 207);

	GUI_AddInputKey(&g_GUIInputKeys[2], "LEFT", 212);
	GUI_AddInputKey(&g_GUIInputKeys[2], "LEFT", 228);
	GUI_AddInputKey(&g_GUIInputKeys[2], "LEFT", 312);
	GUI_AddInputKey(&g_GUIInputKeys[2], "LEFT", 328);
	GUI_AddInputKey(&g_GUIInputKeys[2], "LEFT", K_LEFTARROW);

	GUI_AddInputKey(&g_GUIInputKeys[3], "RIGHT", 213);
	GUI_AddInputKey(&g_GUIInputKeys[3], "RIGHT", 229);
	GUI_AddInputKey(&g_GUIInputKeys[3], "RIGHT", 313);
	GUI_AddInputKey(&g_GUIInputKeys[3], "RIGHT", 329);
	GUI_AddInputKey(&g_GUIInputKeys[3], "RIGHT", K_RIGHTARROW);

	GUI_AddInputKey(&g_GUIInputKeys[4], "TRIANGLE", 214);
	GUI_AddInputKey(&g_GUIInputKeys[4], "TRIANGLE", 314);
	GUI_AddInputKey(&g_GUIInputKeys[4], "TRIANGLE", K_BACKSPACE);
	GUI_AddInputKey(&g_GUIInputKeys[4], "TRIANGLE", 201);
	GUI_AddInputKey(&g_GUIInputKeys[4], "TRIANGLE", K_ESCAPE);

	GUI_AddInputKey(&g_GUIInputKeys[5], "CIRCLE", 217);
	GUI_AddInputKey(&g_GUIInputKeys[5], "CIRCLE", 317);

	GUI_AddInputKey(&g_GUIInputKeys[6], "X", 215);
	GUI_AddInputKey(&g_GUIInputKeys[6], "X", 315);
	GUI_AddInputKey(&g_GUIInputKeys[6], "X", K_ENTER);
	GUI_AddInputKey(&g_GUIInputKeys[6], "X", 200);

	GUI_AddInputKey(&g_GUIInputKeys[7], "SQUARE", 216);
	GUI_AddInputKey(&g_GUIInputKeys[7], "SQUARE", 316);
	GUI_AddInputKey(&g_GUIInputKeys[7], "SQUARE", 148);

	GUI_AddInputKey(&g_GUIInputKeys[8], "RIGHTSHOULDER1", 221);
	GUI_AddInputKey(&g_GUIInputKeys[8], "RIGHTSHOULDER1", 321);

	GUI_AddInputKey(&g_GUIInputKeys[9], "RIGHTSHOULDER2", 222);
	GUI_AddInputKey(&g_GUIInputKeys[9], "RIGHTSHOULDER2", 322);

	GUI_AddInputKey(&g_GUIInputKeys[10], "R3", 223);
	GUI_AddInputKey(&g_GUIInputKeys[10], "R3", 323);

	GUI_AddInputKey(&g_GUIInputKeys[11], "LEFTSHOULDER1", 218);
	GUI_AddInputKey(&g_GUIInputKeys[11], "LEFTSHOULDER1", 318);

	GUI_AddInputKey(&g_GUIInputKeys[12], "LEFTSHOULDER2", 219);
	GUI_AddInputKey(&g_GUIInputKeys[12], "LEFTSHOULDER2", 319);

	GUI_AddInputKey(&g_GUIInputKeys[13], "L3", 220);
	GUI_AddInputKey(&g_GUIInputKeys[13], "L3", 320);

	GUI_AddInputKey(&g_GUIInputKeys[14], "SELECT", 224);
	GUI_AddInputKey(&g_GUIInputKeys[14], "SELECT", 324);
	GUI_AddInputKey(&g_GUIInputKeys[14], "SELECT", K_TAB);

	GUI_AddInputKey(&g_GUIInputKeys[15], "START", 225);
	GUI_AddInputKey(&g_GUIInputKeys[15], "START", 325);
	GUI_AddInputKey(&g_GUIInputKeys[15], "START", K_ENTER);

	GUI_AddInputKey(&g_GUIInputKeys[16], "P1_UP", 210);
	GUI_AddInputKey(&g_GUIInputKeys[16], "P1_UP", 226);
	GUI_AddInputKey(&g_GUIInputKeys[16], "P1_UP", K_UPARROW);

	GUI_AddInputKey(&g_GUIInputKeys[17], "P1_DOWN", 211);
	GUI_AddInputKey(&g_GUIInputKeys[17], "P1_DOWN", 227);
	GUI_AddInputKey(&g_GUIInputKeys[17], "P1_DOWN", K_DOWNARROW);

	GUI_AddInputKey(&g_GUIInputKeys[18], "P1_LEFT", 212);
	GUI_AddInputKey(&g_GUIInputKeys[18], "P1_LEFT", 228);
	GUI_AddInputKey(&g_GUIInputKeys[18], "P1_LEFT", K_LEFTARROW);

	GUI_AddInputKey(&g_GUIInputKeys[19], "P1_RIGHT", 213);
	GUI_AddInputKey(&g_GUIInputKeys[19], "P1_RIGHT", 229);
	GUI_AddInputKey(&g_GUIInputKeys[19], "P1_RIGHT", K_RIGHTARROW);

	GUI_AddInputKey(&g_GUIInputKeys[20], "P1_TRIANGLE", 214);
	GUI_AddInputKey(&g_GUIInputKeys[20], "P1_TRIANGLE", K_BACKSPACE);
	GUI_AddInputKey(&g_GUIInputKeys[20], "P1_TRIANGLE", K_ESCAPE);

	GUI_AddInputKey(&g_GUIInputKeys[21], "P1_CIRCLE", 217);

	GUI_AddInputKey(&g_GUIInputKeys[22], "P1_X", 215);
	GUI_AddInputKey(&g_GUIInputKeys[22], "P1_X", K_ENTER);

	GUI_AddInputKey(&g_GUIInputKeys[23], "P1_SQUARE", 216);

	GUI_AddInputKey(&g_GUIInputKeys[24], "P1_RIGHTSHOULDER1", 221);

	GUI_AddInputKey(&g_GUIInputKeys[25], "P1_RIGHTSHOULDER2", 222);

	GUI_AddInputKey(&g_GUIInputKeys[26], "P1_R3", 223);

	GUI_AddInputKey(&g_GUIInputKeys[27], "P1_LEFTSHOULDER1", 218);

	GUI_AddInputKey(&g_GUIInputKeys[28], "P1_LEFTSHOULDER2", 219);

	GUI_AddInputKey(&g_GUIInputKeys[29], "P1_L3", 220);

	GUI_AddInputKey(&g_GUIInputKeys[30], "P1_SELECT", 224);
	GUI_AddInputKey(&g_GUIInputKeys[30], "P1_SELECT", K_TAB);

	GUI_AddInputKey(&g_GUIInputKeys[31], "P1_START", 225);
	GUI_AddInputKey(&g_GUIInputKeys[31], "P1_START", K_ENTER);

	GUI_AddInputKey(&g_GUIInputKeys[32], "P2_UP", 310);
	GUI_AddInputKey(&g_GUIInputKeys[32], "P2_UP", 326);

	GUI_AddInputKey(&g_GUIInputKeys[33], "P2_DOWN", 311);
	GUI_AddInputKey(&g_GUIInputKeys[33], "P2_DOWN", 327);

	GUI_AddInputKey(&g_GUIInputKeys[34], "P2_LEFT", 312);
	GUI_AddInputKey(&g_GUIInputKeys[34], "P2_LEFT", 328);

	GUI_AddInputKey(&g_GUIInputKeys[35], "P2_RIGHT", 313);
	GUI_AddInputKey(&g_GUIInputKeys[35], "P2_RIGHT", 329);

	GUI_AddInputKey(&g_GUIInputKeys[36], "P2_TRIANGLE", 314);

	GUI_AddInputKey(&g_GUIInputKeys[37], "P2_CIRCLE", 317);

	GUI_AddInputKey(&g_GUIInputKeys[38], "P2_X", 315);

	GUI_AddInputKey(&g_GUIInputKeys[39], "P2_SQUARE", 316);

	GUI_AddInputKey(&g_GUIInputKeys[40], "P2_RIGHTSHOULDER1", 321);

	GUI_AddInputKey(&g_GUIInputKeys[41], "P2_RIGHTSHOULDER2", 322);

	GUI_AddInputKey(&g_GUIInputKeys[42], "P2_R3", 323);

	GUI_AddInputKey(&g_GUIInputKeys[43], "P2_LEFTSHOULDER1", 318);

	GUI_AddInputKey(&g_GUIInputKeys[44], "P2_LEFTSHOULDER2", 319);

	GUI_AddInputKey(&g_GUIInputKeys[45], "P2_L3", 320);

	GUI_AddInputKey(&g_GUIInputKeys[46], "P2_SELECT", 324);

	GUI_AddInputKey(&g_GUIInputKeys[47], "P2_START", 325);

	GUI_AddInputKey(&g_GUIInputKeys[48], "DEL", 148);

	GUI_AddInputKey(&g_GUIInputKeys[49], "MOUSE1", 200);
}

/*
==========================
CGUIElementInput::KeyEvent
==========================
*/
void CGUIElementInput::KeyEvent( int key )
{
	for (int i = 0; i < m_iCount; i++)
	{
		if (MatchesKey(m_ppCommands[i], key))
		{
			m_ppCommands[i]->pCommand->Execute(m_pScreen->GetGUI());
			break;
		}
	}
}

/*
============================
CGUIElementInput::AddCommand
============================
*/
void CGUIElementInput::AddCommand( int iKeyCount, const int* pKeys )
{
	CGUIParser* pParser = m_pScreen->GetGUI()->GetParser();

	if (m_iCount == m_iCapacity)
	{
		m_iCapacity++;
		m_ppCommands = (GUIInputCommand**)realloc(m_ppCommands, m_iCapacity * sizeof(GUIInputCommand*));
		m_ppCommands[m_iCount] = (GUIInputCommand*)malloc(sizeof(GUIInputCommand));
		m_ppCommands[m_iCount]->iKeyCount = 0;
		m_ppCommands[m_iCount]->pCommand = 0;
	}

	GUIInputCommand* pCommand = m_ppCommands[m_iCount];
	pCommand->pCommand = new CGUICommand;
	pCommand->pCommand->Parse(pParser);
	pCommand->iKeyCount = iKeyCount;

	if (iKeyCount > 0)
		memcpy(pCommand->iKeys, pKeys, iKeyCount * sizeof(int));

	m_iCount++;
}

/*
============================
CGUIElementInput::MatchesKey
============================
*/
int CGUIElementInput::MatchesKey( GUIInputCommand* pCommand, int key )
{
	if (pCommand->iKeyCount == GUI_INPUT_ANY_KEY)
		return 1;

	for (int i = 0; i < pCommand->iKeyCount; i++)
	{
		if (pCommand->iKeys[i] == key)
			return 1;
	}

	return 0;
}

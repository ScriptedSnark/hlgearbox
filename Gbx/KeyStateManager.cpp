#include "KeyStateManager.h"
#include "../engine/keys.h"
#include "../Launcher/HalfLife.h"
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "Jade/Memory.h"

char* keybindings[MAX_KEYS];

/*
==============
Key_SetBinding
==============
*/
void Key_SetBinding( int key, const char* binding )
{
	if (key < 0 || key >= MAX_KEYS || !binding)
		return;

	if (keybindings[key] && !strcmp(keybindings[key], binding))
		return;

	char* copy = (char*)malloc(strlen(binding) + 1);

	if (!copy)
		return;

	strcpy(copy, binding);
	free(keybindings[key]);
	keybindings[key] = copy;
}

/*
================
Key_ClearBinding
================
*/
void Key_ClearBinding( int key )
{
	if (key < 0 || key >= MAX_KEYS)
		return;

	free(keybindings[key]);
	keybindings[key] = NULL;
}

/*
================
Key_FindBindings
================
*/
int Key_FindBindings( const char* binding, int maxKeys, int firstMatch, int* numKeys, int* keys )
{
	*numKeys = 0;
	int match = 0;

	for (int key = 0; key < MAX_KEYS; key++)
	{
		if (!keybindings[key] || strcasecmp(keybindings[key], binding))
			continue;

		match++;

		if (match < firstMatch)
			continue;

		if (*numKeys == maxKeys)
			return 0;

		keys[(*numKeys)++] = key;
	}

	return 1;
}

enum
{
	KEYSTATE_UP,
	KEYSTATE_PRESSED,
	KEYSTATE_RELEASE_PENDING,
	KEYSTATE_HELD
};

/*
========================
CKeyStateManager::CKeyStateManager
========================
*/
CKeyStateManager::CKeyStateManager()
{
	m_fInitialized = 0;
}

/*
========================
CKeyStateManager::Initialize
========================
*/
int CKeyStateManager::Initialize( int count )
{
	if (m_fInitialized)
		Shutdown();

	m_iCount = count;
	m_pKeys = (KeyState*)calloc(count, sizeof(*m_pKeys));
	if (!m_pKeys)
		return 0;

	m_fInitialized = 1;
	return 1;
}

/*
========================
CKeyStateManager::Shutdown
========================
*/
void CKeyStateManager::Shutdown( void )
{
	free(m_pKeys);
	m_fInitialized = 0;
}

/*
========================
CKeyStateManager::SetKey
========================
*/
void CKeyStateManager::SetKey( int index, int key )
{
	m_pKeys[index].key = key;
}

/*
=======================
CKeyStateManager::Press
=======================
*/
void CKeyStateManager::Press( int index )
{
	KeyState &key = m_pKeys[index];

	if (key.state == KEYSTATE_UP)
		key.state = KEYSTATE_PRESSED;
	else if (key.state == KEYSTATE_RELEASE_PENDING)
		key.state = KEYSTATE_HELD;
}

/*
========================
CKeyStateManager::Release
========================
*/
void CKeyStateManager::Release( int index )
{
	KeyState &key = m_pKeys[index];

	if (key.state >= KEYSTATE_PRESSED && key.state <= KEYSTATE_HELD)
		key.state = KEYSTATE_RELEASE_PENDING;
}

/*
========================
CKeyStateManager::Dispatch
========================
*/
void CKeyStateManager::Dispatch( void )
{
	int i;

	for (i = 0; i < m_iCount; i++)
	{
		KeyState &key = m_pKeys[i];

		switch (key.state)
		{
		case KEYSTATE_PRESSED:
		case KEYSTATE_HELD:
			key.state = KEYSTATE_RELEASE_PENDING;
			pfnKey_Event(key.key, 1);
			break;
		case KEYSTATE_RELEASE_PENDING:
			key.state = KEYSTATE_UP;
			pfnKey_Event(key.key, 0);
			break;
		}
	}
}

/*
========================
CKeyStateManager::DispatchTransitions
========================
*/
void CKeyStateManager::DispatchTransitions( void )
{
	int i;

	for (i = 0; i < m_iCount; i++)
	{
		KeyState &key = m_pKeys[i];

		if (key.state == KEYSTATE_PRESSED)
		{
			key.state = KEYSTATE_HELD;
			pfnKey_Event(key.key, 1);
		}
		else if (key.state == KEYSTATE_RELEASE_PENDING)
		{
			key.state = KEYSTATE_UP;
			pfnKey_Event(key.key, 0);
		}
	}
}

/*
========================
CKeyStateManager::ReleaseAll
========================
*/
void CKeyStateManager::ReleaseAll( void )
{
	int i;

	for (i = 0; i < m_iCount; i++)
	{
		KeyState &key = m_pKeys[i];

		if (key.state >= KEYSTATE_PRESSED && key.state <= KEYSTATE_HELD)
		{
			key.state = KEYSTATE_UP;
			pfnKey_Event(key.key, 0);
		}
	}
}

/*
========================
CKeyStateManager::IsAnyPressed
========================
*/
int CKeyStateManager::IsAnyPressed( void )
{
	int i;

	for (i = 0; i < m_iCount; i++)
	{
		if (m_pKeys[i].state >= KEYSTATE_PRESSED && m_pKeys[i].state <= KEYSTATE_HELD)
			return 1;
	}

	return 0;
}

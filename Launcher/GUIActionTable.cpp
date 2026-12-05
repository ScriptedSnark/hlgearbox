#include "GUI.h"
#include <stdlib.h>
#include <string.h>

#define GUI_ACTION_TABLE_GROWTH 10

CGUIActionTable::CGUIActionTable()
{
	m_fInitialized = 0;
}

CGUIActionTable::~CGUIActionTable()
{
	if ( !m_fInitialized )
		return;

	m_fInitialized = 0;

	for ( int i = 0; i < m_iCount; i++ )
	{
		delete m_ppActions[i];

		m_ppActions[i] = 0;
	}

	free( m_ppActions );
	m_ppActions = 0;
	m_iCount = 0;
}

void CGUIActionTable::Initialize( CGUI *pGUI )
{
	m_fInitialized = 1;
	m_pGUI = pGUI;
	m_iCount = 0;
	m_iCapacity = 0;
	m_ppActions = 0;
}

void CGUIActionTable::Add( CGUIAction *pAction )
{
	if ( m_iCount == m_iCapacity )
	{
		m_iCapacity += GUI_ACTION_TABLE_GROWTH;
		m_ppActions = (CGUIAction **)realloc( m_ppActions, m_iCapacity * sizeof( CGUIAction * ) );
	}

	m_ppActions[m_iCount++] = pAction;
}

CGUIAction *CGUIActionTable::GetAction( const char *pName )
{
	for ( int i = 0; i < m_iCount; i++ )
	{
		if ( m_ppActions[i]->IsNamed( pName ) )
			return m_ppActions[i];
	}

	return 0;
}

CGUI *CGUIActionTable::GetGUI( void )
{
	return m_pGUI;
}

int CGUIActionTable::HasAction( CGUIAction *pAction )
{
	for ( int i = 0; i < m_iCount; i++ )
	{
		if ( m_ppActions[i]->IsNamed( pAction ) )
			return 1;
	}

	return 0;
}

CGUIAction::CGUIAction()
{
	m_pszName = 0;
	m_fInitialized = 0;
}

CGUIAction::~CGUIAction()
{
	free( m_pszName );
	m_pszName = 0;
}

int CGUIAction::IsNamed( const char *pName )
{
	return m_pszName == pName || !strcmp( m_pszName, pName );
}

int CGUIAction::IsNamed( CGUIAction *pAction )
{
	return IsNamed( pAction->m_pszName );
}

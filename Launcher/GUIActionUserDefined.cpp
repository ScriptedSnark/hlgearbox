#include "GUI.h"
#include "GUIRuntime.h"
#include "../engine/sys.h"
#include <stdlib.h>
#include <string.h>
#include "../Gbx/Jade/Memory.h"
#include "../Gbx/Jade/String.h"

#define GUI_USER_COMMAND_GROWTH	3
#define GUI_USER_COMMAND_LENGTH	200

/*
============================================
CGUIUserDefinedAction::CGUIUserDefinedAction
============================================
*/
CGUIUserDefinedAction::CGUIUserDefinedAction()
{
}

/*
=============================================
CGUIUserDefinedAction::~CGUIUserDefinedAction
=============================================
*/
CGUIUserDefinedAction::~CGUIUserDefinedAction()
{
	if (!m_fInitialized)
		return;

	for (int i = 0; i < m_iCount; i++)
	{
		free(m_ppCommands[i]);
		m_ppCommands[i] = 0;
	}

	free(m_ppCommands);
	m_ppCommands = 0;
}

/*
============================
CGUIUserDefinedAction::Parse
============================
*/
void CGUIUserDefinedAction::Parse( CGUIParser* pParser )
{
	m_iCapacity = 0;
	m_iCount = 0;
	m_ppCommands = 0;
	m_fInitialized = 1;

	pParser->GetToken();
	m_pszName = Jade_CloneString(pParser->GetToken());

	char* pToken;

	while ((pToken = pParser->GetToken()) != 0 && strcmp(pToken, "END"))
	{
		char szCommand[GUI_USER_COMMAND_LENGTH];

		if (strlen(pToken) + 1 >= sizeof(szCommand))
		{
			Sys_Error("GUI command is too long in action %s", m_pszName);
			return;
		}

		strcpy(szCommand, pToken);
		strcat(szCommand, " ");

		pToken = pParser->GetToken("\r\n", 1);
		if (pToken)
		{
			if (strlen(szCommand) + strlen(pToken) >= sizeof(szCommand))
			{
				Sys_Error("GUI command is too long in action %s", m_pszName);
				return;
			}

			strcat(szCommand, pToken);
		}

		AddCommand(szCommand);
	}
}

/*
==============================
CGUIUserDefinedAction::Execute
==============================
*/
void CGUIUserDefinedAction::Execute( CGUI* pGUI )
{
	CGUIParser* pParser = pGUI->GetParser();

	for (int i = 0; i < m_iCount; i++)
	{
		pParser->Open(m_ppCommands[i], -1);

		char* pToken = pParser->GetToken();

		if (pToken && !strcmp(pToken, "GUI_COMMAND"))
		{
			CGUICommand command;

			command.Parse(pParser);
			command.Execute(pGUI);
		}
	}
}

/*
=================================
CGUIUserDefinedAction::AddCommand
=================================
*/
void CGUIUserDefinedAction::AddCommand( const char* pCommand )
{
	if (m_iCount == m_iCapacity)
	{
		m_iCapacity += GUI_USER_COMMAND_GROWTH;
		m_ppCommands = (char**)realloc(m_ppCommands, m_iCapacity * sizeof(char*));
	}

	m_ppCommands[m_iCount++] = Jade_CloneString(pCommand);
}

#include "GUI.h"
#include "GUIRuntime.h"
#include "../engine/sys.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define GUI_COMMAND_ARGUMENT_GROWTH 4

struct GUIStringNode
{
	char* pText;
	int index;
	GUIStringNode* pParent;
	GUIStringNode* pGreater;
	GUIStringNode* pLesser;
};

GUIStringNode* g_pGUIStringRoot;
int g_iGUIStringIndex;

/*
================
GUI_InternString
================
*/
const char* GUI_InternString( const char* pText )
{
	GUIStringNode* pParent = 0;

	GUIStringNode** ppNode = &g_pGUIStringRoot;

	while (*ppNode)
	{
		pParent = *ppNode;
		int order = strcmp(pParent->pText, pText);

		if (!order)
			return pParent->pText;

		if (order < 0)
			ppNode = &pParent->pGreater;
		else
			ppNode = &pParent->pLesser;
	}

	GUIStringNode* pEntry = (GUIStringNode*)malloc(sizeof(GUIStringNode));
	pEntry->pText = strdup(pText);
	pEntry->index = g_iGUIStringIndex++;
	pEntry->pParent = pParent;
	pEntry->pGreater = 0;
	pEntry->pLesser = 0;
	*ppNode = pEntry;

	return pEntry->pText;
}

/*
====================
GUI_FreeStringBranch
====================
*/
void GUI_FreeStringBranch( GUIStringNode* pNode )
{
	if (!pNode)
		return;

	GUI_FreeStringBranch(pNode->pGreater);
	pNode->pGreater = 0;
	GUI_FreeStringBranch(pNode->pLesser);
	pNode->pLesser = 0;
	free(pNode->pText);
	free(pNode);
}

/*
================
GUI_ClearStrings
================
*/
void GUI_ClearStrings( void )
{
	GUI_FreeStringBranch(g_pGUIStringRoot);
	g_pGUIStringRoot = 0;
}

/*
========================
CGUICommand::CGUICommand
========================
*/
CGUICommand::CGUICommand()
{
	m_fInitialized = 0;
}

/*
=========================
CGUICommand::~CGUICommand
=========================
*/
CGUICommand::~CGUICommand()
{
	for (int i = 0; i < m_iArgumentCount; i++)
		m_ppArguments[i] = 0;

	free(m_ppArguments);
	m_ppArguments = 0;
	m_pszAction = 0;
	m_pszLeft = 0;
	m_pszRight = 0;
}

/*
==================
CGUICommand::Parse
==================
*/
void CGUICommand::Parse( CGUIParser* pParser )
{
	m_pszAction = 0;
	m_pszLeft = 0;
	m_pszRight = 0;
	m_iComparison = GUI_COMPARE_NONE;
	m_iArgumentCount = 0;
	m_iArgumentCapacity = 0;
	m_ppArguments = 0;
	m_fInitialized = 1;

	char* pToken;

	while ((pToken = pParser->GetToken()) != 0 && strcmp(pToken, "END"))
	{
		int fComparison = 0;

		if (!strcmp(pToken, "EQUALS"))
		{
			m_iComparison = GUI_COMPARE_EQUALS;
			fComparison = 1;
		}

		if (!strcmp(pToken, "NOTEQUALS"))
		{
			m_iComparison = GUI_COMPARE_NOTEQUALS;
			fComparison = 1;
		}

		if (!strcmp(pToken, "GREATERTHAN"))
		{
			m_iComparison = GUI_COMPARE_GREATERTHAN;
			fComparison = 1;
		}

		if (!strcmp(pToken, "LESSTHAN"))
		{
			m_iComparison = GUI_COMPARE_LESSTHAN;
			fComparison = 1;
		}

		if (fComparison)
		{
			m_pszLeft = GUI_InternString(pParser->GetToken());
			m_pszRight = GUI_InternString(pParser->GetToken());
		}
		else if (!m_pszAction)
			m_pszAction = GUI_InternString(pToken);
		else
		{
			if (m_iArgumentCount == m_iArgumentCapacity)
			{
				m_iArgumentCapacity += GUI_COMMAND_ARGUMENT_GROWTH;
				m_ppArguments = (const char**)realloc(m_ppArguments, m_iArgumentCapacity * sizeof(const char*));
			}

			m_ppArguments[m_iArgumentCount++] = GUI_InternString(pToken);
		}
	}
}

/*
========================
CGUICommand::CGUICommand
========================
*/
CGUICommand::CGUICommand( const CGUICommand& command )
{
	m_fInitialized = command.m_fInitialized;
	m_pszAction = command.m_pszAction ? GUI_InternString(command.m_pszAction) : 0;
	m_pszLeft = command.m_pszLeft ? GUI_InternString(command.m_pszLeft) : 0;
	m_pszRight = command.m_pszRight ? GUI_InternString(command.m_pszRight) : 0;

	m_ppArguments = (const char**)malloc(command.m_iArgumentCount * sizeof(const char*));
	m_iArgumentCount = command.m_iArgumentCount;
	m_iArgumentCapacity = command.m_iArgumentCount;

	for (int i = 0; i < m_iArgumentCount; i++)
		m_ppArguments[i] = GUI_InternString(command.m_ppArguments[i]);

	m_iFlags = command.m_iFlags;
}

/*
====================
CGUICommand::Execute
====================
*/
void CGUICommand::Execute( CGUI* pGUI )
{
	int fExecute = 1;

	if (m_iComparison != GUI_COMPARE_NONE)
	{
		float flLeft, flRight;

		if (!EvaluateOperand(pGUI, m_pszLeft, &flLeft) || !EvaluateOperand(pGUI, m_pszRight, &flRight))
			return;

		switch (m_iComparison)
		{
		case GUI_COMPARE_EQUALS:
			fExecute = flLeft == flRight;
			break;
		case GUI_COMPARE_NOTEQUALS:
			fExecute = flLeft != flRight;
			break;
		case GUI_COMPARE_GREATERTHAN:
			fExecute = flLeft > flRight;
			break;
		case GUI_COMPARE_LESSTHAN:
			fExecute = flLeft < flRight;
			break;
		default:
			break;
		}
	}

	if (!fExecute)
		return;

	CGUIParser* pParser = pGUI->GetParser();
	pParser->PushSubstitutions();

	for (int i = 0; i < m_iArgumentCount; i++)
	{
		char szName[GUI_VARIABLE_NAME_LENGTH];

		sprintf(szName, "$param%d", i);
		pParser->AddSubstitution(szName, m_ppArguments[i]);
	}

	if (m_pszAction)
	{
		CGUIAction* pAction = pGUI->GetActionTable()->GetAction(m_pszAction);

		if (!pAction)
		{
			pParser->PopSubstitutions();
			Sys_Error("Unknown GUI action %s", m_pszAction);
			return;
		}

		pAction->Execute(pGUI);
	}

	pParser->PopSubstitutions();
}

/*
========================
CGUICommand::GetArgument
========================
*/
const char* CGUICommand::GetArgument( int index )
{
	return m_ppArguments[index];
}

/*
============================
CGUICommand::EvaluateOperand
============================
*/
int CGUICommand::EvaluateOperand( CGUI* pGUI, const char* pOperand, float* pValue )
{
	int fNegative = 0;

	for (const char* p = pOperand; *p; p++)
	{
		if (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')
			continue;

		if (*p >= '0' && *p <= '9')
		{
			*pValue = atof(pOperand);
			return 1;
		}

		if (*p != '-' || fNegative)
			break;

		fNegative = 1;
	}

	CGUIVariable* pVariable = pGUI->GetVariableManager()->GetVariable(pOperand);

	if (!pVariable)
	{
		Sys_Error("Unknown GUI variable %s", pOperand);
		return 0;
	}

	*pValue = 0;

	if (pVariable->IsType("Float"))
		*pValue = ((CGUIFloatVariable*)pVariable)->GetValue();

	return 1;
}

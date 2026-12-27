#include "GUI.h"
#include "GUIRuntime.h"
#include "../Gbx/CDRead.h"
#include "../Gbx/HL1Compress.h"
#include "../engine/common.h"
#include "../engine/cvar.h"
#include <limits.h>
#include <malloc.h>
#include <stdlib.h>
#include <string.h>
#include "../Gbx/Jade/Memory.h"
#include "../Gbx/Jade/String.h"

void HalfLife_SetFrontendScreen( const char* screen );
extern "C" void Draw_ReloadDecals( void );

cvar_t AddOnSwapState = { "AddOnSwapState", "0", 0, 0, 0 };
cvar_t AddOnErrorMessage = { "AddOnErrorMessage", "0", 0, 0, 0 };
int g_fRegisterAddOnCvars = 1;

enum
{
	ADDON_SWAP_IDLE,
	ADDON_SWAP_BEGIN,
	ADDON_SWAP_BUSY,
	ADDON_SWAP_OPEN,
	ADDON_SWAP_WAIT_DISC,
	ADDON_SWAP_LOAD,
	ADDON_SWAP_COMPLETE,
	ADDON_SWAP_FAILED,
	ADDON_SWAP_INACTIVE,
	ADDON_SWAP_WRONG_DISC = 10
};

class CGUIActionAddOnDisc : public CGUIAction
{
public:
	CGUIActionAddOnDisc();
	virtual ~CGUIActionAddOnDisc();

	virtual void Parse( CGUIParser* pParser );
	virtual void Execute( CGUI* pGUI );

private:
	void Start( void );
	void Run( void );
	void SetState( unsigned int state );
	int LoadManifest( void );
	int ApplyManifest( void );

	unsigned int m_iState;
	char* m_pszManifest;
	int m_iManifestLength;
};

/*
========================================
CGUIActionAddOnDisc::CGUIActionAddOnDisc
========================================
*/
CGUIActionAddOnDisc::CGUIActionAddOnDisc()
{
	m_iState = ADDON_SWAP_IDLE;
	m_pszManifest = 0;
	m_iManifestLength = 0;
}

/*
=========================================
CGUIActionAddOnDisc::~CGUIActionAddOnDisc
=========================================
*/
CGUIActionAddOnDisc::~CGUIActionAddOnDisc()
{
	Jade_AlignedFree(m_pszManifest);
}

/*
==========================
CGUIActionAddOnDisc::Parse
==========================
*/
void CGUIActionAddOnDisc::Parse( CGUIParser* pParser )
{
	if (g_fRegisterAddOnCvars)
	{
		Cvar_RegisterVariable(&AddOnSwapState);
		Cvar_RegisterVariable(&AddOnErrorMessage);
		g_fRegisterAddOnCvars = 0;
	}

	m_iState = ADDON_SWAP_IDLE;
	m_pszName = Jade_CloneString("GUI_ACTION_ADD_ON_STATE");
	m_fInitialized = 1;
}

/*
============================
CGUIActionAddOnDisc::Execute
============================
*/
void CGUIActionAddOnDisc::Execute( CGUI* pGUI )
{
	CGUIParser* pParser = pGUI->GetParser();

	pParser->Open("$param0 $param1", -1);

	char* pCommand = pParser->GetToken();

	if (!pCommand)
		return;

	if (!strcmp(pCommand, "Initialize"))
		Start();
	else if (!strcmp(pCommand, "Run"))
		Run();
	else if (!strcmp(pCommand, "Set"))
		pParser->GetToken();
}

/*
==========================
CGUIActionAddOnDisc::Start
==========================
*/
void CGUIActionAddOnDisc::Start( void )
{
	SetState(ADDON_SWAP_BEGIN);
}

/*
========================
CGUIActionAddOnDisc::Run
========================
*/
void CGUIActionAddOnDisc::Run( void )
{
	unsigned int nextState = ADDON_SWAP_IDLE;

	switch (m_iState)
	{
	case ADDON_SWAP_IDLE:
		break;

	case ADDON_SWAP_BEGIN:
		HalfLife_SetFrontendScreen(0);
		nextState = ADDON_SWAP_BUSY;
		CD_BeginSwap();
		break;

	case ADDON_SWAP_BUSY:
	case ADDON_SWAP_OPEN:
	case ADDON_SWAP_WAIT_DISC:
		switch (CD_PollSwap())
		{
		case CD_SWAP_BUSY:
			nextState = ADDON_SWAP_BUSY;
			break;

		case CD_SWAP_TRAY_OPEN:
			nextState = ADDON_SWAP_OPEN;
			break;

		case CD_SWAP_WAIT_DISC:
			Cvar_SetValue("AddOnErrorMessage", 0);
			nextState = ADDON_SWAP_WAIT_DISC;
			break;

		case CD_SWAP_READY:
			nextState = ADDON_SWAP_LOAD;
			break;

		case 4:
			nextState = ADDON_SWAP_FAILED;
			break;

		case CD_SWAP_WRONG_DISC:
			nextState = ADDON_SWAP_WRONG_DISC;
			break;

		case CD_SWAP_INACTIVE:
			nextState = ADDON_SWAP_INACTIVE;
			break;
		}

		break;

	case ADDON_SWAP_LOAD:
		nextState = LoadManifest() ? ADDON_SWAP_COMPLETE : ADDON_SWAP_FAILED;
		CD_EndSwap();
		break;

	case ADDON_SWAP_COMPLETE:
		nextState = ADDON_SWAP_COMPLETE;
		break;

	case ADDON_SWAP_FAILED:
		Cvar_SetValue("AddOnErrorMessage", 1);
		nextState = ADDON_SWAP_BEGIN;
		Start();
		break;

	case ADDON_SWAP_INACTIVE:
	case 9:
		nextState = m_iState;
		break;

	case ADDON_SWAP_WRONG_DISC:
		Cvar_SetValue("AddOnErrorMessage", 1);
		nextState = ADDON_SWAP_BUSY;
		break;
	}

	SetState(nextState);
}

/*
=============================
CGUIActionAddOnDisc::SetState
=============================
*/
void CGUIActionAddOnDisc::SetState( unsigned int state )
{
	m_iState = state;
	Cvar_SetValue("AddOnSwapState", state);
}

/*
=================================
CGUIActionAddOnDisc::LoadManifest
=================================
*/
int CGUIActionAddOnDisc::LoadManifest( void )
{
	CD_ResumeRPC();

	if (!CD_Init())
		return 0;

	int length, sector, sectors;

	if (!CD_FindAddon(&length, &sector, &sectors) || length <= 0 || sectors <= 0
		|| sectors > (INT_MAX - 1) / CD_SECTOR_SIZE || length > sectors * CD_SECTOR_SIZE)
		return 0;

	char* pManifest = (char*)memalign(64, (size_t)sectors * CD_SECTOR_SIZE + 1);

	if (!pManifest)
		return 0;

	if (!CD_TryReadSectors(sector, sectors, pManifest))
	{
		Jade_AlignedFree(pManifest);
		return 0;
	}

	Jade_AlignedFree(m_pszManifest);
	m_pszManifest = pManifest;
	m_iManifestLength = length;
	return ApplyManifest();
}

/*
==================================
CGUIActionAddOnDisc::ApplyManifest
==================================
*/
int CGUIActionAddOnDisc::ApplyManifest( void )
{
	CGUIParser parser;

	m_pszManifest[m_iManifestLength] = 0;
	parser.Open(m_pszManifest, -1);

	char* pToken = parser.GetToken();

	if (!pToken || strcmp(pToken, "SDJ") || !parser.GetToken())
		return 0;

	pToken = parser.GetToken();
	if (!pToken)
		return 0;

	CD_SetDirectory(pToken);
	COM_ResetGameDirectory();
	Draw_ReloadDecals();
	HL1_ReloadDictionaries();
	return 1;
}

/*
==========================
GUI_CreateAddOnStateAction
==========================
*/
CGUIAction* GUI_CreateAddOnStateAction()
{
	return new CGUIActionAddOnDisc;
}

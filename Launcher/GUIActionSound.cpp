#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "GUI.h"
#include "GUIRuntime.h"
#include "../Gbx/FrontendSound.h"
#include "../Gbx/Jade/String.h"

class CGUIActionPlaySound : public CGUIAction
{
public:
	virtual void Parse( CGUIParser* pParser );
	virtual void Execute( CGUI* pGUI );
};

class CGUIActionSetVolume : public CGUIAction
{
public:
	virtual void Parse( CGUIParser* pParser );
	virtual void Execute( CGUI* pGUI );
};

/*
==========================
CGUIActionPlaySound::Parse
==========================
*/
void CGUIActionPlaySound::Parse( CGUIParser* )
{
	m_fInitialized = 1;
	m_pszName = Jade_CloneString("GUI_ACTION_PLAY_SOUND");
}

/*
============================
CGUIActionPlaySound::Execute
============================
*/
void CGUIActionPlaySound::Execute( CGUI* pGUI )
{
	char szParameters[200] = "$param0 $param1";
	CGUIParser* pParser = pGUI->GetParser();

	pParser->Open(szParameters, -1);

	char szSound[100];
	strcpy(szSound, pParser->GetToken());
	float volume = atof(pParser->GetToken());
	FrontendSound_Play(szSound, volume, volume);
}

/*
==========================
CGUIActionSetVolume::Parse
==========================
*/
void CGUIActionSetVolume::Parse( CGUIParser* )
{
	m_pszName = Jade_CloneString("GUI_ACTION_SET_VOLUME");
	m_fInitialized = 1;
}

/*
============================
CGUIActionSetVolume::Execute
============================
*/
void CGUIActionSetVolume::Execute( CGUI* pGUI )
{
	char szParameter[200] = "$param0";
	CGUIParser* pParser = pGUI->GetParser();

	pParser->Open(szParameter, -1);

	const char* pszVolume = pParser->GetToken();

	if (!strcasecmp("BGMVolume", pszVolume))
		FrontendSound_SetBGMVolume(bgmvolume.value);

	if (!strcasecmp("EffectVolume", pszVolume))
		FrontendSound_SetEffectVolume(volume.value);
}

/*
=========================
GUI_CreatePlaySoundAction
=========================
*/
CGUIAction* GUI_CreatePlaySoundAction( void )
{
	return new CGUIActionPlaySound;
}

/*
=========================
GUI_CreateSetVolumeAction
=========================
*/
CGUIAction* GUI_CreateSetVolumeAction( void )
{
	return new CGUIActionSetVolume;
}

//========= Copyright © 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=====================================================================================//

#include "voptions.h"
#include "vfooterpanel.h"
#include "vhybridbutton.h"

#include "vgui_controls/button.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;
using namespace L4D360UI;

//=============================================================================
Options::Options( Panel *parent, const char *panelName ):
BaseClass( parent, panelName )
{
	SetDeleteSelfOnClose(true);
	SetProportional( true );
	SetTitle( "#L4D360UI_Options", false );

	m_BtnGame = new L4D360HybridButton( this, "BtnGame", "#L4D360UI_Game", this, "Game" );
	m_BtnAudioVideo = new L4D360HybridButton( this, "BtnAudioVideo", "#L4D360UI_AudioVideo", this, "AudioVideo" );
	m_BtnController = new L4D360HybridButton( this, "BtnController", "#L4D360UI_Controller", this, "Controller" );
	m_BtnStorage = new L4D360HybridButton( this, "BtnStorage", "#L4D360UI_Storage", this, "Storage" );
	m_BtnCredits = new L4D360HybridButton( this, "BtnCredits", "#L4D360UI_Credits", this, "Credits" );

	SetUpperGarnishEnabled( true );
	SetLowerGarnishEnabled( true );

	CL4DFooterPanel *footer = L4D360UI::CL4DBasePanel::GetSingleton().GetFooterPanel();
	if ( footer )
	{
		footer->SetButtons( FB_ABUTTON | FB_BBUTTON, FF_AB_ONLY, false );
		footer->SetButtonText( FB_ABUTTON, "#L4D360UI_Select" );
		footer->SetButtonText( FB_BBUTTON, "#L4D360UI_Cancel" );
	}

	m_ActiveControl = m_BtnGame;
}

//=============================================================================
Options::~Options()
{
	delete m_BtnGame;
	delete m_BtnAudioVideo;
	delete m_BtnController;
	delete m_BtnStorage;
	delete m_BtnCredits;
}

//=============================================================================
void Options::OnCommand(const char *command)
{
	int iUserSlot = CL4DBasePanel::GetSingleton().GetLastActiveUserId();
	int iController = XBX_GetUserId( iUserSlot );

	if ( UI_IsDebug() )
	{
		Msg("[L4DUI] Handling options menu command %s from user%d ctrlr%d\n", command, iUserSlot, iController );
	}

	if(!Q_strcmp(command, "Game"))
	{
		CL4DBasePanel::GetSingleton().OpenWindow(WT_GAMEOPTIONS, this);
	}
	else if(!Q_strcmp(command, "AudioVideo"))
	{
		CL4DBasePanel::GetSingleton().OpenWindow(WT_AUDIOVIDEO, this);
	}
	else if(!Q_strcmp(command, "Controller"))
	{
		CL4DBasePanel::GetSingleton().OpenWindow(WT_CONTROLLER, this);
	}
	else if(!Q_strcmp(command, "Storage"))
	{
		CUIGameData::Get()->SelectStorageDevice( new CChangeStorageDevice( iController ) );
	}
}

//========= Copyright © 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=====================================================================================//

#include "vvoteoptions.h"
#include "vfooterpanel.h"
#include "vgenericconfirmation.h"
#include "engineinterface.h"
#include "gameui_util.h"
#include "vgui_controls/button.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;
using namespace L4D360UI;

//=============================================================================
VoteOptions::VoteOptions(Panel *parent, const char *panelName):
BaseClass(parent, panelName)
{
	SetDeleteSelfOnClose(true);
	SetTitle("#L4D360UI_VoteOptions", false);

	m_BtnChangeScenario = new Button(this, "BtnChangeScenario", "#L4D360UI_ChangeScenario", this, "ChangeScenario");
	m_BtnChangeDifficulty = new Button(this, "BtnChangeDifficulty", "#L4D360UI_ChangeDifficulty", this, "ChangeDifficulty");
	m_BtnRestartScenario = new Button(this, "BtnRestartScenario", "#L4D360UI_RestartScenario", this, "RestartScenario");
	m_BtnChangeAllTalk = new Button(this, "BtnChangeAllTalk", "#L4D360UI_ChangeAllTalk", this, "ChangeAllTalk");

	SetUpperGarnishEnabled(true);
	SetLowerGarnishEnabled(true);

	CL4DFooterPanel *footer = L4D360UI::CL4DBasePanel::GetSingleton().GetFooterPanel();
	if ( footer )
	{
		footer->SetButtons( 0, FF_NONE, true );
	}

	m_ActiveControl = m_BtnChangeScenario;
}

//=============================================================================
VoteOptions::~VoteOptions()
{
	delete m_BtnChangeScenario;
	delete m_BtnChangeDifficulty;
	delete m_BtnRestartScenario;
	delete m_BtnChangeAllTalk;
}

//=============================================================================
void VoteOptions::OnCommand(const char *command)
{
	if(!Q_strcmp(command, "ChangeScenario"))
	{
		CL4DBasePanel::GetSingleton().OpenWindow(WT_INGAMECHAPTERSELECT, this);
	}
	else if(!Q_strcmp(command, "ChangeDifficulty"))
	{
		CL4DBasePanel::GetSingleton().OpenWindow(WT_INGAMEDIFFICULTYSELECT, this, false);
	}
	else if(!Q_strcmp(command, "ChangeAllTalk"))
	{
		int iUser = GetGameUIActiveSplitScreenPlayerSlot();
		GAMEUI_ACTIVE_SPLITSCREEN_PLAYER_GUARD( iUser );

		engine->ClientCmd_Unrestricted("gameui_hide");
		engine->ClientCmd("callvote ChangeAllTalk;");
		Close();
	}
	else if(!Q_strcmp(command, "RestartScenario"))
	{
		int iUser = GetGameUIActiveSplitScreenPlayerSlot();
		GAMEUI_ACTIVE_SPLITSCREEN_PLAYER_GUARD( iUser );

		engine->ClientCmd_Unrestricted("gameui_hide");
		engine->ClientCmd("callvote RestartGame;");
		Close();
	}
}

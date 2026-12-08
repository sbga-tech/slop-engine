//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//

#ifndef CREATEMULTIPLAYERGAMEBOTPAGE_H
#define CREATEMULTIPLAYERGAMEBOTPAGE_H
#ifdef _WIN32
#pragma once
#endif

#include "vgui_controls/propertypage.h"
#include "vgui_controls/cvartogglecheckbutton.h"

class CPanelListPanel;
class CDescription;
class mpcontrol_t;
class CvarToggleCheckButton;
class CGameUIConVarRef;
//-----------------------------------------------------------------------------
// Purpose: advanced bot properties page of the create game server dialog
//-----------------------------------------------------------------------------
class CCreateMultiplayerGameBotPage : public vgui::PropertyPage
{
	DECLARE_CLASS_SIMPLE( CCreateMultiplayerGameBotPage, vgui::PropertyPage );

public:
	CCreateMultiplayerGameBotPage( vgui::Panel *parent, const char *name, KeyValues *botKeys );
	~CCreateMultiplayerGameBotPage();

protected:
	virtual void OnResetChanges();
	virtual void OnApplyChanges();

private:
	vgui::CvarToggleCheckButton<CGameUIConVarRef> *m_joinAfterPlayer;

	vgui::CvarToggleCheckButton<CGameUIConVarRef> *m_allowRogues;

	vgui::CvarToggleCheckButton<CGameUIConVarRef> *m_allowPistols;
	vgui::CvarToggleCheckButton<CGameUIConVarRef> *m_allowShotguns;
	vgui::CvarToggleCheckButton<CGameUIConVarRef> *m_allowSubmachineGuns;
	vgui::CvarToggleCheckButton<CGameUIConVarRef> *m_allowMachineGuns;
	vgui::CvarToggleCheckButton<CGameUIConVarRef> *m_allowRifles;
	vgui::CvarToggleCheckButton<CGameUIConVarRef> *m_allowGrenades;
#ifdef CS_SHIELD_ENABLED
	vgui::CvarToggleCheckButton<CGameUIConVarRef> *m_allowShields;
#endif // CS_SHIELD_ENABLED
	vgui::CvarToggleCheckButton<CGameUIConVarRef> *m_allowSnipers;

	vgui::CvarToggleCheckButton<CGameUIConVarRef> *m_deferToHuman;

	vgui::ComboBox *m_joinTeamCombo;
	void SetJoinTeamCombo( const char *team );

	vgui::ComboBox *m_chatterCombo;
	void SetChatterCombo( const char *team );

	vgui::TextEntry *m_prefixEntry;

	KeyValues *m_pSavedData;
};


#endif // CREATEMULTIPLAYERGAMEBOTPAGE_H

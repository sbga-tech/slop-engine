//===== Copyright © 1996-2008, Valve Corporation, All rights reserved. ======//
//
// Purpose: Tip display during loads, lobby, etc.
//
//===========================================================================//

#ifndef TIP_PANEL_H
#define TIP_PANEL_H
#ifdef _WIN32
#pragma once
#endif

#include "iconpanel.h"
#include "vgui_controls/editablepanel.h"
#include "vgui_controls/label.h"

#define MAX_TIP_LENGTH 64

struct sTipInfo
{
	char szTipString[MAX_TIP_LENGTH];
	char szTipImage[MAX_TIP_LENGTH];
};

enum eTipMode
{
	TIP_MODE_SURVIVOR,
	TIP_MODE_INFECTED,

	TIP_MODE_COUNT,
};

class CTipPanel : vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( CTipPanel, vgui::EditablePanel )

public:
	CTipPanel( Panel *pParent );
	~CTipPanel();

	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	void ReloadScheme( void );

	void SetTipMode( int iMode );
	void NextTip( void );

private:
	void ReadTips( KeyValues *pKeys, CUtlVector< sTipInfo > &tips );
	void SetupTips( void );

	CIconPanel *m_pTipIcon;

	CUtlVector< sTipInfo > m_survivorTips;
	CUtlVector< sTipInfo > m_infectedTips;

	int m_iCurrentSurvivorTip;
	int m_iCurrentInfectedTip;
	int m_iTipMode;
};


#endif // TIP_PANEL_H

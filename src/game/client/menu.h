//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//

#ifndef MENU_H
#define MENU_H
#ifdef _WIN32
#pragma once
#endif

#include "utlvector.h"
#include "hudelement.h"
#include <vgui_controls/panel.h>

#define MAX_MENU_STRING	1024
#define MENU_SELECTION_TIMEOUT	5.0f

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CHudMenu : public CHudElement, public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( CHudMenu, vgui::Panel );
public:
	struct ProcessedLine
	{
		static const int OVERRIDE_UNSET = 9999;
		int	menuitem; // -1 for just text
		int startchar;
		int length;
		int pixels;
		int height;
		int xOverride;
		int yOverride;
		bool colorOverrideSet;
		Color colorOverride;
		ProcessedLine() : menuitem(0), startchar(0), length(0), pixels(0), height(0), 
			xOverride(OVERRIDE_UNSET), yOverride(OVERRIDE_UNSET), colorOverrideSet(false) {}
	};

	class CHudMenuOptions
	{
	public:
		// Will run on each line before displaying, allowing game-specific processing.
		CHudMenuOptions() : m_centerBackground(false) {}
		virtual void PostProcessLine(int choice, CHudMenu::ProcessedLine *line, int selectedItem, int currentAlpha) {}
		virtual void PrePaintProcess(){}

		bool m_centerBackground;
	};

	CHudMenu( const char *pElementName );
	void Init( void );
	void VidInit( void );
	void Reset( void );
	virtual bool ShouldDraw( void );
	void MsgFunc_ShowMenu( bf_read &msg );
	void HideMenu( void );
	void ShowMenu( const char * menuName, int keySlot, float shutoffTime = -1, CHudMenuOptions* perLineProcessor = NULL );
	void ShowMenu_KeyValueItems( KeyValues *pKV );

	bool IsMenuOpen( void );
	void SelectMenuItem( int menu_item );
	int GetSelectedMenuItem() { return m_nSelectedItem; }

	bool IsMenuItem( int index );
	int GetMenuSelectionFromLine( int index );
	void MoveHighlightUp( void );
	void MoveHighlightDown( void );
	void UpdateStickSelection( void );

private:
	virtual void OnThink();
	virtual void Paint();
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);
private:
	void		ProcessText( void );

	void PaintString( const wchar_t *text, int textlen, vgui::HFont& font, int x, int y );

	CUtlVector< ProcessedLine >	m_Processed;

	int				m_nMaxPixels;
	int				m_nHeight;

	bool			m_bMenuDisplayed;
	int				m_bitsValidSlots;
	float			m_flShutoffTime;
	int				m_fWaitingForMore;
	int				m_nSelectedItem;
	bool			m_bMenuTakesInput;

	int				m_nHighlightItem; //used by the X360 to store the active focus

	float			m_flSelectionTime;
	CHudMenuOptions *m_options;

	CPanelAnimationVar( float, m_flOpenCloseTime, "OpenCloseTime", "1" );

	CPanelAnimationVar( float, m_flBlur, "Blur", "0" );
	CPanelAnimationVar( float, m_flTextScan, "TextScane", "1" );

	CPanelAnimationVar( float, m_flAlphaOverride, "Alpha", "255.0" );
	CPanelAnimationVar( float, m_flSelectionAlphaOverride, "SelectionAlpha", "255.0" );

	CPanelAnimationVar( vgui::HFont, m_hTextFont, "TextFont", "MenuTextFont" );
	CPanelAnimationVar( vgui::HFont, m_hItemFont, "ItemFont", "MenuItemFont" );
	CPanelAnimationVar( vgui::HFont, m_hItemFontPulsing, "ItemFontPulsing", "MenuItemFontPulsing" );

	CPanelAnimationVar( Color, m_MenuColor, "MenuColor", "MenuColor" );
	CPanelAnimationVar( Color, m_ItemColor, "MenuItemColor", "ItemColor" );
	CPanelAnimationVar( Color, m_BoxColor, "MenuBoxColor", "MenuBoxBg" );
};

#endif // MENU_H

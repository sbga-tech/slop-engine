//========= Copyright © 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=====================================================================================//

#ifndef __L4D360UI_FOUND_PUBLIC_GAMES_H__
#define __L4D360UI_FOUND_PUBLIC_GAMES_H__

#include "l4d360ui.h"
#include "vfoundgames.h"

namespace L4D360UI {

	class GenericPanelList;
	class FoundGames;
	class L4D360HybridButton;


	//=============================================================================

	class FoundPublicGames : public FoundGames
	{
		DECLARE_CLASS_SIMPLE( FoundPublicGames, FoundGames );

	public:
		FoundPublicGames( vgui::Panel *parent, const char *panelName );
		~FoundPublicGames();
	
		virtual void PaintBackground();
		virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
		virtual void OnCommand( const char *command );
		virtual void Activate();
		virtual void OnEvent( KeyValues *pEvent );
		virtual void OnKeyCodePressed( vgui::KeyCode code );
		
	protected:

		virtual void StartSearching( void );
		virtual void AddServersToList( void );
		virtual void SortListItems();
		virtual bool IsADuplicateServer( FoundGameListItem *item, FoundGameListItem::Info const &fi );
		virtual char const * GetListHeaderText();

	private:
		bool ShouldShowPublicGame( KeyValues *pGameDetails );
		void UpdateFilters( bool newState );

#if !defined( _X360 ) && !defined( NO_STEAM )
		CCallResult<FoundPublicGames, NumberOfCurrentPlayers_t> m_callbackNumberOfCurrentPlayers;
		void Steam_OnNumberOfCurrentPlayers( NumberOfCurrentPlayers_t *pResult, bool bError );
#endif

		DropDownMenu* m_drpDifficulty;
		DropDownMenu* m_drpGameStatus;
		DropDownMenu* m_drpCampaign;
		L4D360UI::L4D360HybridButton *m_btnFilters;

		vgui::Label *m_pSupportRequiredDetails;
		L4D360UI::L4D360HybridButton *m_pInstallSupportBtn;

		int m_numCurrentPlayers;
		vgui::EditablePanel *m_pSupportRequiredPanel;
		vgui::EditablePanel *m_pInstallingSupportPanel;
	public:
		ISearchManager *m_pSearchManager;
	};

};

#endif // __L4D360UI_FOUND_PUBLIC_GAMES_H__

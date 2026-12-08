//========= Copyright © 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=====================================================================================//

#ifndef __L4D360UI_FOUND_GROUP_GAMES_H__
#define __L4D360UI_FOUND_GROUP_GAMES_H__

#include "vfoundgames.h"

namespace L4D360UI {

	class GenericPanelList;
	class FoundGames;
	class L4D360HybridButton;


	//=============================================================================

	class FoundGroupGames : public FoundGames
	{
		DECLARE_CLASS_SIMPLE( FoundGroupGames, FoundGames );

	public:
		FoundGroupGames( vgui::Panel *parent, const char *panelName );

		enum EGroupGamesFilter
		{
			kGroupGamesFilter_None,
			kGroupGamesFilter_Empty
		};
	
		virtual void PaintBackground();
		virtual void OnEvent( KeyValues *pEvent );

		void SetJoinHandler( void (*joinHandler)( FoundGameListItem::Info const& fi ) );

		void SetFilter( EGroupGamesFilter filter ) { m_groupGamesFilter = filter; }
		
	protected:

		virtual void StartSearching( void );
		virtual void AddServersToList( void );
		virtual void SortListItems();
		virtual bool IsADuplicateServer( FoundGameListItem *item, FoundGameListItem::Info const &fi );

		bool ShouldAddServerToList( KeyValues *pGameSettings );
	private:
		void (*m_pJoinHandler)( FoundGameListItem::Info const& fi );
		EGroupGamesFilter m_groupGamesFilter;
	};

};

#endif // __L4D360UI_FOUND_GROUP_GAMES_H__

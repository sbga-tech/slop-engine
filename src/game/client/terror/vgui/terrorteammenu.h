//--------------------------------------------------------------------------------------------------------
// Copyright 2007 Turtle Rock Studios, Inc.

#ifndef TERRORTEAMMENU_H
#define TERRORTEAMMENU_H
#ifdef _WIN32
#pragma once
#endif

#include "terrorpanels.h"
#include "terrorshared.h"
#include "clientterrorplayer.h"
#include "transitioningplayer.h"
#include "terrorviewportpanel.h"

class CSurvivorTeamPlayerPanel;

//--------------------------------------------------------------------------------------------------------
class AvailableSurvivorCollector
{
public:
	AvailableSurvivorCollector();

	bool operator()( C_TransitioningPlayer *player )
	{
		if ( player->GetTeamNumber() != TEAM_SURVIVOR )
		{
			return true;
		}

		SurvivorCharacterType character = player->GetCharacter();
		m_empty.FindAndRemove( character );
		m_players.AddToTail( character );

		return true;
	}

	bool IsTeamFull( void ) const
	{
		return m_bots.Count() == 0 && m_empty.Count() == 0;
	}

	CUtlVector< SurvivorCharacterType > m_bots;
	CUtlVector< SurvivorCharacterType > m_empty;
	CUtlVector< SurvivorCharacterType > m_players;
};

//--------------------------------------------------------------------------------------------------------
class AvailableInfectedCollector
{
	int m_empty;

public:
	AvailableInfectedCollector();

	bool operator()( C_TransitioningPlayer *player )
	{
		if ( player->GetTeamNumber() != TEAM_ZOMBIE )
		{
			return true;
		}

		--m_empty;

		return true;
	}

	bool IsTeamFull( void ) const
	{
		return m_empty <= 0;
	}
};

//--------------------------------------------------------------------------------------------------------
// Displays the team menu
class CTerrorTeamMenu : public CTerrorViewportPanel
{
private:
	DECLARE_CLASS_SIMPLE( CTerrorTeamMenu, CTerrorViewportPanel );
		
public:
	CTerrorTeamMenu( IViewPort *pViewPort );
	~CTerrorTeamMenu();

	virtual void OnThink( void );

private:
	// VGUI2 override
	virtual void OnCommand( const char *command);
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
};


//--------------------------------------------------------------------------------------------------------
class CSurvivorTeamMenu : public CTerrorViewportPanel
{
private:
	DECLARE_CLASS_SIMPLE( CSurvivorTeamMenu, CTerrorViewportPanel );

public:
	CSurvivorTeamMenu( IViewPort *pViewPort, const char *name );
	virtual ~CSurvivorTeamMenu();

	virtual void Update( void );

protected:
	// VGUI2 overrides
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void OnCommand( const char *command );

	CSurvivorTeamPlayerPanel *m_survivors[NUM_SURVIVOR_CHARACTERS];
};


//--------------------------------------------------------------------------------------------------------
class CInfectedTeamMenu : public CTerrorViewportPanel
{
private:
	DECLARE_CLASS_SIMPLE( CInfectedTeamMenu, CTerrorViewportPanel );

public:
	CInfectedTeamMenu( IViewPort *pViewPort, const char *name );
	virtual ~CInfectedTeamMenu();

	virtual void SetData( KeyValues *data );

protected:
	// VGUI2 overrides
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void OnCommand( const char *command );
};


//--------------------------------------------------------------------------------------------------------
/*
class CTeamFullMenu : public CTerrorViewportPanel
{
private:
	DECLARE_CLASS_SIMPLE( CTeamFullMenu, CTerrorViewportPanel );

public:
	CTeamFullMenu( IViewPort *pViewPort );
	virtual ~CTeamFullMenu();

	virtual void SetData( KeyValues *data );

protected:
	// VGUI2 overrides
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void OnCommand( const char *command );

	int m_teamNumber;
};
*/


#endif // TERRORTEAMMENU_H

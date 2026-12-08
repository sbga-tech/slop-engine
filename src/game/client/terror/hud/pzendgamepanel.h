// PZEndGamePanel.h
// Scroll player stats like movie credits when a mission is over
// Copyright (c) 2009 Turtle Rock Studios, Inc.

#ifndef PZENDGAMEPANEL_H
#define PZENDGAMEPANEL_H

#ifdef _WIN32
#pragma once
#endif

#include <vgui_controls/editablepanel.h>
#include "hudelement.h"
#include "statcollection.h"

class VoteBarPanel;

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
class CPZEndGamePanel : public CHudElement, public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( CPZEndGamePanel, vgui::EditablePanel );

public:
	CPZEndGamePanel( const char *pElementName );
	virtual ~CPZEndGamePanel( void );

	virtual void LevelInit( void );
	virtual void Init( void );
	virtual void OnThink();
	virtual void LevelShutdown( void );

	void MsgFunc_PZEndGamePanelMsg( bf_read &msg );
	void MsgFunc_PZEndGamePanelVoteRegisteredMsg( bf_read &msg );
	void MsgFunc_PZEndGameVoteStatsMsg( bf_read &msg );

	virtual bool ShouldDraw( void ) 
	{ 
		return IsActive(); 
	}

	virtual int	KeyInput( int down, ButtonCode_t keynum, const char *pszCurrentBinding );

protected:
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );

private:
	void UpdatePanels();

	EditablePanel *m_pVoteActive;
	EditablePanel *m_pVoteWait;
	EditablePanel *m_pVoteFailed;
	EditablePanel *m_pVotePassed;

	VoteBarPanel *m_pVoteBar;
	VoteBarPanel *m_pVoteBar2;

	SEndGameVoteStats m_stats;

	EPZEndGamePanelVote m_voteResult;

	CountdownTimer m_votePanelTimer;

	int m_hasVoted;
};

extern CPZEndGamePanel *g_pPZEndGamePanel;

#endif // PZENDGAMEPANEL_H
//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//

#ifndef HUD_VOTE_H
#define HUD_VOTE_H
#ifdef _WIN32
#pragma once
#endif

#include "hudelement.h"
#include <vgui_controls/editablepanel.h>

class VoteBarPanel : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( VoteBarPanel, vgui::Panel );

	VoteBarPanel( vgui::Panel *parent, const char *panelName );

	virtual void Paint( void );
	void SetVoteDetails( int yesVotes, int noVotes, int potentialVotes );

private:
	int m_yesVotes;
	int m_noVotes;
	int m_potentialVotes;// If set, draw a line at this point to show the required bar length

	CPanelAnimationVarAliasType( int, m_iBoxSize, "box_size", "16", "proportional_int" );
	CPanelAnimationVarAliasType( int, m_iSpacer, "spacer", "4", "proportional_int" );
	CPanelAnimationVarAliasType( int, m_iBoxInset, "box_inset", "1", "proportional_int" );
	CPanelAnimationVarAliasType( int, m_nYesTextureId, "yes_texture", "vgui/hud/vote_yes", "textureid" );
	CPanelAnimationVarAliasType( int, m_nNoTextureId, "no_texture", "vgui/hud/vote_no", "textureid" );
};

class CHudVote : public vgui::EditablePanel, public CHudElement
{
	DECLARE_CLASS_SIMPLE( CHudVote, vgui::EditablePanel );

	CHudVote( const char *pElementName );

	virtual void LevelInit( void );
	virtual void Init( void );
	virtual bool ShouldDraw( void );
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );

	virtual void FireGameEvent( IGameEvent *event );

	virtual void OnThink();

	void MsgFunc_VoteRegistered( bf_read &msg );
	void MsgFunc_CallVoteFailed( bf_read &msg );

	void MsgFunc_VoteStart( bf_read &msg );
	void MsgFunc_VotePass( bf_read &msg );
	void MsgFunc_VoteFail( bf_read &msg );

	virtual int KeyInput( int down, ButtonCode_t keynum, const char *pszCurrentBinding );

private:
	void SetVoteActive( bool bActive );

	EditablePanel *m_pVoteActive;
	EditablePanel *m_pVoteFailed;
	EditablePanel *m_pVotePassed;

	EditablePanel *m_pCallVoteFailed;

	VoteBarPanel *m_voteBar;

	bool m_voteActive;

	float m_flVoteResultCycleTime;	// what time will we cycle to the result
	float m_flHideTime;				// what time will we hide
	bool m_bVotePassed;		// what mode are we going to cycle to

	bool m_bMyVoteWasRegistered;	
};


#endif // HUD_VOTE_H

//========= Copyright © 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=====================================================================================//

#ifndef __L4D360UI_BLOGPOST_H__
#define __L4D360UI_BLOGPOST_H__

#include "../l4d360ui/l4d360ui.h"
#include "matchmaking/imatchframework.h"
#include "utlstringmap.h"
#ifdef _X360
#include "vfooterpanel.h"
#endif

namespace L4D360UI {

class GenericPanelList;
class L4D360HybridButton;

//=============================================================================

class BlogPost : public CL4DFrame, public IL4DFrameListener, public IMatchEventsSink
{
	DECLARE_CLASS_SIMPLE( BlogPost, CL4DFrame );

public:
	explicit BlogPost( vgui::Panel *parent );
	~BlogPost();

	// IMatchEventsSink
public:
	virtual void OnEvent( KeyValues *pEvent );

public:
	void Activate();
	void OnKeyCodePressed( vgui::KeyCode code );
	void OnThink();
	void RunFrame() {};
	void PaintBackground();

	void UpdateFooterButtons();

	static uint32 GetBlogConfigVersion();

	enum VoteState_t { VOTE_AVAILABLE, VOTE_UPLOADING, VOTE_SUCCESS };
	void OnVoteStateChange( VoteState_t eState );

protected:
	void ApplySchemeSettings( vgui::IScheme *pScheme );

	virtual void OnClose();
	virtual void OnOpen();
	virtual void OnCommand( const char *szCommand );

	virtual void OnMousePressed( vgui::MouseCode code );
	virtual void OnMouseReleased( vgui::MouseCode code );
	virtual void OnMouseWheeled( int delta );

protected:
	void PrepareDlcSuffix();
	void ParseBlogTextConfig();
	wchar_t const * ResolveDialogControlString( char const *szControlString );
	void FixDialogControlsText( Panel *pParent );
	void ParseFooterButtonLayout();
	void ParseTitleConfiguration();
	
	bool IsBlogPostActionEnabled( wchar_t const *wszAction );
	void ExecuteBlogPostAction( wchar_t const *wszAction );
	void ExecuteVoteUi( wchar_t const *wszAction, unsigned int nOfferType, uint64 uiOfferID );

	void UploadBlogPostViewVersion();

	void SetControlsListVisible( wchar_t const *wszList, bool bVisible );
	void BuildControlsList( wchar_t const *wszList, CUtlVector< Panel * > &arrList );
	void ScrollBlogText( int iDirection );
	void SetScrollBlogTextState( bool bScrollUp, bool bScrollDown );

	void DetectScrollArrowMousePressed();

protected:
	float m_LastEngineSpinnerTime;
	int m_CurrentSpinnerValue;

	wchar_t const *m_wszTitleMajor;
	wchar_t const *m_wszTitleMinor;
	wchar_t const *m_wszTitleMinorR;
	wchar_t const *m_wszAButtonText;
	wchar_t const *m_wszBButtonText;
	wchar_t const *m_wszYButtonText;
	wchar_t const *m_wszXButtonText;

	int m_nTitleMarginPct;
	Color m_clrTitleMajor, m_clrTitleMinor, m_clrTitleMinorR;
#ifdef _X360
	buttonLayout_t m_FotterButtonLayout;
#endif

	// Scrolling support
	bool m_bScrolling;
	int m_iScrollingTopTarget;
	float m_flHoldingScrollArrowTime;

	CFmtStr m_sDlcSuffix;

	uint32 m_uiBlogVersion;
	CUtlBuffer m_bufBlogPostText;
	CUtlStringMap< wchar_t const * > m_mapTextKeys;

	wchar_t const **m_ppwszLastActionButtonText;

	// Voting support
	uint64 m_uiVoteOfferID;
	uint32 m_uiVoteOfferType;
};

};

#endif // __L4D360UI_BLOGPOST_H__

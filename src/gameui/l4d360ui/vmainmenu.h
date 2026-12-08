//========= Copyright © 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=====================================================================================//

#ifndef __L4D360UI_MAINMENU_H__
#define __L4D360UI_MAINMENU_H__

#include "l4d360ui.h"
#include "vflyoutmenu.h"
#include "matchmaking/imatchframework.h"

#if !defined( NO_STEAM )
#include "iworkshop.h"
#endif // !NO_STEAM

namespace L4D360UI {

class MainMenu : public CL4DFrame, public IL4DFrameListener, public FlyoutMenuListener, public IMatchEventsSink
{
	DECLARE_CLASS_SIMPLE( MainMenu, CL4DFrame );

public:
	MainMenu(vgui::Panel *parent, const char *panelName);
	~MainMenu();

#ifdef _X360
	void Activate();
#endif //_X360

	void UpdateVisibility();

	MESSAGE_FUNC_CHARPTR( OpenMainMenuJoinFailed, "OpenMainMenuJoinFailed", msg );
	MESSAGE_FUNC_INT_CHARPTR( MsgOnMutationModeSelected, "OnMutationModeSelected", chapter, campaign );
#if !defined( NO_STEAM )
	MESSAGE_FUNC( AddOnLoadComplete, "AddOnLoadComplete" );
#endif
	//flyout menu listener
	virtual void OnNotifyChildFocus( vgui::Panel* child );
	virtual void OnFlyoutMenuClose( vgui::Panel* flyTo );
	virtual void OnFlyoutMenuCancelled();

#if !defined( NO_STEAM )
	void CancelPendingAddOns( void ) 
	{ 
		m_bWaitingForAddOns = false; 
		m_strDeferredCommand.Clear();
	}
#endif // !NO_STEAM

protected:
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);
	virtual void OnCommand(const char *command);
	virtual void OnKeyCodePressed(vgui::KeyCode code);
	virtual void OnThink();
	virtual void OnOpen();
	virtual void RunFrame();
	virtual void PaintBackground();

	void	Demo_DisableButtons( void );

	virtual void OnEvent( KeyValues *pEvent );

private:
	static void AcceptCommentaryRulesCallback();
	static void AcceptSplitscreenDisableCallback();
	static void AcceptVersusSoftLockCallback();
	static void AcceptQuitGameCallback();
	void SetFooterState();
	
#if !defined( NO_STEAM )
	MESSAGE_FUNC_CHARPTR( OnDeferredCommand, "DeferredCommand", command );
#endif // !NO_STEAM

	void UpdateCurrentCustomMode();
	void UpdateBlogPostStatus();
	void OnPlayerSeenBlogPost();

	enum MainMenuQuickJoinHelpText
	{
		MMQJHT_NONE,
		MMQJHT_QUICKMATCH,
		MMQJHT_QUICKSTART,
	};
	
	int					m_iQuickJoinHelpText;
	float				m_flNewBlogPostColorAnim;
	uint32				m_uiNewBlogPostVersion;

#if !defined( NO_STEAM )

	void MaintainAddonSpinner( void );
	void ForceAddonWaitScreen( const char *lpszCommand );

	bool m_bWaitingForAddOns;
	CUtlString	m_strDeferredCommand;
	vgui::ImagePanel *m_pImgAddonSpinner;

#endif // !NO_STEAM
};

}

#endif // __L4D360UI_MAINMENU_H__

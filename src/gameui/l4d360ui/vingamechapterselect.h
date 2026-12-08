//========= Copyright © 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=====================================================================================//

#ifndef __L4D360UI_INGAMECHAPTERSELECT_H__
#define __L4D360UI_INGAMECHAPTERSELECT_H__

#include "l4d360ui.h"
#include "vflyoutmenu.h"

namespace L4D360UI {

	class InGameChapterSelect : public CL4DFrame, public FlyoutMenuListener
	{
		DECLARE_CLASS_SIMPLE( InGameChapterSelect, CL4DFrame );

	public:
		InGameChapterSelect(vgui::Panel *parent, const char *panelName);
		~InGameChapterSelect();

		virtual void PaintBackground();
		virtual void ApplySchemeSettings(vgui::IScheme *pScheme);
		virtual void Activate( void );
		virtual void OnCommand(const char *command);

	public:
		MESSAGE_FUNC( MsgOnMissionSelectConfirmed, "OnMissionSelectConfirmed" );
		void OnMissionSelected( char const *szMissionItem );
		void InitiateVote( bool bConfirmation = true );

	private:
		static void StartNewCampaignOkCallback();
		static void StartNewCampaignCancelCallback();

		// IFlyoutMenuListener
		virtual void OnNotifyChildFocus( vgui::Panel* child );
		virtual void OnFlyoutMenuClose( vgui::Panel* flyTo );
		virtual void OnFlyoutMenuCancelled();

		void UpdateChapterImage( char const *szMission, int nChapter, char const *szForceImage = NULL );

	private:
		vgui::Button* m_BtnStartNewCampaign;

		char m_chCampaign[128];
		int m_nChapter;
	};

}

#endif // __L4D360UI_INGAMECHAPTERSELECT_H__

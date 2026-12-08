//========= Copyright © 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=====================================================================================//

#ifndef __L4D360UI_INGAMEKICKPLAYERLIST_H__
#define __L4D360UI_INGAMEKICKPLAYERLIST_H__

#include "l4d360ui.h"

namespace L4D360UI {

	class InGameKickPlayerList : public CL4DFrame
	{
		DECLARE_CLASS_SIMPLE( InGameKickPlayerList, CL4DFrame );

	public:
		InGameKickPlayerList(vgui::Panel *parent, const char *panelName);

		virtual void PaintBackground();
		virtual void ApplySchemeSettings(vgui::IScheme *pScheme);
		virtual void LoadLayout( void );

		void OnCommand(const char *command);

	private:
		CUtlVector<int> m_KickablePlayersUserIDs;
	};

};

#endif // __L4D360UI_INGAMEKICKPLAYERLIST_H__

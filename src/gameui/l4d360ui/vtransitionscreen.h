//========= Copyright © 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=====================================================================================//

#ifndef __L4D360UI_TRANSITIONSCREEN_H__
#define __L4D360UI_TRANSITIONSCREEN_H__

#include "l4d360ui.h"

namespace L4D360UI 
{

class CTransitionScreen : public CL4DFrame
{
	DECLARE_CLASS_SIMPLE( CTransitionScreen, CL4DFrame );

public:
	CTransitionScreen( vgui::Panel *parent, const char *panelName );
	~CTransitionScreen();

	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void PaintBackground();

	// returns true when transition screen has finalized its presentation
	bool IsTransitionComplete();

private:
	int			m_iImageID;
	float		m_flTransitionStartTime;
	vgui::HFont	m_hFont;
	bool		m_bComplete;
};

};

#endif // __L4D360UI_TRANSITIONSCREEN_H__

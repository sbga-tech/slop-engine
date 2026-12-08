//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//

#ifndef CSTEXTWINDOW_H
#define CSTEXTWINDOW_H
#ifdef _WIN32
#pragma once
#endif

#include "vguitextwindow.h"

//-----------------------------------------------------------------------------
// Purpose: displays the MOTD
//-----------------------------------------------------------------------------

class CCSTextWindow : public CTextWindow
{
private:
	DECLARE_CLASS_SIMPLE( CCSTextWindow, CTextWindow );

public:
	CCSTextWindow(IViewPort *pViewPort);
	virtual ~CCSTextWindow();

	virtual void Update();
	virtual void SetVisible(bool state);

protected:
	ButtonCode_t m_iScoreBoardKey;
};


#endif // CSTEXTWINDOW_H

// Copyright (c) 2007 Turtle Rock Studios, Inc.

#ifndef NONSTEAMSERVERHISTORYDIALOG_H
#define NONSTEAMSERVERHISTORYDIALOG_H
#ifdef _WIN32
#pragma once
#endif

#include "vgui_controls/frame.h"

//-----------------------------------------------------------------------------
// Purpose: Simple non-Steam server history dialog
//-----------------------------------------------------------------------------
class CNonSteamServerHistoryDialog : public vgui::Frame
{
	DECLARE_CLASS_SIMPLE( CNonSteamServerHistoryDialog, vgui::Frame );
public:
	CNonSteamServerHistoryDialog(vgui::Panel *parent, const char *name);

private:
	vgui::ComboBox *m_pServerCombo;
	MESSAGE_FUNC( ConnectToServer, "ConnectToServer" );
};


#endif // NONSTEAMSERVERHISTORYDIALOG_H

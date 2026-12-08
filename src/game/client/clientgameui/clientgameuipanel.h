//--------------------------------------------------------------------------------------------------------
// Copyright 2006 Turtle Rock Studios, Inc.

#ifndef CLIENT_GAMEUI_PANEL_H
#define CLIENT_GAMEUI_PANEL_H
#ifdef _WIN32
#pragma once
#endif

#include <vgui_controls/frame.h>

//--------------------------------------------------------------------------------------------------------
class ClientGameUIPanel : public vgui::Frame
{
	typedef vgui::Frame BaseClass;
public:
	ClientGameUIPanel( const char *panelName );

	virtual void ShowWindow( void );
};


//--------------------------------------------------------------------------------------------------------
class IClientGameUIManager
{
public:
	virtual void Start( void ) = 0;
	virtual void Update( void ) = 0;
	virtual void VGui_Shutdown( void ) = 0;

	virtual void AddPanel( ClientGameUIPanel *panel ) = 0;
	virtual void ShowPanel( ClientGameUIPanel *panel ) = 0;
};

IClientGameUIManager *TheClientGameUI( void );

#endif // CLIENT_GAMEUI_PANEL_H

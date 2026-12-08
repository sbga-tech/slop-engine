//--------------------------------------------------------------------------------------------------------
// Copyright 2006 Turtle Rock Studios, Inc.

#include "cbase.h"

#include "navui/navui.h"
#include "fogtool.h"
#include "terrorselectiontool.h"
#include "terrornav.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#ifdef SERVER_USES_VGUI

//--------------------------------------------------------------------------------------------------------
class CTerrorNavUIBasePanel : public CNavUIBasePanel
{
	DECLARE_CLASS_SIMPLE( CTerrorNavUIBasePanel, CNavUIBasePanel );

public:
	CTerrorNavUIBasePanel();
	virtual ~CTerrorNavUIBasePanel();

	virtual void OnCommand( const char *command );
	virtual CNavUIToolPanel *CreateTool( const char *toolName, vgui::Panel *toolParent );
};


//--------------------------------------------------------------------------------------------------------
CTerrorNavUIBasePanel::CTerrorNavUIBasePanel() : CNavUIBasePanel()
{
}


//--------------------------------------------------------------------------------------------------------
CTerrorNavUIBasePanel::~CTerrorNavUIBasePanel()
{
}


//--------------------------------------------------------------------------------------------------------
CNavUIBasePanel *CreateNavUI( void )
{
	return new CTerrorNavUIBasePanel();
}


//--------------------------------------------------------------------------------------------------------
CNavUIToolPanel *CTerrorNavUIBasePanel::CreateTool( const char *toolName, vgui::Panel *toolParent )
{
	if ( FStrEq( toolName, "Fog Edit" ) )
		return new FogEditToolPanel( toolParent, toolName );
	if ( FStrEq( toolName, "Selection" ) )
		return new TerrorSelectionToolPanel( toolParent, toolName );
	return BaseClass::CreateTool( toolName, toolParent );
}


//--------------------------------------------------------------------------------------------------------
void CTerrorNavUIBasePanel::OnCommand( const char *command )
{
	if ( FStrEq( "FogTool", command ) )
	{
		ActivateTool( "Fog Edit" );
		return;
	}

	BaseClass::OnCommand( command );
}

#endif // SERVER_USES_VGUI


//--------------------------------------------------------------------------------------------------------


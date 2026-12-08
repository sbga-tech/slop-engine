//========= Copyright © 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=====================================================================================//

#ifndef __VFOOTERPANEL_H__
#define __VFOOTERPANEL_H__

#include "l4d360ui.h"

#define FOOTERPANEL_TEXTLEN 64

namespace L4D360UI
{

enum FooterFormat_t
{
	FF_NONE,
	FF_MAINMENU,
	FF_MAINMENU_FLYOUT,
	FF_CONTROLLER,
	FF_AB_ONLY,
	FF_ABX_ONLY,
	FF_ABY_ONLY,
	FF_A_GAMERCARD_BY,
	FF_A_GAMERCARD_BX,
	FF_A_GAMERCARD_BY__X_HIGH,
	FF_B_ONLY,
	FF_CONTROLLER_STICKS,
	FF_ACHIEVEMENTS,
	FF_CUSTOM_1,
	FF_CUSTOM_2,
	FF_CUSTOM_3,
	FF_MAX
};

enum Button_t
{
	FB_NONE		= 0x00,
	FB_ABUTTON	= 0x01,
	FB_BBUTTON	= 0x02,
	FB_XBUTTON	= 0x04,
	FB_YBUTTON	= 0x08,
	FB_DPAD		= 0x10,
};

struct buttonLayout_t
{
	int		A_rAlign;
	int		A_x;
	int		A_y;

	int		B_rAlign;
	int		B_x;
	int		B_y;

	int		X_rAlign;
	int		X_x;
	int		X_y;

	int		Y_rAlign;
	int		Y_x;
	int		Y_y;

	int		DPad_rAlign;
	int		DPad_x;
	int		DPad_y;

	unsigned int buttons;
};

class CL4DFooterPanel : public CL4DFrame
{
public:
	DECLARE_CLASS_SIMPLE( CL4DFooterPanel , CL4DFrame );

	typedef unsigned int FooterButtons_t;

	CL4DFooterPanel( vgui::Panel *pParent, const char *pPanelName );
	~CL4DFooterPanel();

	void			SetButtons( FooterButtons_t flag, FooterFormat_t format, bool bEnableHelp, buttonLayout_t const *pbCustomLayout = NULL );
	void			SetButtonText( Button_t button, const char *pText );
	void			SetButtonText( Button_t button, const wchar_t *pwText );
	FooterButtons_t GetButtons();
	FooterFormat_t	GetFormat();
	bool			GetHelpTextEnabled();
	void			SetHelpText( const char *text );
	void			FadeHelpText( void );
	void			GetPosition( int &x, int &y );
	bool			HasContent( void );

	void			SetShowCloud( bool bShow );

protected:
	virtual void	ApplySchemeSettings( vgui::IScheme * pScheme );
	virtual void	PaintBackground();

private:
	void			UpdateHelp();
	void			DrawButtonAndText( int iAlignment, int x, int y, const char *pButton, const wchar_t *pwText );
	void			SetHelpTextEnabled( bool bEnabled );

	wchar_t			m_AButtonText[FOOTERPANEL_TEXTLEN];
	wchar_t			m_BButtonText[FOOTERPANEL_TEXTLEN];
	wchar_t			m_XButtonText[FOOTERPANEL_TEXTLEN];
	wchar_t			m_YButtonText[FOOTERPANEL_TEXTLEN];
	wchar_t			m_DPadButtonText[FOOTERPANEL_TEXTLEN];
	char			m_HelpText[ 512 ];
	wchar_t			m_szconverted[ 512 ];

	FooterButtons_t	m_Buttons;
	FooterFormat_t	m_Format;
	bool			m_bHelpTextEnabled;

	vgui::HFont		m_hHelpTextFont;
	vgui::HFont		m_hButtonFont;
	vgui::HFont		m_hButtonTextFont;

	bool			m_bInitialized;

	float			m_fFadeHelpTextStart;
};

//
//
//

class CL4DWorkshopDownPanel : public CL4DFrame
{
public:
	DECLARE_CLASS_SIMPLE( CL4DWorkshopDownPanel , CL4DFrame );

	CL4DWorkshopDownPanel( vgui::Panel *pParent, const char *pPanelName );
	~CL4DWorkshopDownPanel();
	
	void Update();

protected:
	virtual void	ApplySchemeSettings( vgui::IScheme * pScheme );
	virtual void	PaintBackground( void );
	vgui::ProgressBar	*m_pProgressBar;
	vgui::Label			*m_pDownloadProgress;
	vgui::Label			*m_pDownloadFileTitle;
};

};

#endif

//========= Copyright (c) 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=======================================================================================//

#ifndef __L4D360UI_VIDEO_H__
#define __L4D360UI_VIDEO_H__

#include "l4d360ui.h"
#include "vflyoutmenu.h"
#include "optionssubvideo.h"


#define MAX_DYNAMIC_AA_MODES 10
#define MAX_DYNAMIC_VIDEO_MODES 15


namespace L4D360UI {

class DropDownMenu;
class SliderControl;


struct AAMode_t
{
	int m_nNumSamples;
	int m_nQualityLevel;
};

struct ResolutionMode_t
{
	int m_nWidth;
	int m_nHeight;
};


class Video : public CL4DFrame, public FlyoutMenuListener
{
	DECLARE_CLASS_SIMPLE( Video, CL4DFrame );

public:
	Video(vgui::Panel *parent, const char *panelName);
	~Video();

	//FloutMenuListener
	virtual void OnNotifyChildFocus( vgui::Panel* child );
	virtual void OnFlyoutMenuClose( vgui::Panel* flyTo );
	virtual void OnFlyoutMenuCancelled();

	Panel* NavigateBack();

#ifndef POSIX
	void OpenPagedPoolMem( void );
#endif

protected:
	virtual void Activate( bool bRecommendedSettings = false );
	virtual void OnThink();
	virtual void PaintBackground();
	virtual void ApplySchemeSettings( vgui::IScheme* pScheme );
	virtual void OnKeyCodePressed(vgui::KeyCode code);
	virtual void OnCommand( const char *command );

	int FindMSAAMode( int nAASamples, int nAAQuality );
	void PrepareResolutionList();
	void ApplyChanges();

private:
	void SetupActivateData( void );
	bool SetupRecommendedActivateData( void );
	void UpdateFooter();

	void OpenThirdPartyVideoCreditsDialog();

private:
	int					m_nNumAAModes;
	AAMode_t			m_nAAModes[ MAX_DYNAMIC_AA_MODES ];

	int					m_nNumResolutionModes;
	ResolutionMode_t	m_nResolutionModes[ MAX_DYNAMIC_VIDEO_MODES ];

	DropDownMenu		*m_drpAspectRatio;
	DropDownMenu		*m_drpResolution;
	DropDownMenu		*m_drpDisplayMode;
	SliderControl		*m_sldFilmGrain;

	L4D360HybridButton	*m_btnAdvanced;

	DropDownMenu		*m_drpModelDetail;
#ifndef POSIX
	DropDownMenu		*m_drpPagedPoolMem;
#endif
	DropDownMenu		*m_drpQueuedMode;
	DropDownMenu		*m_drpAntialias;
	DropDownMenu		*m_drpFiltering;
	DropDownMenu		*m_drpVSync;
	DropDownMenu		*m_drpShaderDetail;
	DropDownMenu		*m_drpCPUDetail;

	L4D360HybridButton	*m_btnUseRecommended;
	L4D360HybridButton	*m_btnCancel;
	L4D360HybridButton	*m_btnDone;

	L4D360HybridButton	*m_btn3rdPartyCredits;

	int iBtnUseRecommendedYPos;
	int iBtnCancelYPos;
	int iBtnDoneYPos;

	bool	m_bDirtyValues;
	int		m_iAspectRatio;
	int		m_iResolutionWidth;
	int		m_iResolutionHeight;
	bool	m_bWindowed;
	int		m_iFullscreenIndex;
	bool	m_bNoBorder;
	int		m_iModelTextureDetail;
	int		m_iPagedPoolMem;
	int		m_iAntiAlias;
	int		m_iFiltering;
	int		m_nAASamples;
	int		m_nAAQuality;
	bool	m_bVSync;
	bool	m_bTripleBuffered;
	int		m_iQueuedMode;
	int		m_iGPUDetail;
	int		m_iCPUDetail;
	int		m_flFilmGrain;

	float	m_flFilmGrainInitialValue;

	vgui::DHANDLE<class COptionsSubVideoThirdPartyCreditsDlg> m_OptionsSubVideoThirdPartyCreditsDlg;
};

};

#endif // __L4D360UI_VIDEO_H__

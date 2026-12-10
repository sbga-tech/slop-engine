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
#include "tier1/utlstring.h"


#define MAX_DYNAMIC_AA_MODES 10
#define MAX_DYNAMIC_VIDEO_MODES 15

namespace vgui { class Label; class ScrollBar; }

namespace GraphicsOptions
{
	// Sections of the DX12 graphics page, in table order; the page lists them in its own order.
	enum
	{
		TAB_DISPLAY = 0,
		TAB_LIGHTING,
		TAB_POST,
		TAB_FRAMEGEN,
		TAB_UPSCALING,
		TAB_NEURAL,
		TAB_COUNT
	};
	struct RowDef_t;
}

namespace L4D360UI {

class DropDownMenu;
class SliderControl;
class L4D360HybridButton;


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

	virtual void LoadControlSettings( const char *dialogResourceName, const char *pathID = NULL, KeyValues *pPreloadedKeyValues = NULL, KeyValues *pConditions = NULL );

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
	SliderControl		*m_sldBrightness;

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
	L4D360HybridButton	*m_btnGraphicsDX12;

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
	float	m_flGammaInitialValue;

	vgui::DHANDLE<class COptionsSubVideoThirdPartyCreditsDlg> m_OptionsSubVideoThirdPartyCreditsDlg;
};

// DX12 graphics options: one row per GraphicsOptions::RowDef_t, cloned from the Video screen's own controls.
class GraphicsDX12 : public CL4DFrame, public FlyoutMenuListener
{
	DECLARE_CLASS_SIMPLE( GraphicsDX12, CL4DFrame );

public:
	GraphicsDX12( vgui::Panel *parent, const char *panelName );
	~GraphicsDX12();

	virtual void LoadControlSettings( const char *dialogResourceName, const char *pathID = NULL, KeyValues *pPreloadedKeyValues = NULL, KeyValues *pConditions = NULL );
	virtual vgui::Panel *CreateControlByName( const char *controlName );
	virtual void OnOpen();
	virtual vgui::Panel *NavigateBack();
	virtual void OnMouseWheeled( int delta );

	// In game on DX12 the page sits beside the live scene so setting changes can be judged; no blur over it.
	bool HasLivePreview() const { return m_bLivePreview; }

	// Scrolls a focused row or button fully into the list.
	void RevealRow( vgui::Panel *row );

	//FlyoutMenuListener
	virtual void OnNotifyChildFocus( vgui::Panel * ) {}
	virtual void OnFlyoutMenuClose( vgui::Panel *flyTo );
	virtual void OnFlyoutMenuCancelled() {}

protected:
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void PerformLayout();
	virtual void PaintBackground();
	virtual void OnThink();
	virtual void OnCommand( const char *command );

private:
	struct Widget_t
	{
		const GraphicsOptions::RowDef_t *row;
		vgui::DHANDLE<vgui::Panel> control;
		int rowIndex;
		int y;
		float initial;
	};

	int Scale( int value );
	void ReadSettings( bool bRebuildChoices );
	void BuildFlyout( Widget_t &widget, int selected );
	void ReadRecommendation();
	int LayoutRecommendation( vgui::IScheme *pScheme );
	void LayoutRows();
	void PositionRows();
	void PlaceInList( vgui::Panel *panel, int y, bool bShown );
	void SetScroll( int value );
	void SaveSettings();
	void UpdateFooter();
	static void PositionFlyout( DropDownMenu *pDropDownMenu, FlyoutMenu *pFlyoutMenu );

	CUtlVector<Widget_t> m_Widgets;
	KeyValues *m_pFlyoutSettings;	// the Video screen's filtering flyout, without its resource file
	KeyValues *m_pFlyoutItems;		// that flyout's resource: PnlBackground and the first item button
	CUtlString m_FlyoutResource;
	vgui::ScrollBar *m_pScroll;
	vgui::Label *m_pHeaders[GraphicsOptions::TAB_COUNT];
	vgui::Label *m_pNrRequirement;
	vgui::Label *m_pDetectedGpu;
	vgui::Label *m_pRecommendationStatus;
	vgui::Label *m_pPerformanceSummary;
	L4D360HybridButton *m_pApplyOptimized;
	int m_nHeaderY[GraphicsOptions::TAB_COUNT];
	int m_nApplyY;
	int m_nCapabilities;
	int m_nNrAvailability;
	int m_nContentHeight;
	int m_nScroll;
	int m_nListX, m_nListTop, m_nListWide, m_nListTall;
	bool m_bLivePreview;
	bool m_bRecommendation;
	bool m_bFocusPending;
	bool m_bDirty;
	bool m_bRefreshing;
};

};

#endif // __L4D360UI_VIDEO_H__

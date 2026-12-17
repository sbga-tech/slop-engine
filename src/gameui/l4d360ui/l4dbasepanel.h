//========= Copyright � 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=====================================================================================//

#ifndef _FACTORYBASEPANEL_H__
#define _FACTORYBASEPANEL_H__

#include "vgui_controls/panel.h"
#include "vgui_controls/frame.h"
#include "vgui_controls/button.h"
#include "tier1/utllinkedlist.h"
#include "optionsdialog.h"
#include "optionssubkeyboard.h"
#include "avi/iquicktime.h"
#include "terror_bink_movie.h"
#include "ixboxsystem.h"
#include "matchmaking/imatchframework.h"

#if !defined( NO_STEAM )
#include "iworkshop.h"
#endif // !NO_STEAM

// must supply some non-trivial time to let the movie startup smoothly
// the attract screen also uses this so it doesn't pop in either
#define TRANSITION_TO_MOVIE_DELAY_TIME	0.5f	// how long to wait before starting the fade
#define TRANSITION_TO_MOVIE_FADE_TIME	0.7f	// how fast to fade

namespace L4D360UI 
{
	enum WINDOW_TYPE 
	{
		WT_NONE = 0,
		WT_ACHIEVEMENTS,
		WT_AUDIO,
		WT_AUDIOVIDEO,
		WT_CONTROLLER,
		WT_CONTROLLER_STICKS,
		WT_CONTROLLER_BUTTONS,
		WT_DOWNLOADS,
		WT_GAMELOBBY,
		WT_GAMEOPTIONS,
		WT_GAMESETTINGS,
		WT_GENERICCONFIRMATION,
		WT_INGAMEDIFFICULTYSELECT,
		WT_INGAMEMAINMENU,
		WT_INGAMECHAPTERSELECT,
		WT_INGAMEKICKPLAYERLIST,
		WT_VOTEOPTIONS,
		WT_KEYBOARDMOUSE,
		WT_LOADINGPROGRESSBKGND,
		WT_LOADINGPROGRESS,
		WT_MAINMENU,
		WT_MULTIPLAYER,
		WT_OPTIONS,
		WT_SEARCHINGFORLIVEGAMES,
		WT_SIGNINDIALOG,
		WT_SINGLEPLAYER,
		WT_GENERICWAITSCREEN,
		WT_ATTRACTSCREEN,
		WT_ALLGAMESEARCHRESULTS,
		WT_FOUNDPUBLICGAMES,
		WT_TRANSITIONSCREEN,
		WT_PASSWORDENTRY,
		WT_VIDEO,
		WT_STEAMGROUPSERVERS,
		WT_CUSTOMCAMPAIGNS,
		WT_SCRIPTEDMODES,
		WT_ADDONS,
		WT_DOWNLOADCAMPAIGN,
		WT_LEADERBOARD,
		WT_BLOGPOST,
		WT_GETLEGACYDATA,
		WT_GRAPHICSDX12,
		WT_WINDOW_COUNT // WT_WINDOW_COUNT must be last in the list!
	};

	enum WINDOW_PRIORITY 
	{
		WPRI_NONE,
		WPRI_BKGNDSCREEN,
		WPRI_NORMAL,
		WPRI_WAITSCREEN,
		WPRI_MESSAGE,
		WPRI_LOADINGPLAQUE,
		WPRI_TOPMOST,			// must be highest priority, no other windows can obscure
		WPRI_COUNT				// WPRI_COUNT must be last in the list!
	};

	enum UISound_t
	{
		UISOUND_BACK,
		UISOUND_ACCEPT,
		UISOUND_INVALID,
		UISOUND_COUNTDOWN,
		UISOUND_FOCUS,
		UISOUND_CLICK,
		UISOUND_DENY,
	};

	class CL4DFrame;
	class CL4DFooterPanel;

#if !defined( NO_STEAM )
	class CL4DWorkshopDownPanel;
#endif // !NO_STEAM

	//=============================================================================
	//
	//=============================================================================
	class CL4DBasePanel : public vgui::EditablePanel, public IMatchEventsSink
	{
		DECLARE_CLASS_SIMPLE( CL4DBasePanel, vgui::EditablePanel );

	public:
		CL4DBasePanel();
		~CL4DBasePanel();

		// IMatchEventSink implementation
	public:
		virtual void OnEvent( KeyValues *pEvent );

	public:
		static CL4DBasePanel& GetSingleton();
		static CL4DBasePanel* GetSingletonPtr();

		void ReloadScheme();

		CL4DFrame* OpenWindow( const WINDOW_TYPE& wt, CL4DFrame * caller, bool hidePrevious = true, KeyValues *pParameters = NULL );
		CL4DFrame* GetWindow( const WINDOW_TYPE& wt );

		void OnFrameClosed( WINDOW_PRIORITY pri, WINDOW_TYPE wt );
		void DbgShowCurrentUIState();
		bool IsLevelLoading();

		WINDOW_TYPE GetActiveWindowType();
		WINDOW_PRIORITY GetActiveWindowPriority();
		void SetActiveWindow( CL4DFrame * frame );

		enum CloseWindowsPolicy_t
		{
			CLOSE_POLICY_DEFAULT = 0,			// will keep msg boxes alive
			CLOSE_POLICY_EVEN_MSGS = 1,			// will kill even msg boxes
			CLOSE_POLICY_EVEN_LOADING = 2,		// will kill even loading screen
			CLOSE_POLICY_KEEP_BKGND = 0x100,	// will keep bkgnd screen
		};
		void CloseAllWindows( int ePolicyFlags = CLOSE_POLICY_DEFAULT );

		void OnGameUIActivated();
		void OnGameUIHidden();
		void OpenFrontScreen();
		void DisplayHudPanel( vgui::Panel* hudPanel );
		void RunFrame();
		void OnLevelLoadingStarted( char const *levelName, bool bShowProgressDialog );
		void OnLevelLoadingFinished( KeyValues *kvEvent );
		bool UpdateProgressBar(float progress, const char *statusText);
		const wchar_t *GetLoadingStatus() const { return m_wszLoadingStatus; }
		void OnCreditsFinished(void);

		void SetHelpText( const char* helpText );
		void SetOkButtonEnabled( bool enabled );
		void SetCancelButtonEnabled( bool enabled );

		bool IsReadyToWriteConfig( void );
		const char *GetUISoundName(  UISound_t uiSound );
		void PlayUISound( UISound_t uiSound );
		void StartExitingProcess( bool bWarmRestart );

		CL4DFooterPanel* GetFooterPanel();
		void SetLastActiveUserId( int userId );
		int GetLastActiveUserId();
		void OpenOptionsDialog( Panel *parent );
		void OpenKeyBindingsDialog( Panel *parent );

		MESSAGE_FUNC_CHARPTR( OnNavigateTo, "OnNavigateTo", panelName );

		bool IsMenuBackgroundMovieValid( void );

		bool IsBackgroundMusicPlaying();
		bool StartBackgroundMusic( float fVol );
		void UpdateBackgroundMusicVolume( float fVol );
		void ReleaseBackgroundMusic();

		void SafeNavigateTo( Panel *pExpectedFrom, Panel *pDesiredTo, bool bAllowStealFocus );

#if !defined( NO_STEAM )
		bool AddOnsLoaded( void ) const { return m_bAddOnsLoaded; }
		bool GetAddOnDownloadProgress( int *pNumDownloads = NULL, int *pTotalDownloads =NULL, float *pDownloadPercentage = NULL, const PublishedFileInfo_t **pInfo =NULL );
#endif // !NO_STEAM

#if defined( _X360 ) && defined( _DEMO )
		void OnDemoTimeout();
#endif

	protected:
		CL4DBasePanel(const CL4DBasePanel&);
		CL4DBasePanel& operator=(const CL4DBasePanel&);

		void ApplySchemeSettings(vgui::IScheme *pScheme);
		void PaintBackground();

		void OnCommand(const char *command);
		void OnSetFocus();

		MESSAGE_FUNC( OnMovedPopupToFront, "OnMovedPopupToFront" );

	private:
		void DrawColoredText( vgui::HFont hFont, int x, int y, unsigned int color, const char *pAnsiText );
		void DrawCopyStats();
		void OnEngineLevelLoadingSession( KeyValues *pEvent );
		bool ActivateBackgroundEffects();

		// Background movie playback
		bool			InitBackgroundMovie( void );
		void			CalculateMovieParameters( void );
		bool			RenderBackgroundMovie( float *pflFadeDelta );	// Render and update our movie in the background
		void			ShutdownBackgroundMovie( void );

#if defined ( QUICKTIME_VIDEO )
		QUICKTIMEMaterial_t	m_VideoHandle;
		static const QUICKTIMEMaterial_t s_InvalidVideoHandle = QUICKTIMEMATERIAL_INVALID;
		IQuickTime *m_pVideoPlayer;
#else
		CTerrorBinkMovie m_Movie;
#endif
		IMaterial		*m_pMovieMaterial;
		float			m_flU0, m_flV0, m_flU1, m_flV1;
		float			m_flMovieFadeInTime;					// Time to be fully faded in
		bool			m_bMovieFailed;

		static CL4DBasePanel* m_CFactoryBasePanel;

		vgui::DHANDLE< CL4DFrame > m_Frames[WT_WINDOW_COUNT];
		vgui::DHANDLE< CL4DFooterPanel > m_FooterPanel;
		WINDOW_TYPE m_ActiveWindow[WPRI_COUNT];
		bool m_LevelLoading;
		// The poster can be replaced during a connection; these belong to the entire load.
		double m_flLastLoadingUpdate = 0;
		wchar_t m_wszLoadingStatus[512] = {};
		vgui::HScheme m_UIScheme;
		vgui::DHANDLE<COptionsDialog> m_hOptionsDialog;	// standalone options dialog - PC only
		int m_lastActiveUserId;

		vgui::HFont m_hDefaultFont;

		int	m_iBackgroundImageID;
		int	m_iFadeToBackgroundImageID;
		int m_iMovieTransitionImage;

		int m_DelayActivation;
		int m_ExitingFrameCount;
		bool m_bWarmRestartMode;
		bool m_bClosingAllWindows;

		float m_flBlurScale;
		float m_flLastBlurTime;

		CUtlString m_backgroundMusic;
		int m_nBackgroundMusicGUID;
		bool m_bFadeMusicUp;

		int m_iProductImageID;
		int m_nProductImageWide;
		int m_nProductImageTall;

#if !defined( NO_STEAM )

		void UpdateAddOnState( void );
		bool MayRefreshVPKs( void ) const;
		void MaintainAddonSpinner( void );
		void ReloadAddons( void );

		bool m_bAddOnsLoaded;
		bool m_bAddOnsCollected;
		CUtlVector< PublishedFileId_t>	m_PendingAddOnDownloads;
		const PublishedFileInfo_t *m_pCurrentAddOnDownload;
		int	m_nNumDownloadsTotal;

		L4D360UI::CL4DWorkshopDownPanel *m_pWorkshopDownloadPanel;

#endif // !NO_STEAM

	};
};

#endif

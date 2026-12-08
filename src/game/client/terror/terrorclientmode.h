// TerrorClientmode.h
// Copyright (c) 2006 Turtle Rock Studios, Inc.

#ifndef TERROR_CLIENTMODE_H
#define TERROR_CLIENTMODE_H
#ifdef _WIN32
#pragma once
#endif

#include "clientmode_csnormal.h"
#include "terrorshared.h"
#include "colorcorrectionmgr.h"
#include "award.h"
#include "materialsystem/materialsystemutil.h"

class C_TerrorPlayer;
class CHudCrosshair;
class CTerrorClientScoreBoardDialog;
class CFullscreenSurvivalModeScoreboard;

enum PostProcessEffect_t
{
	POST_EFFECT_DEFAULT = 0,
	POST_EFFECT_TOOK_PILLS,			// 1st person	event
	POST_EFFECT_TOOK_PILLS_2,			// 1st person	event
	POST_EFFECT_HEALED,				// 1st person	event
	POST_EFFECT_IT,					// 1st person	state
	POST_EFFECT_POUNCED,			// event
	POST_EFFECT_POUNCED_INCAP,		// event
	POST_EFFECT_CHOKED,				// event
	POST_EFFECT_CHOKED_INCAP,		// event
	POST_EFFECT_3RD_STRIKE,			// 1st person	state
	POST_EFFECT_INCAPACITATED,		// 1st person	state
	POST_EFFECT_INCAPACITATED_2,		// 1st person	state
	POST_EFFECT_INCAPACITATED_3,		// 1st person	state
	POST_EFFECT_HIGH_STRESS,
	POST_EFFECT_ON_FIRE,
	POST_EFFECT_ADRENALINE,
	POST_EFFECT_DEFIBRILLATOR,
	POST_EFFECT_MAP_CONTROLLED,
	NUM_POST_EFFECTS
};

struct PostProcessEffectParams_t
{
	float fLocalContrastStrength;
	float fLocalContrastEdgeStrength;
	float fVignetteStart;
	float fVignetteEnd;
	float fVignetteBlurStrength;
	float fFadeToBlackStrength;
	float fGrainStrength;
	float fTopVignetteStrength;
};

//--------------------------------------------------------------------------------------------------------
class TerrorClientMode : public ClientModeCSNormal 
{
DECLARE_CLASS( TerrorClientMode, ClientModeCSNormal );

private:

// IClientMode overrides.
public:

					TerrorClientMode();
	virtual			~TerrorClientMode();

	virtual void	InitViewport( void );
	virtual void	LevelInit( const char *newmap );
	virtual void	LevelShutdown( void );
	virtual void	GameShutdown();
	virtual void	Init( void );
	virtual void	Shutdown( void );
	virtual void	Update( void );
	virtual void	FireGameEvent( IGameEvent *event );
	virtual void	DoPostScreenSpaceEffects( const CViewSetup *pSetup );
	virtual void	OnColorCorrectionWeightsReset( void );
	virtual void	OnRemoveColorCorrectionEntity( C_ColorCorrection *pEntity );
	virtual float	GetColorCorrectionScale( void ) const;
	virtual void	OnResetHUD( void );
	virtual void	OnLevelLoadingStarted( void );

	void SetIsInTransition( bool bInTransition ) { m_bIsInTransition = bInTransition; }
	bool IsInTransition( void ) const { return m_bIsInTransition; }

	bool GetUsableItemGlowColor( float *r, float *g, float *b ) const;
	void GetPropGlowColor( float *r, float *g, float *b ) const;
	void GetTargetGasNozzleGlowColor( float *r, float *g, float *b ) const;

	void SetOverrideGlowPostprocessingDisable( bool bDisable ) { m_bGlowDisabled = bDisable; }

	void DrawDebugOverlays( void ) const;

	void StartBlurFade( bool bHold );

	void MarkDeathPanelOpen( void );
	virtual void OverrideView( CViewSetup *pSetup );
	float GetViewYawOffset( void ) const
	{
		return m_viewYawOffset;
	}

	enum HudPositionType
	{
		HUD_POSITION_NORMAL = 0,
		HUD_POSITION_DEATH = 1,
		HUD_POSITION_INTRO = 2,
	};

	void AddHudPosition( HudPositionType pos );
	void RemoveHudPosition( HudPositionType pos );

	void LoadPostProcessParamsFromFile( const char* pFileName = NULL );

	void ShowTransitionStatsIn( float flSeconds );
	float GetViewModelFOV( void );

	virtual int HudElementKeyInput( int down, ButtonCode_t keynum, const char *pszCurrentBinding );
	virtual int HandleSpectatorKeyInput( int down, ButtonCode_t keynum, const char *pszCurrentBinding );

	virtual void SetBlurFade( float scale );
	virtual float GetBlurFade( void ) { return m_BlurFadeScale; }
	virtual void ClearBlurFade( void );

private:

	void UpdateHudPosition( void );

	void ApplyEntityGlowEffects( const CViewSetup *pSetup, CMatRenderContextPtr &pRenderContext, float flBloomScale, int x, int y, int w, int h );
	bool RenderGlowModels( const CViewSetup *pSetup, CMatRenderContextPtr &pRenderContext );

	void UpdateColorCorrectionWeights( void );
	
	void UpdateCinematicFlashlightEffect();
	void CancelCinematicFlashlightEffect();

	void UpdatePostProcessingEffects();
	void PostProcessLerpTo( PostProcessEffect_t effectID, float fFadeDuration = 0.75f, const PostProcessEffectParams_t* pTargetParams = NULL );
	void PostProcessLerpTo( PostProcessEffect_t effectID, const C_PostProcessController* pPPController );
	void DoPostProcessParamLerp();
	void LerpPostProcessParam(	float fAmount, PostProcessEffectParams_t& result, const PostProcessEffectParams_t& from,
								const PostProcessEffectParams_t& to ) const;
	PostProcessEffect_t PostProcessEffectFromName( const char* pName ) const;
	void GetDefaultPostProcessingParams( C_TerrorPlayer* pPlayer, PostProcessEffectParams_t* pParams );

	void StartPounceShake();
	void StopPounceShake();

	void WriteSurvivalLeaderboardStats( uint64 uiRoundTime );

	float m_infectedColorCorrectionPercent;
	float m_thirdstrikeColorCorrectionPercent;
	float m_ghostColorCorrectionPercent;
	float m_zombieIntroColorCorrectionPercent;

	ClientCCHandle_t m_infectedColorCorrectionHandle;
	ClientCCHandle_t m_thirdstrikeColorCorrectionHandle;
	ClientCCHandle_t m_ghostColorCorrectionHandle;
	ClientCCHandle_t m_zombieIntroColorCorrectionHandle;

	float m_deathPanelOpenTime;
	float m_viewYawOffset;

	int m_hudPosition;
	int m_activeHudPosition;

	bool m_bFlashlightEffectActive;
	float m_fFlashlightEffectStartTonemapScale;
	bool m_bOverrideTonemapping;
	CTextureReference m_spotLightTexture;
	float m_fFlashlightEffectStartTime;
	CountdownTimer m_flashLightFadeTimer;

	bool m_bIsInTransition;
	bool m_bBlurFadeActive;
	bool m_bHoldBlurFade;
	CountdownTimer m_blurFadeTimer;
	float m_BlurFadeScale;

	static PostProcessEffectParams_t ms_postProcessParams[];
	static const char* ms_postProcessEffectNames[];
	PostProcessEffect_t m_activePostProcessEffect;
	const C_PostProcessController* m_pActivePostProcessController;
	CountdownTimer m_postProcessEffectCountdown;
	PostProcessEffectParams_t m_postProcessLerpStartParams;
	PostProcessEffectParams_t m_postProcessLerpEndParams;
	PostProcessEffectParams_t m_postProcessCurrentParams;
	CountdownTimer m_pillsUsedTimer;
	CountdownTimer m_healedTimer;
	float m_fSmoothHealth;
	bool m_bShakeActive;

	bool m_bGlowDisabled;

	CHudCrosshair *m_pCrosshair;

	C_ColorCorrection* m_pActiveFXVolumeColorCorrection;		// color correction node for the fx volume the player currently resides in

	float m_flShowTransitionStatsTime;

	CUtlVector< vgui::PHandle > m_vecSpawnModeMenus;
};

class FullscreenTerrorClientMode : public ClientModeCSNormal
{
public:
	DECLARE_CLASS( FullscreenTerrorClientMode, ClientModeCSNormal );

	FullscreenTerrorClientMode();

	virtual void InitViewport();

	virtual void InitWeaponSelectionHudElement( void );

	virtual int	HudElementKeyInput( int down, ButtonCode_t keynum, const char *pszCurrentBinding );

#if defined( _X360 )
	virtual int HandleSpectatorKeyInput( int down, ButtonCode_t keynum, const char *pszCurrentBinding );
#endif

private:

#if defined( _X360 )
	CTerrorClientScoreBoardDialog	*m_pScoreboard;
	CFullscreenSurvivalModeScoreboard *m_pFullscreenSurvivalScoreboard;
#endif
};

//--------------------------------------------------------------------------------------------------------
enum LoadingBackgroundType
{
	LOADING_BACKGROUND_NORMAL,
	LOADING_BACKGROUND_TRANSITION_STATS,
};


//--------------------------------------------------------------------------------------------------------
extern void SetLoadingBackground( LoadingBackgroundType background );
extern TerrorClientMode* GetTerrorClientMode( void );
extern TerrorClientMode* GetTerrorClientMode( int nSplitScreenSlot );


#endif // TERROR_CLIENTMODE_H

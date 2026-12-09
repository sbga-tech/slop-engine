//========= Copyright © 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=============================================================================//

#ifndef C_POSTPROCESSCONTROLLER_H
#define C_POSTPROCESSCONTROLLER_H
#ifdef _WIN32
#pragma once
#endif

//=============================================================================
//
// Class Postprocess Controller:
//
class C_PostProcessController : public C_BaseEntity
{
	DECLARE_CLASS( C_PostProcessController, C_BaseEntity );
public:
	DECLARE_CLIENTCLASS();

	C_PostProcessController();
	virtual ~C_PostProcessController();

	virtual void PostDataUpdate( DataUpdateType_t updateType );

	static C_PostProcessController* GetMasterController() { return ms_pMasterController; }

	float m_fLocalContrastStrength;
	float m_fLocalContrastEdgeStrength;
	float m_fVignetteStart;
	float m_fVignetteEnd;
	float m_fVignetteBlurStrength;
	float m_fFadeToBlackStrength;
	float m_fGrainStrength;
	float m_fTopVignetteStrength;	// the static vignette at the top of the screen
	float m_fFadeTime;

private:
	bool m_bMaster;

	static C_PostProcessController* ms_pMasterController;
};


#endif // C_POSTPROCESSCONTROLLER_H

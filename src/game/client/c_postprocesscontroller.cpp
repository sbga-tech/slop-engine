//====== Copyright © 1996-2008, Valve Corporation, All rights reserved. =======
//
// Purpose: stores map postprocess params
//
//=============================================================================
#include "cbase.h"
#include "c_postprocesscontroller.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#ifdef CPostProcessController
#undef CPostProcessController
#endif

IMPLEMENT_CLIENTCLASS_DT( C_PostProcessController, DT_PostProcessController, CPostProcessController )
	RecvPropFloat( RECVINFO(m_fLocalContrastStrength) ),
	RecvPropFloat( RECVINFO(m_fLocalContrastEdgeStrength) ),
	RecvPropFloat( RECVINFO(m_fVignetteStart) ),
	RecvPropFloat( RECVINFO(m_fVignetteEnd) ),
	RecvPropFloat( RECVINFO(m_fVignetteBlurStrength) ),
	RecvPropFloat( RECVINFO(m_fFadeToBlackStrength) ),
	RecvPropFloat( RECVINFO(m_fGrainStrength) ),
	RecvPropFloat( RECVINFO(m_fTopVignetteStrength) ),
	RecvPropFloat( RECVINFO(m_fFadeTime) ),
	RecvPropBool( RECVINFO(m_bMaster) )
END_RECV_TABLE()

C_PostProcessController* C_PostProcessController::ms_pMasterController = NULL;

//-----------------------------------------------------------------------------
C_PostProcessController::C_PostProcessController( void )
: 	m_fLocalContrastStrength( 0.0f ),
	m_fLocalContrastEdgeStrength( 0.0f ),
	m_fVignetteStart( 1.0f ),
	m_fVignetteEnd( 2.0f ),
	m_fVignetteBlurStrength( 0.0f ),
	m_fFadeToBlackStrength( 0.0f ),
	m_fGrainStrength( 1.0f ),
	m_fTopVignetteStrength( 1.0f ),
	m_fFadeTime( 2.0f ),
	m_bMaster( false )
{
	if ( ms_pMasterController == NULL )
	{
		ms_pMasterController = this;
	}
}

//-----------------------------------------------------------------------------
C_PostProcessController::~C_PostProcessController( void )
{
	if ( ms_pMasterController == this )
	{
		ms_pMasterController = NULL;
	}
}

void C_PostProcessController::PostDataUpdate( DataUpdateType_t updateType )
{
	BaseClass::PostDataUpdate( updateType );

	if ( m_bMaster )
	{
		ms_pMasterController = this;
	}
}

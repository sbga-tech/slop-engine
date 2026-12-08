//========= Copyright © 1996-2007, Valve Corporation, All rights reserved. ====
//
// An entity that allows level designer control over the fog parameters.
//
//=============================================================================

#include "cbase.h"
#include "postprocesscontroller.h"
#include "entityinput.h"
#include "entityoutput.h"
#include "eventqueue.h"
#include "player.h"
#include "world.h"
#include "ndebugoverlay.h"
#include "triggers.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

CPostProcessSystem s_PostProcessSystem( "PostProcessSystem" );

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
CPostProcessSystem *PostProcessSystem( void )
{
	return &s_PostProcessSystem;
}


LINK_ENTITY_TO_CLASS( postprocess_controller, CPostProcessController );

BEGIN_DATADESC( CPostProcessController )
	DEFINE_KEYFIELD( m_fLocalContrastStrength, FIELD_FLOAT,	"localcontraststrength" ),
	DEFINE_KEYFIELD( m_fLocalContrastEdgeStrength, FIELD_FLOAT,	"localcontrastedgestrength" ),
	DEFINE_KEYFIELD( m_fVignetteStart, FIELD_TIME,	"vignettestart" ),
	DEFINE_KEYFIELD( m_fVignetteEnd, FIELD_TIME,	"vignetteend" ),
	DEFINE_KEYFIELD( m_fVignetteBlurStrength, FIELD_FLOAT,	"vignetteblurstrength" ),
	DEFINE_KEYFIELD( m_fFadeToBlackStrength, FIELD_FLOAT,	"fadetoblackstrength" ),
	DEFINE_KEYFIELD( m_fGrainStrength, FIELD_FLOAT,	"grainstrength" ),
	DEFINE_KEYFIELD( m_fTopVignetteStrength, FIELD_FLOAT,	"topvignettestrength" ),
	DEFINE_KEYFIELD( m_fFadeTime, FIELD_FLOAT,	"fadetime" ),

	// Inputs
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetLocalContrastStrength", InputSetLocalContrastStrength ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetLocalContrastEdgeStrength", InputSetLocalContrastEdgeStrength ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetVignetteStart", InputSetVignetteStart ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetVignetteEnd", InputSetVignetteEnd ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetVignetteBlurStrength", InputSetVignetteBlurStrength ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetFadeToBlackStrength", InputSetFadeToBlackStrength ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetGrainStrength", InputSetGrainStrength ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetTopVignetteStrength", InputSetTopVignetteStrength ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetFadeTime", InputSetFadeTime ),
END_DATADESC()

IMPLEMENT_SERVERCLASS_ST( CPostProcessController, DT_PostProcessController )
	SendPropFloat( SENDINFO(m_fLocalContrastStrength), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO(m_fLocalContrastEdgeStrength), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO(m_fVignetteStart), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO(m_fVignetteEnd), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO(m_fVignetteBlurStrength), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO(m_fFadeToBlackStrength), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO(m_fGrainStrength), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO(m_fTopVignetteStrength), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO(m_fFadeTime), 0, SPROP_NOSCALE ),
	SendPropBool( SENDINFO(m_bMaster) ),
END_SEND_TABLE()


CPostProcessController::CPostProcessController()
:	m_fLocalContrastStrength( 0.0f ),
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
}

CPostProcessController::~CPostProcessController()
{
}

void CPostProcessController::Spawn( void )
{
	BaseClass::Spawn();

	m_bMaster = IsMaster();
}

//-----------------------------------------------------------------------------
// Activate!
//-----------------------------------------------------------------------------
void CPostProcessController::Activate( ) 
{
	BaseClass::Activate();
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
int CPostProcessController::UpdateTransmitState()
{
	return SetTransmitState( FL_EDICT_ALWAYS );
}

void CPostProcessController::InputSetLocalContrastStrength( inputdata_t &inputdata )
{
	m_fLocalContrastStrength = inputdata.value.Float();
}

void CPostProcessController::InputSetLocalContrastEdgeStrength( inputdata_t &inputdata )
{
	m_fLocalContrastEdgeStrength = inputdata.value.Float();
}

void CPostProcessController::InputSetVignetteStart( inputdata_t &inputdata )
{
	m_fVignetteStart = inputdata.value.Float();
}

void CPostProcessController::InputSetVignetteEnd( inputdata_t &inputdata )
{
	m_fVignetteEnd = inputdata.value.Float();
}

void CPostProcessController::InputSetVignetteBlurStrength( inputdata_t &inputdata )
{
	m_fVignetteBlurStrength = inputdata.value.Float();
}

void CPostProcessController::InputSetFadeToBlackStrength( inputdata_t &inputdata )
{
	m_fFadeToBlackStrength = inputdata.value.Float();
}

void CPostProcessController::InputSetGrainStrength( inputdata_t &inputdata )
{
	m_fGrainStrength = inputdata.value.Float();
}

void CPostProcessController::InputSetTopVignetteStrength( inputdata_t &inputdata )
{
	m_fTopVignetteStrength = inputdata.value.Float();
}

void CPostProcessController::InputSetFadeTime( inputdata_t &inputdata )
{
	m_fFadeTime = inputdata.value.Float();
}

//-----------------------------------------------------------------------------
// Purpose: Clear out the PostProcess controller.
//-----------------------------------------------------------------------------
void CPostProcessSystem::LevelInitPreEntity( void )
{
	m_hMasterController = NULL;
	ListenForGameEvent( "round_start" );
}

//-----------------------------------------------------------------------------
// Purpose: Find the master controller.  If no controller is 
//			set as Master, use the first controller found.
//-----------------------------------------------------------------------------
void CPostProcessSystem::InitMasterController( void )
{
	CPostProcessController *pPostProcessController = NULL;

	do
	{
		pPostProcessController = dynamic_cast<CPostProcessController*>( gEntList.FindEntityByClassname( pPostProcessController, "postprocess_controller" ) );
		if ( pPostProcessController )
		{
			if ( m_hMasterController.Get() == NULL )
			{
				m_hMasterController = pPostProcessController;
			}
			else
			{
				if ( pPostProcessController->IsMaster() )
				{
					m_hMasterController = pPostProcessController;
				}
			}
		}
	} while ( pPostProcessController );
}

//-----------------------------------------------------------------------------
// Purpose: On a multiplayer map restart, re-find the master controller.
//-----------------------------------------------------------------------------
void CPostProcessSystem::FireGameEvent( IGameEvent *pEvent )
{
	InitMasterController();
}

//-----------------------------------------------------------------------------
// Purpose: On level load find the master PostProcess controller.  If no controller is 
//			set as Master, use the first PostProcess controller found.
//-----------------------------------------------------------------------------
void CPostProcessSystem::LevelInitPostEntity( void )
{
	InitMasterController();

	// HACK: Singleplayer games don't get a call to CBasePlayer::Spawn on level transitions.
	// CBasePlayer::Activate is called before this is called so that's too soon to set up the PostProcess controller.
	// We don't have a hook similar to Activate that happens after LevelInitPostEntity
	// is called, or we could just do this in the player itself.
	if ( gpGlobals->maxClients == 1 )
	{
		CBasePlayer *pPlayer = UTIL_GetLocalPlayer();
		if ( pPlayer && ( pPlayer->m_hPostProcessCtrl.Get() == NULL ) )
		{
			pPlayer->InitPostProcessController();
		}
	}
}

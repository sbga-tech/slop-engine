//========= Copyright © Valve Corporation, All rights reserved. ====
//
//=============================================================================
#include "cbase.h"
#include "terrorplayer.h"
#include "pointscriptusetarget.h"

LINK_ENTITY_TO_CLASS( point_script_use_target, CPointScriptUseTarget );

BEGIN_DATADESC( CPointScriptUseTarget )
	DEFINE_KEYFIELD( m_sUseModelName, FIELD_STRING, "model" ),
	DEFINE_FIELD( m_flDuration, FIELD_FLOAT ),
	DEFINE_INPUTFUNC( FIELD_STRING, "SetUseModel", InputSetUseModel ),
	DEFINE_OUTPUT( m_OnUseStarted, "OnUseStarted" ),
	DEFINE_OUTPUT( m_OnUseFinished, "OnUseFinished" ),
	DEFINE_OUTPUT( m_OnUseCanceled, "OnUseCanceled" ),
	DEFINE_THINKFUNC( Think ),
END_DATADESC()

IMPLEMENT_SERVERCLASS_ST( CPointScriptUseTarget, DT_PointScriptUseTarget )
	SendPropStringT( SENDINFO( m_sUseString ) ),
	SendPropStringT( SENDINFO( m_sUseSubString ) ),
	SendPropFloat( SENDINFO( m_flPreviousProgressPercent ) ),
	SendPropBool( SENDINFO( m_bCanShowBuildPanel ) ),
END_SEND_TABLE()

BEGIN_ENT_SCRIPTDESC( CPointScriptUseTarget, CBaseEntity, "Script driven player use functionality." )
	DEFINE_SCRIPTFUNC_NAMED( ScriptSetUseString, "SetProgressBarText", "Set the display text on the progress bar." )
	DEFINE_SCRIPTFUNC_NAMED( ScriptSetUseSubString, "SetProgressBarSubText", "Set the display subtext on the progress bar." )
	DEFINE_SCRIPTFUNC_NAMED( ScriptSetUseTime, "SetProgressBarFinishTime", "Set the time required to use this button. If '0', no progress bar will be displayed." )
	DEFINE_SCRIPTFUNC_NAMED( ScriptSetPreviousProgress, "SetProgressBarCurrentProgress", "Set the ammount of time has been 'used' so far." )
	DEFINE_SCRIPTFUNC( StopUse, "Stop the current use action." )
	DEFINE_SCRIPTFUNC( GetUseModelName, "Get the name of the use model." )
	DEFINE_SCRIPTFUNC( CanShowBuildPanel, "Set whether the pop-up build panel should appear.")
END_SCRIPTDESC()

CPointScriptUseTarget::CPointScriptUseTarget()
{
	m_hPlayerUsingMe = NULL;
	m_sUseModelName = m_sUseString = m_sUseSubString = NULL_STRING;
	m_flDuration = 0.0f;
	m_flEffectiveDuration = 0.0f;
	m_hUseModelEntity = NULL;
	m_flPreviousProgress = 0.0f;
	m_flPreviousProgressPercent = 0.0f;
	m_hOnUseStart = m_hOnUseStop = m_hOnUseFinished = NULL;
	m_bCanShowBuildPanel = true;
}

void CPointScriptUseTarget::Spawn( void )
{
	DispatchUpdateTransmitState(); // This point entity networks.
	SetThink( &CPointScriptUseTarget::Think );
	SetNextThink( TICK_NEVER_THINK );

	BaseClass::Spawn();
}

void CPointScriptUseTarget::UpdateOnRemove( void )
{
	if ( m_hUseModelEntity )
	{
		Assert( m_hUseModelEntity->m_hScriptUseTarget.Get() == this );
		m_hUseModelEntity->m_hScriptUseTarget = NULL;
	}
	StopUse();
	BaseClass::UpdateOnRemove();
}

void CPointScriptUseTarget::InputSetUseModel( inputdata_t &inputdata )
{
	m_sUseModelName = inputdata.value.StringID();
	UpdateUseModelEntity();
}

void CPointScriptUseTarget::CanShowBuildPanel( bool bEnable )
{
	m_bCanShowBuildPanel = bEnable;
}

void CPointScriptUseTarget::UpdateUseModelEntity( void )
{
	m_hUseModelEntity = gEntList.FindEntityByName( NULL, m_sUseModelName );
	if ( gEntList.FindEntityByName( m_hUseModelEntity, m_sUseModelName) )
	{
		Warning( "Level design error: Two entities with the name '%s' found. point_script_use_target named '%s' may not be finding the correct use entity.", STRING(m_sUseModelName), GetDebugName() );
	}

	Assert( m_hUseModelEntity );
	if ( m_hUseModelEntity )
	{
		m_hUseModelEntity->m_hScriptUseTarget = this;
	}
	else
	{
		Warning( "Level design error: point_script_use_target '%s' has an invalid use model.\n", GetDebugName() );
	}

	// Give the script access to our use model entity
	m_ScriptScope.SetValue( "UseModelEntity", m_hUseModelEntity );
}

void CPointScriptUseTarget::Activate( void )
{
	Assert( ValidateScriptScope() );

	// Grab script callbacks
	m_hOnUseStart = m_ScriptScope.LookupFunction( "OnUseStart" );
	m_hOnUseStop = m_ScriptScope.LookupFunction( "OnUseStop" );
	m_hOnUseFinished = m_ScriptScope.LookupFunction( "OnUseFinished" );
	
	UpdateUseModelEntity();

	BaseClass::Activate();
}

int CPointScriptUseTarget::UpdateTransmitState()
{
	// TODO: we could stop networking if our use entity is out of PVS?
	// possible optimization saving for later.
	return SetTransmitState( FL_EDICT_ALWAYS );
}

void CPointScriptUseTarget::ScriptSetUseTime( float flDuration )
{
	m_flDuration = flDuration;
}

void CPointScriptUseTarget::ScriptSetPreviousProgress( float flPreviousProgess )
{
	m_flPreviousProgress = flPreviousProgess;
	if ( m_flDuration > 0.f )
	{
		m_flPreviousProgressPercent = m_flPreviousProgress / m_flDuration;
	}
}

void CPointScriptUseTarget::ScriptSetUseSubString( const char* szText )
{
	// TODO: This may have abuse potential... If script sets lots of strings
	// we bloat the string pool which may have perf implications. Revsist and examine.
	m_sUseSubString = AllocPooledString( szText );
}

void CPointScriptUseTarget::ScriptSetUseString( const char* szText )
{
	// TODO: This may have abuse potential... If script sets lots of strings
	// we bloat the string pool which may have perf implications. Revsist and examine.
	m_sUseString = AllocPooledString( szText );
}

const char *CPointScriptUseTarget::GetUseModelName( void )
{
	return STRING( m_sUseModelName );
}

void CPointScriptUseTarget::Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value )
{
	Assert( pActivator->IsPlayer() ); // Is use by anything else even valid?
	if ( !pActivator->IsPlayer() )
		return;

	CTerrorPlayer *pPlayer = ToTerrorPlayer( pActivator );
	Assert( pPlayer );
	if ( !pPlayer )
		return;

		
	if ( m_hPlayerUsingMe == NULL )
	{
		ScriptVariant_t ret;
		m_hPlayerUsingMe = pPlayer;
		m_ScriptScope.SetValue( "PlayerUsingMe", m_hPlayerUsingMe );

		if ( RunScriptCallback( m_hOnUseStart, &ret ) )
		{
			// Allow scripts to refuse a use start.
			Assert( ret.GetType() == FIELD_BOOLEAN );
			if ( !ret )
			{
				m_hPlayerUsingMe = NULL;
				return;
			}
		}

		m_OnUseStarted.FireOutput( pActivator, this );
		SetNextThink( gpGlobals->curtime );

		float flPreviousProgress = m_flPreviousProgress;
		m_flEffectiveDuration = m_flDuration;

		m_bAdrenalineUse = m_hPlayerUsingMe->IsAdrenalineActive();
		if ( m_bAdrenalineUse )
		{
			m_flEffectiveDuration *= 0.5f;
			flPreviousProgress *= 0.5f;
		}

		// Start action with 'duration' seconds till completion
		pPlayer->StartUseAction( USE_ACTION_SCRIPT_OBJECT, m_hUseModelEntity, m_flEffectiveDuration , m_flEffectiveDuration > 0.0f );
		// Doctor start time to reflect any previous progress on this button. - @todo: read this as part of setup
		pPlayer->SetProgressBarStartTime( pPlayer->GetProgressBarStartTime() - flPreviousProgress );
	}
}

void CPointScriptUseTarget::OnAdrenalineEnd( void )
{
	m_bAdrenalineUse = false;

	CTerrorPlayer *pPlayer = m_hPlayerUsingMe.Get(); 
	if ( !pPlayer )
		return;

	m_flPreviousProgress = ( gpGlobals->curtime - pPlayer->GetProgressBarStartTime() ) * 2;
	m_flEffectiveDuration = m_flDuration;

	pPlayer->ModifyUseActionProgress( m_flPreviousProgress, m_flEffectiveDuration );
}

void CPointScriptUseTarget::Think()
{
	CTerrorPlayer *pPlayer = m_hPlayerUsingMe.Get(); 
	if ( !pPlayer )
		return;

	if ( m_bAdrenalineUse && !pPlayer->IsAdrenalineActive() )
	{
		OnAdrenalineEnd();
	}

	float flTimeUsed = gpGlobals->curtime - pPlayer->GetProgressBarStartTime();

	if (  pPlayer->IsDead() || pPlayer->IsIncapacitated() 
		 || !(pPlayer->m_nButtons & IN_USE) 
		 || pPlayer->GetCurrentUseAction() != USE_ACTION_SCRIPT_OBJECT 
		 || pPlayer->GetEntityIAmPerformingActionOn() != m_hUseModelEntity )
	{
		StopUse();
		m_OnUseCanceled.FireOutput( pPlayer, this );
	}
	else if ( flTimeUsed >= m_flEffectiveDuration  )
	{
		StopUse();
		m_OnUseFinished.FireOutput( pPlayer, this );
		RunScriptCallback( m_hOnUseFinished );
	}
	else
	{
		SetNextThink( gpGlobals->curtime + 0.033f );
	}
}

float CPointScriptUseTarget::StopUse()
{
	CTerrorPlayer *pPlayer = m_hPlayerUsingMe.Get(); 
	if ( !pPlayer )
		return 0.0f;

	float flTotalTimeUsed = gpGlobals->curtime - pPlayer->GetProgressBarStartTime();
	if ( pPlayer->IsAdrenalineActive() )
	{
		flTotalTimeUsed *= 2.f;
	}
	RunScriptCallback( m_hOnUseStop, NULL, &flTotalTimeUsed );
	
	// If this fires, we may be interrupting somebody else's use action.
	Assert( pPlayer->GetEntityIAmPerformingActionOn() == NULL || pPlayer->GetEntityIAmPerformingActionOn() == m_hUseModelEntity );

	pPlayer->StopUseActions();
	pPlayer->SetUseEntity( NULL );

	m_hPlayerUsingMe = NULL;
	m_ScriptScope.SetValue( "PlayerUsingMe", NULL );
	SetNextThink( TICK_NEVER_THINK );
	return flTotalTimeUsed;
}

// HACK: Badness propagated from func_buildable_button. This is to avoid reentrancy from script callbacks
// and the template hackyness is to reduce boilerplate around callbacks.
// This is silly... Really jumping through hoops to prevent code duplication 
// This will of course not scale well when we start adding >1 arg callbacks. 
template <typename T>
bool CPointScriptUseTarget::RunScriptCallback( HSCRIPT script, ScriptVariant_t* ret /*= NULL*/, T* arg1 /*= NULL*/ )
{
	if ( script && !m_bBlockScriptCalls )
	{
		m_bBlockScriptCalls = true; 
		if ( arg1 )
		{
			m_ScriptScope.Call( script, ret, *arg1 );
		}
		else
		{
			m_ScriptScope.Call( script, ret );
		}
		m_bBlockScriptCalls = false;
		return true;
	}
	return false;
}

bool CPointScriptUseTarget::RunScriptCallback( HSCRIPT script, ScriptVariant_t *ret/*= NULL*/ )
{
	return RunScriptCallback<int>( script, ret, NULL );
}

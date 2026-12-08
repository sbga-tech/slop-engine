//------------------------------------------------------------------------------

#include "cbase.h"
#include "entityinput.h"
#include "entityoutput.h"
#include "eventqueue.h"
#include "mathlib/mathlib.h"
#include "terror/terrorgamerules.h"
#include "globalstate.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar nav_edit;

//------------------------------------------------------------------------------

class CInfoGameMode : public CBaseEntity
{
public:
	DECLARE_CLASS( CInfoGameMode, CBaseEntity );

	void Activate(void);
	int ObjectCaps(void) { return BaseClass::ObjectCaps() & ~FCAP_ACROSS_TRANSITION; }

	DECLARE_DATADESC();

private:
	void InputPostSpawnActivate( inputdata_t &inputdata );
	void InputPreRoundActivate( inputdata_t &inputdata );
	void InputFireScavengeMatchStart( inputdata_t &inputdata );

	COutputEvent m_OnCoop;
	COutputEvent m_OnVersus;
	COutputEvent m_OnSurvival;
	COutputEvent m_OnScavenge;

	COutputEvent m_OnCoopPreRound;
	COutputEvent m_OnVersusPreRound;
	COutputEvent m_OnSurvivalPreRound;
	COutputEvent m_OnScavengePreRound;

	COutputEvent m_OnScavengeMatchStart;

	COutputEvent m_OnNavAnalyze;
};

//------------------------------------------------------------------------------

LINK_ENTITY_TO_CLASS(info_gamemode, CInfoGameMode);

//------------------------------------------------------------------------------

BEGIN_DATADESC( CInfoGameMode )

	DEFINE_INPUTFUNC( FIELD_VOID, "PostSpawnActivate", InputPostSpawnActivate ),
	DEFINE_INPUTFUNC( FIELD_VOID, "PreRoundActivate", InputPreRoundActivate ),
	DEFINE_INPUTFUNC( FIELD_VOID, "FireScavengeMatchStart", InputFireScavengeMatchStart ),

	// Outputs
	DEFINE_OUTPUT(m_OnCoop, "OnCoop" ),
	DEFINE_OUTPUT(m_OnVersus, "OnVersus" ),
	DEFINE_OUTPUT(m_OnSurvival, "OnSurvival" ),
	DEFINE_OUTPUT(m_OnScavenge, "OnScavenge" ),

	DEFINE_OUTPUT(m_OnCoopPreRound, "OnCoopPostIO" ),
	DEFINE_OUTPUT(m_OnVersusPreRound, "OnVersusPostIO" ),
	DEFINE_OUTPUT(m_OnSurvivalPreRound, "OnSurvivalPostIO" ),
	DEFINE_OUTPUT(m_OnScavengePreRound, "OnScavengePostIO" ),

	DEFINE_OUTPUT(m_OnScavengeMatchStart, "OnScavengeMatchStart" ),

	DEFINE_OUTPUT(m_OnNavAnalyze, "OnNavAnalyze" ),

END_DATADESC()

//------------------------------------------------------------------------------
void CInfoGameMode::Activate( void )
{
	BaseClass::Activate();

	if ( CommandLine()->FindParm( "-navforceanalyze" ) || CommandLine()->FindParm( "-navanalyze" ) )
	{
		m_OnNavAnalyze.FireOutput( NULL, this );
	}
}

//------------------------------------------------------------------------------
// Purpose : Fire my outputs after all entities have been spawned and activated
//------------------------------------------------------------------------------
void CInfoGameMode::InputPostSpawnActivate( inputdata_t &inputdata )
{
	COutputEvent *pOnGameMode = NULL;

	if ( CTerrorGameRules::IsSurvivalMode() )
	{
		pOnGameMode = &m_OnSurvival;
	}
	else if ( CTerrorGameRules::IsVersusMode() )
	{
		pOnGameMode = &m_OnVersus;
	}
	else if ( CTerrorGameRules::IsGenericCooperativeMode() )
	{
		pOnGameMode = &m_OnCoop;
	}
	else if ( CTerrorGameRules::IsScavengeMode() )
	{
		pOnGameMode = &m_OnScavenge;
	}

	if ( pOnGameMode )
	{
		pOnGameMode->FireOutput( NULL, this );
	}

	// service the event queue so all mode-specific entity IO finishes before 
	// the game continues. Typically, this means deleting unwanted entities.
	g_EventQueue.ServiceEvents();
	gEntList.CleanupDeleteList();
}


//------------------------------------------------------------------------------
// Purpose : Fire my outputs after all entities have been spawned and activated
//------------------------------------------------------------------------------
void CInfoGameMode::InputPreRoundActivate( inputdata_t &inputdata )
{
	// This output lets level designers start spawning new entities
	// now that everything else has been cleaned up.
	COutputEvent *pOnGameModePreRound = NULL;

	if ( CTerrorGameRules::IsSurvivalMode() )
	{
		pOnGameModePreRound = &m_OnSurvivalPreRound;
	}
	else if ( CTerrorGameRules::IsVersusMode() )
	{
		pOnGameModePreRound = &m_OnVersusPreRound;
	}
	else if ( CTerrorGameRules::IsGenericCooperativeMode() )
	{
		pOnGameModePreRound = &m_OnCoopPreRound;
	}
	else if ( CTerrorGameRules::IsScavengeMode() )
	{
		pOnGameModePreRound = &m_OnScavengePreRound;
	}

	if ( pOnGameModePreRound )
	{
		pOnGameModePreRound->FireOutput( NULL, this );
	}
}

//-----------------------------------------------------------------------------
void CInfoGameMode::InputFireScavengeMatchStart( inputdata_t &data  )
{
	m_OnScavengeMatchStart.FireOutput( this, this );
}


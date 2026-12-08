//------------------------------------------------------------------------------

#include "cbase.h"
#include "entityinput.h"
#include "entityoutput.h"
#include "eventqueue.h"
#include "mathlib/mathlib.h"
#include "terror/terrorgamerules.h"
#include "globalstate.h"
#include "game_timescale_shared.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//------------------------------------------------------------------------------

class CFuncTimescale : public CBaseEntity
{
public:
	CFuncTimescale();

	DECLARE_CLASS( CFuncTimescale, CBaseEntity );
	DECLARE_DATADESC();

	void InputStart( inputdata_t &inputdata );
	void InputStop( inputdata_t &inputdata );
	void InputReset( inputdata_t &inputdata );

private:
	float m_flDesiredTimescale;
	float m_flAcceleration;
	float m_flMinBlendRate;
	float m_flBlendDeltaMultiplier;

	bool m_isStarted;
};

//------------------------------------------------------------------------------

LINK_ENTITY_TO_CLASS(func_timescale, CFuncTimescale);

//------------------------------------------------------------------------------

BEGIN_DATADESC( CFuncTimescale )

	DEFINE_INPUTFUNC( FIELD_VOID, "Start", InputStart ),
	DEFINE_INPUTFUNC( FIELD_VOID, "Stop", InputStop ),
	DEFINE_INPUTFUNC( FIELD_VOID, "Reset", InputReset ),

	DEFINE_KEYFIELD( m_flDesiredTimescale, FIELD_FLOAT, "desiredTimescale" ),
	DEFINE_KEYFIELD( m_flAcceleration,FIELD_FLOAT, "acceleration"),
	DEFINE_KEYFIELD( m_flMinBlendRate,FIELD_FLOAT, "minBlendRate"),
	DEFINE_KEYFIELD( m_flBlendDeltaMultiplier, FIELD_FLOAT, "blendDeltaMultiplier" ),

END_DATADESC()

//-----------------------------------------------------------------------------
CFuncTimescale::CFuncTimescale()
: m_flDesiredTimescale( 1.0f )
, m_flAcceleration( GAME_TIMESCALE_DEFAULT_ACCELERATION )
, m_flMinBlendRate( GAME_TIMESCALE_DEFAULT_MIN_BLEND_RATE )
, m_flBlendDeltaMultiplier( GAME_TIMESCALE_DEFAULT_BLEND_DELTA_MULTIPLIER )
, m_isStarted( false )
{
}

//-----------------------------------------------------------------------------
void CFuncTimescale::InputStart( inputdata_t &inputdata )
{
	if ( !m_isStarted )
	{
		GameTimescale()->SetDesiredTimescale( m_flDesiredTimescale, m_flAcceleration, m_flMinBlendRate, m_flBlendDeltaMultiplier );
		m_isStarted = true;
	}
}

//-----------------------------------------------------------------------------
void CFuncTimescale::InputStop( inputdata_t &inputdata )
{
	if ( m_isStarted )
	{
		GameTimescale()->SetDesiredTimescale( 1.0f, m_flAcceleration, m_flMinBlendRate, m_flBlendDeltaMultiplier );
		m_isStarted = false;
	}
}

//-----------------------------------------------------------------------------
void CFuncTimescale::InputReset( inputdata_t &inputdata )
{
	if ( m_isStarted )
	{
		GameTimescale()->SetCurrentTimescale( 1.0f );
		m_isStarted = false;
	}
}


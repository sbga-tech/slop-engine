//-----------------------------------------------------------------------------
// An entity that attracts infected like the pipe bomb to give them something
// to do during outros. Put this in hierarchy with your escape vehicle or with
// a func_tracktrain to make all the infected in your map chase it!
//-----------------------------------------------------------------------------
#include "cbase.h"

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"


class CInfoGoalInfectedChase : public CPointEntity
{
public:
	DECLARE_CLASS( CInfoGoalInfectedChase, CPointEntity );

	void Spawn();
	void Precache();

	void InputEnable( inputdata_t &inputdata );
	void InputDisable( inputdata_t &inputdata );
	void AttractInfectedThink();

	DECLARE_DATADESC();
};

LINK_ENTITY_TO_CLASS( info_goal_infected_chase, CInfoGoalInfectedChase );

BEGIN_DATADESC( CInfoGoalInfectedChase )
	DEFINE_INPUTFUNC( FIELD_VOID, "Enable", InputEnable ),
	DEFINE_INPUTFUNC( FIELD_VOID, "Disable", InputDisable ),
END_DATADESC()


void CInfoGoalInfectedChase::Spawn()
{
	Precache();
	BaseClass::Spawn();
}

void CInfoGoalInfectedChase::Precache()
{
	PrecacheScriptSound( "InfectedChaseGoal.Attract" );
}


void CInfoGoalInfectedChase::InputEnable( inputdata_t &inputdata )
{
	SetThink( &CInfoGoalInfectedChase::AttractInfectedThink );
	SetNextThink( gpGlobals->curtime );
}


void CInfoGoalInfectedChase::InputDisable( inputdata_t &inputdata )
{
	SetThink( NULL );
}


void CInfoGoalInfectedChase::AttractInfectedThink()
{
	EmitSound( "InfectedChaseGoal.Attract" );
	SetNextThink( gpGlobals->curtime + 0.5 );
}

#include "cbase.h"

#include "../boomer.h"
#include "boomerselfdestruct.h"
#include "abilities/baseability.h"
#include "particle_parse.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//----------------------------------------------------------------------------------------
BoomerSelfDestruct::BoomerSelfDestruct()
{
}


//----------------------------------------------------------------------------------------
ActionResult< Boomer > BoomerSelfDestruct::OnStart( Boomer *me, Action< Boomer > *priorAction )
{
	switch ( GetDifficulty() )
	{
	case DIFFICULTY_EASY:
		// extremely long delay on EASY difficulty
		m_delayTimer.Start( 4.0f );
		break;

	case DIFFICULTY_NORMAL:
		// long delay on NORMAL difficulty
		m_delayTimer.Start( 2.0f );
		break;

	case DIFFICULTY_HARD:
	case DIFFICULTY_IMPOSSIBLE:
		m_delayTimer.Start( 1.0f );
		break;
	}

	me->Vocalize( "BoomerZombie.Warn" );

	DispatchParticleEffect( "boomer_vomit", PATTACH_POINT_FOLLOW, me, me->LookupAttachment( "leak_rectum" ), false );

	// stop moving
	me->GetLocomotionInterface()->Stop();
	me->PressFireButton( 1.0f );
	me->PressCrouchButton( 10.0f );

	return Continue();
}

//----------------------------------------------------------------------------------------
ActionResult< Boomer > BoomerSelfDestruct::Update( Boomer *me, float interval )
{
	// wait until it's time to explode. The ability will handle it for us.
	return Continue();
}


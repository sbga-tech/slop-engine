// TutorClient.cpp
// Manage the display of tutorial lessons to the player
// Author: Michael Booth, Copyright 2007 Turtle Rock Studios, Inc.

#include "cbase.h"

#include "tutorclient.h"
#include "clientterrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


// keep this in sync with TutorLessonType order
static const char *narration[ NUM_LESSON_TYPES+1 ] =
{
	"",
	"Tutor.SEE_BOOMER",
	"Tutor.SEE_SMOKER",
	"Tutor.SEE_HUNTER",
	"Tutor.SEE_WITCH",
	"Tutor.SEE_TANK",
	"Tutor.SEE_WANDERERING_INFECTED",
	"Tutor.SEE_ALERT_INFECTED",
	"Tutor.SEE_ENRAGED_INFECTED",
	"Tutor.SEE_MOB",
	"Tutor.SEE_AMBUSH_OPPORTUNITY",
	"Tutor.SEE_UNLOCKED_DOOR",
	"Tutor.EXPLAIN_LOCKED_DOOR",
	"Tutor.EXPLAIN_EQUIPMENT_NEEDS",
	"Tutor.SEE_COLLECTIBLE_ITEM",
	"Tutor.SEE_EQUIPMENT_TABLE",
	"Tutor.SEE_PAIN_PILLS",
	"Tutor.SEE_FIRST_AID_KIT",
	"Tutor.EXPLAIN_FLASHLIGHT",
	"Tutor.EXPLAIN_RELOADING",
	"Tutor.EXPLAIN_SHOVE_ATTACK",
	"Tutor.EXPLAIN_QUICKSWITCH",
	"Tutor.EXPLAIN_ZOOM",
	"Tutor.EXPLAIN_MOLOTOV",
	"Tutor.EXPLAIN_PIPE_BOMB",
	"Tutor.EXPLAIN_PAIN_PILLS",
	"Tutor.EXPLAIN_PAIN_PILLS_WEAR_OFF",
	"Tutor.EXPLAIN_FIRST_AID_KIT",
	"Tutor.EXPLAIN_INCAPACITATION",
	"Tutor.EXPLAIN_LEDGE_HANG",
	"Tutor.EXPLAIN_WAITING_FOR_RESCUE",
	"Tutor.EXPLAIN_HURT",
	"Tutor.EXPLAIN_HURT_USE_FIRST_AID_KIT",
	"Tutor.EXPLAIN_HURT_USE_PAIN_PILLS",
	"Tutor.EXPLAIN_GIFT_FROM_FRIEND",
	"Tutor.EXPLAIN_FRIEND_NEEDS_YOUR_HEALING_ITEM",
	"Tutor.SEE_FRIEND_IN_RESCUE_CLOSET",
	"Tutor.SEE_INCAPACITATED_FRIEND",
	"Tutor.SEE_LEDGE_HANGING_FRIEND",
	"Tutor.SEE_POUNCED_FRIEND",
	"Tutor.SEE_CHOKING_FRIEND",
	"Tutor.SEE_CHECKPOINT_DOOR",
	"Tutor.SEE_SMOKER_CLOUD",
	"Tutor.EXPLAIN_VOCALIZATION_ROSETTA",
	"Tutor.EXPLAIN_VOMITED_ON",
	"Tutor.EXPLAIN_EXPLODED_ON",
	"Tutor.EXPLAIN_GRABBED_BY_TONGUE",
	"Tutor.EXPLAIN_CHOKED_BY_TONGUE",
	"Tutor.EXPLAIN_LUNGED_INTO",
	"Tutor.EXPLAIN_POUNCED_ON",
	"Tutor.EXPLAIN_THIRD_STRIKE",
	"Tutor.EXPLAIN_LIMPING",
	"Tutor.EXPLAIN_LIMPING_CRITICAL",
	"Tutor.SEE_WITCH_ANGRY",
	"Tutor.EXPLAIN_WITCH_ATTACK",
	"Tutor.EXPLAIN_SLUGGED_BY_TANK",
	"Tutor.SEE_TANK_START_TO_THROW_ROCK",
	"Tutor.EXPLAIN_HIT_BY_TANK_ROCK",
	"Tutor.EXPLAIN_FINALE",
	"Tutor.SEE_FINALE_RADIO",
	"Tutor.SEE_MOUNTED_MACHINE_GUN",
	"Tutor.EXPLAIN_RESCUE_VEHICLE_APPROACHING",
	"Tutor.EXPLAIN_RESCUE_VEHICLE_WAITING",
	"Tutor.EXPLAIN_ATTACKED_FROM_BEHIND",
	"Tutor.EXPLAIN_DEATH",
	"Tutor.EXPLAIN_WIN",
	"Tutor.EXPLAIN_LOSE",
	"Tutor.EXPLAIN_REPORT_SCREEN",
	"Tutor.EXPLAIN_AWARD_EARNED",
	"Tutor.EXPLAIN_DEMERIT_EARNED",
	"Tutor.EXPLAIN_ACHIEVEMENT_EARNED",
	"Tutor.SEE_BREAKABLE_ITEM",
	"Tutor.SEE_BETTER_WEAPON",
	"Tutor.EXPLAIN_ACCURACY_BAD_WHILE_RUNNING",
	"Tutor.EXPLAIN_HIDING",
	"Tutor.EXPLAIN_VOTING",
	NULL
};


//------------------------------------------------------------------------------
TutorClient &TheTutorDisplay( void )
{
	static TutorClient tutor;
	return tutor;
}

//------------------------------------------------------------------------------
void TutorPrecache( void *pUser )
{
	const char **c;
	for( c = narration+1; *c; ++c )
	{
		CBaseEntity::PrecacheScriptSound( *c );	
	}
}

/* MERGETODO:
PRECACHE_REGISTER_FN( TutorPrecache );
*/




//------------------------------------------------------------------------------
TutorClient::TutorClient( void )
{
	Reset();
}


//------------------------------------------------------------------------------
TutorClient::~TutorClient()
{
}


//------------------------------------------------------------------------------
/**
 * Reset to initial state
 */
void TutorClient::Reset( void )
{
	m_currentLesson = NO_LESSON;
}


//------------------------------------------------------------------------------
/**
 * Per frame maintenance
 */
void TutorClient::Update( void )
{
	C_TerrorPlayer *player = C_TerrorPlayer::GetLocalTerrorPlayer();
	if ( !player )
		return;

	if ( m_currentLesson != NO_LESSON )
	{
		if ( m_unpauseTime < 0.0f )
		{
			// waiting to start the lesson narration
			if ( m_startNarrationTime < gpGlobals->realtime )
			{
				// start the narration
				float duration;
				player->EmitSound( narration[ m_currentLesson ], 0.0f, &duration );	

				const float outroTime = 1.0f;
				m_unpauseTime = m_startNarrationTime + duration + outroTime;
			}
		}
		else if ( m_unpauseTime < gpGlobals->realtime )
		{	
			// when lesson is over, un-pause the game
			if ( m_subject != NULL )
			{
				m_subject->RemoveEffects( EF_BRIGHTLIGHT );
			}			

			// un-pause
			engine->ClientCmd( "unpause\n" );
			m_currentLesson = NO_LESSON;		
			player->SetFOV( player, player->GetDefaultFOV(), 0.2f );
			
			player->EmitSound( "Tutor.EndLesson" );
		}
		else
		{
			// waiting for narration to complete
			player->SetFOV( player, m_goalFOV, 0.1f );
		}
	}
}


//------------------------------------------------------------------------------
void TutorClient::StartLesson( TutorLessonType lesson, CBaseEntity *subject )
{
	if ( m_currentLesson != NO_LESSON )
	{
		// already playing a lesson somehow
		DevMsg( "Tutor lesson collision\n" );
		return;
	}

	C_TerrorPlayer *player = C_TerrorPlayer::GetLocalTerrorPlayer();
	if ( !player )
		return;

	// emit alert sound
	player->EmitSound( "Tutor.StartLesson" );
	
	if ( subject )
	{
		// illuminate our subject
		subject->AddEffects( EF_BRIGHTLIGHT );

		// zoom in
		m_origFOV = player->GetFOV();

		float range = ( subject->GetAbsOrigin() - player->GetAbsOrigin() ).Length();
		
		const float halfSize = 200.0f;
		m_goalFOV = 180.0f * atanf( halfSize / range ) / 3.141592f;
		
		if ( m_goalFOV > m_origFOV )
		{
			m_goalFOV = m_origFOV;
		}
	}

	m_currentLesson = lesson;
	m_subject = subject;

	// pause the game
	engine->ClientCmd( "unpause; pause\n" );

	const float introTime = 1.5f;
	m_startNarrationTime = gpGlobals->realtime + introTime;
	m_unpauseTime = -1.0f;
}


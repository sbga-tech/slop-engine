// Smoker.h
// The Smoker NextBot
// Author: Michael Booth, June 2008

#ifndef _SMOKER_H_
#define _SMOKER_H_

#include "smokerintention.h"
#include "smokerlocomotion.h"
#include "zombiebot/zombiebotvision.h"

#include "../bosszombieplayerbot.h"
#include "nextbotplayerbody.h"



//----------------------------------------------------------------------------------------------------------------
/**
 * The Smoker
 */
class Smoker : public BossZombiePlayerBot 
{
public:
	DECLARE_CLASS( Smoker, BossZombiePlayerBot );
	DECLARE_DATADESC();
	DECLARE_NETWORKCLASS();

	Smoker( void );
	virtual ~Smoker();

	virtual void Spawn( void );
	virtual void Precache();
	virtual bool CanBeA( ZombieClassType type ) const;

	// REQUIRED: allocate a Smoker class and bind it to the edict
	static CBasePlayer *AllocatePlayerEntity( edict_t *edict, const char *playerName );

public:
	// begin INextBot ------------------------------------------------------------------------------------------------------------------
	virtual Smoker *					GetEntity( void ) const					{ return const_cast< Smoker * >( this ); }

	virtual SmokerLocomotion *		GetLocomotionInterface( void ) const	{ return m_locomotor; }
	virtual PlayerBody *			GetBodyInterface( void ) const			{ return m_body; }
	virtual SmokerIntention *		GetIntentionInterface( void ) const 	{ return m_intention; }
	virtual ZombieBotVision *		GetVisionInterface( void ) const		{ return m_vision; }

	virtual bool IsAbleToBreak( const CBaseEntity *object ) const;

protected:
	PlayerBody *m_body;
	SmokerIntention *m_intention;
	SmokerLocomotion *m_locomotor;
	ZombieBotVision *m_vision;
};


//--------------------------------------------------------------------------------------------------------
inline bool Smoker::CanBeA( ZombieClassType type ) const
{
	return type == ZOMBIE_SMOKER;
}



//--------------------------------------------------------------------------------------------------------------
/**
 * Pathfinding cost functor for the Smoker.  He likes to be high above his victims.
 */
class SmokerPathCost : public IPathCost
{
public:
	SmokerPathCost( Smoker *me, CTerrorPlayer *victim )
	{
		m_me = me;
		m_mover = me->GetLocomotionInterface();
		m_victim = victim;
	}

	float operator() ( CNavArea *area, CNavArea *fromArea, const CNavLadder *ladder, const CFuncElevator *elevator, float length ) const
	{
		// check if we can use this area
		if ( m_mover->IsAreaTraversable( area ) )
		{
			if ( fromArea == NULL )
			{
				// first area in path, no cost
				return 0.0f;
			}
			else
			{
				// compute distance traveled along path so far
				float range;

				// add cost for any areas that are level with or below our victim
				float belowVictimCost = 1.0f;
				if ( m_victim != NULL )
				{
					Vector onArea;
					area->GetClosestPointOnArea( m_victim->GetAbsOrigin(), &onArea );

					const float minDesiredZ = m_victim->GetAbsOrigin().z + 100.0f;

					if ( onArea.z > minDesiredZ )
					{
						// this area is above our victim, no penalty
						belowVictimCost = 1.0f;
					}
					else
					{
						belowVictimCost = 2.0f;
					}
				}

				// avoid areas the Survivors can see
				if ( ( (TerrorNavArea *)area )->IsPotentiallyVisibleToSurvivorTeam() )
				{
					belowVictimCost *= 2.0f;
				}

				if ( ladder )
				{
					float ladderCostFactor = 1.0f;

					// much slower to go down a ladder than to just jump
					if ( area->GetCenter().z < fromArea->GetCenter().z )
					{
						ladderCostFactor = 3.0f;
					}

					range = ladderCostFactor * ladder->m_length;
				}
				else
				{
					float deltaZ = fromArea->GetZDeltaAtEdgeToArea( *area );

					if ( deltaZ > m_mover->GetMaxJumpHeight() )
					{
						// too high to jump
						return -1.0f;
					}

					// 'range' is cost of moving between these areas
					range = ( length > 0.0f ) ? length : (area->GetCenter() - fromArea->GetCenter()).Length();

					// smokers like to climb and stay high up, penalize downward hops
					if ( deltaZ < 0.0f )
					{
						// try not to go down at all - must be lower cost than down ladder
						deltaZ *= 2.0f;
					}
					else if ( deltaZ > 0.0f )
					{
						// don't penalize climbing
						deltaZ = 0.0f;
					}

					// include between-area link cost
					range += fabs( deltaZ );

					// PZ's avoid areas visible to the Survivors where we can
					TerrorNavArea *goalArea = (TerrorNavArea *)area;
					if ( goalArea->IsCompletelyVisibleToSurvivorTeam() )
					{
						range *= 10.0f;
					}
					else if ( goalArea->IsPotentiallyVisibleToSurvivorTeam() )
					{
						range *= 5.0f;
					}
				}

				return belowVictimCost * range + fromArea->GetCostSoFar();
			}
		}
		else
		{
			return -1.0f;
		}
	}

private:
	Smoker *m_me;
	ILocomotion *m_mover;
	CTerrorPlayer *m_victim;
};


#endif // _SMOKER_H_

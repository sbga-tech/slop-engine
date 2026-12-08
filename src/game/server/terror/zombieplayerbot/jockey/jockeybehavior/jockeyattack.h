// JockeyAttack.h
// The Jockey is attacking

#ifndef _JOCKEY_ATTACK_H_
#define _JOCKEY_ATTACK_H_

#include "../jockey.h"
#include "zombiebot/infected/infected.h"


//----------------------------------------------------------------------------------------------
/**
 * Attack!
 */
class JockeyAttack : public Action< Jockey >
{
public:
	JockeyAttack( void );
	virtual ~JockeyAttack() { }

	virtual ActionResult< Jockey > OnStart( Jockey *me, Action< Jockey > *priorAction );
	virtual ActionResult< Jockey > Update( Jockey *me, float interval );

	virtual EventDesiredResult< Jockey > OnInjured( Jockey *me, const CTakeDamageInfo &info );
	virtual EventDesiredResult< Jockey > OnContact( Jockey *me, CBaseEntity *other, CGameTrace *result = NULL );
	virtual EventDesiredResult< Jockey > OnShoved( Jockey *me, CBaseEntity *pusher );
	virtual EventDesiredResult< Jockey > OnCommandAttack( Jockey *me, CBaseEntity *victim );		// ordered to attack something
	virtual EventDesiredResult< Jockey > OnCommandApproach( Jockey *me, const Vector &pos, float range = 0.0f );
	virtual EventDesiredResult< Jockey > OnCommandAssault( Jockey *me );

	virtual const char *GetName( void ) const	{ return "JockeyAttack"; }
	
private:

	bool IsTargetVisible( Jockey *me );
	void ClearTargetVisibleCache()			{ m_iTargetVisibilityFrame = 0; }

	int m_iTargetVisibilityFrame;
	bool m_bCachedTargetVisibility;

	CHandle< CTerrorPlayer > m_victim;
	ChasePath m_chasePath;
	PathFollower m_followPath;

	CNavArea *m_pTargetArea;
		
	CountdownTimer m_rescanRunTimer;
};

//----------------------------------------------------------------------------------------
/**
* For use with SearchSurroundingAreas().  Finds area that fewest Survivors can see
* that is farthest away from them, that we have LOS to.
*/
class JockeyScan
{
public:
	JockeyScan( BossZombiePlayerBot *me, CNavArea *currentTargetArea );
	bool operator() ( CNavArea *baseArea );

	BossZombiePlayerBot *m_me;
	TerrorNavArea *m_targetArea;
	CNavArea *m_currentTargetArea;
	float m_fScore;
};

class JockeyRidePathCost : public IPathCost
{
public:
	JockeyRidePathCost( BossZombiePlayerBot *me, bool bRiding )
	{
		m_me = me;
		m_mover = me->GetLocomotionInterface();
		m_bRiding = bRiding;
	}

	float operator() ( CNavArea *area, CNavArea *fromArea, const CNavLadder *ladder, const CFuncElevator *elevator, float length ) const
	{
		TerrorNavArea *pGoalArea = (TerrorNavArea *)area;

		// While riding don't try to go up ladders or through doors or jump areas
		if ( m_bRiding )
		{
			if ( ladder || pGoalArea->GetDoor() || area->HasAttributes( NAV_MESH_JUMP ) )
			{
				return -1;
			}
		}

		// Don't path through crouch areas
		if ( area->HasAttributes( NAV_MESH_CROUCH ) )
			return -1;

		// check if we can use this area
		if ( !m_mover->IsAreaTraversable( area ) )
		{
			return -1.0f;
		}

		if ( fromArea == NULL )
		{
			// first area in path, no cost
			return 0.0f;
		}
		else
		{
			float fCostMultiplier = 1.0f;

			float deltaZ = fromArea->GetZDeltaAtEdgeToArea( *area );
			if ( m_bRiding && ( deltaZ > m_mover->GetStepHeight() ) )
			{
				return -1.0f;
			}

			if ( deltaZ > m_mover->GetMaxJumpHeight() && ( ladder == NULL ) )
			{
				// too high to jump
				return -1.0f;
			}

			// do not take players through playerclips
			if ( m_bRiding && area->HasAttributes( TerrorNavArea::NAV_PLAYERCLIP) )
			{
				return -1.0f;
			}

			// avoid nav areas marked to avoid
			if ( area->HasAttributes( NAV_MESH_AVOID ) )
			{
				fCostMultiplier *= 10.0f;
			}

			if ( pGoalArea->IsCompletelyVisibleToSurvivorTeam() )
			{
				fCostMultiplier *= 10.0f;
			}
			else if ( pGoalArea->IsPotentiallyVisibleToSurvivorTeam() )
			{
				fCostMultiplier *= 5.0f;
			}

			if ( area->HasAvoidanceObstacle() )
			{
				fCostMultiplier *= 20.0f;
			}

			if ( area->HasAttributes( TerrorNavArea::NAV_BREAKABLEWALL ) )
			{
				fCostMultiplier *= 10.0f;
			}

			// 'range' is cost of moving between these areas
			float fRange = ( length > 0.0f ) ? length : (area->GetCenter() - fromArea->GetCenter()).Length();

			// include between-area link cost
			fRange += fabs( deltaZ );

			return fRange * fCostMultiplier + fromArea->GetCostSoFar();
		}
	}

private:
	BossZombiePlayerBot *m_me;
	ILocomotion *m_mover;
	bool m_bRiding;
};

#endif // _JOCKEY_ATTACK_H_

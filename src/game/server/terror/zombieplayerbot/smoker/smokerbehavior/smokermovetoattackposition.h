// SmokerMoveToAttackPosition.h
// Author: Michael Booth, June 2008

#ifndef _SMOKER_MOVE_TO_ATTACK_POSITION_H_
#define _SMOKER_MOVE_TO_ATTACK_POSITION_H_

class Smoker;

//----------------------------------------------------------------------------------------------
/**
 * Aim at our victim and vomit on them.
 */
class SmokerMoveToAttackPosition : public Action< Smoker >
{
public:
	SmokerMoveToAttackPosition( CTerrorPlayer *victim );
	virtual ~SmokerMoveToAttackPosition() { }

	virtual ActionResult< Smoker > OnStart( Smoker *me, Action< Smoker > *priorAction );
	virtual ActionResult< Smoker > Update( Smoker *me, float interval );

	virtual EventDesiredResult< Smoker > OnStuck( Smoker *me );

	virtual const char *GetName( void ) const	{ return "SmokerMoveToAttackPosition"; }

private:
	CHandle< CTerrorPlayer > m_victim;
	PathFollower m_path;
	CountdownTimer m_repathTimer;
	CountdownTimer m_forceRepathTimer;
	void ComputePath( Smoker *me );
};

#endif // _SMOKER_MOVE_TO_ATTACK_POSITION_H_

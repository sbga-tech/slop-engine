// SurvivorHealFriend.h
// Use a First Aid Kit on a friend
// Author: Michael Booth, July 1, 2008

#ifndef _SURVIVOR_HEAL_FRIEND_H_
#define _SURVIVOR_HEAL_FRIEND_H_


//----------------------------------------------------------------------------------------------
class SurvivorHealFriend : public SurvivorAction
{
public:
	SurvivorHealFriend( CTerrorPlayer *teammate );
	virtual ~SurvivorHealFriend() { }

	virtual SurvivorActionResult OnStart( SurvivorBot *me, SurvivorAction *priorAction );
	virtual SurvivorActionResult Update( SurvivorBot *me, float interval );
	virtual void OnEnd( SurvivorBot *me, SurvivorAction *nextAction );

	virtual SurvivorEventDesiredResult OnInjured( SurvivorBot *me, const CTakeDamageInfo &info );
	virtual SurvivorEventDesiredResult OnStuck( SurvivorBot *me );

	virtual const char *GetName( void ) const	{ return "SurvivorHealFriend"; }

	virtual QueryResultType ShouldHurry( const INextBot *me ) const;		// are we in a hurry?

	bool IsLineOfSightClearToPatient( SurvivorBot *me );

private:
	CHandle< CTerrorPlayer > m_patient;
	Behavior< SurvivorBot > *m_oldLegBehavior;				// the leg behavior going on when this Action started - replace it on our way out
	bool m_isMoving;
};


#endif // _SURVIVOR_HEAL_FRIEND_H_

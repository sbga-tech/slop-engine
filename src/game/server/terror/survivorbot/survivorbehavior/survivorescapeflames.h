// SurvivorEscapeFlames.h
// Get out of the fire!
// Author: Michael Booth, July, 2008

#ifndef _SURVIVOR_ESCAPE_FLAMES_H_
#define _SURVIVOR_ESCAPE_FLAMES_H_


//----------------------------------------------------------------------------------------------
class SurvivorEscapeFlames : public SurvivorAction
{
public:
	virtual SurvivorAction *InitialContainedAction( SurvivorBot *me );

	virtual SurvivorActionResult OnStart( SurvivorBot *me, SurvivorAction *priorAction );
	virtual SurvivorActionResult Update( SurvivorBot *me, float interval );
	virtual void OnEnd( SurvivorBot *me, SurvivorAction *nextAction );

	virtual SurvivorEventDesiredResult OnIgnite( SurvivorBot *me );
	virtual SurvivorEventDesiredResult OnInjured( SurvivorBot *me, const CTakeDamageInfo &info );

	virtual const char *GetName( void ) const	{ return "SurvivorEscapeFlames"; }

	virtual QueryResultType ShouldHurry( const INextBot *me ) const;		// are we in a hurry?
	virtual QueryResultType IsHindrance( const INextBot *me, CBaseEntity *blocker ) const;		// return true if we should wait for 'blocker' that is across our path somewhere up ahead.

private:
	Behavior< SurvivorBot > *m_oldLegBehavior;				// the leg behavior going on when this Action started - replace it on our way out
	IntervalTimer m_burnTimer;
	CountdownTimer m_retryTimer;
	TerrorNavArea *m_safeArea;

	TerrorNavArea *FindSafeArea( SurvivorBot *me );
};


class SurvivorEscapeSpit : public SurvivorAction
{
public:
	virtual SurvivorAction *InitialContainedAction( SurvivorBot *me );

	virtual SurvivorActionResult OnStart( SurvivorBot *me, SurvivorAction *priorAction );
	virtual SurvivorActionResult Update( SurvivorBot *me, float interval );
	virtual void OnEnd( SurvivorBot *me, SurvivorAction *nextAction );

	virtual SurvivorEventDesiredResult OnEnteredSpit( SurvivorBot *me );
	virtual SurvivorEventDesiredResult OnInjured( SurvivorBot *me, const CTakeDamageInfo &info );

	virtual const char *GetName( void ) const	{ return "SurvivorEscapeSpit"; }

	virtual QueryResultType ShouldHurry( const INextBot *me ) const;		// are we in a hurry?
	virtual QueryResultType IsHindrance( const INextBot *me, CBaseEntity *blocker ) const;		// return true if we should wait for 'blocker' that is across our path somewhere up ahead.

private:
	Behavior< SurvivorBot > *m_oldLegBehavior;				// the leg behavior going on when this Action started - replace it on our way out
	IntervalTimer m_spitInjuryTimer;
	CountdownTimer m_retryTimer;
	TerrorNavArea *m_safeArea;
	bool m_bCheckedSpitLocation;

	TerrorNavArea *FindSafeArea( SurvivorBot *me );
};

#endif // _SURVIVOR_ESCAPE_FLAMES_H_

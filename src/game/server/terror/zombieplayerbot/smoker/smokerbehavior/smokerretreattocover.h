// SmokerRetreatToCover.h
// Author: Michael Booth, June 2008

#ifndef _SMOKER_RETREAT_TO_COVER_H_
#define _SMOKER_RETREAT_TO_COVER_H_

class Smoker;

//----------------------------------------------------------------------------------------------
/**
 * Retreat to a safe place.
 */
class SmokerRetreatToCover : public Action< Smoker >
{
public:
	virtual ActionResult< Smoker > OnStart( Smoker *me, Action< Smoker > *priorAction );
	virtual ActionResult< Smoker > Update( Smoker *me, float interval );

	virtual EventDesiredResult< Smoker > OnShoved( Smoker *me, CBaseEntity *pusher );
	virtual EventDesiredResult< Smoker > OnInjured( Smoker *me, const CTakeDamageInfo &info );
	virtual EventDesiredResult< Smoker > OnMoveToSuccess( Smoker *actor, const Path *path );
	virtual EventDesiredResult< Smoker > OnMoveToFailure( Smoker *actor, const Path *path, MoveToFailureType reason );

	virtual const char *GetName( void ) const	{ return "SmokerRetreatToCover"; }

private:
	PathFollower m_escapePath;
};

#endif // _SMOKER_RETREAT_TO_COVER_H_

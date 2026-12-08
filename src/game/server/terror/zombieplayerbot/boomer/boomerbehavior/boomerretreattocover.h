// BoomerRetreatToCover.h
// Author: Michael Booth, June 2008

#ifndef _BOOMER_RETREAT_TO_COVER_H_
#define _BOOMER_RETREAT_TO_COVER_H_

class Boomer;

//----------------------------------------------------------------------------------------------
/**
 * Retreat to a safe place.
 */
class BoomerRetreatToCover : public Action< Boomer >
{
public:
	BoomerRetreatToCover( TerrorNavArea *goalArea );

	virtual ActionResult< Boomer > OnStart( Boomer *me, Action< Boomer > *priorAction );
	virtual ActionResult< Boomer > Update( Boomer *me, float interval );

	virtual EventDesiredResult< Boomer > OnShoved( Boomer *me, CBaseEntity *pusher );
	virtual EventDesiredResult< Boomer > OnInjured( Boomer *me, const CTakeDamageInfo &info );
	virtual EventDesiredResult< Boomer > OnMoveToSuccess( Boomer *actor, const Path *path );
	virtual EventDesiredResult< Boomer > OnMoveToFailure( Boomer *actor, const Path *path, MoveToFailureType reason );

	virtual const char *GetName( void ) const	{ return "BoomerRetreatToCover"; }

private:
	TerrorNavArea *m_goalArea;
	PathFollower m_escapePath;
};

#endif // _BOOMER_RETREAT_TO_COVER_H_

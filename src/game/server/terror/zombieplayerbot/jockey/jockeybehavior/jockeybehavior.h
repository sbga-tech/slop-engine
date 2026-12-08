// JockeyBehavior.h

#ifndef _JOCKEY_BEHAVIOR_H_
#define _JOCKEY_BEHAVIOR_H_

class Jockey;

//----------------------------------------------------------------------------------------------
/**
 * Top-level executive Action.
 */
class JockeyBehavior : public Action< Jockey >
{
public:
	JockeyBehavior() : m_timeStuck( 0 ) {}

	virtual Action< Jockey > *InitialContainedAction( Jockey *me );

	virtual ActionResult< Jockey > Update( Jockey *me, float interval );
	virtual EventDesiredResult< Jockey > OnContact( Jockey *me, CBaseEntity *other, CGameTrace *result = NULL );
	virtual EventDesiredResult< Jockey > OnStuck( Jockey *me );

	virtual const char *GetName( void ) const	{ return "JockeyBehavior"; }
private:
	float m_timeStuck;
};

#endif // _JOCKEY_BEHAVIOR_H_

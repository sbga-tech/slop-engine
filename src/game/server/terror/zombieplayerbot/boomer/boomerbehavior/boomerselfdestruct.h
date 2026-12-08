#ifndef _BOOMER_SELF_DESTRUCT_H_
#define _BOOMER_SELF_DESTRUCT_H_

#include "nextbotbehavior.h"
#include "nextbotcomponentinterface.h"

class Boomer;

//----------------------------------------------------------------------------------------------
/**
 * Squat, wait, and explode.
 */
class BoomerSelfDestruct : public Action< Boomer >
{
public:
	BoomerSelfDestruct();

	virtual ActionResult< Boomer > OnStart( Boomer *me, Action< Boomer > *priorAction );
	virtual ActionResult< Boomer > Update( Boomer *me, float interval );

	virtual const char *GetName( void ) const	{ return "BoomerSelfDestruct"; }

private:
	CountdownTimer m_delayTimer;
};

#endif // _BOOMER_SELF_DESTRUCT_H_

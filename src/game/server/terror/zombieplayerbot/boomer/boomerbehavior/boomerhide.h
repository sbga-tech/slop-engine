// BoomerHide.h
// Author: Michael Booth, August 2008

#ifndef _BOOMER_HIDE_H_
#define _BOOMER_HIDE_H_

class Boomer;

//----------------------------------------------------------------------------------------------
/**
 * Wait while hidden for a bit
 */
class BoomerHide : public Action< Boomer >
{
public:
	virtual ActionResult< Boomer > OnStart( Boomer *me, Action< Boomer > *priorAction );
	virtual ActionResult< Boomer > Update( Boomer *me, float interval );

	virtual const char *GetName( void ) const	{ return "BoomerHide"; }

private:
	CountdownTimer m_timer;
};

#endif // _BOOMER_HIDE_H_

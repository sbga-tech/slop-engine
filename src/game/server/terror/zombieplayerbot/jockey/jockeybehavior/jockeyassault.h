//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose:
//
//=============================================================================//

#ifndef _JOCKEY_ASSAULT_H_
#define _JOCKEY_ASSAULT_H_

#include "../jockey.h"
#include "zombiebot/infected/infected.h"


//----------------------------------------------------------------------------------------------
/**
 * Attack!
 */
class JockeyAssault : public Action< Jockey >
{
public:
	JockeyAssault( void );
	virtual ~JockeyAssault() { }

	virtual ActionResult< Jockey > OnStart( Jockey *me, Action< Jockey > *priorAction );
	virtual ActionResult< Jockey > Update( Jockey *me, float interval );

	virtual EventDesiredResult< Jockey > OnInjured( Jockey *me, const CTakeDamageInfo &info );
	virtual EventDesiredResult< Jockey > OnContact( Jockey *me, CBaseEntity *other, CGameTrace *result = NULL );
	virtual EventDesiredResult< Jockey > OnShoved( Jockey *me, CBaseEntity *pusher );

	virtual const char *GetName( void ) const	{ return "JockeyAssault"; }
	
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

#endif // _JOCKEY_ASSAULT_H_

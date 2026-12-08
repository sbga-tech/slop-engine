// Hunter.h
// The Hunter boss infected
// Author: Michael Booth, June 2008

#ifndef _HUNTER_H_
#define _HUNTER_H_

#include "hunterintention.h"
#include "hunterlocomotion.h"
#include "zombiebot/zombiebotvision.h"

#include "../bosszombieplayerbot.h"
#include "nextbotplayerbody.h"

//--------------------------------------------------------------------------------------------------
class Hunter : public BossZombiePlayerBot
{
public:
	DECLARE_CLASS( Hunter, BossZombiePlayerBot );
	DECLARE_DATADESC();
	DECLARE_NETWORKCLASS();
	
	Hunter( void );
	virtual ~Hunter();

	virtual void Spawn( void );
	virtual void Precache();
	virtual bool CanBeA( ZombieClassType type ) const;

	// REQUIRED: allocate a Hunter class and bind it to the edict
	static CBasePlayer *AllocatePlayerEntity( edict_t *edict, const char *playerName );

public:
	// begin INextBot ------------------------------------------------------------------------------------------------------------------
	virtual Hunter *					GetEntity( void ) const					{ return const_cast< Hunter * >( this ); }

	virtual HunterLocomotion *		GetLocomotionInterface( void ) const	{ return m_locomotor; }
	virtual PlayerBody *			GetBodyInterface( void ) const			{ return m_body; }
	virtual HunterIntention *		GetIntentionInterface( void ) const 	{ return m_intention; }
	virtual ZombieBotVision *		GetVisionInterface( void ) const		{ return m_vision; }

	virtual bool IsAbleToBreak( const CBaseEntity *object ) const;

protected:
	PlayerBody *m_body;
	HunterIntention *m_intention;
	HunterLocomotion *m_locomotor;
	ZombieBotVision *m_vision;
};


//--------------------------------------------------------------------------------------------------------
inline bool Hunter::CanBeA( ZombieClassType type ) const
{
	return type == ZOMBIE_HUNTER;
}


#endif // _HUNTER_H_

// Jockey.h
// The Jockey boss infected
// Author: Michael Booth, June 2008

#ifndef _JOCKEY_H_
#define _JOCKEY_H_

#include "jockeyintention.h"
#include "jockeylocomotion.h"
#include "zombiebot/zombiebotvision.h"

#include "../bosszombieplayerbot.h"
#include "nextbotplayerbody.h"

//--------------------------------------------------------------------------------------------------
class Jockey : public BossZombiePlayerBot
{
public:
	DECLARE_CLASS( Jockey, BossZombiePlayerBot );
	DECLARE_DATADESC();
	DECLARE_NETWORKCLASS();

	Jockey( void );
	virtual ~Jockey();

	virtual void Spawn( void );
	virtual void Precache();
	virtual bool CanBeA( ZombieClassType type ) const;

	// REQUIRED: allocate a Jockey class and bind it to the edict
	static CBasePlayer *AllocatePlayerEntity( edict_t *edict, const char *playerName );

public:
	// begin INextBot ------------------------------------------------------------------------------------------------------------------
	virtual Jockey *				GetEntity( void ) const					{ return const_cast< Jockey * >( this ); }

	virtual JockeyLocomotion *		GetLocomotionInterface( void ) const	{ return m_locomotor; }
	virtual PlayerBody *			GetBodyInterface( void ) const			{ return m_body; }
	virtual JockeyIntention *		GetIntentionInterface( void ) const 	{ return m_intention; }
	virtual ZombieBotVision *		GetVisionInterface( void ) const		{ return m_vision; }

	virtual bool IsAbleToBreak( const CBaseEntity *object ) const;

protected:
	PlayerBody *m_body;
	JockeyIntention *m_intention;
	JockeyLocomotion *m_locomotor;
	ZombieBotVision *m_vision;
};


//--------------------------------------------------------------------------------------------------------
inline bool Jockey::CanBeA( ZombieClassType type ) const
{
	return type == ZOMBIE_JOCKEY;
}


#endif // _JOCKEY_H_

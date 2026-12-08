// Boomer.h
// The Boomer boss infected
// Author: Michael Booth, June 2008

#ifndef _BOOMER_H_
#define _BOOMER_H_

#include "boomerintention.h"
#include "boomerlocomotion.h"
#include "zombiebot/zombiebotvision.h"

#include "../bosszombieplayerbot.h"
#include "nextbotplayerbody.h"

//--------------------------------------------------------------------------------------------------
class Boomer : public BossZombiePlayerBot
{
public:
	DECLARE_CLASS( Boomer, BossZombiePlayerBot );
	DECLARE_DATADESC();
	DECLARE_NETWORKCLASS();
	
	Boomer( void );
	virtual ~Boomer();

	virtual void Spawn( void );
	virtual void Precache();
	virtual bool CanBeA( ZombieClassType type ) const;

	// REQUIRED: allocate a Boomer class and bind it to the edict
	static CBasePlayer *AllocatePlayerEntity( edict_t *edict, const char *playerName );

	virtual void DoBloodEffect( float flDamage, const CTakeDamageInfo &info, const Vector &vecDir, trace_t *ptr );


	virtual int OnTakeDamage( const CTakeDamageInfo &info );


public:
	// begin INextBot ------------------------------------------------------------------------------------------------------------------
	virtual Boomer *					GetEntity( void ) const					{ return const_cast< Boomer * >( this ); }

	virtual BoomerLocomotion *		GetLocomotionInterface( void ) const	{ return m_locomotor; }
	virtual PlayerBody *			GetBodyInterface( void ) const			{ return m_body; }
	virtual BoomerIntention *		GetIntentionInterface( void ) const 	{ return m_intention; }
	virtual ZombieBotVision *		GetVisionInterface( void ) const		{ return m_vision; }

	virtual bool IsAbleToBreak( const CBaseEntity *object ) const;
	bool ShouldBackOff( void ) const;	// Returns true if the Director says we should back off and give the survivors a break

	virtual bool CanBeShoved( CBaseEntity *pAttacker ) const;

protected:
	PlayerBody *m_body;
	BoomerIntention *m_intention;
	BoomerLocomotion *m_locomotor;
	ZombieBotVision *m_vision;

	CountdownTimer	m_leakTimer;
};


//--------------------------------------------------------------------------------------------------------
inline bool Boomer::CanBeA( ZombieClassType type ) const
{
	return type == ZOMBIE_BOOMER;
}


#endif // _BOOMER_H_

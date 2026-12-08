// Tank.h
// The Tank boss infected
// Author: Michael Booth, May 2008

#ifndef _TANK_H_
#define _TANK_H_

#include "tankintention.h"
#include "tanklocomotion.h"
#include "zombiebot/zombiebotvision.h"

#include "../bosszombieplayerbot.h"
#include "nextbotplayerbody.h"

//--------------------------------------------------------------------------------------------------
class Tank : public BossZombiePlayerBot
{
public:
	DECLARE_CLASS( Tank, BossZombiePlayerBot );
	DECLARE_DATADESC();
	DECLARE_NETWORKCLASS();
	
	Tank( void );
	virtual ~Tank();

	virtual void Spawn( void );
	virtual void Precache();
	virtual void Event_Killed( const CTakeDamageInfo &info );
	virtual int	OnTakeDamage_Alive( const CTakeDamageInfo &info );
	virtual bool CanBeA( ZombieClassType type ) const;	

	// REQUIRED: allocate a Tank class and bind it to the edict
	static CBasePlayer *AllocatePlayerEntity( edict_t *edict, const char *playerName );

public:
	// begin INextBot ------------------------------------------------------------------------------------------------------------------
	virtual Tank *					GetEntity( void ) const					{ return const_cast< Tank * >( this ); }

	virtual TankLocomotion *		GetLocomotionInterface( void ) const	{ return m_locomotor; }
	virtual PlayerBody *			GetBodyInterface( void ) const			{ return m_body; }
	virtual TankIntention *			GetIntentionInterface( void ) const 	{ return m_intention; }
	virtual ZombieBotVision *		GetVisionInterface( void ) const		{ return m_vision; }

	virtual bool IsAbleToBreak( const CBaseEntity *object ) const;

	void EnterStasis( void );
	void LeaveStasis( void );

// 	virtual const char *GetDebugIdentifier( void ) const;	// return the name of this bot for debugging purposes
// 	virtual bool IsDebugFilterMatch( const char *name ) const;	// return true if we match the given debug symbol

protected:
	PlayerBody *m_body;
	TankIntention *m_intention;
	TankLocomotion *m_locomotor;
	ZombieBotVision *m_vision;

	CUtlVector<int> m_attackerList;

	unsigned int m_iDamageTypesTaken;
	bool m_bTankKillMsg;
};


//--------------------------------------------------------------------------------------------------------
inline bool Tank::CanBeA( ZombieClassType type ) const
{
	return type == ZOMBIE_TANK;
}


#endif // _TANK_H_

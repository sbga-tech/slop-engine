// Witch.h
// The Witch NextBot
// Author: Michael Booth, August 2006
// Copyright (c) 2006 Turtle Rock Studios, Inc. - All Rights Reserved

#ifndef _WITCH_H_
#define _WITCH_H_

#include "../infected/infected.h"
#include "witchintention.h"
#include "witchvision.h"
#include "witchlocomotion.h"
#include "witchbody.h"


extern ConVar ZombieWitchAngerRate;
extern ConVar ZombieWitchRelaxRate;
extern ConVar ZombieWitchThreatNormalRange;
extern ConVar ZombieWitchThreatHostileRange;
extern ConVar ZombieWitchHostileAtMeAnger;
extern ConVar ZombieWitchTongueRange;

extern ConVar ZombieWitchSpeed;
extern ConVar ZombieWitchSpeedInjured;

extern ConVar ZombieWitchHealth;
extern ConVar ZombieWitchDamage;
extern ConVar ZombieWitchMinThreatTime;
extern ConVar ZombieWitchMaxThreatTime;
extern ConVar ZombieWitchBerserkRange;

extern ConVar WitchBurnTime;

extern ConVar ZombieDoorPoundDamage;

extern CUtlVector<Witch *>TheWitches;

#define DIRECTLY_AT_ME 0.98f



//----------------------------------------------------------------------------------------------------------------
/**
 * The Witch
 */
class Witch : public Infected 
{
public:
	DECLARE_CLASS( Witch, Infected );
	DECLARE_SERVERCLASS();

	Witch( void );
	virtual ~Witch();

	virtual void Update( void );					// (EXTEND) update internal state

	virtual void Spawn( void );
	virtual void Precache();
	virtual const char *GetFootstepSound( const char *baseSound, bool rightFoot, float speed, bool jumping ) const;
	virtual float GetFootstepRunThreshold( void ) const { return 0.0f; }	// witch doesn't have walk footstep sounds

	virtual void OnModelChanged( void );			// when the entity's model has been changed	

	virtual int	OnTakeDamage_Alive( const CTakeDamageInfo &info );

	virtual bool IsAllowedToClimb() const;
	/**
	 * Sometimes we want to pass through other NextBots. OnContact() will always
	 * be invoked, but collision resolution can be skipped if this
	 * method returns false.
	 */
	virtual bool IsAbleToBlockMovementOf( const INextBot *botInMotion ) const;

	virtual bool ShouldCollide( int collisionGroup, int contentsMask ) const; // allows players to pass through

	virtual bool IsSacrificeFor( ZombieClassType replacementType ) const;	// return true if this Infected can be removed to make way given type
	virtual bool TryToCull( void );					// return true if we removed ourself

	virtual ZombieClassType GetClass( void ) const;	// what kind of infected is this @todo REMOVE THIS

	virtual ZombieAction *CreateDeathAction( const CTakeDamageInfo &info ) const;	// @todo Remove this hack too

	virtual float GetEyeOffsetUpdateInterval( void ) const;	// how often to update our eye offset

	// Witch specific follows ----------------------------------------------------

	// these interface accessors have virtual covariant return types to avoid casting later
	virtual Witch *GetEntity( void ) const							{ return const_cast< Witch * >( this ); }
	virtual WitchLocomotion *GetLocomotionInterface( void ) const 	{ return static_cast< WitchLocomotion * >( m_locomotor ); }
	virtual WitchBody *GetBodyInterface( void ) const 				{ return static_cast< WitchBody * >( m_body ); }
	virtual WitchIntention *GetIntentionInterface( void ) const 	{ return static_cast< WitchIntention * >( m_think ); }
	virtual WitchVision *GetVisionInterface( void ) const			{ return static_cast< WitchVision * >( m_vision ); }

	float GetRageLevel( void ) const;				// return 0 (calm) to 1 (furious)
	void ChangeRageLevel( float value );			// increase or decrease rage

	void SetWanderRageLevel( float value ) { m_wanderrage.Set( value ); }
	float GetWanderRageLevel() { return m_wanderrage.Get(); }

	bool IsHostileToMe( CBaseEntity *other ) const;	// return true if they are being very hostile

	CBaseEntity *GetHarasser( void ) const;			// Whom do we blame for us being in the attack state?
	void SetHarasser( CBaseEntity *harasser );		// Set this entity as our harasser
	void SetPendingHarasser( CBaseEntity *harasser );	// This person will be blamed later when the witch goes off

	bool DoAttack( CBaseEntity *victim );			// Deal slashing damage to entities in our swipe arc, but the only player that can be hurt is 'victim'

	virtual void DoBloodEffect( float flDamage, const CTakeDamageInfo &info, const Vector &vecDir, trace_t *ptr ); // We are getting hit and need to bleed

	float GetFirstDamageTime() const	{ return m_fFirstDamageTime; }
	const CUtlVector<int> &GetAttackerList() const	{ return m_damageInflictorList; }

	void StartRageRamp( const float flDuration );

protected:
	virtual void CreateComponents( void );			// instantiate this bot's unique components
	
	// Client-side animation networking
	CNetworkVar( float, m_rage );
	CNetworkVar( float, m_wanderrage)
	int m_ragePoseParameter;	
	float m_flRageRampStartTime;
	float m_flRageRampDuration;
	EHANDLE m_harasser;
	EHANDLE m_hPendingHarasser;

	// These are book-keeping data for the 'Kill Witch In One Shot' achievement
	float m_fFirstDamageTime;
	CUtlVector<int> m_damageInflictorList;
};


inline bool Witch::IsAbleToBlockMovementOf( const INextBot *botInMotion ) const
{
	// for now, block no-one
	return false;
}


inline ZombieClassType Witch::GetClass( void ) const
{
	return ZOMBIE_WITCH;
}

inline float Witch::GetRageLevel( void ) const
{
	return m_rage;
}

inline CBaseEntity *Witch::GetHarasser( void ) const
{
	return m_harasser.Get();
}

inline void Witch::SetPendingHarasser( CBaseEntity *pHarasser )
{
	m_hPendingHarasser = pHarasser;
}

#endif // _WITCH_H_

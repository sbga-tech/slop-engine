// Infected.h
// Common infected victim
// Author: Michael Booth, May 2006
// Copyright (c) 2006 Turtle Rock Studios, Inc. - All Rights Reserved

#ifndef _INFECTED_H_
#define _INFECTED_H_

#define INFECTED_CLIENT_SIDE_ANIMATION

#include "nextbot.h"
#include "nextbotbehavior.h"
#include "terrorshared.h"
#include "terrornav.h"
#include "nextbotchasepath.h"
#include "terrorplayer.h"

/**
 * Infected behavior actions
 */
class Infected;
typedef ActionResult< Infected > ZombieActionResult;
typedef EventDesiredResult< Infected > ZombieEventDesiredResult;
typedef Action< Infected > ZombieAction;


#include "zombiebot/zombiebotbody.h"
#include "zombiebot/zombiebotlocomotion.h"
#include "zombiebot/zombiebotintention.h"
#include "zombiebot/zombiebotvision.h"

#include "infectedbehavior.h"

#include "weapons/meleeweaponinfo.h"

//-------------------------------------
// Infected flags
//-------------------------------------
#define INFECTED_FLAGS_NONE					0x00000000
#define INFECTED_FLAG_RESERVED_WANDERER		0x00000001
#define INFECTED_FLAG_FIRE_RESISTANT		0x00000002 // The infected in the CEDA suits do not burn.
#define INFECTED_FLAG_CRAWL_MOVE			0x00000004 // Swamp guy always crawls
#define INFECTED_FLAG_UNDISTRACTABLE		0x00000008
#define INFECTED_FLAG_FALLEN				0x00000010 // Carries molotov + ammo + pipe and/or pills and/or medkit
#define INFECTED_FLAG_CHEST_PROTECTED		0x00000020 // Cannot be harmed from the front by firearms
#define INFECTED_FLAG_NEVER_BEEN_BASHED		0x00000040 // This flag is set until the first time someone bashes (alt-fire) an infected.
#define INFECTED_FLAG_AMBIENT_MOB			0x00000080 // I am an ambient mob member. Among other things, don't cull me.
#define INFECTED_FLAG_MOB_MEMBER			0x00000100 // I was spawned as part of a mob. I was never a wanderer.
#define INFECTED_FLAG_WITCH_WANDERING		0x00000200 // Should only be used on witches. Indicates a witch that is wandering rather than sitting
#define INFECTED_FLAG_FLEE					0x00000400 // When alerted, flee the survivors instead of attacking
#define INFECTED_FLAG_HEADSHOT_ONLY			0x00000800 // Only take damage from headshots. Body shots cause a stumble
#define INFECTED_FLAG_WITCH_BRIDE			0x00001000 // Should only be used on witches, indicates the witch is a bride.
#define INFECTED_FLAG_CANT_SEE_SURVIVORS	0x00002000
#define INFECTED_FLAG_CANT_HEAR_SURVIVORS	0x00004000
#define INFECTED_FLAG_CANT_FEEL_SURVIVORS	0x00008000

//----------------------------------------------------------------------------------------------------------------
class CInfectedAnimationLayer
{
public:	
	DECLARE_CLASS_NOBASE( CInfectedAnimationLayer );
	DECLARE_EMBEDDED_NETWORKVAR();

	CInfectedAnimationLayer( void );

	void Reset( void );
	void Update( CBaseAnimating *owner, CAnimationLayer *sourceLayer, int layerIndex );

	CNetworkVar( int, m_nSequence );
	CNetworkVar( float, m_flStartTime );
	CNetworkVar( int, m_nOrder );
	CNetworkVar( bool, m_bLooping );

private:
	float m_flCycle;
};


//----------------------------------------------------------------------------------------------------------------
/**
 * A common infected victim
 */
class Infected : public NextBotCombatCharacter
{
public:
	DECLARE_CLASS( Infected, NextBotCombatCharacter );
	DECLARE_SERVERCLASS();

	Infected( void );
	virtual ~Infected();

	virtual void UpdateOnRemove( void );

	virtual void Update( void );							// (EXTEND) update internal state
	virtual void Upkeep( void );							// (EXTEND) lightweight update guaranteed to occur every server tick

	virtual void Spawn( void );
	virtual void Precache();

	void RandomizeColor( void );

	virtual int	OnTakeDamage( const CTakeDamageInfo &info );
	virtual Infected *MyInfectedPointer( void ) { return this; }
	virtual Class_T Classify ( void );

	virtual void TraceAttack( const CTakeDamageInfo &info, const Vector &vecDir, trace_t *ptr );
	virtual void DoBloodEffect( float flDamage, const CTakeDamageInfo &info, const Vector &vecDir, trace_t *ptr ); // We are getting hit and need to bleed
	bool SetIdleBodyGroupVariant( const char *group, const char *part );	// Find an idle version of the current part for the given bodygroup
	bool SetAlertBodyGroupVariant( const char *group, const char *part );	// Find an alert version of the current part for the given bodygroup
	bool SetDamagedBodyGroupVariant( const char *group, const char *part );	// Find a damaged version of the current part for the given bodygroup
	virtual int DrawDebugTextOverlays( void );
	virtual TerrorNavArea *GetLastKnownArea( void ) const;					// return the last nav area the player occupied - NULL if unknown
	virtual const char *GetFootstepSound( const char *baseSound, bool rightFoot, float speed, bool jumping ) const;

	virtual bool ReactToSurvivorVisibility() const { return !HasInfectedFlags( INFECTED_FLAG_CANT_SEE_SURVIVORS ); }
	virtual bool ReactToSurvivorNoise() const { return !HasInfectedFlags( INFECTED_FLAG_CANT_HEAR_SURVIVORS ); }
	virtual bool ReactToSurvivorContact() const { return !HasInfectedFlags( INFECTED_FLAG_CANT_FEEL_SURVIVORS ); }

	bool IsValidHitgroupForWound( int hitgroup );
	void CheckForBulletWoundEffect( int hitbox, int hitgroup, bool bFatal );  // Potentially cause a cutout wound
	void CheckForMeleeWoundEffect( int hitbox, int hitgroup, int iDamagetype, bool bBackAttack, MeleeSwingDirection start, MeleeSwingDirection end );
	bool CheckForCustomWoundEffect( int iWoundType, int hitbox = -1 );
	bool RequestWound( int iWound );
	int GetRequestedWound( int iSlot ) const;
	bool IsNeutral( void ) const;

	virtual Vector EyePosition( void );										// return the eye position in world space
	virtual void Event_Killed( const CTakeDamageInfo &info );

	bool GetReservedWandererStatus() const;
	void SetReservedWandererStatus( bool bShouldBeReserved );

	bool HasInfectedFlags( int nTestFlags ) const	{ return ((m_nInfectedFlags&nTestFlags) == nTestFlags); }
	void AddInfectedFlags( int nAddFlags )			{ m_nInfectedFlags |= nAddFlags; }
	void RemoveInfectedFlags( int nRemoveFlags )	{ m_nInfectedFlags &= ~nRemoveFlags; }

	int m_nInfectedFlags;

	CNetworkVar( int, m_nFallenFlags );

	void SetLimbForce( const Vector &force )							{ m_gibbedLimbForce = force; }

	virtual void Ignite( float flFlameLifetime, CBaseEntity *pAttacker );

	void OnHitByVomitJar( CBaseCombatCharacter *pAttacker );			// player threw a vomit jar and the explosion hit us

	bool IsUncommonCommon( void );

	// begin INextBot ------------------------------------------------------------------------------------------------------------------
	// these interface accessors have virtual covariant return types to avoid casting later
	virtual Infected *GetEntity( void )	const							{ return const_cast< Infected * >( this ); }
	virtual ZombieBotLocomotion *GetLocomotionInterface( void ) const 	{ return m_locomotor; }
	virtual ZombieBotBody *GetBodyInterface( void ) const 				{ return m_body; }
	virtual InfectedIntention *GetIntentionInterface( void ) const 		{ return m_think; }
	virtual ZombieBotVision *GetVisionInterface( void ) const			{ return m_vision; }

	virtual void OnIgnite( void );							// when bot starts to burn

	/**
	 * Can we climb onto this entity?
	 */	
	virtual bool IsAbleToClimbOnto( const CBaseEntity *object ) const;

	/**
	* Can we break this entity?
	*/	
	virtual bool IsAbleToBreak( const CBaseEntity *object ) const;

	/**
	 * Sometimes we want to pass through other NextBots. OnContact() will always
	 * be invoked, but collision resolution can be skipped if this
	 * method returns false.
	 */
	virtual bool IsAbleToBlockMovementOf( const INextBot *botInMotion ) const;

	/**
	* Should we ever care about noticing physical contact with this entity?
	*/
	virtual bool ShouldTouch( const CBaseEntity *object ) const;

	virtual bool ShouldCollide( int collisionGroup, int contentsMask ) const; // allows players to pass through
	virtual unsigned int PhysicsSolidMaskForEntity( void ) const;


	// Infected specific ---------------------------------------------------------------------------------------------------------------
	void SetAttackTarget( CBaseEntity *target );	// attack the given target until it dies	
	CBaseEntity *GetAttackTarget( void ) const;

	bool HasBeenSeenBySurvivors( void ) const;		// return true if this Infected has potentially been spotted by a Survivor, ever
	float GetTimeSinceVisibleToSurvivor( void ) const;

	bool IsInActiveSet( void ) const;				// return true if we are in the active area set around the Survivors
	float GetTimeOutsideOfActiveSet( void ) const;
	float GetFlowDistance( void ) const;			// return our current 'flow' distance from last spawn

	void AttackSurvivorTeam( void );				// pick a survivor and rush them

	bool IsMobRush( void ) const;					// return true if this Infected is part of a mob rush

	void RunAmbientMob( void );

	bool IsAmbientMob( void ) const;

	virtual bool IsSacrificeFor( ZombieClassType replacementType ) const;	// return true if this Infected can be removed to make way given type
	virtual bool TryToCull( void );					// return true if we removed ourself

	bool IsA( ZombieClassType type ) const;			// return true if this Infected is of the given type
	virtual ZombieClassType GetClass( void ) const;	// what kind of infected is this @todo REMOVE THIS

	virtual ZombieAction *CreateDeathAction( const CTakeDamageInfo &info );	// @todo Remove this hack too.... CAREFUL morasky added m_isDying member set by this function!

	float GetBurningDuration( void ) const;			// how long have we been on fire

	enum
	{
		MAX_CLIENT_ANIMATED_LAYERS = 6,
	};

	float GetClimbingPreference( void ) const;		// returns a value between zero (hates to climb) and one (loves to climb)

	#define MUST_SAY true
	void Vocalize( const char *soundName, bool mustSay = false );	// emit a vocal sound effect

	bool IsOutside( void ) const;					// return true if we're in the great outdoors
	bool IsGroundLevel( float radius ) const;		// return true if ground is fairly level within the given radius around me

	void OnAmbushed( CTerrorPlayer *attacker );		// we've been killed by an ambusher
	bool IsAmbushVictim( void ) const;				// did we die from an ambush

	virtual float GetEyeOffsetUpdateInterval( void ) const;	// how often to update our eye offset

	// Client-side animation
	void SetClientLookatTarget( CBaseEntity *entity );
	void SetClientLeanYaw( float yaw );
	void ReportAnimationState( CBasePlayer *player );	// send debugging info to the specified player

	bool IsDying( void ) const;
	bool IsStumbling( void ) const;					// return true if we stumbling from being shoved

	const CUtlVector< CHandle< Infected > > &GetNeighbors( void ) const;	// return set of nearby zombies
	void ClearNeighbors( void );
	void AddNeighbor( Infected *them );

	virtual void MakeLowViolence( void );			// Convert the zombie to be low violence safe.

	void IgnoreSurvivorCharacter( SurvivorCharacterType nSurvivorCharacter, float flDuration );

	virtual bool IsIT( void ) const;	// return true if zombie is "it" and very attractive to infected

	// dynamic mix optimizations
	CRecipientFilter m_mixDynamicFilter;

	void SetWitchNearbySurvivorRatio( float ratio );  // storing wandering witch data
	float GetWitchNearbySurvivorRatio( void );

	virtual Vector	GetAutoAimCenter();
	virtual Vector	BodyTarget( const Vector &posSrc, bool bNoisy = true );

	void SetDontDoBashSideEffects( bool bDontDoEffects ) { m_bDontDoBashSideEffects = bDontDoEffects; }
	bool ShouldDoBashSideEffects( void )                 { return !m_bDontDoBashSideEffects; }

protected:
	ZombieBotLocomotion		*m_locomotor;
	ZombieBotBody			*m_body;
	InfectedIntention		*m_think;
	ZombieBotVision			*m_vision;
	virtual void CreateComponents( void );			// instantiate this bot's unique components

private:
	void CheckSurvivorVisibility( void );			// If any survivor can see us, record the time.
	void CheckActiveSet( void );					// Check if we are in the active set
	void DrawInfectedDebug( void );					// Master debug is on, so draw debug info

	IntervalTimer m_visibleToSurvivorTimer;
	IntervalTimer m_outsideActiveSetTimer;
	bool m_isInActiveSet;
	CNetworkVar( bool, m_mobRush );					// size of mob we started in

	bool m_ambientMob;

	IntervalTimer m_burningTimer;					// how long have we been on fire
	CountdownTimer m_sacrificeTimer;
	CNetworkVar( bool, m_bIsBurning );				// used for client-side burn effects

	IMPLEMENT_NETWORK_VAR_FOR_DERIVED( m_fFlags );
	CNetworkVar( float, m_sequenceStartTime );
	virtual void OnSequenceSet( int nOldSequence );

	CNetworkVector( m_gibbedLimbForce );
	CNetworkVar( int, m_originalBody );				// for low-violence mode

	float m_climbingPreference;

	void RememberLastHitGroup( const trace_t *trace );
	int m_lastHitGroupFrame;						// for prioritizing simultaneous bullet hits (ie: shotgun pellets)
	CNetworkVar( int, m_iRequestedWound1 );
	CNetworkVar( int, m_iRequestedWound2 );

	CountdownTimer m_vocalizeTimer;
	bool m_isAmbushVictim;

	bool m_isDying;

	// Client-side animation networking
	CNetworkVar( EHANDLE, m_clientLookatTarget );
	CNetworkVar( float, m_clientLeanYaw );
	CUtlVector< CInfectedAnimationLayer > m_clientAnimatedOverlay;
	void UpdateClientAnimationLayers( void );

	void UpdateNeighbors( void );
	CUtlVector< CHandle< Infected > > m_neighbors;	// array of other Infected near me (for avoidance)
	CountdownTimer m_neighborSearchTimer;

	// An array of timers (one for each survivor) that allows us to be told to temporarily
	// ignore certain survivors for specified periods of time.
	CountdownTimer m_ignoreSurvivorTimer[ NUM_SURVIVOR_CHARACTERS ];

	CNetworkVarEmbedded( CountdownTimer, m_itTimer);			// if not elapsed, player is "it" and very attractive to infected
	CHandle< CTerrorPlayer > m_itSource;						// player that made us IT

	bool m_bDecapitated;

	float m_nearbySurvivorRatio;

	bool m_bDontDoBashSideEffects;								// set this is you dont want auto-kill ambush, etc
};


inline const CUtlVector< CHandle< Infected > > &Infected::GetNeighbors( void ) const
{
	return m_neighbors;
}

inline void Infected::ClearNeighbors( void )
{
	m_neighbors.RemoveAll();
}

inline void Infected::AddNeighbor( Infected *them )
{
	m_neighbors.AddToTail( them );
}

inline TerrorNavArea *Infected::GetLastKnownArea( void ) const
{
	return (TerrorNavArea *)BaseClass::GetLastKnownArea();
}

inline float Infected::GetBurningDuration( void ) const
{
	return m_burningTimer.GetElapsedTime();
}

inline bool Infected::IsA( ZombieClassType type ) const
{
	if ( GetTeamNumber() == TEAM_ZOMBIE )
	{
		return ( GetClass() == type );
	}
	return NUM_ZOMBIE_CLASSES;
}

inline ZombieClassType Infected::GetClass( void ) const
{
	return ZOMBIE_NORMAL;
}

inline bool Infected::HasBeenSeenBySurvivors( void ) const
{
	return m_visibleToSurvivorTimer.HasStarted();
}

inline float Infected::GetTimeSinceVisibleToSurvivor( void ) const
{
	return m_visibleToSurvivorTimer.GetElapsedTime();
}

inline bool Infected::IsInActiveSet( void ) const
{
	return m_isInActiveSet;
}

inline float Infected::GetTimeOutsideOfActiveSet( void ) const
{
	return m_outsideActiveSetTimer.GetElapsedTime();
}

inline float Infected::GetClimbingPreference( void ) const
{
	return m_climbingPreference;
}

inline bool Infected::IsAmbushVictim( void ) const
{
	return m_isAmbushVictim;
}

inline bool Infected::IsDying( void ) const
{
	return m_isDying;
}

inline void Infected::SetWitchNearbySurvivorRatio( float ratio )
{
	m_nearbySurvivorRatio = ratio;
}

inline float Infected::GetWitchNearbySurvivorRatio( void )
{
	return m_nearbySurvivorRatio;
}

//--------------------------------------------------------------------------------------------------------------
/**
 * Pathfinding cost functor for Infected
 */
class CHideDesires
{
public:
	static void NoHiding( float *pRange, TerrorNavArea *goalArea ) {}

	template <int howMuch>
	static void Hiding( float *pRange, TerrorNavArea *goalArea  )
	{
		if ( goalArea->IsCompletelyVisibleToSurvivorTeam() )
		{
			*pRange *= ( howMuch ) ? 10.f : 3.f;
		}
		else if ( goalArea->IsPotentiallyVisibleToSurvivorTeam() )
		{
			*pRange *= ( howMuch ) ? 5.f : 2.f;
		}
	}
};

class InfectedPathCost : public IPathCost
{
public:
	InfectedPathCost( INextBot *me )
	{
		m_me = me;
		m_mover = me->GetLocomotionInterface();

		CBaseCombatCharacter *pBCC = me->GetEntity();
		Infected *infected = pBCC->MyInfectedPointer();
		m_climbPreference = ( infected ) ? infected->GetClimbingPreference() : 1.0f;
	
		m_player = ToTerrorPlayer( pBCC );
		m_zombieClass = ( pBCC->GetTeamNumber() == TEAM_ZOMBIE ) ? pBCC->GetClass() : NUM_ZOMBIE_CLASSES;
	}

	float operator() ( CNavArea *area, CNavArea *fromArea, const CNavLadder *ladder, const CFuncElevator *elevator, float length ) const
	{
		// check if we can use this area
		if ( m_mover->IsAreaTraversable( area ) )
		{
			float size = ( area->GetSizeX() + area->GetSizeY() )/2.0f; // used later approximate density of teammates based on area, calculated here to avoid load hit store on PPC
			if ( fromArea == NULL )
			{
				// first area in path, no cost
				return 0.0f;
			}

			// compute distance traveled along path so far
			float range;
			float climbAversionFactor = 1.0f - m_climbPreference;

			if ( ladder )
			{
				float ladderCostFactor = 5.0f + climbAversionFactor * 5.0f;

				// much slower to go down a ladder than to just jump
				if ( area->GetCenter().z < fromArea->GetCenter().z )
				{
					ladderCostFactor *= 3.0f;
				}
				else if ( m_zombieClass == ZOMBIE_SMOKER )
				{
					// smokers like to climb high
					ladderCostFactor = 1.0f;
				}
				
				range = ladderCostFactor * ladder->m_length;
			}
			else
			{
				float deltaZ = fromArea->GetZDeltaAtEdgeToArea( *area );
				
				if ( deltaZ > m_mover->GetMaxJumpHeight() )
				{
					// too high to jump
					return -1.0f;
				}

				// 'range' is cost of moving between these areas
				//Assert( length < 0.0 || fabs( (area->GetCenter() - fromArea->GetCenter()).Length() - length ) < .1 );
				range = ( length > 0.0f ) ? length : (area->GetCenter() - fromArea->GetCenter()).Length();

				if ( m_zombieClass == ZOMBIE_SMOKER )
				{
					// smokers like to climb and stay high up, penalize downward hops
					if ( deltaZ < 0.0f )
					{
						// try not to go down at all - must be lower cost than down ladder
						deltaZ *= 2.0f;
					}
					else if ( deltaZ > 0.0f )
					{
						// don't penalize climbing
						deltaZ = 0.0f;
					}
				}
				else
				{
					// dropping down is free
					// Note using fsel rather than floating point compare to avoid penalties on 360 [7/28/2008 tom]
					deltaZ = fsel( deltaZ, deltaZ, 0.0f );

					// jumping up to ledges takes time - incur additional cost
					const float minClimb = 24.0f;
					const float costAtMaxClimb = 1.0f + 3.0f * climbAversionFactor;
					deltaZ *= fsel( deltaZ - minClimb, costAtMaxClimb, 1.0f );
				}

				// include between-area link cost
				float deltaZAbs = fabs( deltaZ );
				if( deltaZAbs > 3.0f )
				{
					range += deltaZAbs;
				}

				// PZ's avoid areas visible to the Survivors where we can
				TerrorNavArea *goalArea = (TerrorNavArea *)area;
				if ( m_player )
				{
					typedef void (*HideFunc_t)( float *, TerrorNavArea * );
					static HideFunc_t hideDesire[] =
					{
						&CHideDesires::NoHiding,	// ZOMBIE_NORMAL
						&CHideDesires::Hiding<1>,	// ZOMBIE_SMOKER
						&CHideDesires::Hiding<1>,	// ZOMBIE_BOOMER
						&CHideDesires::Hiding<0>,	// ZOMBIE_HUNTER
						&CHideDesires::Hiding<1>,	// ZOMBIE_SPITTER
						&CHideDesires::NoHiding,	// ZOMBIE_JOCKEY
						&CHideDesires::NoHiding,	// ZOMBIE_CHARGER
						&CHideDesires::NoHiding,	// ZOMBIE_WITCH	
						&CHideDesires::Hiding<0>,	// ZOMBIE_TANK
					};

					COMPILE_TIME_ASSERT( ARRAYSIZE(hideDesire) == NUM_ZOMBIE_CLASSES );

					(hideDesire[m_zombieClass])( &range, goalArea);
				}

				if ( m_player && area->HasAttributes( NAV_MESH_CROUCH ) )
				{
					// Do not pathfind using areas marked as CROUCH.
					// The m_player pointer will be NULL if we're just a common, so this only affects
					// specials and tanks.
					return -1.0f;
				}

				// Bias strongly against trying to walk through breakable walls.
				if ( area->HasAttributes( TerrorNavArea::NAV_BREAKABLEWALL ) )
				{
					range *= 10.0f;
				}

				// add in danger cost of places where other infected have recently died
				// don't add danger cost if a Survivor is in the area - we want to get to them
	// causes stupid climbing choices
	// 			if ( !area->GetPlayerCount( TEAM_SURVIVOR ) )
	// 			{
	// 				range *= area->GetDanger( TEAM_ZOMBIE );
	// 			}
			}

			float cost = range + fromArea->GetCostSoFar();

			// add in cost of teammates in the way
			int nTeammates = area->GetPlayerCount( TEAM_ZOMBIE );
			if ( nTeammates ) 
			{
				// approximate density of teammates based on area

				// degenerate check
				if ( size >= 1.0f )
				{
					// cost is proportional to the density of teammates in this area
					const float costPerFriendPerUnit = 50000.0f;
					cost += costPerFriendPerUnit * (float)nTeammates / size;
				}
			}

			return cost;
		}
		else
		{
			return -1.0f;
		}
	}

private:
	INextBot *m_me;
	CTerrorPlayer *m_player;
	ILocomotion *m_mover;
	float m_climbPreference;
	ZombieClassType m_zombieClass;
};


//----------------------------------------------------------------------------------------------
/**
 * How the Infected chase down their victims
 */
class InfectedChasePath : public DirectChasePath
{
public:

	InfectedChasePath( void ) : DirectChasePath( ChasePath::LEAD_SUBJECT )
	{
	}


	//--------------------------------------------------------------------------------------------------------------
	/**
	 * Given an int, return a deterministic 'noise' value between -1 and 1
	 */
	float Noise( int x ) const
	{
		return cos( (float)x );
	}


	/**
	 * Determine exactly where the path goes between the given two areas
	 * on the path. Return this point in 'crossPos'.
	 */
	virtual void ComputeAreaCrossing( INextBot *bot, const CNavArea *from, const Vector &fromPos, const CNavArea *to, NavDirType dir, Vector *crossPos ) const
	{
		Vector center;
		float halfWidth;
		from->ComputePortal( to, dir, &center, &halfWidth );

		// limit path deviation
		const float maxDeviation = 50.0f;
		if ( halfWidth > maxDeviation )
		{
			halfWidth = maxDeviation;
		}

 		*crossPos = center;

		// if this is a very narrow area, go through the center
		if ( ((TerrorNavArea *)to)->IsBottleneck() )
		{
			return;
		}

		// generate deterministic pseudo-random number that will be the same
		// for each path for this bot
		float rnd = Noise( bot->GetEntity()->entindex() + from->GetID() + to->GetID() );

		// pick "random" place along portal
		float variance = halfWidth - ( bot->GetBodyInterface()->GetHullWidth() / 2.0f );
		if ( variance < 0.0f )
		{
			variance = 0.0f;
		}

		if ( dir == NORTH || dir == SOUTH )
		{
			crossPos->x += rnd * variance;
		}
		else
		{
			crossPos->y += rnd * variance;
		}
	}


	// Return duration this path is valid. Path will become invalid at its earliest opportunity once this duration elapses. Zero = infinite lifetime

// causes too much dithering running back and forth without progressing
// 	virtual float GetLifetime( void ) const
// 	{
// 		return RandomFloat( 2.0f, 3.0f );
// 	}
};

//--------------------------------------------------------------------------------------------------------
inline bool Infected::IsIT( void ) const
{
	return !m_itTimer.IsElapsed();
}


//----------------------------------------------------------------------------------------------
/**
* Try to keep some "personal space" between ourselves and our nearest neighbors
*/
void AvoidNeighbors( Infected *me, CBaseEntity *victim, PathFollower *m_followPath );


#endif // _INFECTED_H_

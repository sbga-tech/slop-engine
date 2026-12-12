// Versioned NextBot event boundary. Only server.dll knows Action<Actor> layouts.
#pragma once

class CBaseEntity;

namespace NextBotHooks
{
constexpr const char *kVersion = "NextBotActionHooks001";

#define NEXTBOT_ACTION_METHODS( X ) \
	X( OnStart ) \
	X( Update ) \
	X( OnEnd ) \
	X( OnSuspend ) \
	X( OnResume ) \
	X( InitialContainedAction ) \
	X( OnLeaveGround ) \
	X( OnLandOnGround ) \
	X( OnContact ) \
	X( OnMoveToSuccess ) \
	X( OnMoveToFailure ) \
	X( OnStuck ) \
	X( OnUnStuck ) \
	X( OnPostureChanged ) \
	X( OnAnimationActivityComplete ) \
	X( OnAnimationActivityInterrupted ) \
	X( OnAnimationEvent ) \
	X( OnIgnite ) \
	X( OnInjured ) \
	X( OnKilled ) \
	X( OnOtherKilled ) \
	X( OnSight ) \
	X( OnLostSight ) \
	X( OnThreatChanged ) \
	X( OnSound ) \
	X( OnSpokeConcept ) \
	X( OnNavAreaChanged ) \
	X( OnModelChanged ) \
	X( OnPickUp ) \
	X( OnDrop ) \
	X( OnShoved ) \
	X( OnBlinded ) \
	X( OnEnteredSpit ) \
	X( OnHitByVomitJar ) \
	X( OnCommandAttack ) \
	X( OnCommandAssault ) \
	X( OnCommandRetreat ) \
	X( OnCommandPause ) \
	X( OnCommandResume ) \
	X( OnCommandString ) \
	X( IsAbleToBlockMovementOf ) \
	X( ShouldPickUp ) \
	X( ShouldHurry ) \
	X( IsHindrance ) \
	X( ShouldRetreat ) \
	X( ShouldAttack ) \
	X( SelectTargetPoint ) \
	X( IsPositionAllowed ) \
	X( QueryCurrentPath ) \
	X( SelectMoreDangerousThreat ) \
	X( OnCommandApproachByEntity ) \
	X( OnCommandApproachByVector ) \
	X( OnActorEmoted ) \
	X( OnTerritoryContested ) \
	X( OnTerritoryCaptured ) \
	X( OnTerritoryLost ) \
	X( OnWeaponFired ) \
	X( OnWin ) \
	X( OnLose )

enum class Method
{
#define NEXTBOT_ENUM( name ) name,
	NEXTBOT_ACTION_METHODS( NEXTBOT_ENUM )
#undef NEXTBOT_ENUM
	Count,
	OnCommandApproach = OnCommandApproachByEntity
};

enum class Kind { Integer, Real, Entity, Address, Position, Text, Action };
struct CArgument
{
	Kind m_Kind;
	union
	{
		int m_Integer;
		float m_Real;
		const void *m_Address;
		const CBaseEntity *m_Entity;
		const float *m_Position;
		const char *m_Text;
	};
};

struct CResult
{
	int m_Type;
	int m_Priority;
	void *m_Action;
	const char *m_Reason;
	const void *m_Address;
	float m_Position[3];
};

struct CState
{
	void *m_Parent, *m_Child, *m_Under, *m_Above;
	bool m_Started, m_Suspended;
};

// Each actor specialization supplies its own operations; a script action is materialized
// only when ownership passes into a concrete behavior tree.
struct COperations
{
	CState ( *m_State )( void * );
	void ( *m_SetFlags )( void *, bool, bool );
	void ( *m_Store )( void *, const CResult & );
	void *( *m_Create )( const char * );
};

struct CInvocation
{
	void *m_Self;
	CBaseEntity *m_Actor;
	const char *m_Name;
	const COperations *m_Ops;
	Method m_Method;
	const CArgument *m_Args;
	int m_Count;
	CResult m_Result;
	bool m_Skip;
	bool m_Post;
	bool m_Override;
};

class IListener
{
public:
	virtual void Before( CInvocation &call ) = 0;
	virtual void After( CInvocation &call, const char *targetName ) = 0;
	virtual void Destroyed( void *action ) = 0;
};

class IActions
{
public:
	virtual void SetListener( IListener *listener ) = 0;
	virtual const char *SaveReason( const char *reason ) = 0;
};
}

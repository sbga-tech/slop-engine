// Included after the two result types. Keep conversion and script dispatch off the no-listener path.
#pragma once
#include "nextbot_actionhooks.h"

namespace NextBotHooks
{
extern IListener *g_Listener;

inline CArgument Arg( int n ) { return { Kind::Integer, { n } }; }
inline CArgument Arg( float n )
{
	CArgument arg = { Kind::Real };
	arg.m_Real = n;
	return arg;
}
inline CArgument Arg( const Vector &v )
{
	CArgument arg = { Kind::Position };
	arg.m_Position = v.Base();
	return arg;
}
inline CArgument Arg( const char *text )
{
	CArgument arg = { Kind::Text };
	arg.m_Text = text;
	return arg;
}
inline CArgument Arg( const CBaseEntity *entity )
{
	CArgument arg = { Kind::Entity };
	arg.m_Entity = entity;
	return arg;
}
inline CArgument Arg( const void *address )
{
	CArgument arg = { Kind::Address };
	arg.m_Address = address;
	return arg;
}
inline CArgument Arg( const CTakeDamageInfo &info ) { return Arg( &info ); }
inline CArgument Arg( const CAI_Concept &concept ) { return Arg( &concept ); }

template <typename Actor>
CArgument Arg( Action<Actor> *action )
{
	CArgument arg = { Kind::Action };
	arg.m_Address = action;
	return arg;
}


template <typename Actor>
struct CAdapter
{
	using A = Action<Actor>;
	class CScriptAction final : public A
	{
	public:
		explicit CScriptAction( const char *name ) : m_Name( "%s", name ) {}
		const char *GetName() const override { return m_Name; }
	private:
		CFmtStrN<32> m_Name;
	};

	static CState State( void *ptr )
	{
		A *a = static_cast<A *>( ptr );
		return { a->m_parent, a->m_child, a->m_buriedUnderMe, a->m_coveringMe, a->m_isStarted, a->m_isSuspended };
	}
	static void SetFlags( void *ptr, bool started, bool suspended )
	{
		A *a = static_cast<A *>( ptr );
		a->m_isStarted = started;
		a->m_isSuspended = suspended;
	}
	static void Store( void *ptr, const CResult &r )
	{
		EventDesiredResult<Actor> result;
		Decode( r, result );
		static_cast<A *>( ptr )->StorePendingEventResult( result, "Actions" );
	}
	static void *Create( const char *name ) { return new CScriptAction( name ); }

	static void Encode( CResult &r, const IActionResult<Actor> &value )
	{
		r.m_Type = value.m_type;
		r.m_Action = value.m_action;
		r.m_Reason = value.m_reason;
	}
	static void Encode( CResult &r, const EventDesiredResult<Actor> &value )
	{
		Encode( r, static_cast<const IActionResult<Actor> &>( value ) );
		r.m_Priority = value.m_priority;
	}
	static void Encode( CResult &r, A *value ) { r.m_Action = value; }
	static void Encode( CResult &r, QueryResultType value ) { r.m_Type = value; }
	static void Encode( CResult &r, const Vector &value ) { value.CopyToArray( r.m_Position ); }
	static void Encode( CResult &r, const void *value ) { r.m_Address = value; }

	static void Decode( const CResult &r, IActionResult<Actor> &value )
	{
		value.m_type = static_cast<ActionResultType>( r.m_Type );
		value.m_reason = r.m_Reason;
		value.m_action = static_cast<A *>( r.m_Action );
	}
	static void Decode( const CResult &r, EventDesiredResult<Actor> &value )
	{
		Decode( r, static_cast<IActionResult<Actor> &>( value ) );
		value.m_priority = static_cast<EventResultPriorityType>( r.m_Priority );
	}
	static void Decode( const CResult &r, A *&value ) { value = static_cast<A *>( r.m_Action ); }
	static void Decode( const CResult &r, QueryResultType &value ) { value = static_cast<QueryResultType>( r.m_Type ); }
	static void Decode( const CResult &r, Vector &value )
	{
		value.Init( r.m_Position[0], r.m_Position[1], r.m_Position[2] );
	}
	static void Decode( const CResult &r, const Path *&value ) { value = static_cast<const Path *>( r.m_Address ); }
	static void Decode( const CResult &r, CBaseCombatCharacter *&value )
	{
		value = static_cast<CBaseCombatCharacter *>( const_cast<void *>( r.m_Address ) );
	}

	static void Discard( A *target, const CInvocation &call )
	{
		if ( target && target != call.m_Result.m_Action && target != call.m_Self && !target->m_isStarted )
			delete target;
	}

	template <typename F, typename R>
	static R Run( CInvocation &call, F original, R * )
	{
		if ( !call.m_Skip )
		{
			CResult result = {};
			Encode( result, original() );
			if ( !call.m_Override )
				call.m_Result = result;
			else
				Discard( static_cast<A *>( result.m_Action ), call );
		}
		auto *target = static_cast<A *>( call.m_Result.m_Action );
		// Register even unobserved targets before OnSuspend/OnEnd receives the next action.
		if ( target || call.m_Post )
			g_Listener->After( call, target ? target->GetName() : nullptr );
		// A discarded transition owns its not-yet-started action, not the current tree.
		Discard( target, call );
		R value;
		Decode( call.m_Result, value );
		return value;
	}
	template <typename F>
	static void Run( CInvocation &call, F original, void * )
	{
		if ( !call.m_Skip )
			original();
		if ( call.m_Post )
			g_Listener->After( call, nullptr );
	}

	static const COperations s_Ops;
	template <typename F, typename T, typename... Args>
	static NOINLINE auto Dispatch( A *self, Method method, F original, T *actor, const Args &...args )
		-> decltype( original() )
	{
		CArgument input[] = { Arg( static_cast<const void *>( actor ) ), Arg( args )... };
		if ( method == Method::OnCommandApproach && sizeof...( args ) == 2 )
			method = Method::OnCommandApproachByVector;
		const bool query = method >= Method::ShouldPickUp && method <= Method::SelectMoreDangerousThreat;
		CInvocation call = { self, self->m_actor, self->GetName(), &s_Ops, method, input + !query,
							 int( sizeof...( args ) ) + query, {} };
		call.m_Result.m_Priority = RESULT_TRY;
		if ( !call.m_Actor )
			return original();
		g_Listener->Before( call );
		return Run( call, original, static_cast<decltype( original() ) *>( nullptr ) );
	}
};

template <typename Actor>
const COperations CAdapter<Actor>::s_Ops = { State, SetFlags, Store, Create };
}

#define NEXTBOT_CALL( self, method, ... ) \
	( !NextBotHooks::g_Listener ? ( self )->method( __VA_ARGS__ ) : \
		NextBotHooks::CAdapter<Actor>::Dispatch( self, NextBotHooks::Method::method, \
			[&] { return ( self )->method( __VA_ARGS__ ); }, __VA_ARGS__ ) )

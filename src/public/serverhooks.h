// Direct server extension points. Each module owns its slots; the bridge owns listener fan-out.
#pragma once

#include "tier1/interface.h"
#include "tier1/utlvector.h"
#include "soundflags.h"
#include "engine/iserverplugin.h"

class SendProp;
struct datamap_t;
class CUserCmd;
class CBaseEntity;
class CCommand;
class CGlobalVars;
class ConCommand;
class IGameEvent;
class IRecipientFilter;
class SendTable;
class Vector;
class bf_write;
struct CSoundParameters;
struct edict_t;

namespace ServerHooks
{
// Call state is per invocation, including nested dispatch. Skip still runs post. An override
// survives the original call; m_Original is only meaningful in post when !m_Skip.
template <typename R>
struct CCall
{
	bool m_Skip = false;
	bool m_Overridden = false;
	R m_Result{};
	R m_Original{};

	void Override( R value )
	{
		m_Result = value;
		m_Overridden = true;
	}

	template <typename F>
	void Run( F &original )
	{
		m_Original = original();
	}

	R Result() const { return m_Overridden ? m_Result : m_Original; }
};

template <>
struct CCall<void>
{
	bool m_Skip = false;

	template <typename F>
	void Run( F &original )
	{
		original();
	}

	void Result() const {}
};

// Slots are installed during DLLInit and cleared during DLLShutdown, outside simulation.
// Arguments alias the locals captured by the original. Pointer parameters can be redirected.
template <typename R, typename... Args>
struct CPoint
{
	using Callback = void ( * )( CCall<R> &, Args &... );
	struct CListener
	{
		Callback m_Pre;
		Callback m_Post;
	};
	const CListener *m_Listener = nullptr;

	template <typename F>
	FORCEINLINE R Invoke( F original, Args &...args ) const
	{
		if ( !m_Listener )
			return original();
		return Dispatch( original, args... );
	}

private:
	template <typename F>
	NOINLINE R Dispatch( F &original, Args &...args ) const
	{
		CCall<R> call;
		if ( m_Listener->m_Pre )
			m_Listener->m_Pre( call, args... );
		if ( !call.m_Skip )
			call.Run( original );
		if ( m_Listener->m_Post )
			m_Listener->m_Post( call, args... );
		return call.Result();
	}
};

// Server owns entity pointers. Only this invocation may access the payload.
struct CEntityEvent
{
	CBaseEntity *m_Entity;
	CBaseEntity *m_Other = nullptr;
	CBaseEntity *m_Caller = nullptr;
	int m_Value = 0;
	int m_Extra = 0;
	float m_Amount = 0;
	int m_DamageType = 0;
	int m_Custom = 0;
	Vector *m_Force = nullptr;
	Vector *m_Position = nullptr;
	CBaseEntity *m_Weapon = nullptr;
	const char *m_Name = nullptr;
};

struct CEntityPoints
{
	CPoint<int, CEntityEvent> m_EndTouch;
	CPoint<int, CEntityEvent> m_FireBullets;
	CPoint<int, CEntityEvent> m_GetMaxHealth;
	CPoint<int, CEntityEvent> m_GroundEntChanged;
	CPoint<int, CEntityEvent> m_OnTakeDamage;
	CPoint<int, CEntityEvent> m_OnTakeDamageAlive;
	CPoint<int, CEntityEvent> m_PreThink;
	CPoint<int, CEntityEvent> m_PostThink;
	CPoint<int, CEntityEvent> m_Reload;
	CPoint<int, CEntityEvent> m_SetTransmit;
	CPoint<int, CEntityEvent> m_Spawn;
	CPoint<int, CEntityEvent> m_StartTouch;
	CPoint<int, CEntityEvent> m_Think;
	CPoint<int, CEntityEvent> m_Touch;
	CPoint<int, CEntityEvent> m_TraceAttack;
	CPoint<int, CEntityEvent> m_Use;
	CPoint<int, CEntityEvent> m_VPhysicsUpdate;
	CPoint<int, CEntityEvent> m_WeaponCanSwitchTo;
	CPoint<int, CEntityEvent> m_WeaponCanUse;
	CPoint<int, CEntityEvent> m_WeaponDrop;
	CPoint<int, CEntityEvent> m_WeaponEquip;
	CPoint<int, CEntityEvent> m_WeaponSwitch;
	CPoint<int, CEntityEvent> m_ShouldCollide;
	CPoint<int, CEntityEvent> m_Blocked;
	CPoint<int, CEntityEvent> m_Created;
	CPoint<int, CEntityEvent> m_Deleted;
	CPoint<int, CEntityEvent> m_FireOutput;
	CPoint<const char *> m_GetGameDescription;
	CPoint<void, CBaseEntity *, CUserCmd *> m_PlayerRunCmd;
};

// Implemented in server.dll, so all virtual dispatch and field access use its own headers.
struct CEntityAPI
{
	int ( *Index )( CBaseEntity * );
	CBaseEntity *( *Entity )( int );
	void ( *Teleport )( CBaseEntity *, const Vector *, const Vector *, const Vector * );
	CBaseEntity *( *Give )( CBaseEntity *, const char *, int );
	void ( *Model )( CBaseEntity *, const char * );
	void ( *Damage )( CEntityEvent &, bool );
	bool ( *Drop )( CBaseEntity *, CBaseEntity *, const Vector *, const Vector * );
	bool ( *Input )( CEntityEvent &, int, const void * );
	void ( *Output )( CEntityEvent & );
	CBaseEntity *( *Create )( const char * );
	bool ( *Spawn )( CBaseEntity * );
	bool ( *KeyValue )( CBaseEntity *, const char *, const char * );
	CBaseEntity *( *Slot )( CBaseEntity *, int );
	bool ( *RemoveItem )( CBaseEntity *, CBaseEntity * );
	void ( *Equip )( CBaseEntity *, CBaseEntity * );
	void ( *Ignite )( CBaseEntity *, float, bool, float, bool );
	void ( *Extinguish )( CBaseEntity * );
	void ( *Slay )( CBaseEntity *, bool, bool );
	bool ( *Eye )( CBaseEntity *, Vector *, bool );
	void ( *Team )( CBaseEntity *, int );
	void *( *TempEntity )( const char *, SendTable **, int * );
	datamap_t *( *DataMap )( CBaseEntity * );
	const char *( *ClassName )( CBaseEntity * );
	int ( *VectorOffset )( const SendProp * );
	bool ( *Alive )( CBaseEntity * );
	void *( *Rules )();
	CBaseEntity *( *Resource )();
	int ( *TeamCount )();
	CBaseEntity *( *TeamEntity )( int );
	const char *( *TeamName )( int );
	int ( *TeamScore )( int );
	void ( *SetScore )( int, int );
	int ( *TeamSize )( int );
	void ( *Activate )( CBaseEntity * );
	void ( *CollisionGroup )( CBaseEntity *, int );
	void ( *CollisionChanged )( CBaseEntity * );
	void ( *Owner )( CBaseEntity *, CBaseEntity * );
	int ( *Ammo )( CBaseEntity *, int, int, bool );
	int ( *Attachment )( CBaseEntity *, const char * );
	bool ( *AttachmentPos )( CBaseEntity *, int, Vector *, Vector * );
	bool ( *PrecacheScript )( const char * );
	bool ( *SoundParams )( const char *, CSoundParameters * );
	void ( *UserCmd )( CUserCmd *, int *, float *, bool );
};

struct CGamePoints
{
	CPoint<void, bool> m_GameFrame;
	CPoint<bool, const char *, const char *, const char *, const char *, bool, bool> m_LevelInit;
	CPoint<void> m_LevelShutdown;
	CPoint<void, edict_t *, int, int> m_ServerActivate;
	CPoint<bool, edict_t *, const char *, const char *, char *, int> m_ClientConnect;
	CPoint<void, edict_t *, const char *> m_ClientPutInServer;
	CPoint<void, edict_t *> m_ClientDisconnect;
	CPoint<void, edict_t *, const CCommand *> m_ClientCommand;
	CPoint<void, edict_t *> m_ClientSettingsChanged;
	CPoint<void, int> m_SetCommandClient;
	CPoint<void, bool> m_Think;
	CPoint<void, bool> m_ServerHibernationUpdate;
	CPoint<void, edict_t *, KeyValues *> m_ClientCommandKeyValues;
	CPoint<void, QueryCvarCookie_t, edict_t *, EQueryCvarValueStatus, const char *, const char *> m_QueryFinished;
	CEntityPoints m_Entities;
	CEntityAPI m_API;
	CPoint<int, CEntityEvent> m_PassServerEntityFilter;
	CPoint<int, CEntityEvent> m_PhysicsPair;
	CPoint<bool, int, const char *> m_CastVote;
	CPoint<bool> m_BlockGameVote;
	CPoint<bool> m_ResolveBotCollision;
};

#define SERVER_ENGINE_POINTS_VERSION "ServerEnginePoints001"
struct CEnginePoints
{
	CPoint<void, ConCommand *, const CCommand *> m_Dispatch;
	// FireEvent consumes its event. Pre must copy it for post, and free it on skip or replacement.
	CPoint<bool, IGameEvent *, bool> m_FireEvent;
	CPoint<bf_write *, IRecipientFilter *, int, const char *> m_UserMessageBegin;
	CPoint<void> m_MessageEnd;
	CPoint<int, IRecipientFilter *, int, int, const char *, unsigned int, const char *, float, soundlevel_t,
		int, int, int, const Vector *, const Vector *, CUtlVector<Vector> *, bool, float, int,
		const CSoundParameters *> m_EmitSound;
	CPoint<bool, int, int, bool> m_SetClientListening;
	CPoint<void, IRecipientFilter *, float, const void *, const SendTable *, int> m_PlaybackTempEntity;
	CPoint<void, const char *, const char *> m_ChangeLevel;
	CPoint<const char *> m_GetMapEntitiesString;
	CPoint<void, edict_t *, const char *> m_ClientPrintf;
	CPoint<void, const char *> m_LogPrint;
	CPoint<void, edict_t *, DIALOG_TYPE, KeyValues *, IServerPluginCallbacks *> m_CreateMessage;
	CPoint<void, const char *, bf_write *, int> m_WriteBaselines;
	CPoint<void, edict_t *> m_ClientVoice;
	CPoint<void, edict_t *, const char *> m_SendClientCommand;
	CPoint<void, int, Vector *, const char *, float, soundlevel_t, int, int, float> m_AmbientSound;
	CPoint<bool, void *, const char *, unsigned int> m_SendFile;
	CPoint<bool, void *, const char *> m_ReceiveFile;
};

#define SERVER_CLIENT_API_VERSION "ServerClientAPI001"
struct CClientAPI
{
	void ( *ClientInfo )( int, const char *, const char * );
	void ( *ClientState )( int, bool );
	void ( *Stats )( float &, float & );
	unsigned int ( *CustomFile )( int, int );
};

#define SERVER_BRIDGE_VERSION "ServerBridge002"
class IServerBridge
{
public:
	virtual bool Load( CreateInterfaceFn engineFactory, CreateInterfaceFn gameFactory, CGlobalVars *pGlobals,
		const char *pRoot, CGamePoints &game, CEnginePoints &engine ) = 0;
	virtual void Unload() = 0;
};
}

extern ServerHooks::CEnginePoints g_ServerEnginePoints;

extern ServerHooks::CGamePoints g_ServerGamePoints;

namespace ServerHooks
{
// One intrusive list per DLL. Static construction links points before the bridge loads;
// the simulation thread owns listeners. No lookup or frame materialization on the cold path.
enum class Type : unsigned char
{
	Void, Bool, Int, Float, Entity, Address, String, Triple, Object
};

enum class Pass : unsigned char
{
	Value, Pointer, Reference, ConstReference
};

struct CParameter
{
	Type m_Type;
	Pass m_Pass = Pass::Value;
};

struct CNamedPoint;
struct CFrame
{
	const void *m_This;
	void **m_Args;
	void *m_Result;
	bool m_Skip = false;
	bool m_Override = false;
};

inline CNamedPoint *&Registry()
{
	static CNamedPoint *head;
	return head;
}

struct CNamedPoint
{
	using Callback = void ( * )( CNamedPoint &, CFrame &, bool );
	const char *m_Name;
	Type m_This;
	Type m_Return;
	int m_Count;
	CParameter m_Params[8];
	CNamedPoint *m_Next;
	Callback m_Listener = nullptr;

	template <typename... Params>
	CNamedPoint( const char *name, Type receiver, Type result, Params... params )
		: m_Name( name ), m_This( receiver ), m_Return( result ), m_Count( sizeof...( Params ) ),
		  m_Params{ params... }, m_Next( Registry() )
	{
		Registry() = this;
	}

	template <typename F, typename... Args>
	FORCEINLINE auto Invoke( F original, const void *receiver, Args &...args ) -> decltype( original() )
	{
		if ( !m_Listener )
			return original();
		return Dispatch<decltype( original() )>( original, receiver, args... );
	}

private:
	template <typename R>
	struct CResult
	{
		R m_Value{};
		void *Data() { return &m_Value; }
		template <typename F>
		void Run( F &original, bool keep )
		{
			R value = original();
			if ( !keep )
				m_Value = value;
		}
		R Get() const { return m_Value; }
	};

	template <typename R, typename F, typename... Args>
	__declspec( noinline ) R Dispatch( F &original, const void *receiver, Args &...args )
	{
		Assert( m_Count == sizeof...( Args ) );
		void *argv[] = { const_cast<void *>( static_cast<const void *>( &args ) )..., nullptr };
		CResult<R> result;
		CFrame frame{ receiver, argv, result.Data() };
		Callback listener = m_Listener;
		listener( *this, frame, false );
		if ( !frame.m_Skip )
			result.Run( original, frame.m_Override );
		listener( *this, frame, true );
		return result.Get();
	}
};

template <>
struct CNamedPoint::CResult<void>
{
	void *Data() { return nullptr; }
	template <typename F>
	void Run( F &original, bool ) { original(); }
	void Get() const {}
};
}

// Export once in each participating DLL. The registry's lifetime is the module's lifetime.
#define EXPORT_SERVER_REGISTRY() \
	DLL_EXPORT ServerHooks::CNamedPoint *ServerRegistry001() { return ServerHooks::Registry(); }

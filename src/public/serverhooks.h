// Direct server extension points. Each module owns its slots; the bridge owns listener fan-out.
#pragma once

#include "tier1/interface.h"
#include "tier1/utlvector.h"
#include "soundflags.h"
#include "engine/iserverplugin.h"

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
};

#define SERVER_BRIDGE_VERSION "ServerBridge001"
class IServerBridge
{
public:
	virtual bool Load( CreateInterfaceFn engineFactory, CreateInterfaceFn gameFactory, CGlobalVars *pGlobals,
		const char *pRoot, CGamePoints &game, CEnginePoints &engine ) = 0;
	virtual void Unload() = 0;
};
}

extern ServerHooks::CEnginePoints g_ServerEnginePoints;

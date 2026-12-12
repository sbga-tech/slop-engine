// Direct calls stay in server.dll, including virtual dispatch and variant conversion.
#include "dt_utlvector_send.h"
#include "player_resource.h"
#include "team.h"
#include "usercmd.h"
#include "basetempentity.h"
#include "basecombatweapon_shared.h"

static void InstallEntityAPI( ServerHooks::CEntityAPI &api )
{
	using ServerHooks::CEntityEvent;
	api.Index = []( CBaseEntity *p ) { return p ? p->GetRefEHandle().GetEntryIndex() : -1; };
	api.Entity = []( int i ) -> CBaseEntity * {
		if ( i < 0 || i >= NUM_ENT_ENTRIES )
			return nullptr;
		auto *p = static_cast<IServerUnknown *>( gEntList.LookupEntityByNetworkIndex( i ) );
		return p ? p->GetBaseEntity() : nullptr;
	};
	api.Teleport = []( CBaseEntity *p, const Vector *pos, const Vector *angles, const Vector *vel ) {
		QAngle a;
		if ( angles )
			a.Init( angles->x, angles->y, angles->z );
		p->Teleport( pos, angles ? &a : nullptr, vel );
	};
	api.Give = []( CBaseEntity *p, const char *name, int subtype ) {
		return ToBasePlayer( p )->GiveNamedItem( name, subtype );
	};
	api.Model = []( CBaseEntity *p, const char *name ) { p->SetModel( name ); };
	api.Damage = []( CEntityEvent &e, bool bypass ) {
		CTakeDamageInfo info( e.m_Caller, e.m_Other, e.m_Weapon, *e.m_Force, *e.m_Position, e.m_Amount, e.m_DamageType );
		if ( bypass )
			e.m_Entity->OnTakeDamage( info );
		else
			e.m_Entity->TakeDamage( info );
	};
	api.Drop = []( CBaseEntity *p, CBaseEntity *item, const Vector *pos, const Vector *vel ) {
		auto *weapon = item->MyCombatWeaponPointer();
		if ( !weapon || weapon->GetOwner() != p )
			return false;
		ToBasePlayer( p )->Weapon_Drop( weapon, pos, vel );
		return true;
	};
	api.Input = []( CEntityEvent &e, int type, const void *value ) {
		variant_t v;
		switch ( type )
		{
		case FIELD_BOOLEAN: v.SetBool( *static_cast<const int *>( value ) != 0 ); break;
		case FIELD_INTEGER: v.SetInt( *static_cast<const int *>( value ) ); break;
		case FIELD_FLOAT: v.SetFloat( *static_cast<const float *>( value ) ); break;
		case FIELD_COLOR32: v.SetColor32( *static_cast<const color32 *>( value ) ); break;
		case FIELD_VECTOR: v.SetVector3D( *static_cast<const Vector *>( value ) ); break;
		case FIELD_STRING: v.SetString( AllocPooledString( static_cast<const char *>( value ) ) ); break;
		case FIELD_EHANDLE: v.SetEntity( e.m_Weapon ); break;
		}
		return e.m_Entity->AcceptInput( e.m_Name, e.m_Other, e.m_Caller, v, e.m_Value );
	};
	api.Output = []( CEntityEvent &e ) {
		e.m_Entity->FireNamedOutput( e.m_Name, variant_t(), e.m_Other, e.m_Entity, e.m_Amount );
	};
	api.Create = []( const char *name ) { return CreateEntityByName( name ); };
	api.Spawn = []( CBaseEntity *p ) { return DispatchSpawn( p ) >= 0; };
	api.KeyValue = []( CBaseEntity *p, const char *k, const char *v ) { return p->KeyValue( k, v ); };
	api.Slot = []( CBaseEntity *p, int slot ) -> CBaseEntity * { return ToBasePlayer( p )->Weapon_GetSlot( slot ); };
	api.RemoveItem = []( CBaseEntity *p, CBaseEntity *item ) {
		auto *weapon = item->MyCombatWeaponPointer();
		return weapon && ToBasePlayer( p )->RemovePlayerItem( weapon );
	};
	api.Equip = []( CBaseEntity *p, CBaseEntity *item ) {
		if ( auto *weapon = item->MyCombatWeaponPointer() )
			ToBasePlayer( p )->Weapon_Equip( weapon );
	};
	api.Ignite = []( CBaseEntity *p, float duration, bool npc, float size, bool designer ) {
		if ( auto *anim = p->GetBaseAnimating() )
			anim->Ignite( duration, npc, size, designer );
	};
	api.Extinguish = []( CBaseEntity *p ) {
		if ( auto *anim = p->GetBaseAnimating() )
			anim->Extinguish();
	};
	api.Slay = []( CBaseEntity *p, bool explode, bool force ) { ToBasePlayer( p )->CommitSuicide( explode, force ); };
	api.Eye = []( CBaseEntity *p, Vector *out, bool angles ) {
		if ( angles )
		{
			const QAngle &a = p->EyeAngles();
			out->Init( a.x, a.y, a.z );
		}
		else
			*out = p->EyePosition();
		return true;
	};
	api.Team = []( CBaseEntity *p, int team ) { p->ChangeTeam( team ); };
	api.DataMap = []( CBaseEntity *p ) { return p->GetDataDescMap(); };
	api.ClassName = []( CBaseEntity *p ) { return p->GetClassname(); };
	api.VectorOffset = SendPropUtlVector_GetOffset;
	api.Alive = []( CBaseEntity *p ) { return p->m_lifeState == LIFE_ALIVE; };
	api.Rules = []() -> void * { return GameRules(); };
	api.Resource = []() -> CBaseEntity * { return g_pPlayerResource; };
	api.TeamCount = GetNumberOfTeams;
	api.TeamEntity = []( int i ) -> CBaseEntity * { return GetGlobalTeam( i ); };
	api.TeamName = []( int i ) { return GetGlobalTeam( i )->GetName(); };
	api.TeamScore = []( int i ) { return GetGlobalTeam( i )->GetScore(); };
	api.SetScore = []( int i, int value ) { GetGlobalTeam( i )->SetScore( value ); };
	api.TeamSize = []( int i ) { return GetGlobalTeam( i )->GetNumPlayers(); };
	api.Activate = []( CBaseEntity *p ) { p->Activate(); };
	api.CollisionGroup = []( CBaseEntity *p, int group ) { p->SetCollisionGroup( group ); };
	api.CollisionChanged = []( CBaseEntity *p ) { p->CollisionRulesChanged(); };
	api.Owner = []( CBaseEntity *p, CBaseEntity *owner ) { p->SetOwnerEntity( owner ); };
	api.Ammo = []( CBaseEntity *p, int count, int type, bool silent ) {
		return ToBasePlayer( p )->GiveAmmo( count, type, silent );
	};
	api.Attachment = []( CBaseEntity *p, const char *name ) {
		auto *anim = p->GetBaseAnimating();
		return anim ? anim->LookupAttachment( name ) : 0;
	};
	api.AttachmentPos = []( CBaseEntity *p, int id, Vector *pos, Vector *angles ) {
		auto *anim = p->GetBaseAnimating();
		QAngle a;
		if ( !anim || !anim->GetAttachment( id, *pos, a ) )
			return false;
		angles->Init( a.x, a.y, a.z );
		return true;
	};
	api.PrecacheScript = []( const char *name ) {
		return CBaseEntity::PrecacheScriptSound( name ) != SOUNDEMITTER_INVALID_HANDLE;
	};
	api.SoundParams = []( const char *name, CSoundParameters *params ) {
		return CBaseEntity::GetParametersForSound( name, *params, nullptr );
	};
	api.UserCmd = []( CUserCmd *cmd, int *data, float *vectors, bool apply ) {
		if ( apply )
		{
			cmd->buttons = data[0];
			cmd->impulse = static_cast<byte>( data[1] );
			cmd->weaponselect = data[2];
			cmd->weaponsubtype = data[3];
			cmd->command_number = data[4];
			cmd->tick_count = data[5];
			cmd->random_seed = data[6];
			cmd->mousedx = static_cast<short>( data[7] );
			cmd->mousedy = static_cast<short>( data[8] );
			cmd->forwardmove = vectors[0];
			cmd->sidemove = vectors[1];
			cmd->upmove = vectors[2];
			cmd->viewangles.Init( vectors[3], vectors[4], vectors[5] );
		}
		else
		{
			data[0] = cmd->buttons;
			data[1] = cmd->impulse;
			data[2] = cmd->weaponselect;
			data[3] = cmd->weaponsubtype;
			data[4] = cmd->command_number;
			data[5] = cmd->tick_count;
			data[6] = cmd->random_seed;
			data[7] = cmd->mousedx;
			data[8] = cmd->mousedy;
			vectors[0] = cmd->forwardmove;
			vectors[1] = cmd->sidemove;
			vectors[2] = cmd->upmove;
			vectors[3] = cmd->viewangles.x;
			vectors[4] = cmd->viewangles.y;
			vectors[5] = cmd->viewangles.z;
		}
	};
	api.TempEntity = []( const char *name, SendTable **table, int *id ) -> void * {
		for ( auto *p = CBaseTempEntity::GetList(); p; p = p->GetNext() )
		{
			if ( !V_stricmp( p->GetName(), name ) )
			{
				*table = p->GetServerClass()->m_pTable;
				*id = p->GetServerClass()->m_ClassID;
				return p;
			}
		}
		return nullptr;
	};
}

// Compile, but never ship or run, this server header view with the Win32 compiler.
// gameinterface.h normally instantiates a registration object in every TU. This
// view needs the class declaration, not registration or server implementations.
#include "tier1/interface.h"
#undef EXPOSE_SINGLE_INTERFACE
#define EXPOSE_SINGLE_INTERFACE( type, interfaceType, version )
#include "cbase.h"
#include "terrorplayer.h"
#include "terrorplayeranimstate.h"
#include "zombiemanager.h"
#include "director_versus.h"
#include "director_scavenge.h"
#include "director_survival.h"
#include "director_scriptedevents.h"
#include "terrorgamerules.h"
#include "ammodef.h"
#include "weapons/terrorweapon.h"
#include "weapons/meleeweaponinfo.h"
#include "gamemovement.h"
#include "usercmd.h"
#include "effects/inferno.h"
#include "survivorbot/survivorbot.h"
#include "zombieplayerbot/tank/tank.h"
#include "zombieplayerbot/boomer/boomer.h"
#include "zombieplayerbot/smoker/smoker.h"
#include "zombieplayerbot/hunter/hunter.h"
#include "zombieplayerbot/charger/charger.h"
#include "zombieplayerbot/spitter/spitter.h"
#include "zombieplayerbot/jockey/jockey.h"
#include "zombiebot/infected/infectedshoved.h"
#include "basegrenade_shared.h"
#include "world.h"

static_assert( sizeof( void * ) == 4 );

// sizeof alone can be folded before CodeView emission. Make every root reachable
// from a function signature retained by the linker. Nothing is constructed.
struct CLayoutRoots
{
	NavAreaVector areas;
	TerrorNavArea area;
	TerrorNavMesh mesh;
	NavConnect connection;
	CNavLadder ladder;
	CDirector director;
	CDirectorScavengeMode scavenge;
	CDirectorVersusMode versus;
	CDirectorSurvivalMode survival;
	CDirectorScriptedEventManager events;
	ZombieManager zombies;
	CTerrorGameRules rules;
	ScriptVariant_t variant;
	CGameTrace trace;
	CTerrorPlayer player;
	CTerrorPlayerAnimState animation;
	CWorld *world;
	IVEngineServer *engine;
	CAmmoDef ammo;
	ConVar variable;
	CGameMovement *movement;
	CUserCmd command;
	CTerrorWeaponInfo weapon;
	CMeleeWeaponInfo melee;
	CInferno inferno;
	CBaseGrenade grenade;
	InfectedShoved shoved;
};

extern "C" __declspec( dllexport ) int LayoutSize( CLayoutRoots *roots )
{
	return sizeof( *roots );
}

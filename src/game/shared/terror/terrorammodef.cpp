//--------------------------------------------------------------------------------------------------------
// TerrorAmmoDef.cpp
// Copyright (c) 2008 Turtle Rock Studios, Inc. - All Rights Reserved

#include "cbase.h"
#include "terrorammodef.h"
#include "terrorshared.h"
#ifdef CLIENT_DLL
#include "clientterrorplayer.h"
#else
#include "terrorplayer.h"
#endif

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//--------------------------------------------------------------------------------------------------------
ConVar ammo_pistol_max( "ammo_pistol_max", "-2", FCVAR_REPLICATED );
ConVar ammo_assaultrifle_max( "ammo_assaultrifle_max", "360", FCVAR_REPLICATED );
ConVar ammo_huntingrifle_max( "ammo_huntingrifle_max", "150", FCVAR_REPLICATED );
ConVar ammo_sniperrifle_max( "ammo_sniperrifle_max", "180", FCVAR_REPLICATED );
ConVar ammo_minigun_max( "ammo_minigun_max", "800", FCVAR_REPLICATED );
ConVar ammo_smg_max( "ammo_smg_max", "650", FCVAR_REPLICATED );
ConVar ammo_shotgun_max( "ammo_shotgun_max", "56", FCVAR_REPLICATED );
ConVar ammo_autoshotgun_max( "ammo_autoshotgun_max", "90", FCVAR_REPLICATED );
ConVar ammo_pipebomb_max( "ammo_pipebomb_max", "1", FCVAR_REPLICATED );
ConVar ammo_molotov_max( "ammo_molotov_max", "1", FCVAR_REPLICATED );
ConVar ammo_vomitjar_max( "ammo_vomitjar_max", "1", FCVAR_REPLICATED );
ConVar ammo_painpills_max( "ammo_painpills_max", "1", FCVAR_REPLICATED );
ConVar ammo_firstaid_max( "ammo_firstaid_max", "-1", FCVAR_REPLICATED );
ConVar ammo_turret_max( "ammo_turret_max", "300", FCVAR_REPLICATED );
ConVar ammo_grenadelauncher_max( "ammo_grenadelauncher_max", "30", FCVAR_REPLICATED );
ConVar ammo_ammo_pack_max( "ammo_ammo_pack_max", "1", FCVAR_REPLICATED );
ConVar ammo_adrenaline_max( "ammo_adrenaline_max", "1", FCVAR_REPLICATED );
ConVar ammo_chainsaw_max( "ammo_chainsaw_max", "20", FCVAR_REPLICATED );
ConVar ammo_m60_max( "ammo_m60_max", "0", FCVAR_REPLICATED );

//--------------------------------------------------------------------------------------------------------
static CAmmoDef ammoDef;
CAmmoDef* GetAmmoDef()
{
	return &ammoDef;
}

//
// All the client .dll version does is add the types in Init() and then it can go away.
//
class CTerrorAmmoDefSystem : public CAutoGameSystemPerFrame
{
	typedef CAutoGameSystemPerFrame BaseClass;
public:
	CTerrorAmmoDefSystem() : BaseClass( "CTerrorAmmoDefSystem" )
	{
	}

	virtual bool Init()
	{
		// The bigger guns get DMG_DISMEMBER, which controls shooting limbs off of the infected horde.
		ammoDef.AddAmmoType( AMMO_TYPE_PISTOL,			DMG_BULLET, TRACER_LINE, 0, 0, "ammo_pistol_max",		2400, 0, 10, 14 ); // weapon_pistol
		ammoDef.AddAmmoType( AMMO_TYPE_PISTOL_MAGNUM,	DMG_BULLET | DMG_DISMEMBER, TRACER_LINE, 0, 0, "ammo_pistol_max", 2400, AMMO_ONE_SHOT_COMMON_ALWAYS, 10, 14 ); // weapon_pistol_magnum, dismember + must one-shot commons
		ammoDef.AddAmmoType( AMMO_TYPE_ASSAULTRIFLE,	DMG_BULLET | DMG_DISMEMBER, TRACER_LINE, 0, 0, "ammo_assaultrifle_max",	2400, 0, 10, 14 ); // weapon rifle
		ammoDef.AddAmmoType( AMMO_TYPE_MINIGUN,			DMG_BULLET | DMG_DISMEMBER | DMG_FULLGIB, TRACER_LINE, 0, 0, "ammo_minigun_max", 2400, 0, 10, 14 ); // weapon machinegun
		ammoDef.AddAmmoType( AMMO_TYPE_SMG,				DMG_BULLET, TRACER_LINE, 0, 0, "ammo_smg_max",		2000, 0, 5, 10 ); // weapon smg
		ammoDef.AddAmmoType( AMMO_TYPE_M60,				DMG_BULLET | DMG_DISMEMBER | DMG_FULLGIB, TRACER_LINE, 0, 0, "ammo_m60_max",	2400, 0, 10, 14 ); // weapon rifle

		// TERROR: More push to the buckshot
		// Note that you need to keep Bullet even if adding specific type, because there are places that assume
		// you are a bullet, a blast, or melee.
		ammoDef.AddAmmoType( AMMO_TYPE_SHOTGUN,			DMG_BULLET | DMG_BUCKSHOT | DMG_DISMEMBER, TRACER_LINE, 0, 0, "ammo_shotgun_max", 800,  0, 3, 6 ); // weapon pumpshotgun, weapon shotgun_chrome
		ammoDef.AddAmmoType( AMMO_TYPE_AUTOSHOTGUN,		DMG_BULLET | DMG_BUCKSHOT | DMG_DISMEMBER, TRACER_LINE, 0, 0, "ammo_autoshotgun_max", 800,  0, 3, 6 ); // autoshotgun, shotgun_spas

		ammoDef.AddAmmoType( AMMO_TYPE_HUNTINGRIFLE,	DMG_BULLET | DMG_DISMEMBER, TRACER_LINE, 0, 0, "ammo_huntingrifle_max",	2400, AMMO_ONE_SHOT_COMMON_EXCEPT_REALISM, 10, 14 ); // weapon hunting rifle
		ammoDef.AddAmmoType( AMMO_TYPE_SNIPERRIFLE,		DMG_BULLET | DMG_DISMEMBER, TRACER_LINE, 0, 0, "ammo_sniperrifle_max",	2400, AMMO_ONE_SHOT_COMMON_EXCEPT_REALISM, 10, 14 ); // sniper_military, higher clip, so more ammo

		ammoDef.AddAmmoType( AMMO_TYPE_TURRET,			DMG_BULLET, TRACER_LINE, 0, 0, "ammo_turret_max",		2400, 0, 10, 14 ); // turrets

		ammoDef.AddAmmoType( AMMO_TYPE_PIPEBOMB,		DMG_BLAST,	TRACER_LINE, 0, 0,	"ammo_pipebomb_max", 1, 0 );
		ammoDef.AddAmmoType( AMMO_TYPE_MOLOTOV,			DMG_BLAST,	TRACER_LINE, 0, 0,	"ammo_molotov_max", 1, 0 );
		ammoDef.AddAmmoType( AMMO_TYPE_VOMITJAR,		DMG_BLAST,	TRACER_LINE, 0, 0,	"ammo_vomitjar_max", 1, 0 );

		ammoDef.AddAmmoType( AMMO_TYPE_PAINPILLS,		0,			TRACER_LINE, 0,	0,	"ammo_painpills_max", 1, 0 );
		ammoDef.AddAmmoType( AMMO_TYPE_FIRSTAID,		0,			TRACER_LINE, 0, 0,	"ammo_firstaid_max", 1, 0 );

		ammoDef.AddAmmoType( AMMO_TYPE_GRENADELAUNCHER, DMG_BLAST,	TRACER_NONE, 0, 0, "ammo_grenadelauncher_max", 1, 0 );

		ammoDef.AddAmmoType( AMMO_TYPE_ADRENALINE,		0,			TRACER_LINE, 0, 0,	"ammo_adrenaline_max", 1, 0 );

		ammoDef.AddAmmoType( AMMO_TYPE_CHAINSAW,		0,			0, 0, 0, 1, 0.0f, 0 );

		ammoDef.AddAmmoType( AMMO_CARRIED_ITEM,			0,			0, 0, 0, 1 /* max carry */, 0.0f, 0 );

		return true;
	}

#if defined( CLIENT_DLL )
	virtual void SafeRemoveIfDesired( void )
	{
		Remove( this );
	}
#else

#endif
};

static CTerrorAmmoDefSystem g_TerrorAmmoDefSystem;

//--------------------------------------------------------------------------------------------------------

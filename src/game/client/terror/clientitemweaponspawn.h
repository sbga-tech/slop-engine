// ClientItemWeaponSpawn.h
// A usable entity that can spawn multiple copies of an item
// Copyright 2005 Turtle Rock Studios, Inc.

#ifndef CLIENT_ITEM_WEAPON_SPAWN_H
#define CLIENT_ITEM_WEAPON_SPAWN_H


#define CWeaponSpawn C_WeaponSpawn

//--------------------------------------------------------------------------------------------------------
class C_WeaponSpawn : public C_BaseAnimating
{
public:
	DECLARE_CLASS( C_WeaponSpawn, CBaseAnimating );
	DECLARE_CLIENTCLASS();

	virtual CStudioHdr *OnNewModel( void );

	virtual bool InSameTeam( C_BaseEntity *other ) { return true; }

	virtual UseType GetUseType( CBaseEntity *pActivator );
	virtual UsePriorityType GetUsePriority( CBaseEntity *pActivator );
	virtual wchar_t *GetUseString( CBaseEntity *pActivator );
	virtual int GetWeaponID( void ) const { return m_weaponID; }

	virtual bool IsPotentiallyUsable( void ) { return true; }
	virtual int ObjectCaps( void );

private:
	bool DoesLocalPlayerNeedAmmo( void );

	CNetworkVar( int, m_weaponID );
};


//--------------------------------------------------------------------------------------------------------

#endif // CLIENT_ITEM_WEAPON_SPAWN_H

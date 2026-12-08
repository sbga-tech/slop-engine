// SubMachinegun.cpp
// SubMachinegun for Terror
// Copyright (c) Turtle Rock Studios, Inc.

#include "cbase.h"
#include "weapons/submachinegun.h"
#include "terrorgamerules.h"

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"


//--------------------------------------------------------------------------------------------------------

IMPLEMENT_NETWORKCLASS_ALIASED( SubMachinegun, DT_SubMachinegun )

BEGIN_NETWORK_TABLE( CSubMachinegun, DT_SubMachinegun )
END_NETWORK_TABLE()

#ifdef CLIENT_DLL
	BEGIN_PREDICTION_DATA( CSubMachinegun )
	END_PREDICTION_DATA()
#else
	BEGIN_DATADESC( CSubMachinegun )
	END_DATADESC()
#endif

LINK_ENTITY_TO_CLASS( weapon_smg, CSubMachinegun );
PRECACHE_WEAPON_REGISTER_CONDITIONAL( weapon_smg );

acttable_t CSubMachinegun::m_acttable[] = 
{
	{ ACT_IDLE,								ACT_IDLE_SMG,					false },
	{ ACT_CROUCHIDLE,						ACT_CROUCHIDLE_SMG,				false },
	{ ACT_RUN_CROUCH,						ACT_RUN_CROUCH_SMG,				false },
	{ ACT_WALK,								ACT_WALK_SMG,					false },
	{ ACT_RUN,								ACT_RUN_SMG,					false },
	{ ACT_IDLE_INJURED,						ACT_IDLE_INJURED_SMG,			false },
	{ ACT_WALK_INJURED,						ACT_WALK_INJURED_SMG,			false },
	{ ACT_RUN_INJURED,						ACT_RUN_INJURED_SMG,			false },
	{ ACT_IDLE_CALM,						ACT_IDLE_CALM_SMG,				false },
	{ ACT_WALK_CALM,						ACT_WALK_CALM_SMG,				false },
	{ ACT_RUN_CALM,							ACT_RUN_CALM_SMG,				false },
	{ ACT_JUMP,								ACT_JUMP_SMG,					false },
};

IMPLEMENT_ACTTABLE( CSubMachinegun );

//--------------------------------------------------------------------------------------------------------
Activity CSubMachinegun::TranslateViewmodelActivity( Activity vmActivity ) const
{
	switch ( vmActivity )
	{
	case ACT_VM_PRIMARYATTACK:
		return ACT_VM_PRIMARYATTACK_LAYER;
	}

	return BaseClass::TranslateViewmodelActivity( vmActivity );
}

//--------------------------------------------------------------------------------------------------------
Activity CSubMachinegun::GetWeaponFireActivity( PlayerAnimEvent_t animEvent, Activity mainActivity )
{
	switch ( animEvent )
	{
	case PLAYERANIMEVENT_MELEE_SWEEP:
	case PLAYERANIMEVENT_MELEE_SHOVE:
	case PLAYERANIMEVENT_MELEE_STRAIGHT:
	case PLAYERANIMEVENT_MELEE_STOMP:
		return BaseClass::GetWeaponFireActivity( animEvent, mainActivity );

	default:
		return ACT_PRIMARYATTACK_SMG;
	}
}

//--------------------------------------------------------------------------------------------------------
Activity CSubMachinegun::GetWeaponReloadActivity( PlayerAnimEvent_t animEvent, Activity mainActivity )
{
	return ACT_RELOAD_SMG;
}

//--------------------------------------------------------------------------------------------------------


/*


                                                                       .:.
                        +-+         ###                               |   |
                     \--+ +-________) (_______________________________|  o|
                 _____/===%====/======------------------------------------!\
  ______________/ / //! ||||||||||||| (%) ================    ======      ! X
 '______________! ! !!! ||||||||||||||| ._================_.. ======   -- ! X
                \\\\\\\ o||XX|||XX||o||_!  o   { o    }     |===----------!M|
                 """"""\_!_!_|_!_!_!!!/ !________!-------___X____________ !-.
                                        |    "X  ||__|  |.            ^\\ o |
                                        | |    / |!     ||              \\  |
                                        |     /""|!!!   |"               || |
                                        "----"   |!!!!! ".               || |
                                                 |!!+-+!!|                | |
                                                 |!!|:|!!|                | |
                                                 `--+-+--"                `-"
                                                  |%%#|
                                                  |%%#|
                                                  |%%#|
                                                  |%%#|
                                                  |#%#|
                                                  |###|
                                                  |###|
                                                  +---+


*/
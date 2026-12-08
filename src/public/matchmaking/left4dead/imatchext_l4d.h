//===== Copyright c 1996-2009, Valve Corporation, All rights reserved. ======//
//
// Purpose: 
//
// $NoKeywords: $
//===========================================================================//

#ifndef IMATCHEXT_L4D_H
#define IMATCHEXT_L4D_H

#ifdef _WIN32
#pragma once
#endif


//
//
//	WARNING!! WARNING!! WARNING!! WARNING!!
//		This structure TitleData1 should remain
//		intact after we ship otherwise
//		users profiles will be busted.
//		You are allowed to add fields at the end
//		as long as structure size stays under
//		XPROFILE_SETTING_MAX_SIZE = 1000 bytes.
//	WARNING!! WARNING!! WARNING!! WARNING!!
//
struct TitleData1
{
	// Versus games statistics
	uint32 vsRoundsPlayed;
	uint32 vsRoundsWon;
	uint64 vsRoundsStreak01;
};

//
//
//	WARNING!! WARNING!! WARNING!! WARNING!!
//		This structure TitleData2 should remain
//		intact after we ship otherwise
//		users profiles will be busted.
//		You are allowed to add fields at the end
//		as long as structure size stays under
//		XPROFILE_SETTING_MAX_SIZE = 1000 bytes.
//	WARNING!! WARNING!! WARNING!! WARNING!!
//
struct TitleData2
{
	// Achievement Counters
	uint8 iCountBeatCampaignsExpertMode;	// ACHIEVEMENT_L4D_BEAT_CAMPAIGNS_EXPERT_MODE
	uint8 iCountCutOffHeadsMelee;			// ACHIEVEMENT_L4D_CUT_OFF_HEADS_MELEE
	uint8 iCountKillWithEveryMelee;			// ACHIEVEMENT_L4D_KILL_WITH_EVERY_MELEE
	uint8 iCountKillInfectedWithChainsaw;	// ACHIEVEMENT_L4D_KILL_INFECTED_WITH_CHAINSAW
	uint8 iCountResSurvivorsWithDefib;		// ACHIEVEMENT_L4D_RES_SURVIVORS_WITH_DEFIB
	uint8 iCountSpeedReviveWithAdrenaline;	// ACHIEVEMENT_L4D_SPEED_REVIVE_WITH_ADRENALINE
	uint8 iCountIgniteInfectedFireAmmo;		// ACHIEVEMENT_L4D_IGNITE_INFECTED_FIRE_AMMO
	uint8 iCountKillEveryUncommonInfected;	// ACHIEVEMENT_L4D_KILL_EVERY_UNCOMMON_INFECTED
	uint8 iCountKillSubmergedMudmen;		// ACHIEVEMENT_L4D_KILL_SUBMERGED_MUDMEN
	uint8 iCountCollectCEDAVials;			// ACHIEVEMENT_L4D_COLLECT_CEDA_VIALS
	uint8 iCountScavengeCollectCanGrind;	// ACHIEVEMENT_L4D_SCAVENGE_COLLECT_CAN_GRIND
	uint8 iCountScavengeCanDropGrind;		// ACHIEVEMENT_L4D_SCAVENGE_CAN_DROP_GRIND
	uint8 iCountHonkAClownsNose;			// ACHIEVEMENT_L4D_HONK_A_CLOWNS_NOSE
	
	// Achievement Component Bitfields
	uint8 iCompBeatCampaignsExpertMode;		// ACHIEVEMENT_L4D_BEAT_CAMPAIGNS_EXPERT_MODE
	uint16 iCompKillWithEveryMelee;			// ACHIEVEMENT_L4D_KILL_WITH_EVERY_MELEE
	uint16 iCompKillEveryUncommonInfected;	// ACHIEVEMENT_L4D_KILL_EVERY_UNCOMMON_INFECTED

	// Asset Award Achievements
	uint8 iCountBeatCampaignsAnyMode;		// Beat all campaigns in any mode.
	uint8 iCompBeatCampaignsAnyMode;
	uint16 iCountKillTenThousandZombies;	// Kill 10,000 zombies.
	uint8 iCountWinScavengerMatches;
	uint8 iCountWinVersusMatches;

	// Spawn panels seen counts
	uint8 iCountZombiePanelIntro;
	uint8 iCountZombiePanelSmoker;
	uint8 iCountZombiePanelBoomer;
	uint8 iCountZombiePanelHunter;
	uint8 iCountZombiePanelSpitter;
	uint8 iCountZombiePanelJockey;
	uint8 iCountZombiePanelCharger;

	// DLC 1 Achievement counts
	uint8 iCountCollectFallenSurvivorItems;
	uint8 iCountBeatChallengeModes;
	uint32 iCompBeatChallengeModes;
	uint8 iCountHeadsWithGolfClub;
	uint8 iCountOpenFootLockers;
	uint8 iCountPlayC6Scavenge;
	uint8 iCountL4D2Hat;

	// Blog post seen version
	uint32 uiBlogPostSeenVersion;
	uint32 uiBlogPostVoteCastVersion;

	// Holiday 2011 Achievement
	uint8 iCountCollectHolidayGifts;
};

//
//
//	WARNING!! WARNING!! WARNING!! WARNING!!
//		This structure TitleData3 should remain
//		intact after we ship otherwise
//		users profiles will be busted.
//		You are allowed to add fields at the end
//		as long as structure size stays under
//		XPROFILE_SETTING_MAX_SIZE = 1000 bytes.
//	WARNING!! WARNING!! WARNING!! WARNING!!
//
struct TitleData3
{
	uint64 unused; // unused, free for taking
};

/*

Left4Dead2
{
	GameModes
	{
		coop
		{
			"L4D2C4"	"ptr->L4D2C4"
			"L4D2C5"	"ptr->L4D2C5"
		}
		versus
		{
			"L4D2C4"	"ptr->L4D2C4"
			"L4D2C5"	"ptr->L4D2C5"
		}
	}

	Missions
	{
		L4D2C5
		{
			"Name"		"L4D2C5"
			"Version"	"1"
			"Author"	"Valve"
			"Website"	"http://store.steampowered.com"
			
			"BuiltIn"	"1"							// <- added automatically
			"CfgFile"	"missions/campaign5.txt"	// <- added automatically
			"CfgTag"	"L4D2C5_1"					// <- added automatically
			"x360ctx"	"#int"						// <- added automatically for Xbox 360 context value
			
			"DisplayTitle"	"#CampaignName_C5"
			"Description"	"#CampaignObjective_C5"
			"OuttroImage"	"vgui/outtro_C5"

			Poster
			{
				"posterImage"	"TheParish"
				"posterTitle"	"#PosterTitle_C5"
				"posterTagline"	"#PosterTagline_C5"
			}

			Modes
			{
				coop
				{
					"chapters"		"5"				// <- added automatically

					1
					{
						"map"				"c5m1"
						"DisplayName"		"#Level_coop_c5m1"
						"image"				"maps/c5m1"
						"chapter"			"1"		// <- added automatically
						"x360ctx"			"#int"	// <- added automatically for Xbox 360 context value
					}
				}
				
				versus
				{
					"chapters"		"5"				// <- added automatically

					1
					{
						"map"				"c5m1"
						"DisplayName"		"#Level_versus_c5m1"
						"image"				"maps/c5m1"
						"VersusModifier"	"1.3"
						"chapter"			"1"		// <- added automatically
						"x360ctx"			"#int"	// <- added automatically for Xbox 360 context value
					}
				}
			}
		}
	}
}

*/

abstract_class IMatchExtL4D
{
public:
	// Get server map information for the session settings
	virtual KeyValues * GetAllMissions() = 0;
	virtual KeyValues * GetAllModes( void ) = 0;
	virtual KeyValues * GetMapInfo( KeyValues *pSettings, KeyValues **ppMissionInfo = NULL ) = 0;
	virtual KeyValues * GetMapInfoByBspName( KeyValues *pSettings, char const *szBspMapName, KeyValues **ppMissionInfo = NULL ) = 0;
	virtual KeyValues * GetGameModeInfo( const char *gameMode = NULL ) = 0;
	virtual KeyValues * GetRandomMission( KeyValues *pSettings, uint64 uiDlcMask ) = 0;
};

#define IMATCHEXT_L4D_INTERFACE "IMATCHEXT_L4D_INTERFACE_001"

#define L4D2_DLC_NUMBER_BAT			20
#define L4D2_DLC_NUMBER_CSGUNS		21

#define L4D2_OFFICIAL_MISSION_SUBSTR		"campaign"
#define L4D2_FIRST_OFFICIAL_MISSION_IDX		1
#define L4D2_LAST_OFFICIAL_MISSION_IDX		13

#define L4D2_OFFICIAL_MODE_SUBSTR			"mutation"
#define L4D2_FIRST_OFFICIAL_MODE_IDX		1
#define L4D2_LAST_OFFICIAL_MODE_IDX			20

#define L4D2_COMMUNITY_MODE_SUBSTR			"community"
#define L4D2_FIRST_COMMUNITY_MODE_IDX		1
#define L4D2_LAST_COMMUNITY_MODE_IDX		6

#endif // IMATCHEXT_L4D_H

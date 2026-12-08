// AwardPool.cpp
// The factory for making AwardTemplates for players
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

/*
	The Award code starts with this class.  When a player is spawned, he comes to the AwardPool for
	the list of AwardTemplates that he qualifies for.  These templates are all event listeners.
	They each listen for specific events or sequences of events to meet their individual
	requirements.  When these are met, they create the actual Award, which is just an int in an index on the player.
	On the server, the Award goes towards the Permanent Record system for reputation points.  On
	the client, the Awards are used in the AwardGUI to show how well people are doing.
*/

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"

#include "awardpool.h"
#include "awardtemplate.h"

#include "awardtemplates/abandonmentawardtemplate.h"
#include "awardtemplates/abusivebehaviorawardtemplate.h"
#include "awardtemplates/ambushawardtemplate.h"
#include "awardtemplates/boomerblunderawardtemplate.h"
#include "awardtemplates/boomercomboawardtemplate.h"
#include "awardtemplates/checkpointcompleteawardtemplate.h"
#include "awardtemplates/darkmissionawardtemplate.h"
#include "awardtemplates/earlymourningawardtemplate.h"
#include "awardtemplates/forgetfulawardtemplate.h"
#include "awardtemplates/friendlyfireawardtemplate.h"
#include "awardtemplates/goodteammateawardtemplate.h"
#include "awardtemplates/gotchaawardtemplate.h"
#include "awardtemplates/greedawardtemplate.h"
#include "awardtemplates/grenadeblunderawardtemplate.h"
#include "awardtemplates/grenadeexpertawardtemplate.h"
#include "awardtemplates/grenadierawardtemplate.h"
#include "awardtemplates/headhunterawardtemplate.h"
#include "awardtemplates/helpinghandawardtemplate.h"
#include "awardtemplates/heroawardtemplate.h"
#include "awardtemplates/hinderingescapeawardtemplate.h"
#include "awardtemplates/hulkshutoutawardtemplate.h"
#include "awardtemplates/hulkslayerawardtemplate.h"
#include "awardtemplates/hurdleawardtemplate.h"
#include "awardtemplates/itsurvivorawardtemplate.h"
#include "awardtemplates/knockdownawardtemplate.h"
#include "awardtemplates/left4deadawardtemplate.h"
#include "awardtemplates/leftbehindawardtemplate.h"
#include "awardtemplates/murderawardtemplate.h"
#include "awardtemplates/mvpawardtemplate.h"
#include "awardtemplates/narrowescapeawardtemplate.h"
#include "awardtemplates/parryawardtemplate.h"
#include "awardtemplates/perfectteamawardtemplate.h"
#include "awardtemplates/protectorawardtemplate.h"
#include "awardtemplates/rescuerawardtemplate.h"
#include "awardtemplates/revivefriendawardtemplate.h"
#include "awardtemplates/saviorawardtemplate.h"
#include "awardtemplates/scenariowinawardtemplate.h"
#include "awardtemplates/securityfailureawardtemplate.h"
#include "awardtemplates/sharingawardtemplate.h"
#include "awardtemplates/sharpshooterawardtemplate.h"
#include "awardtemplates/skeetshootawardtemplate.h"
#include "awardtemplates/sniperawardtemplate.h"
#include "awardtemplates/teamnarrowescapeawardtemplate.h"
#include "awardtemplates/toughguyawardtemplate.h"
#include "awardtemplates/vomitstopawardtemplate.h"
#include "awardtemplates/weaponexpertawardtemplate.h"
#include "awardtemplates/whiplashawardtemplate.h"
#include "awardtemplates/witchharassmentawardtemplate.h"
#include "awardtemplates/witchslayerawardtemplate.h"

#include "awardtemplates/clawhitawardtemplate.h"
#include "awardtemplates/doomsdayawardtemplate.h"
#include "awardtemplates/explosionawardtemplate.h"
#include "awardtemplates/fallcauserawardtemplate.h"
#include "awardtemplates/hitandrunawardtemplate.h"
#include "awardtemplates/hiteverybodyawardtemplate.h"
#include "awardtemplates/hulkphysicsawardtemplate.h"
#include "awardtemplates/hulkpunchawardtemplate.h"
#include "awardtemplates/hulkrockawardtemplate.h"
#include "awardtemplates/mosthitsawardtemplate.h"
#include "awardtemplates/nosurvivorsawardtemplate.h"
#include "awardtemplates/pounceawardtemplate.h"
#include "awardtemplates/redecoratorawardtemplate.h"
#include "awardtemplates/survivorkillawardtemplate.h"
#include "awardtemplates/tonguechokeawardtemplate.h"
#include "awardtemplates/vomithitawardtemplate.h"

#include "terrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

CAwardPool *TheAwardPool = NULL;

//-----------------------------------------------------------------------------------------------------------
CAwardPool::CAwardPool()
{
}

//-----------------------------------------------------------------------------------------------------------
CAwardPool::~CAwardPool()
{
	Reset();
}

//-----------------------------------------------------------------------------------------------------------
void CAwardPool::Reset()
{
}

//-----------------------------------------------------------------------------------------------------------
bool CAwardPool::CreateTemplatesForPlayer( int userid, AwardTemplateList *storageList )
{
	CBasePlayer *player = UTIL_PlayerByUserId( userid );
	if( player == NULL )
		return false;

	int playerTeam = player->GetTeamNumber();
	if( playerTeam == TEAM_SURVIVOR )
		AWARD_LOG( 1, UTIL_VarArgs("Player %d having survivor templates created.\n", userid) );
	else if( playerTeam == TEAM_ZOMBIE )
		AWARD_LOG( 1, UTIL_VarArgs("Player %d having zombie templates created.\n", userid) );
	else 
		return false; // Don't delete and remake templates for Unassigned team.  The templates themselves all have team guards anyway.

	AwardTemplateList *templateList = storageList;

	DeleteTemplatesForPlayer( userid, storageList );

	CAwardTemplate *newTemplate;
	if( player->GetTeamNumber() == TEAM_SURVIVOR )
	{
		// Add all of the award templates they are eligible to receive
		newTemplate = new CAbandonmentAwardTemplate( userid );
		if( newTemplate )
		{
			newTemplate->OnCreate();
			templateList->AddToTail( newTemplate );
		}
		newTemplate = new CAbusiveBehaviorAwardTemplate( userid );
		if( newTemplate )
		{
			newTemplate->OnCreate();
			templateList->AddToTail( newTemplate );
		}
		newTemplate = new CAmbushAwardTemplate( userid );
		if( newTemplate )
		{
			newTemplate->OnCreate();
			templateList->AddToTail( newTemplate );
		}
		newTemplate = new CBoomerBlunderAwardTemplate( userid );
		if( newTemplate )
		{
			newTemplate->OnCreate();
			templateList->AddToTail( newTemplate );
		}
		newTemplate = new CBoomerComboAwardTemplate( userid );
		if( newTemplate )
		{
			newTemplate->OnCreate();
			templateList->AddToTail( newTemplate );
		}
		newTemplate = new CCheckpointCompleteAwardTemplate( userid );
		if( newTemplate )
		{
			newTemplate->OnCreate();
			templateList->AddToTail( newTemplate );
		}
		newTemplate = new CDarkMissionAwardTemplate( userid );
		if( newTemplate )
		{
			newTemplate->OnCreate();
			templateList->AddToTail( newTemplate );
		}
		newTemplate = new CEarlyMourningAwardTemplate( userid );
		if( newTemplate )
		{
			newTemplate->OnCreate();
			templateList->AddToTail( newTemplate );
		}
		newTemplate = new CForgetfulAwardTemplate( userid );
		if( newTemplate )
		{
			newTemplate->OnCreate();
			templateList->AddToTail( newTemplate );
		}
		newTemplate = new CFriendlyFireAwardTemplate( userid );
		if( newTemplate )
		{
			newTemplate->OnCreate();
			templateList->AddToTail( newTemplate );
		}
		newTemplate = new CGreedAwardTemplate( userid );
		if( newTemplate )
		{
			newTemplate->OnCreate();
			templateList->AddToTail( newTemplate );
		}
		newTemplate = new CGrenadeBlunderAwardTemplate( userid );
		if( newTemplate )
		{
			newTemplate->OnCreate();
			templateList->AddToTail( newTemplate );
		}
		newTemplate = new CGrenadeExpertAwardTemplate( userid );
		if( newTemplate )
		{
			newTemplate->OnCreate();
			templateList->AddToTail( newTemplate );
		}
		newTemplate = new CGrenadierAwardTemplate( userid );
		if( newTemplate )
		{
			newTemplate->OnCreate();
			templateList->AddToTail( newTemplate );
		}
		newTemplate = new CHeadhunterAwardTemplate( userid );
		if( newTemplate )
		{
			newTemplate->OnCreate();
			templateList->AddToTail( newTemplate );
		}
		newTemplate = new CHelpingHandAwardTemplate( userid );
		if( newTemplate )
		{
			newTemplate->OnCreate();
			templateList->AddToTail( newTemplate );
		}
		newTemplate = new CHeroAwardTemplate( userid );
		if( newTemplate )
		{
			newTemplate->OnCreate();
			templateList->AddToTail( newTemplate );
		}
		newTemplate = new CHinderingEscapeAwardTemplate( userid );
		if( newTemplate )
		{
			newTemplate->OnCreate();
			templateList->AddToTail( newTemplate );
		}
		newTemplate = new CHulkShutOutAwardTemplate( userid );
		if( newTemplate )
		{
			newTemplate->OnCreate();
			templateList->AddToTail( newTemplate );
		}
		newTemplate = new CHulkSlayerAwardTemplate( userid );
		if( newTemplate )
		{
			newTemplate->OnCreate();
			templateList->AddToTail( newTemplate );
		}
		newTemplate = new CHurdleAwardTemplate( userid );
		if( newTemplate )
		{
			newTemplate->OnCreate();
			templateList->AddToTail( newTemplate );
		}
		newTemplate = new CItSurvivorAwardTemplate( userid );
		if( newTemplate )
		{
			newTemplate->OnCreate();
			templateList->AddToTail( newTemplate );
		}
		newTemplate = new CKnockdownAwardTemplate( userid );
		if( newTemplate )
		{
			newTemplate->OnCreate();
			templateList->AddToTail( newTemplate );
		}
		newTemplate = new CLeft4DeadAwardTemplate( userid );
		if( newTemplate )
		{
			newTemplate->OnCreate();
			templateList->AddToTail( newTemplate );
		}
		newTemplate = new CLeftBehindAwardTemplate( userid );
		if( newTemplate )
		{
			newTemplate->OnCreate();
			templateList->AddToTail( newTemplate );
		}
		newTemplate = new CMurderAwardTemplate( userid );
		if( newTemplate )
		{
			newTemplate->OnCreate();
			templateList->AddToTail( newTemplate );
		}
		newTemplate = new CMVPAwardTemplate( userid );
		if( newTemplate )
		{
			newTemplate->OnCreate();
			templateList->AddToTail( newTemplate );
		}
		newTemplate = new CNarrowEscapeAwardTemplate( userid );
		if( newTemplate )
		{
			newTemplate->OnCreate();
			templateList->AddToTail( newTemplate );
		}
		newTemplate = new CParryAwardTemplate( userid );
		if( newTemplate )
		{
			newTemplate->OnCreate();
			templateList->AddToTail( newTemplate );
		}
		newTemplate = new CPerfectTeamAwardTemplate( userid );
		if( newTemplate )
		{
			newTemplate->OnCreate();
			templateList->AddToTail( newTemplate );
		}
		newTemplate = new CProtectorAwardTemplate( userid );
		if( newTemplate )
		{
			newTemplate->OnCreate();
			templateList->AddToTail( newTemplate );
		}
		newTemplate = new CRescuerAwardTemplate( userid );
		if( newTemplate )
		{
			newTemplate->OnCreate();
			templateList->AddToTail( newTemplate );
		}
		newTemplate = new CReviveFriendAwardTemplate( userid );
		if( newTemplate )
		{
			newTemplate->OnCreate();
			templateList->AddToTail( newTemplate );
		}
		newTemplate = new CSaviorAwardTemplate( userid );
		if( newTemplate )
		{
			newTemplate->OnCreate();
			templateList->AddToTail( newTemplate );
		}
		newTemplate = new CScenarioWinAwardTemplate( userid );
		if( newTemplate )
		{
			newTemplate->OnCreate();
			templateList->AddToTail( newTemplate );
		}
		newTemplate = new CSecurityFailureAwardTemplate( userid );
		if( newTemplate )
		{
			newTemplate->OnCreate();
			templateList->AddToTail( newTemplate );
		}
		newTemplate = new CSharingAwardTemplate( userid );
		if( newTemplate )
		{
			newTemplate->OnCreate();
			templateList->AddToTail( newTemplate );
		}
		newTemplate = new CSharpshooterAwardTemplate( userid );
		if( newTemplate )
		{
			newTemplate->OnCreate();
			templateList->AddToTail( newTemplate );
		}
		newTemplate = new CSkeetShootAwardTemplate( userid );
		if( newTemplate )
		{
			newTemplate->OnCreate();
			templateList->AddToTail( newTemplate );
		}
		newTemplate = new CSniperAwardTemplate( userid );
		if( newTemplate )
		{
			newTemplate->OnCreate();
			templateList->AddToTail( newTemplate );
		}
		newTemplate = new CToughGuyAwardTemplate( userid );
		if( newTemplate )
		{
			newTemplate->OnCreate();
			templateList->AddToTail( newTemplate );
		}
		newTemplate = new CVomitStopAwardTemplate( userid );
		if( newTemplate )
		{
			newTemplate->OnCreate();
			templateList->AddToTail( newTemplate );
		}
		newTemplate = new CWeaponExpertAwardTemplate( userid );
		if( newTemplate )
		{
			newTemplate->OnCreate();
			templateList->AddToTail( newTemplate );
		}
		newTemplate = new CWhiplashAwardTemplate( userid );
		if( newTemplate )
		{
			newTemplate->OnCreate();
			templateList->AddToTail( newTemplate );
		}
		newTemplate = new CWitchHarassmentAwardTemplate( userid );
		if( newTemplate )
		{
			newTemplate->OnCreate();
			templateList->AddToTail( newTemplate );
		}
		newTemplate = new CWitchSlayerAwardTemplate( userid );
		if( newTemplate )
		{
			newTemplate->OnCreate();
			templateList->AddToTail( newTemplate );
		}
		newTemplate = new CGoodTeammateAwardTemplate( userid );
		if( newTemplate )
		{
			newTemplate->OnCreate();
			templateList->AddToTail( newTemplate );
		}
		newTemplate = new CGotchaAwardTemplate( userid );// both get this one
		if( newTemplate )
		{
			newTemplate->OnCreate();
			templateList->AddToTail( newTemplate );
		}
	}
	else if( player->GetTeamNumber() == TEAM_ZOMBIE )
	{
		// And awards for eating teh brains.
		newTemplate = new CGotchaAwardTemplate( userid );// both get this one
		if( newTemplate )
		{
			newTemplate->OnCreate();
			templateList->AddToTail( newTemplate );
		}
 		newTemplate = new CPounceAwardTemplate( userid );
 		if( newTemplate )
 		{
 			newTemplate->OnCreate();
 			templateList->AddToTail( newTemplate );
 		}
		newTemplate = new CRedecoratorAwardTemplate( userid );
		if( newTemplate )
		{
			newTemplate->OnCreate();
			templateList->AddToTail( newTemplate );
		}
		newTemplate = new CTongueChokeAwardTemplate( userid );
 		if( newTemplate )
 		{
 			newTemplate->OnCreate();
 			templateList->AddToTail( newTemplate );
 		}
 		newTemplate = new CFallCauserAwardTemplate( userid );
 		if( newTemplate )
 		{
 			newTemplate->OnCreate();
 			templateList->AddToTail( newTemplate );
 		}
 		newTemplate = new CSurvivorKillAwardTemplate( userid );
 		if( newTemplate )
 		{
 			newTemplate->OnCreate();
 			templateList->AddToTail( newTemplate );
 		}
 		newTemplate = new CHulkPhysicsAwardTemplate( userid );
 		if( newTemplate )
 		{
 			newTemplate->OnCreate();
 			templateList->AddToTail( newTemplate );
 		}
 		newTemplate = new CHulkRockAwardTemplate( userid );
 		if( newTemplate )
 		{
 			newTemplate->OnCreate();
 			templateList->AddToTail( newTemplate );
 		}
 		newTemplate = new CHulkPunchAwardTemplate( userid );
 		if( newTemplate )
 		{
 			newTemplate->OnCreate();
 			templateList->AddToTail( newTemplate );
 		}
		newTemplate = new CClawHitAwardTemplate( userid );
		if( newTemplate )
		{
			newTemplate->OnCreate();
			templateList->AddToTail( newTemplate );
		}
		newTemplate = new CVomitHitAwardTemplate( userid );
 		if( newTemplate )
 		{
 			newTemplate->OnCreate();
 			templateList->AddToTail( newTemplate );
 		}
 		newTemplate = new CExplosionAwardTemplate( userid );
 		if( newTemplate )
 		{
 			newTemplate->OnCreate();
 			templateList->AddToTail( newTemplate );
 		}
 		newTemplate = new CHitEverybodyAwardTemplate( userid );
 		if( newTemplate )
 		{
 			newTemplate->OnCreate();
 			templateList->AddToTail( newTemplate );
 		}
 		newTemplate = new CHitAndRunAwardTemplate( userid );
 		if( newTemplate )
 		{
 			newTemplate->OnCreate();
 			templateList->AddToTail( newTemplate );
 		}
 		newTemplate = new CMostHitsAwardTemplate( userid );
 		if( newTemplate )
 		{
 			newTemplate->OnCreate();
 			templateList->AddToTail( newTemplate );
 		}
 		newTemplate = new CNoSurvivorsAwardTemplate( userid );
 		if( newTemplate )
 		{
 			newTemplate->OnCreate();
 			templateList->AddToTail( newTemplate );
 		}
		newTemplate = new CDoomsdayAwardTemplate( userid );
		if( newTemplate )
		{
			newTemplate->OnCreate();
			templateList->AddToTail( newTemplate );
		}
	}

	AWARD_LOG( 1, UTIL_VarArgs("Player %d finished having templates created.\n", userid) );
	return true;
}

//-----------------------------------------------------------------------------------------------------------
void CAwardPool::DeleteTemplatesForPlayer( int userid, AwardTemplateList *storageList )
{
	// Find the list to use
	AwardTemplateList *templateList = storageList;

	if( templateList->Count() == 0 )
		return;

	AWARD_LOG( 1, UTIL_VarArgs("Player %d having templates deleted.\n", userid) );

	// Wipe it clean 
	FOR_EACH_LL( (*templateList), listIndex )
	{
		delete (*templateList)[listIndex];
	}

	templateList->RemoveAll();
}




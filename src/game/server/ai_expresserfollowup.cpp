//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose:
//
// $NoKeywords: $
//=============================================================================//

#include "cbase.h"

#include "ai_speech.h"

#include "game.h"
#include "eventqueue.h"
#include "ai_basenpc.h"
#include "basemultiplayerplayer.h"
#include "ai_baseactor.h"
#include "flex_expresser.h"
#include "scenefilecache/iscenefilecache.h"
/*
#include "engine/ienginesound.h"
#include "keyvalues.h"
#include "ai_criteria.h"
#include "isaverestore.h"
#include "sceneentity.h"
*/

#include "terror/terrorshared.h"
#include "terror/terrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>


// Given an entity, get the name used to dispatch a response to it.
// In most Source games this will just be the entity name, but in L4D
// we need to resolve survivors to "biker", "namvet", etc -- everything
// else is just the entity name.
const char *GetResponseName( CTerrorPlayer * RESTRICT pPlayer ) // overload for skipping the dynamic cast from CBaseEnt
{
	Assert( pPlayer );
	if ( pPlayer->IsOnASurvivorTeam() )
	{
		return SurvivorCharacterName( pPlayer->GetCharacter() );
	}
	else if ( pPlayer->GetTeamNumber() == TEAM_ZOMBIE )
	{
		return ZombieClassName( pPlayer->GetClass() );
	}
	else
		return pPlayer->IsOnASurvivorTeam() ? SurvivorCharacterName( pPlayer->GetCharacter() ) : STRING( pPlayer->GetEntityName() ) ;
}

const char *GetResponseName( CBaseEntity *pEnt )
{
	Assert( pEnt );
	if ( pEnt == NULL )
		return "";

	CTerrorPlayer *pSurvivor = ToTerrorPlayer( pEnt );
	return pSurvivor ? GetResponseName( pSurvivor ) : STRING( pEnt->GetEntityName() );
}

// This is a tiny helper function for below -- what I'd use a lambda for, usually
static void DispatchComeback( CAI_ExpresserWithFollowup *pExpress, CBaseEntity *pSpeaker, CBaseEntity *pRespondent, AI_ResponseFollowup &followup )
{
	AssertMsg(pSpeaker != NULL, "Response expressor somehow got called with a NULL Outer.\n");
	if ( !pRespondent )
	{
		return;
	}

	float delay = followup.followup_delay;
	if (pSpeaker == pRespondent && delay < 0)
	{
		Warning("Response rule with a 'self' target specified negative delay, which isn't legal because that would make someone talk over himself.");
		delay = 0;
	}

	//	Msg( "%s: Dispatch comeback about %s to %s\n", pSpeaker->GetBotString(), g_pConceptManager->GetTopicName( handle ), pRespondent->GetBotString() );

	// build an input event that we will use to force the bot to talk through the IO system
	variant_t value;
	// Don't send along null contexts
	if (followup.followup_contexts && followup.followup_contexts[0] != '\0')
	{
		value.SetString( MAKE_STRING( followup.followup_contexts ) );
		g_EventQueue.AddEvent( pRespondent, "AddContext", value, delay - 0.01, pSpeaker, pSpeaker );
	}

	/*
	value.SetString(MAKE_STRING(followup.followup_concept));
	g_EventQueue.AddEvent( pRespondent, "SpeakResponseConcept", value, delay , pSpeaker, pSpeaker );
	*/

	AI_CriteriaSet criteria;

	// add in the FROM context so dispatchee knows was from me
	const char * RESTRICT pszSpeakerName = GetResponseName( pSpeaker );
	criteria.AppendCriteria( "From", pszSpeakerName );
	// if a SUBJECT criteria is missing, put it back in.
	if ( criteria.FindCriterionIndex( "Subject" ) == -1 )
	{
		criteria.AppendCriteria( "Subject", pszSpeakerName );
	}

	// add in any provided contexts from the parameters onto the ones stored in the followup
	criteria.Merge( followup.followup_contexts );

	// This is kludgy and needs to be fixed in class hierarchy, but for now, try to guess at the most likely
	// kinds of targets and dispatch to them.
	if (CBaseMultiplayerPlayer *pPlayer = dynamic_cast<CBaseMultiplayerPlayer *>(pRespondent))
	{
		pPlayer->Speak( followup.followup_concept, &criteria );
	}
#ifndef TERROR
	else if (CAI_BaseActor *pActor = dynamic_cast<CAI_BaseActor *>(pRespondent))
	{
		pActor->Speak( followup.followup_concept, &criteria );
	}
#endif
	else if (CFlexExpresser *pFlexPresser = dynamic_cast<CFlexExpresser *>(pRespondent))
	{
		pFlexPresser->Speak( followup.followup_concept, &criteria );
	}

}

#if 0
//-----------------------------------------------------------------------------
// Purpose: Placeholder for rules based response system
// Input  : concept - 
// Output : Returns true on success, false on failure.
//-----------------------------------------------------------------------------
bool CAI_ExpresserWithFollowup::Speak( AIConcept_t &concept, const char *modifiers /*= NULL*/, char *pszOutResponseChosen /* = NULL*/, size_t bufsize /* = 0 */, IRecipientFilter *filter /* = NULL */ )
{
	AI_Response *result = SpeakFindResponse( concept, modifiers );
	if ( !result )
	{
		return false;
	}

	CNPC_CompanionBot *pBot = dynamic_cast<CNPC_CompanionBot *>(GetOuter());
	if ( pBot )
	{
		pBot->SetConversationTopic( g_pConceptManager->GetTopic( handle ) );
		pBot->SetLastSpeaker( g_pConceptManager->GetSpeaker( handle ) );
		//		Msg( "%s: Conversing about %s\n", pBot->GetBotString(), g_pConceptManager->GetTopicName( handle ) );
	}

	SpeechMsg( GetOuter(), "%s (%x) spoke %s (%f)\n", STRING(GetOuter()->GetEntityName()), GetOuter(), g_pConceptManager->GetConcept( handle ), gpGlobals->curtime );

	bool spoke = SpeakDispatchResponse( handle, result, filter );
	if ( pszOutResponseChosen )
	{
		result->GetResponse( pszOutResponseChosen, bufsize );
	}

	return spoke;
}
#endif


// Work out the character from the "subject" context.
// Right now, this is a simple find by entity name search.
// But you can define arbitrary subject names, like L4D does
// for "biker", "manager", etc.
static CBaseEntity *AscertainSpeechSubjectFromContext( AI_Response *response, AI_CriteriaSet &criteria, const char *pContextName )
{
	const char *subject = criteria.GetValue( criteria.FindCriterionIndex( pContextName ) );
	if (subject)
	{
#if defined( TERROR )
		// try looking up "namvet", etc. if not one of those, then look up by name.
		CBaseEntity *pSurvivor = TerrorGetPlayerPointerFromCharacterName(subject);
		return pSurvivor ? pSurvivor : gEntList.FindEntityByName( NULL, subject );
#else
		return gEntList.FindEntityByName( NULL, subject );
#endif
	}
	else
	{
		return NULL;
	}
}

// TODO: Currently uses awful stricmp. Use symbols! Once I know which ones we want, that is. 
static CResponseQueue::CFollowupTargetSpec_t ResolveFollowupTargetToEntity( AIConcept_t &concept, AI_CriteriaSet &criteria, const char * RESTRICT szTarget, AI_Response * RESTRICT response = NULL )
{

#if defined(TERROR)
	SurvivorCharacterType surv;
#endif

	if ( Q_stricmp(szTarget, "self") == 0 )
	{
		return CResponseQueue::CFollowupTargetSpec_t( kDRT_SPECIFIC, concept.GetSpeaker() );
	}
	else if ( Q_stricmp(szTarget, "subject") == 0 )
	{
		return CResponseQueue::CFollowupTargetSpec_t( AscertainSpeechSubjectFromContext( response, criteria, "Subject" ) );
	}
	else if ( Q_stricmp(szTarget, "from") == 0 )
	{
		return CResponseQueue::CFollowupTargetSpec_t( AscertainSpeechSubjectFromContext( response, criteria, "From" ) );
	}
	else if ( Q_stricmp(szTarget, "any") == 0 )
	{
		return CResponseQueue::CFollowupTargetSpec_t( kDRT_ANY, concept.GetSpeaker() );
	}
	else if ( Q_stricmp(szTarget, "all") == 0 )
	{
		return CResponseQueue::CFollowupTargetSpec_t( kDRT_ALL );
	}
#if defined(TERROR)
	else if ( ( surv = GetCharacterFromName( szTarget ) ) < NUM_SURVIVOR_CHARACTERS_INCL_L4D1 )
	{
		return CResponseQueue::CFollowupTargetSpec_t( CTerrorPlayer::GetPlayerByCharacter( surv ) );
	}
#endif
	// last resort, try a named lookup
	else if ( CBaseEntity *pSpecific = gEntList.FindEntityByName(NULL, szTarget) ) // it could be anything
	{
		return CResponseQueue::CFollowupTargetSpec_t( pSpecific );
	}

	Warning("Couldn't resolve response target %s\n", szTarget );
	return CResponseQueue::CFollowupTargetSpec_t(); // couldn't resolve.
}


// TODO: Currently uses awful stricmp. Use symbols! Once I know which ones we want, that is. 
static CResponseQueue::CFollowupTargetSpec_t ResolveFollowupTargetToEntity( AIConcept_t &concept, AI_CriteriaSet &criteria, AI_Response * RESTRICT response, AI_ResponseFollowup * RESTRICT followup )
{
	const char * RESTRICT szTarget = followup->followup_target;
	const CResponseQueue::CFollowupTargetSpec_t INVALID; // default: invalid result
	if ( szTarget == NULL )
		return INVALID; 
	else
		return ResolveFollowupTargetToEntity( concept, criteria, szTarget, response );
}


extern ConVar chet_debug_idle;
bool CAI_ExpresserWithFollowup::Speak( AIConcept_t &concept, const char *modifiers /*= NULL*/, char *pszOutResponseChosen /* = NULL*/, size_t bufsize /* = 0 */, IRecipientFilter *filter /* = NULL */ )
{
	VPROF("CAI_Expresser::Speak");
	if ( IsSpeechGloballySuppressed() )
	{
		return false;
	}

	concept.SetSpeaker(GetOuter());
	AI_CriteriaSet criteria;
	GatherCriteria(&criteria, concept, modifiers);
	GetOuter()->ModifyOrAppendDerivedCriteria(criteria);
	AI_Response result;
	if ( !FindResponse( result, concept, &criteria ) )
	{
		if (chet_debug_idle.GetBool())
		{
			const char *name;
			if ( CTerrorPlayer *pPlayer = ToTerrorPlayer(GetOuter()) )
			{
				name = SurvivorCharacterName(pPlayer->GetCharacter());
			}
			else
			{
				name = GetOuter()->GetDebugName();
			}
			Msg( "TLK_IDLE: %s did not FindResponse\n", name );
		}	
		return false;
	}
	else
	{
		if (chet_debug_idle.GetBool())
		{
			const char *name;
			if ( CTerrorPlayer *pPlayer = ToTerrorPlayer(GetOuter()) )
			{
				name = SurvivorCharacterName(pPlayer->GetCharacter());
			}
			else
			{
				name = GetOuter()->GetDebugName();
			}
			Msg( "TLK_IDLE: %s SUCCESSFUL FindResponse\n", name );
		}
	}

	SpeechMsg( GetOuter(), "%s (%x) spoke %s (%f)", STRING(GetOuter()->GetEntityName()), GetOuter(), (const char*)concept, gpGlobals->curtime );
	// Msg( "%s:%s to %s:%s\n", GetOuter()->GetDebugName(), concept.GetStringConcept(), criteria.GetValue(criteria.FindCriterionIndex("Subject")), pTarget ? pTarget->GetDebugName() : "none" );

	bool spoke = SpeakDispatchResponse( concept, &result, &criteria, filter );
	if ( pszOutResponseChosen )
	{
		result.GetResponse( pszOutResponseChosen, bufsize );
	}

	return spoke;
}

extern ISceneFileCache *scenefilecache;
static float GetSpeechDurationForResponse( const AI_Response * RESTRICT response )
{
	Assert( response->GetType() == RESPONSE_SCENE || response->GetType() == RESPONSE_SCRIPT );
	if ( response->GetType() == RESPONSE_SCRIPT )
		return 0; // assume immediate execution
	else
	{
		char sceneName[256];
		response->GetResponse( sceneName, sizeof(sceneName) );
		// look up the scene in the scene cache
		SceneCachedData_t scenedata;
		bool bHasData = scenefilecache->GetSceneCachedData( sceneName, &scenedata );
		AssertMsg1( bHasData, "Couldn't find %s in scene cache.", sceneName );
		if ( bHasData )
		{
			return scenedata.m_fLastSpeakSecs;
		}
		else
		{
			return -1;
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: Dispatches the result
// Input  : *response - 
//-----------------------------------------------------------------------------
bool CAI_ExpresserWithFollowup::SpeakDispatchResponse( AIConcept_t &concept, AI_Response *response, AI_CriteriaSet *criteria, IRecipientFilter *filter )
{
	// This gives the chance for the other bot to respond.
	if ( !concept.GetSpeaker().IsValid() )
	{
		concept.SetSpeaker(GetOuter());
	}

	const bool bSuc = CAI_Expresser::SpeakDispatchResponse( concept, response, criteria, filter );
	if (!bSuc)
	{
		return false;
	}

	// Record my followup details so that I may defer its use til end of the speech
	AI_ResponseFollowup * RESTRICT followup = response->GetParams()->m_pFollowup;
	const AI_ResponseParams::ScriptFollowup_t &scriptfollowup = response->GetParams()->m_hScriptFollowup;

	// old gimmick for doing entity IO from followups, which was separate from the speech code.
	if ( followup && followup->followup_entityiotarget && followup->followup_entityioinput && criteria ) 
	{
		CBaseEntity * RESTRICT pTarget = gEntList.FindEntityByName( NULL, followup->followup_entityiotarget );
		if ( pTarget )
		{
			g_EventQueue.AddEvent( pTarget, followup->followup_entityioinput, variant_t(), followup->followup_entityiodelay, GetOuter(), GetOuter() );
		}
	}

	const bool bValidOldFollowup = followup && followup->IsValid();
	if ( bValidOldFollowup || scriptfollowup.IsValid()  )
	{
		AssertMsg1( bValidOldFollowup != scriptfollowup.IsValid(),
			"Response %s has both new- and old-style followups, which is probably broken.",
			response->ResponseName() );

		// get certain parameters we will need to dispatch the followups at the appropriate time.
		float followupTime = ( scriptfollowup.IsValid() ? scriptfollowup.delay : followup->followup_delay );

		// work out when the followup ought to be queued for, depending on the scene length and whether the 
		// old gimmick of the "negative followup means seconds after I *start* talking" is used.
		if ( followupTime >= 0 )
		{
			if ( response->GetType() == RESPONSE_SCENE || response->GetType() == RESPONSE_SCRIPT )
			{
				const float fTimeToLastSpeech = GetSpeechDurationForResponse( response );
				AssertMsg2( fTimeToLastSpeech >= 0, "Response %s reports a negative scene duration %.3f which is bizarre.",
					response->ResponseName(), fTimeToLastSpeech );
				
				followupTime = fTimeToLastSpeech + followupTime; // extend delay by length of speech.
			}
			else if ( bValidOldFollowup && response->GetType() == RESPONSE_PRINT )
			{	// zero-duration responses dispatch immediately via the queue (must be the queue bec.
				// the m_pPostponedFollowup will never trigger)
				DispatchFollowupThroughQueue( followup->followup_concept, followup->followup_contexts, 
					ResolveFollowupTargetToEntity( concept, *criteria, response, followup ), 
					followup->followup_delay, GetOuter() );
				return bSuc;
			}
			else
			{
				AssertMsg2( false, "Response %s has a followup with unsupported response type %d",
					response->ResponseName(), response->GetType() );
				Warning( "Response %s has a followup with unsupported response type %d",
					response->ResponseName(), response->GetType() ) ;
				return false;
			}
		}
		else if ( followupTime < 0 )
		{
			// a negative delay has a special meaning. Usually the comeback dispatches after
			// the currently said line is finished; the delay is added to that, to provide a 
			// pause between when character A finishes speaking and B begins. 
			// A negative delay (-n) actually means "dispatch the comeback n seconds
			// after I start talking".
			followupTime = -followupTime;
		}

		if ( bValidOldFollowup )
		{	
			AI_CriteriaSet emptyCriteria; /// < a failsafe in case we somehow get passed null criteria
			if ( !criteria ) 
				criteria = &emptyCriteria;

#if 0
			// KWD 3/13: This block is a bug - a followup_delay of zero is perfectly valid, so followups were falling through this path which breaks sequential responses.
			// Old code used to take this path only if the speech duration was zero, due to some bug resulting in null speech contexts. Careful excavation through 
			// the history of this code would seem to indicate that removing this case is the correct fix, since we can't reach this block with an invalid followup anymore.
			if ( followup->followup_delay == 0 )
			{
				// if the delay is exactly zero, use the very old, very crufty, pre-queue mechanism that i'm
				// too scared to mess with after this many years.
				m_pPostponedFollowup = followup;
				m_followupTarget = ResolveFollowupTargetToEntity( concept, *criteria, response, m_pPostponedFollowup );
			}
			else
#endif
			{
				DispatchFollowupThroughQueue( followup->followup_concept, followup->followup_contexts, 
					ResolveFollowupTargetToEntity( concept, *criteria, response, followup ), 
					followupTime, GetOuter() );
			}
		}
		else
		{
			DispatchScriptFollowupThroughQueue( scriptfollowup.hScript, scriptfollowup.hSourceScope,
				followupTime, GetOuter(), criteria );
		}
	}

	return bSuc;
}

// This is a gimmick used when a negative delay is specified in a followup, which is a shorthand
// for "this many seconds after the beginning of the line" rather than "this may seconds after the end
// of the line", eg to create a THEN rule when two characters talk over each other.
// It's static to avoid accidental use of the postponed followup/target members.
void CAI_ExpresserWithFollowup::DispatchFollowupThroughQueue( const AIConcept_t &concept,
															  const char * RESTRICT criteriaStr,
															  const CResponseQueue::CFollowupTargetSpec_t &target,
															  float delay,
															  CBaseEntity * RESTRICT pOuter
															 )
{
	AI_CriteriaSet criteria;
	// Don't add my own criteria! GatherCriteria( &criteria, followup.followup_concept, followup.followup_contexts );
	CTerrorPlayer *ptplayer = ToTerrorPlayer(pOuter);
	AssertMsg(ptplayer || dynamic_cast<CFlexExpresser *>(pOuter) , "Non-CTerrorPlayer tried to dispatch a followup concept");
	if (ptplayer)
	{
		const char * const RESTRICT survName = GetResponseName( ptplayer );
		criteria.AppendCriteria( "Subject", survName );
		criteria.AppendCriteria( "From", survName );
	}
	else
	{
		criteria.AppendCriteria( "From", STRING( pOuter->GetEntityName() ) );
	}
	criteria.Merge( criteriaStr );
	g_ResponseQueueManager.GetQueue()->Add( concept, &criteria, gpGlobals->curtime + delay, target, pOuter );
}



//-----------------------------------------------------------------------------
// Purpose: Puts a scripted followup event into a queue to be executed later.
//-----------------------------------------------------------------------------
// This is a gimmick used when a negative delay is specified in a followup, which is a shorthand
// for "this many seconds after the beginning of the line" rather than "this may seconds after the end
// of the line", eg to create a THEN rule when two characters talk over each other.
// It's static to avoid accidental use of the postponed followup/target members.
void CAI_ExpresserWithFollowup::DispatchScriptFollowupThroughQueue( HSCRIPT callable, HSCRIPT sourcescope, float fTriggerDelay, CBaseEntity *pOuter,
																   AI_CriteriaSet *pOriginalQuery   )
{
	AI_CriteriaSet criteria;
	// Don't add my own criteria! GatherCriteria( &criteria, followup.followup_concept, followup.followup_contexts );
	CTerrorPlayer *ptplayer = ToTerrorPlayer(pOuter);
	if (ptplayer)
	{
		const char * const RESTRICT survName = GetResponseName( ptplayer );
		criteria.AppendCriteria( "Subject", survName );
		criteria.AppendCriteria( "From", survName );
	}
	else
	{
		criteria.AppendCriteria( "From", STRING( pOuter->GetEntityName() ) );
	}
	criteria.Merge( pOriginalQuery );
	g_ResponseQueueManager.GetScriptQueue()->Add( callable, sourcescope, gpGlobals->curtime + fTriggerDelay, pOuter, &criteria );
}


//-----------------------------------------------------------------------------
// Purpose: Handles the new concept objects
//-----------------------------------------------------------------------------
void CAI_ExpresserWithFollowup::SpeakDispatchFollowup( AI_ResponseFollowup &followup )
{
	if ( !m_followupTarget.IsValid() )
		return;

	// If a specific entity target is given, use the old pathway for now
	if ( m_followupTarget.m_iTargetType == kDRT_SPECIFIC && followup.followup_delay == 0 )
	{
		CBaseEntity *pTarget = m_followupTarget.m_hHandle.Get();
		if (!pTarget)
		{
			return;
		}
		DispatchComeback( this, GetOuter(), pTarget, followup );
	}
	else
	{
		DispatchFollowupThroughQueue( followup.followup_concept, followup.followup_contexts, m_followupTarget, followup.followup_delay, GetOuter() );
	}
	// clear out the followup member just in case.
	m_pPostponedFollowup = NULL;
	m_followupTarget.m_iTargetType = kDRT_MAX;
}

void CAI_ExpresserWithFollowup::OnSpeechFinished()
{
	if (m_pPostponedFollowup && m_pPostponedFollowup->IsValid())
	{
		return SpeakDispatchFollowup(*m_pPostponedFollowup);
	}
}




void CC_RR_ForceConcept_f( const CCommand &args )
{
	if ( args.ArgC() < 3 )
	{
		Msg("USAGE: rr_forceconcept <target> <concept> \"criteria1:value1,criteria2:value2,...\"\n");
		return;
	}

	AI_CriteriaSet criteria;
	if ( args.ArgC() >= 3 )
	{
		const char *criteriastring = args[3];
		criteria.Merge( criteriastring );
	}

	AIConcept_t concept( args[2] );
	QueueSpeak( concept, ResolveFollowupTargetToEntity( concept, criteria, args[1] ), criteria );
}


static ConCommand rr_forceconcept( "rr_forceconcept", CC_RR_ForceConcept_f, 
								  "fire a response concept directly at a given character.\n"
								  "USAGE: rr_forceconcept <target> <concept> \"criteria1:value1,criteria2:value2,...\"\n"
								  "criteria values are optional.\n"
#ifdef TERROR
								  "target may also be 'any', 'all', etc."
#endif
								  , FCVAR_CHEAT );

// cbase must be the first include file in a .cpp file!!!
#include "cbase.h"

#include "deathpanel.h"
#include "terrorshared.h"
#include "clientmode_shared.h"
#include "vgui_controls/animationcontroller.h"
#include "clientterrorplayerresource.h"
#include "clientterrorplayer.h"
#include "fmtstr.h"
#include "vgui_avatarimage.h"
#include <vgui/ilocalize.h>
#include "terrorclientmode.h"

#ifndef	NO_STEAM
#include	"CegClientWrapper.h"
#endif

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

ConVar ShowTickets( "cl_show_tickets", "0", FCVAR_NONE );

//--------------------------------------------------------------------------------------------------------
DECLARE_BUILD_FACTORY( DeathPanel );


//--------------------------------------------------------------------------------------------------------
DeathPanel::DeathPanel( Panel *parent, const char *name ) : BaseClass( parent, name )
{
#if !defined(NO_STEAM) && defined(USE_CEG)
	Steamworks_TestSecret() ; 
	Steamworks_SelfCheck() ; 
#endif
	m_deathStats = NULL;
}


//--------------------------------------------------------------------------------------------------------
DeathPanel::~DeathPanel()
{
	if ( m_deathStats )
	{
		m_deathStats->deleteThis();
		m_deathStats = NULL;
	}

	TerrorClientMode *clientmode = GetTerrorClientMode();
	if ( clientmode )
	{
		clientmode->RemoveHudPosition( TerrorClientMode::HUD_POSITION_DEATH );
	}
}


//--------------------------------------------------------------------------------------------------------
void DeathPanel::SetVisible( bool state )
{
	if ( BaseClass::IsVisible() == state )
		return;

	BaseClass::SetVisible( state );

	TerrorClientMode *clientmode = GetTerrorClientMode();
	if ( clientmode )
	{
		if ( state )
		{
			clientmode->AddHudPosition( TerrorClientMode::HUD_POSITION_DEATH );
		}
		else
		{
			clientmode->RemoveHudPosition( TerrorClientMode::HUD_POSITION_DEATH );
		}
	}
}


//--------------------------------------------------------------------------------------------------------
void DeathPanel::SetDeathStats( KeyValues *data )
{
	if ( m_deathStats )
	{
		m_deathStats->deleteThis();
		m_deathStats = NULL;
	}

	if ( data )
	{
		m_deathStats = data->MakeCopy();
	}

	InvalidateLayout( true, true );
}


//--------------------------------------------------------------------------------------------------------
void DeathPanel::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	LoadControlSettings( "resource/UI/DeathInfected.res" );

	BaseClass::ApplySchemeSettings( pScheme );

	switch ( m_deathStats ? m_deathStats->GetInt( "class" ) : ZOMBIE_NORMAL )
	{
	case ZOMBIE_HUNTER:
		PopulateHunterDeathPanels();
		break;

	case ZOMBIE_SMOKER:
		PopulateSmokerDeathPanels();
		break;

	case ZOMBIE_BOOMER:
		PopulateBoomerDeathPanels();
		break;

	case ZOMBIE_TANK:
		PopulateTankDeathPanels();
		break;

	default:
		SetVisible( false );
	}
}


//--------------------------------------------------------------------------------------------------------
void DeathPanel::OnThink( void )
{
	UpdateRankings();

	if ( IsVisible() )
	{
		TerrorClientMode *clientmode = GetTerrorClientMode();
		if ( clientmode )
		{
			clientmode->MarkDeathPanelOpen();
		}
	}
}


//--------------------------------------------------------------------------------------------------------
struct PZScoreType
{
	const char *name;
	int score;
	int tankTickets;
	int playerIndex;
	bool isLocal;
};


//--------------------------------------------------------------------------------------------------------
static int ScoreSort( const PZScoreType *data1, const PZScoreType *data2 )
{
	if ( data1->score != data2->score )
		return data1->score < data2->score;

	// Ties go to lower playerIndex for deterministic sorting
	return data1->playerIndex < data2->playerIndex;
}


//--------------------------------------------------------------------------------------------------------
void DeathPanel::UpdateRankings( void )
{
	C_TerrorPlayerResource *playerResource = TerrorPlayerResource();
	if ( !playerResource )
		return;

	C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
	if ( !localPlayer )
		return;

	if ( !IsVisible() )
		return;

	// throttle ranking update
	if ( m_rankingTimer.HasStarted() && m_rankingTimer.GetElapsedTime() < 1.0f )
		return;

	//--------------------------------------------------------------------------------------------------------
	// All PZs see the rankings
	CUtlVector< PZScoreType > scores;
	for ( int playerIndex = 1; playerIndex <= gpGlobals->maxClients; ++playerIndex )
	{
		if ( !g_PR->IsConnected( playerIndex ) )
			continue;

		if ( g_PR->GetTeam( playerIndex ) != TEAM_ZOMBIE )
			continue;

		if ( g_PR->IsFakePlayer( playerIndex ) )
			continue;

		PZScoreType score = { g_PR->GetPlayerName( playerIndex ), g_PR->GetPlayerScore( playerIndex ), g_PR->GetTankTickets( playerIndex ), playerIndex, g_PR->IsLocalPlayer( playerIndex ) };
		scores.AddToTail( score );
	}

	scores.Sort( ScoreSort );

	CFmtStrN<64> control;
	control.sprintf( "TicketsTitle" );
	SetControlVisible( control.Access(), ShowTickets.GetBool() );

	int rank;
	for ( rank=0; rank<scores.Count(); ++rank )
	{
		control.sprintf( "PZBackground%d", rank+1 );
		SetControlVisible( control.Access(), scores[rank].isLocal );

		control.sprintf( "PZAvatar%d", rank+1 );
		CAvatarImagePanel *avatar = dynamic_cast< CAvatarImagePanel * >(FindChildByName( control.Access() ) );
		if ( avatar )
		{
			avatar->SetVisible( true );
			avatar->SetPlayerByIndex( scores[rank].playerIndex );
		}
		SetControlVisible( control.Access(), true );

		control.sprintf( "PZName%d", rank+1 );
		SetControlVisible( control.Access(), true );
		SetControlString( control.Access(), scores[rank].name );

		control.sprintf( "PZPoints%d", rank+1 );
		SetControlVisible( control.Access(), true );
		SetControlString( control.Access(), VarArgs( "%d", scores[rank].score ) );

		control.sprintf( "PZTankTickets%d", rank+1 );
		SetControlVisible( control.Access(), ShowTickets.GetBool() );
		SetControlString( control.Access(), VarArgs( "%d", scores[rank].tankTickets ) );

		control.sprintf( "PZLine%d", rank+2 );
		SetControlVisible( control.Access(), true );
	}

	while ( rank < 4 )
	{
		SetControlVisible( VarArgs( "PZBackground%d", rank+1 ), false );
		SetControlVisible( VarArgs( "PZAvatar%d", rank+1 ), false );
		SetControlVisible( VarArgs( "PZName%d", rank+1 ), false );
		SetControlVisible( VarArgs( "PZPoints%d", rank+1 ), false );
		SetControlVisible( VarArgs( "PZTankTickets%d", rank+1 ), false );
		SetControlVisible( VarArgs( "PZLine%d", rank+2 ), false );
		++rank;
	}
}


//--------------------------------------------------------------------------------------------------------
void DeathPanel::PopulatePZDeathPanels( void )
{
	C_TerrorPlayerResource *playerResource = TerrorPlayerResource();
	if ( !playerResource )
		return;

	C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
	if ( !localPlayer )
		return;

	SetVisible( true );

	m_rankingTimer.Invalidate();
	UpdateRankings();

	//--------------------------------------------------------------------------------------------------------
	SetControlString( "Kills", VarArgs( "%d", m_deathStats->GetInt( "kills" ) ) );
	SetControlString( "Incaps", VarArgs( "%d", m_deathStats->GetInt( "incaps" ) ) );

	//--------------------------------------------------------------------------------------------------------
	SetControlString( "TotalPoints", VarArgs( "%d", m_deathStats->GetInt( "points" ) ) );

	//--------------------------------------------------------------------------------------------------------
	int dmgBill = 0;
	C_TerrorPlayer *survivor = C_TerrorPlayer::GetPlayerByCharacter( SURVIVOR_GAMBLER );
	if ( survivor )
	{
		SetControlString( "BillTitle", survivor->GetPlayerName() );
		dmgBill = m_deathStats->GetInt( "dmgBill" );
		SetControlString( "BillDamage", VarArgs( "%d", dmgBill ) );
	}
	SetControlVisible( "BillTitle", survivor != NULL );
	SetControlVisible( "BillDamage", survivor != NULL );

	int dmgZoey = 0;
	survivor = C_TerrorPlayer::GetPlayerByCharacter( SURVIVOR_PRODUCER );
	if ( survivor )
	{
		SetControlString( "ZoeyTitle", survivor->GetPlayerName() );
		dmgZoey = m_deathStats->GetInt( "dmgZoey" );
		SetControlString( "ZoeyDamage", VarArgs( "%d", dmgZoey ) );
	}
	SetControlVisible( "ZoeyTitle", survivor != NULL );
	SetControlVisible( "ZoeyDamage", survivor != NULL );

	int dmgFrancis = 0;
	survivor = C_TerrorPlayer::GetPlayerByCharacter( SURVIVOR_COACH );
	if ( survivor )
	{
		SetControlString( "FrancisTitle", survivor->GetPlayerName() );
		dmgFrancis = m_deathStats->GetInt( "dmgFrancis" );
		SetControlString( "FrancisDamage", VarArgs( "%d", dmgFrancis ) );
	}
	SetControlVisible( "FrancisTitle", survivor != NULL );
	SetControlVisible( "FrancisDamage", survivor != NULL );

	int dmgLouis = 0;
	survivor = C_TerrorPlayer::GetPlayerByCharacter( SURVIVOR_MECHANIC );
	if ( survivor )
	{
		SetControlString( "LouisTitle", survivor->GetPlayerName() );
		dmgLouis = m_deathStats->GetInt( "dmgLouis" );
		SetControlString( "LouisDamage", VarArgs( "%d", dmgLouis ) );
	}
	SetControlVisible( "LouisTitle", survivor != NULL );
	SetControlVisible( "LouisDamage", survivor != NULL );

	SetControlString( "DamageDealt", VarArgs( "%d", dmgBill + dmgZoey + dmgFrancis + dmgLouis ) );
}


//--------------------------------------------------------------------------------------------------------
void DeathPanel::PopulateHunterDeathPanels( void )
{
	PopulatePZDeathPanels();

	SetControlString( "AsA", "#L4D_pz_AsAHunter" );

	SetControlString( "Ability1Title", "#L4D_pz_PounceCount" );
	SetControlString( "Ability1", VarArgs( "%d", m_deathStats->GetInt( "pounces" ) ) );

	SetControlString( "Ability2Title", "#L4D_pz_LungeCount" );
	SetControlString( "Ability2", VarArgs( "%d", m_deathStats->GetInt( "lunges" ) ) );

	const char *hints[] = {
		"#L4D_Hint_pz_falling",
		"#L4D_Hint_pz_glows",
		"#L4D_Hint_pz_ledge_hanger",
		"#L4D_Hint_pz_bash",
		"#L4D_Hint_pz_break_doors",

		"#L4D_Hint_hunter_leap",
		"#L4D_Hint_hunter_leap_aim",
		"#L4D_Hint_hunter_push",
		"#L4D_Hint_hunter_wallkick",
		"#L4D_Hint_hunter_pounce",
		"#L4D_Hint_hunter_pounce_committed",
		"#L4D_Hint_hunter_pounce_defense",
		"#L4D_Hint_hunter_pounce_incaps",
	};

	int hintIndex = RandomInt( 0, ARRAYSIZE( hints ) - 1 );
	UTIL_SetControlStringWithKeybindings( this, "HintText", hints[hintIndex] );
	SetControlVisible( "HintText", true );
}


//--------------------------------------------------------------------------------------------------------
void DeathPanel::PopulateSmokerDeathPanels( void )
{
	PopulatePZDeathPanels();

	SetControlString( "AsA", "#L4D_pz_AsASmoker" );

	SetControlString( "Ability1Title", "#L4D_pz_HangCount" );
	SetControlString( "Ability1", VarArgs( "%d", m_deathStats->GetInt( "chokes" ) ) );

	SetControlString( "Ability2Title", "#L4D_pz_PullCount" );
	SetControlString( "Ability2", VarArgs( "%d", m_deathStats->GetInt( "pulls" ) ) );

	const char *hints[] = {
		"#L4D_Hint_pz_falling",
		"#L4D_Hint_pz_glows",
		"#L4D_Hint_pz_ledge_hanger",
		"#L4D_Hint_pz_bash",
		"#L4D_Hint_pz_break_doors",

		"#L4D_Hint_smoker_choke",
		"#L4D_Hint_smoker_choke_committed",
		"#L4D_Hint_smoker_death_cloud",
		"#L4D_Hint_smoker_poison",
	};

	int hintIndex = RandomInt( 0, ARRAYSIZE( hints ) - 1 );
	UTIL_SetControlStringWithKeybindings( this, "HintText", hints[hintIndex] );
	SetControlVisible( "HintText", true );
}


//--------------------------------------------------------------------------------------------------------
void DeathPanel::PopulateBoomerDeathPanels( void )
{
	PopulatePZDeathPanels();

	SetControlString( "AsA", "#L4D_pz_AsABoomer" );

	SetControlString( "Ability1Title", "#L4D_pz_VomitCount" );
	SetControlString( "Ability1", VarArgs( "%d", m_deathStats->GetInt( "vomits" ) ) );

	SetControlString( "Ability2Title", "#L4D_pz_BoomerBombCount" );
	SetControlString( "Ability2", VarArgs( "%d", m_deathStats->GetInt( "splats" ) ) );

	const char *hints[] = {
		"#L4D_Hint_pz_falling",
		"#L4D_Hint_pz_glows",
		"#L4D_Hint_pz_ledge_hanger",
		"#L4D_Hint_pz_bash",
		"#L4D_Hint_pz_break_doors",

		"#L4D_Hint_boomer_slow",
		"#L4D_Hint_boomer_pop",
		"#L4D_Hint_boomer_bomb",
		"#L4D_Hint_boomer_vomit",
		"#L4D_Hint_boomer_vomit_blind",
		"#L4D_Hint_boomer_it",
		"#L4D_Hint_boomer_recharge",
		"#L4D_Hint_boomer_vomit_no_move",
	};

	int hintIndex = RandomInt( 0, ARRAYSIZE( hints ) - 1 );
	UTIL_SetControlStringWithKeybindings( this, "HintText", hints[hintIndex] );
	SetControlVisible( "HintText", true );
}


//--------------------------------------------------------------------------------------------------------
void DeathPanel::PopulateTankDeathPanels( void )
{
	PopulatePZDeathPanels();

	SetControlString( "AsA", "#L4D_pz_AsATank" );

	SetControlString( "Ability1Title", "#L4D_pz_TankPunchCount" );
	SetControlString( "Ability1", VarArgs( "%d", m_deathStats->GetInt( "claws" ) ) );

	SetControlString( "Ability2Title", "#L4D_pz_TankThrowCount" );
	SetControlString( "Ability2", VarArgs( "%d", m_deathStats->GetInt( "throws" ) ) );

	const char *hints[] = {
		"#L4D_Hint_pz_falling",
		"#L4D_Hint_pz_glows",
		"#L4D_Hint_pz_ledge_hanger",
		"#L4D_Hint_pz_bash",
		"#L4D_Hint_pz_break_doors",

		"#L4D_Hint_tank_health",
		"#L4D_Hint_tank_self_control",
		"#L4D_Hint_tank_throw",
		"#L4D_Hint_tank_attack_incaps",
		"#L4D_Hint_tank_break_walls",
		"#L4D_Hint_tank_punch_cars",
	};

	int hintIndex = RandomInt( 0, ARRAYSIZE( hints ) - 1 );
	UTIL_SetControlStringWithKeybindings( this, "HintText", hints[hintIndex] );
	SetControlVisible( "HintText", true );
}


//--------------------------------------------------------------------------------------------------------

// Copyright 2006 Turtle Rock Studios, Inc.

#include "cbase.h"
#include "hud.h"
#include "hudelement.h"
#include "hud_macros.h"
#include "iclientmode.h"
#include "terrorshared.h"
#include "clientterrorplayer.h"
#include "terrorgamerules.h"

#include <vgui/ischeme.h>
#include <vgui/isurface.h>
#include <vgui/ilocalize.h>
#include <keyvalues.h>
#include <vgui_controls/animationcontroller.h>
#include <vgui_controls/editablepanel.h>
#include <vgui_controls/label.h>
#include "vgui/ivgui.h"
#include "c_l4d_gamestats.h"

#include "survivorbot/survivorbotclient.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

const char *pszLocalizationStringForHitAnn[HITANN_COUNT] =
{
	"",								//	HITANN_UNKNOWN
	"#L4D_KILLED",					//  HITANN_DEATHMSG,
	"#L4D_INCAPACITATE",			//  HITANN_INCAP,
	"#L4D_KILLED",					//  HITANN_SURVIVOR_DEATHMSG,
	"#L4D_DEFIBRILLATOR_USED",		//  HITANN_DEFIBRILLATOR_USED,
	"#L4D_VS_REACHED_MARKER",		//	HITANN_VS_REACHED_MARKER
	"#L4D_SCAVENGE_DESTROY_GASCAN", //  HITANN_SCAVENGE_DESTROY_GASCAN

	// Infected 
	"#L4D_HIT_ASSIST",				//			"%s1 assisted against %s2"
	"#L4D_HIT_ASSIST_ATTACK",		// 			"%s1 hit %s2, assisted by %s3"
	"#L4D_HIT_ATTACK",				//			"%s1 hit %s2"
	"#L4D_HIT_PUSH_ASSIST_ATTACK",	//			"%s1 pushed %s2, assisted by %s3"
	"#L4D_HIT_PUSH_ATTACK",			//			"%s1 pushed %s2"
	"#L4D_HIT_POUNCE_ATTACK",		//			"%s1 pounced %s2 for %s3 damage"
	"#L4D_INCAPACITATE_ASSIST",		//			"%s1 assisted incapacitating %s2"
	"#L4D_INCAPACITATE",			//			"%s1 incapacitated %s2"

	// Survivor
	"#L4D_OnAwardSaved",			//			"%s1 saved %s2"
	"#L4D_OnAwardSharing",			//			"%s1 gave health to %s2"
	"#L4D_OnAwardSharingAdrenaline",	//			"%s1 gave adrenaline to %s2"
	"#L4D_OnAwardProtector",		//			"%s1 protected %s2"
	"#L4D_OnAwardRescuer",			//			"%s1 rescued %s2"
	"#L4D_OnAwardMedic",			//			"%s1 healed %s2"

	// Survival
	"#L4D_BronzeMedalEarned",
	"#L4D_SilverMedalEarned",
	"#L4D_GoldMedalEarned",
};

#define DMGRECORD_FADETIME		2.0
#define DMGRECORD_ALPHA			255

#define NUM_RECORD_LINES		(MAX_INFECTED + 1)		// +1 for the death msg

enum floating_number_directions
{
	FN_DIR_UP,
	FN_DIR_DOWN,
	FN_DIR_LEFT,
	FN_DIR_RIGHT,
};

#define LINE_KILL_LABEL		0

ConVar hud_deathnotice_bots( "hud_deathnotice_bots", "1", FCVAR_NONE, "Show death notices for bots" );
ConVar hud_deathnotice_threats( "hud_deathnotice_threats", "0", FCVAR_NONE, "Show death notices for Tanks and Threats" );
ConVar hud_dmgrecord_persisttime_deaths( "hud_dmgrecord_persisttime_deaths", "4.0", FCVAR_NONE, "Time to show death related lines in the damage record." );
ConVar hud_dmgrecord_persisttime_other( "hud_dmgrecord_persisttime_other", "2.0", FCVAR_NONE, "Time to show non-death related lines in the damage record." );

//---------------------------------------------------------------------------------------------
// Purpose:  Scrolls a floating number up the screen to indicate achievement progression
//---------------------------------------------------------------------------------------------
class CFloatingAchievementNumber : public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( CFloatingAchievementNumber, vgui::EditablePanel );
public:
	CFloatingAchievementNumber( int iProgress, int x, int y, floating_number_directions iDir, vgui::Panel* pParent );
	virtual ~CFloatingAchievementNumber();

	virtual void ApplySchemeSettings( vgui::IScheme *scheme );
	virtual void OnThink();

protected:
	vgui::Label *m_pNumberLabel;
	int m_iStartX;
	int m_iStartY;
	int m_iProgress;
	floating_number_directions m_iDirection;
	float m_fStartTime;

	CPanelAnimationVarAliasType( int, m_iScrollDistance, "ScrollDistance", "40", "proportional_int" );		// how far the floating number will scroll up before disappearing completely
};

//--------------------------------------------------------------------------------------------------------
class CHudPZDamageRecordPanel : public vgui::EditablePanel, public CHudElement
{
	DECLARE_CLASS_SIMPLE( CHudPZDamageRecordPanel, vgui::EditablePanel );
public:
	CHudPZDamageRecordPanel( const char *pElementName );

	virtual void Init( void );
	virtual void LevelInit( void );
	virtual bool ShouldDraw( void );
	virtual void ApplySettings( KeyValues *inResourceData );
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	void		 MsgFunc_PZDmgMsg( bf_read &msg );
	void		 OnTick( void );
	virtual void FireGameEvent( IGameEvent *event );

private:
	int			 FindLineForPlayer( C_TerrorPlayer *pAttacker, C_TerrorPlayer *pTarget );
	void		 ParseDmgMsg( hit_announcement_t iType, C_TerrorPlayer *pAttacker, C_TerrorPlayer *pTarget, C_TerrorPlayer *pAssistingPlayer, int iExtraNum );

private:
	struct linedata_t
	{
		CHandle<C_TerrorPlayer>		m_hPlayer;
		CHandle<C_TerrorPlayer>		m_hTarget;
		vgui::Label					*m_pRecordLabel;
		int							m_iCurType;
		int							m_iCurAmount;
		float						m_flStartFadeAt;
	};
	linedata_t		m_pLines[NUM_RECORD_LINES];
	vgui::Panel		*m_pKillLabelBG;
	int				m_iVisibleLines;
	int				m_iLabelAlignment;
	floating_number_directions m_iFloatDirections;
	bool			m_bScavengeOrSurvivalMode;

};

DECLARE_HUDELEMENT_FLAGS( CHudPZDamageRecordPanel, HUDELEMENT_SS_FULLSCREEN_ONLY );
DECLARE_HUD_MESSAGE( CHudPZDamageRecordPanel, PZDmgMsg );

//--------------------------------------------------------------------------------------------------------
CHudPZDamageRecordPanel::CHudPZDamageRecordPanel( const char *pElementName ) : CHudElement(pElementName), BaseClass( NULL, "HudPZDamageRecord" )
{
	vgui::Panel *pParent = GetFullscreenClientMode()->GetViewport();
	SetParent( pParent );

	for ( int i = 0; i < NUM_RECORD_LINES; i++ )
	{
		m_pLines[i].m_hPlayer = NULL;
		m_pLines[i].m_hTarget = NULL;
		m_pLines[i].m_pRecordLabel = NULL;
		m_pLines[i].m_flStartFadeAt = -1;
	}

	m_pKillLabelBG = NULL;

	m_iVisibleLines = 0;
	m_bScavengeOrSurvivalMode = false;

	vgui::ivgui()->AddTickSignal( GetVPanel(), 50 );
}

//--------------------------------------------------------------------------------------------------------
void CHudPZDamageRecordPanel::Init()
{
	HOOK_HUD_MESSAGE( CHudPZDamageRecordPanel, PZDmgMsg );

	ListenForGameEvent( "player_death" );
	ListenForGameEvent( "player_incapacitated" );
	ListenForGameEvent( "survival_goal_reached" );
	ListenForGameEvent( "defibrillator_used" );
	ListenForGameEvent( "versus_marker_reached" );
}

//--------------------------------------------------------------------------------------------------------
void CHudPZDamageRecordPanel::LevelInit( void )
{
	for ( int i = 0; i < NUM_RECORD_LINES; i++ )
	{
		m_pLines[i].m_hPlayer = NULL;
		m_pLines[i].m_hTarget = NULL;
		m_pLines[i].m_flStartFadeAt = -1;
	}
	m_iVisibleLines = 0;
}

//--------------------------------------------------------------------------------------------------------
void CHudPZDamageRecordPanel::ApplySettings( KeyValues *inResourceData )
{
	BaseClass::ApplySettings( inResourceData );

	const char *alignmentString = inResourceData->GetString( "label_textalign", "" );
	m_iLabelAlignment = -1;
	m_iFloatDirections = FN_DIR_LEFT;
	if ( !stricmp(alignmentString, "north-west") )
	{
		m_iLabelAlignment = vgui::Label::a_northwest;
		m_iFloatDirections = FN_DIR_RIGHT;
	}
	else if ( !stricmp(alignmentString, "north") )
	{
		m_iLabelAlignment = vgui::Label::a_north;
		m_iFloatDirections = FN_DIR_LEFT;
	}
	else if ( !stricmp(alignmentString, "north-east") )
	{
		m_iLabelAlignment = vgui::Label::a_northeast;
		m_iFloatDirections = FN_DIR_LEFT;
	}
	else if ( !stricmp(alignmentString, "west") )
	{
		m_iLabelAlignment = vgui::Label::a_west;
		m_iFloatDirections = FN_DIR_RIGHT;
	}
	else if ( !stricmp(alignmentString, "center") )
	{
		m_iLabelAlignment = vgui::Label::a_center;
		m_iFloatDirections = FN_DIR_LEFT;
	}
	else if ( !stricmp(alignmentString, "east") )
	{
		m_iLabelAlignment = vgui::Label::a_east;
		m_iFloatDirections = FN_DIR_LEFT;
	}
	else if ( !stricmp(alignmentString, "south-west") )
	{
		m_iLabelAlignment = vgui::Label::a_southwest;
		m_iFloatDirections = FN_DIR_RIGHT;
	}
	else if ( !stricmp(alignmentString, "south") )
	{
		m_iLabelAlignment = vgui::Label::a_south;
		m_iFloatDirections = FN_DIR_LEFT;
	}
	else if ( !stricmp(alignmentString, "south-east") )
	{
		m_iLabelAlignment = vgui::Label::a_southeast;
		m_iFloatDirections = FN_DIR_LEFT;
	}
}

//--------------------------------------------------------------------------------------------------------
void CHudPZDamageRecordPanel::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	LoadControlSettings( "Resource/UI/HUD/PZDamageRecordPanel.res" );

	// we want to override some .res file settings for vertical splitscreen scavenge/survival mode
	if ( m_bScavengeOrSurvivalMode )
	{
		if ( engine->IsSplitScreenActive() )
		{
			ConVarRef ss_verticalsplit( "ss_verticalsplit" );
			if ( ss_verticalsplit.IsValid() && ss_verticalsplit.GetBool() )
			{
				// left align the panel if we're in survival or scavenge game mode
				m_iLabelAlignment = vgui::Label::a_west;
				m_iFloatDirections = FN_DIR_RIGHT;

				// are we scavenge game mode?
				if ( TerrorGameRules() && CTerrorGameRules::IsScavengeMode() && !TerrorGameRules()->IsInIntro() )
				{
					int nXPos, nYPos;
					GetPos( nXPos, nYPos );
					SetPos( nXPos, nYPos + YRES(32) ); // nudge the panel down a little to account for the infected spectator panel
				}
			}
		}
	}

	for ( int i = 0; i < NUM_RECORD_LINES; i++ )
	{
		m_pLines[i].m_pRecordLabel = dynamic_cast<vgui::Label *>( FindChildByName( VarArgs("recordlabel%d",i) ));

		if ( m_pLines[i].m_pRecordLabel && m_iLabelAlignment != -1 )
		{
			m_pLines[i].m_pRecordLabel->SetContentAlignment( (vgui::Label::Alignment)m_iLabelAlignment );
		}
	}

	m_pKillLabelBG = FindChildByName( "label4background" );

	BaseClass::ApplySchemeSettings( pScheme );

	OnTick();
}


//--------------------------------------------------------------------------------------------------------
bool CHudPZDamageRecordPanel::ShouldDraw( void )
{
	Panel *pVote = GetClientMode()->GetViewport()->FindChildByName( "CHudVote" );
	if ( pVote && pVote->IsVisible() )
	{
		return false;
	}

	return ( m_iVisibleLines > 0 && CHudElement::ShouldDraw() );
}

//--------------------------------------------------------------------------------------------------------
void CHudPZDamageRecordPanel::MsgFunc_PZDmgMsg( bf_read &msg )
{
	int iType = msg.ReadByte();
	int iUserID = msg.ReadShort();
	C_TerrorPlayer *pAttacker = iUserID <= 0 ? NULL : ToTerrorPlayer( UTIL_PlayerByUserId( iUserID ) );
	iUserID = msg.ReadShort();
	C_TerrorPlayer *pTarget = iUserID <= 0 ? NULL : ToTerrorPlayer( UTIL_PlayerByUserId( iUserID ) );
	iUserID = msg.ReadShort();
	C_TerrorPlayer *pAssistingPlayer = iUserID <= 0 ? NULL : ToTerrorPlayer( UTIL_PlayerByUserId( iUserID ) );
	int iExtraNum = msg.ReadShort();

	ParseDmgMsg( (hit_announcement_t)iType, pAttacker, pTarget, pAssistingPlayer, iExtraNum );
}

//--------------------------------------------------------------------------------------------------------
int CHudPZDamageRecordPanel::FindLineForPlayer( C_TerrorPlayer *pAttacker, C_TerrorPlayer *pTarget )
{
	if ( !pAttacker )
		return -1;

	// Skip the first line, it's used for death messages
	const int iFirstPlayerLine = 1;
	const int iNumPlayerLines = NUM_RECORD_LINES;

	for ( int i = iFirstPlayerLine; i < iNumPlayerLines; i++ )
	{
		if ( m_pLines[i].m_hPlayer == pAttacker && m_pLines[i].m_hTarget == pTarget )
			return i;
	}

	C_BasePlayer *pLocal = C_BasePlayer::GetLocalPlayer();
	// Didn't find the player in the list yet, find the first blank line
	for ( int i = iFirstPlayerLine; i < iNumPlayerLines; i++ )
	{
		if ( m_pLines[i].m_hPlayer && pLocal && m_pLines[i].m_hPlayer->GetTeamNumber() == pLocal->GetTeamNumber() )
			continue;

		m_pLines[i].m_hTarget = pTarget;
		m_pLines[i].m_hPlayer = pAttacker;
		m_pLines[i].m_iCurType = HITANN_UNKNOWN;
		return i;
	}

	// No blank lines. Overwrite another player's line if we are the scorer.
	C_TerrorPlayer *pLocalTP = ToTerrorPlayer( pLocal );
	if ( pLocalTP && pLocalTP == pAttacker )
	{
		for ( int i = iFirstPlayerLine; i < iNumPlayerLines; i++ )
		{
			if ( m_pLines[i].m_hPlayer == pLocalTP )
				continue;

			m_pLines[i].m_hTarget = pTarget;
			m_pLines[i].m_hPlayer = pAttacker;
			m_pLines[i].m_iCurType = HITANN_UNKNOWN;
			return i;
		}
	}

	return -1;
}

//--------------------------------------------------------------------------------------------------------
void CHudPZDamageRecordPanel::ParseDmgMsg( hit_announcement_t iType, C_TerrorPlayer *pAttacker, C_TerrorPlayer *pTarget, C_TerrorPlayer *pAssistingPlayer, int iExtraNum )
{
	// must have attacker and target for valid msg.  assister is optional.
	if ( !pAttacker || !pTarget )
		return;

	// Tracks events such as protecting a team mate, being protected, being revived, etc that don't generate a "game event".
	C_CL4D_GameStats.ParseHUDDisplayMsg( iType, pAttacker, pTarget );

	int iLine = -1;
	if ( iType <= LAST_DEATHMSG_ANNOUNCEMENT )
	{
		iLine = LINE_KILL_LABEL;
	}
	else
	{
		iLine = FindLineForPlayer( pAttacker, pTarget );
	}

	if ( iLine == -1 || iType <= HITANN_UNKNOWN || iType >= HITANN_COUNT )
		return;
	if ( !m_pLines[iLine].m_pRecordLabel )
		return;

	// We play sounds when lower priority messages trigger, so that even if they're ignored, you get feedback.
	C_BasePlayer *pLocal = C_BasePlayer::GetLocalPlayer();
	if ( pLocal && pLocal == pAttacker && CTerrorGameRules::HasPlayerControlledZombies()  )
	{
		// Play a sound to the local player
		CLocalPlayerFilter filter;
		C_BaseEntity::EmitSound( filter, SOUND_FROM_LOCAL_PLAYER, "Hint.LittleReward" );
	}

	// Ignore lower priority messages
	if ( iType < m_pLines[iLine].m_iCurType && m_pLines[iLine].m_pRecordLabel->IsVisible() )
		return;
	
	if ( m_pLines[iLine].m_iCurType == iType && m_pLines[iLine].m_hTarget == pTarget )
	{
		// If we've got a repeat, increment the count
		m_pLines[iLine].m_iCurAmount += iExtraNum ? iExtraNum : 1;
	}
	else
	{
		m_pLines[iLine].m_iCurType = iType;
		m_pLines[iLine].m_iCurAmount = iExtraNum ? iExtraNum : 1;
		m_pLines[iLine].m_hTarget = pTarget;
	}

	// Now recalculate the line
	wchar_t szBuf[4][128];
	wchar_t *pszFormat = g_pVGuiLocalize->Find( pszLocalizationStringForHitAnn[iType] );
	wchar_t *pLocalizedNameAttacker = NULL, *pLocalizedNameTarget = NULL, *pLocalizedNameAssister = NULL;

	// attacker name
	if ( FBitSet( pAttacker->GetFlags(), FL_FAKECLIENT ) )
	{
		if ( pAttacker->GetTeamNumber() == TEAM_ZOMBIE )
		{
			pLocalizedNameAttacker = g_pVGuiLocalize->Find( ZombieClassLocalizedName( pAttacker->GetClass() ) );
		}
		else if ( pAttacker->IsOnASurvivorTeam() )
		{
			C_SurvivorBot *pBot = dynamic_cast< C_SurvivorBot *>( pAttacker );
			if ( pBot && !pBot->HasAHumanSpectator() )
			{
				pLocalizedNameAttacker = g_pVGuiLocalize->Find( SurvivorCharacterLocalizedDisplayName( pAttacker->GetCharacter() ) );
			}
		}
	}

	if ( !pLocalizedNameAttacker )
	{
		g_pVGuiLocalize->ConvertANSIToUnicode( pAttacker->GetPlayerName(), szBuf[0], sizeof(szBuf[0]) );
		pLocalizedNameAttacker = szBuf[0];
	}

	// target name
	if ( FBitSet( pTarget->GetFlags(), FL_FAKECLIENT ) )
	{
		if ( pTarget->GetTeamNumber() == TEAM_ZOMBIE )
		{
			pLocalizedNameTarget = g_pVGuiLocalize->Find( ZombieClassLocalizedName( pTarget->GetClass() ) );
		}
		else if ( pTarget->IsOnASurvivorTeam() )
		{
			C_SurvivorBot *pBot = dynamic_cast< C_SurvivorBot *>( pTarget );
			if ( pBot && !pBot->HasAHumanSpectator() )
			{
				pLocalizedNameTarget = g_pVGuiLocalize->Find( SurvivorCharacterLocalizedDisplayName( pTarget->GetCharacter() ) );
			}
		}
	}

	if ( !pLocalizedNameTarget )
	{
		g_pVGuiLocalize->ConvertANSIToUnicode( pTarget->GetPlayerName(), szBuf[1], sizeof(szBuf[1]) );
		pLocalizedNameTarget = szBuf[1];
	}

	if ( CTerrorGameRules::HasPlayerControlledZombies() )
	{
		// Append the count
		char szCount[8];
		if ( iExtraNum )
		{
			Q_snprintf( szCount, sizeof(szCount), "%d", m_pLines[iLine].m_iCurAmount );
		}
		else
		{
			Q_snprintf( szCount, sizeof(szCount), " x%d", m_pLines[iLine].m_iCurAmount );
		}
	
		g_pVGuiLocalize->ConvertANSIToUnicode( szCount, szBuf[2], sizeof(szBuf[2]) );
		
	}
	else
	{
		g_pVGuiLocalize->ConvertANSIToUnicode( "", szBuf[2], sizeof(szBuf[2]) );
	}

	wchar_t outputBuf[256];
	if ( pAssistingPlayer )
	{
		if ( FBitSet( pAssistingPlayer->GetFlags(), FL_FAKECLIENT ) )
		{
			if ( pAssistingPlayer->GetTeamNumber() == TEAM_ZOMBIE )
			{
				pLocalizedNameAssister = g_pVGuiLocalize->Find( ZombieClassLocalizedName( pAssistingPlayer->GetClass() ) );
			}
			else if ( pAssistingPlayer->IsOnASurvivorTeam() )
			{
				C_SurvivorBot *pBot = dynamic_cast< C_SurvivorBot *>( pAssistingPlayer );
				if ( pBot && !pBot->HasAHumanSpectator() )
				{
					pLocalizedNameAssister = g_pVGuiLocalize->Find( SurvivorCharacterLocalizedDisplayName( pAssistingPlayer->GetCharacter() ) );
				}
			}
		}

		if ( !pLocalizedNameAssister )
		{
			g_pVGuiLocalize->ConvertANSIToUnicode( pAssistingPlayer->GetPlayerName(), szBuf[3], sizeof(szBuf[3]) );
			pLocalizedNameAssister = szBuf[3];
		}
		
		g_pVGuiLocalize->ConstructString( outputBuf, sizeof(outputBuf), pszFormat, 3, pLocalizedNameAttacker, pLocalizedNameTarget, pLocalizedNameAssister );
	}
	else
	{
		// Hacks! 360 ConstructString does not support passing a pszFormat that does not have %s1 or %s2, but has %s3.
		if ( iType == HITANN_VS_REACHED_MARKER )
		{
			g_pVGuiLocalize->ConstructString( outputBuf, sizeof(outputBuf), pszFormat, 1, szBuf[2] );
		}
		else if ( iExtraNum )
		{
			g_pVGuiLocalize->ConstructString( outputBuf, sizeof(outputBuf), pszFormat, 3, pLocalizedNameAttacker, pLocalizedNameTarget, szBuf[2] );
		}
		else
		{
			g_pVGuiLocalize->ConstructString( outputBuf, sizeof(outputBuf), pszFormat, 2, pLocalizedNameAttacker, pLocalizedNameTarget );
		}
	}

	// If we didn't put the extra num in, append it as a times
	if ( !iExtraNum && m_pLines[iLine].m_iCurAmount > 1 && iType > LAST_DEATHMSG_ANNOUNCEMENT )
	{
		wcsncat( outputBuf, szBuf[2], sizeof(outputBuf)-1 );
	}

	m_pLines[iLine].m_pRecordLabel->SetText( outputBuf );
	m_pLines[iLine].m_pRecordLabel->SetVisible( true );
	m_pLines[iLine].m_pRecordLabel->SetAlpha( DMGRECORD_ALPHA );
	m_pLines[iLine].m_flStartFadeAt = gpGlobals->curtime + ((iLine == LINE_KILL_LABEL) ? hud_dmgrecord_persisttime_deaths.GetFloat() : hud_dmgrecord_persisttime_other.GetFloat() );
	
	m_iVisibleLines++;

	int iCW, iCT;
	m_pLines[iLine].m_pRecordLabel->GetContentSize( iCW, iCT );
	int x, y, w, t;
	m_pLines[iLine].m_pRecordLabel->GetBounds( x, y, w, t );

	if ( iLine == LINE_KILL_LABEL && m_pKillLabelBG )
	{
		int iBGWBuffer = XRES(16);
		int iBGWide = iCW + iBGWBuffer;
		int iBGTop = y - YRES(5);

		m_pKillLabelBG->SetVisible( true );
		m_pKillLabelBG->SetAlpha( DMGRECORD_ALPHA );
		m_pKillLabelBG->SetWide( iBGWide );

		if ( m_pKillLabelBG )
		{
			if ( m_iLabelAlignment == vgui::Label::a_west )
			{
				m_pKillLabelBG->SetPos( x - (iBGWBuffer * 0.5),iBGTop );
			}
			else if ( m_iLabelAlignment == vgui::Label::a_east )
			{
				m_pKillLabelBG->SetPos( x + m_pLines[iLine].m_pRecordLabel->GetWide() - iCW - (iBGWBuffer * 0.5), iBGTop );
			}
			else
			{
				m_pKillLabelBG->SetPos( x + (m_pLines[iLine].m_pRecordLabel->GetWide() - iCW - iBGWBuffer) * 0.5, iBGTop );
			}
		}
	}

	if ( CTerrorGameRules::HasPlayerControlledZombies() )
	{
		// Show the increment ping in Vs mode
		if ( !iExtraNum && m_pLines[iLine].m_iCurAmount > 1 )
		{
			int px, py;
			GetPos( px, py );
			switch ( m_iFloatDirections )
			{
			default:
			case FN_DIR_UP:
				x += (w * 0.5f);
				break;
			case FN_DIR_DOWN:
				x += (w * 0.5f);
				y += t;
				break;
			case FN_DIR_LEFT:
				y += ( t * 0.5f );

				if ( m_iLabelAlignment == vgui::Label::a_center )
				{
					x = (x + ((w - iCW)*0.5) - XRES(10));
				}
				else
				{
					x = (x + w - iCW - XRES(10));
				}
				break;
			case FN_DIR_RIGHT:
				if ( m_iLabelAlignment == vgui::Label::a_center )
				{
					x += (iCW * 0.5);
				}
				else
				{
					x += iCW;
				}
				y += ( t * 0.5f );
				break;
			}
			new CFloatingAchievementNumber( iExtraNum ? iExtraNum : 1, x + px, y + py, m_iFloatDirections, GetParent() );
		}
	}
}

//--------------------------------------------------------------------------------------------------------
void CHudPZDamageRecordPanel::OnTick( void )
{
	if ( TerrorGameRules() )
	{
		bool bScavengeOrSurvivalMode = CTerrorGameRules::IsSurvivalMode() || ( CTerrorGameRules::IsScavengeMode() && !TerrorGameRules()->IsInIntro() );

		if ( m_bScavengeOrSurvivalMode != bScavengeOrSurvivalMode )
		{
			m_bScavengeOrSurvivalMode = bScavengeOrSurvivalMode;
			InvalidateLayout( false, true );
		}
	}

	for ( int i = 0; i < NUM_RECORD_LINES; i++ )
	{
		if ( !m_pLines[i].m_pRecordLabel || !m_pLines[i].m_pRecordLabel->IsVisible() )
			continue;

		if ( m_pLines[i].m_flStartFadeAt < 0 )
		{
			m_pLines[i].m_pRecordLabel->SetVisible( false );
			if ( i == LINE_KILL_LABEL && m_pKillLabelBG )
			{
				m_pKillLabelBG->SetVisible( false );
			}
			continue;
		}

		float flDelta = (m_pLines[i].m_flStartFadeAt - gpGlobals->curtime);
		if ( flDelta > 0 )
			continue;

		const float flFadetime = 0.5;
		float frac = RemapValClamped( flDelta, 0, -flFadetime, 1.0, 0.0 );
		int alpha = frac * DMGRECORD_ALPHA;
		if ( alpha > 0 )
		{
			m_pLines[i].m_pRecordLabel->SetAlpha( alpha );
			if ( i == LINE_KILL_LABEL && m_pKillLabelBG )
			{
				m_pKillLabelBG->SetAlpha( alpha );
			}
		}
		else
		{
			m_pLines[i].m_pRecordLabel->SetVisible( false );
			m_pLines[i].m_iCurType = HITANN_UNKNOWN;
			m_pLines[i].m_flStartFadeAt = -1;
			m_pLines[i].m_iCurAmount = 0;
			m_pLines[i].m_hTarget = NULL;
			m_pLines[i].m_hPlayer = NULL;

			if ( i == LINE_KILL_LABEL && m_pKillLabelBG )
			{
				m_pKillLabelBG->SetVisible( false );
			}

			m_iVisibleLines = MAX(m_iVisibleLines-1,0);
		}
	}
}

//--------------------------------------------------------------------------------------------------------
void CHudPZDamageRecordPanel::FireGameEvent( IGameEvent *event )
{
	const char *pszEventName = event->GetName();

	if ( FStrEq( pszEventName, "defibrillator_used" ) )
	{
		C_TerrorPlayer *pPlayer = dynamic_cast< C_TerrorPlayer* >( UTIL_PlayerByUserId( event->GetInt( "userid" ) ) );
		C_TerrorPlayer *pPlayerTarget = dynamic_cast< C_TerrorPlayer* >( UTIL_PlayerByUserId( event->GetInt( "subject" ) ) );

		if ( pPlayer && pPlayerTarget )
		{
			ParseDmgMsg( HITANN_DEFIBRILLATOR_USED, pPlayer, pPlayerTarget, NULL, 0 );
		}

		return;
	}

	if ( FStrEq( pszEventName, "versus_marker_reached" ) )
	{	
		C_TerrorPlayer *pPlayer = dynamic_cast< C_TerrorPlayer* >( UTIL_PlayerByUserId( event->GetInt( "userid" ) ) );
		ParseDmgMsg( HITANN_VS_REACHED_MARKER, pPlayer, pPlayer, NULL, event->GetInt("marker") );

		// Play an exciting sound
		C_BasePlayer *pLocal = C_BasePlayer::GetLocalPlayer();
		if ( pLocal )
		{
			CLocalPlayerFilter filter;
			C_BaseEntity::EmitSound( filter, SOUND_FROM_LOCAL_PLAYER, "Survival.team_record" );
		}
		return;
	}

	// we don't need to display and death messages for bots.
	bool bVictimIsBot = event->GetBool( "victimisbot" );
	if ( bVictimIsBot && !hud_deathnotice_bots.GetBool() )
		return;

	if ( !hud_deathnotice_threats.GetBool() )
	{
		// Don't show death notices for Tanks or Witches
		if ( (!V_strcmp( event->GetString( "victimname" ), "Tank" )) || (!V_strcmp( event->GetString( "victimname" ), "Witch" )) )
			return;
	}

	if ( event->GetBool( "abort" ) )
		return;

	if ( !Q_stricmp( event->GetName(), "survival_goal_reached" ) )
	{
		if ( !Q_stricmp( event->GetString( "goalname" ), "medal" ) )
		{
			hit_announcement_t hit = HITANN_COUNT; 
			int nType = event->GetInt( "id" );
			C_TerrorPlayer *pPlayer = dynamic_cast< C_TerrorPlayer* >( UTIL_PlayerByUserId( event->GetInt( "userid" ) ) );
			switch ( nType )
			{
			case 0:
				hit = L4D_SURVIVAL_BRONZE;
				break;
			
			case 1:
				hit = L4D_SURVIVAL_SILVER;
				break;

			case 2:
				hit = L4D_SURVIVAL_GOLD;
				break;

			}
			if ( hit != HITANN_COUNT )
			{
				ParseDmgMsg( hit, pPlayer, pPlayer, NULL, 0 );
			}
		}
		return;
	}

	// If we have a userid, then the dead guy was a player
	C_TerrorPlayer *pVictim = dynamic_cast<C_TerrorPlayer*>( ClientEntityList().GetEnt( engine->GetPlayerForUserID( event->GetInt("userid") ) ) );
	C_TerrorPlayer *pAttacker = dynamic_cast<C_TerrorPlayer*>( ClientEntityList().GetEnt( engine->GetPlayerForUserID( event->GetInt("attacker") ) ) );
	if ( !pVictim || !pAttacker )
		return;
	if ( pVictim == pAttacker )
		return;

	// We don't show zombie bots killing each other
	bool bAttackerIsBot = event->GetBool( "attackerisbot" );
	if ( bVictimIsBot && bAttackerIsBot && pVictim->GetTeamNumber() == TEAM_ZOMBIE && pAttacker->GetTeamNumber() == TEAM_ZOMBIE )
		return;

	if ( pVictim->IsOnASurvivorTeam() )
	{
		if ( !Q_strcmp( event->GetName(), "player_incapacitated" ) )
		{
			ParseDmgMsg( HITANN_INCAP, pAttacker, pVictim, NULL, 0 );
		}
		else
		{
			ParseDmgMsg( HITANN_SURVIVOR_DEATHMSG, pAttacker, pVictim, NULL, 0 );
		}
	}
	else
	{
		// We ignore incapacitated messages from Tanks (other zombies don't create them), because they're going to create death events after their death anim
		if ( FStrEq(event->GetName(), "player_incapacitated") )
			return;

		ParseDmgMsg( HITANN_DEATHMSG, pAttacker, pVictim, NULL, 0 );
	}
}

//-----------------------------------------------------------------------------
// Purpose: Floating numbers showing how much achievement progress bars have gone up
//-----------------------------------------------------------------------------
CFloatingAchievementNumber::CFloatingAchievementNumber( int iProgress, int x, int y, floating_number_directions iDir, vgui::Panel* pParent )
: BaseClass( pParent, "FloatingAchievementNumber" )
{
	m_iStartX = x;
	m_iStartY = y;
	m_iProgress = iProgress;
	m_iDirection = iDir;
	m_fStartTime = gpGlobals->curtime;

	char szLabel[64];
	Q_snprintf( szLabel, sizeof( szLabel ), "+%d", iProgress );
	m_pNumberLabel = new vgui::Label( this, "FloatingNumberLabel", szLabel );
}

CFloatingAchievementNumber::~CFloatingAchievementNumber()
{
	delete m_pNumberLabel;
}

void CFloatingAchievementNumber::ApplySchemeSettings( vgui::IScheme *scheme )
{
	BaseClass::ApplySchemeSettings( scheme );

	LoadControlSettings( "resource/UI/HudAchievementFloatingNumber.res" );

	int fontHeight = vgui::surface()->GetFontTall( m_pNumberLabel->GetFont() );
	SetPos( m_iStartX, m_iStartY - ( fontHeight * 0.5f ) );
	m_pNumberLabel->SetAlpha( 0 );
	vgui::GetAnimationController()->RunAnimationCommand( m_pNumberLabel, "alpha", 255, 0, 0.3, vgui::AnimationController::INTERPOLATOR_LINEAR );

	switch ( m_iDirection )
	{
	default:
	case FN_DIR_UP:
		vgui::GetAnimationController()->RunAnimationCommand( this, "ypos", m_iStartY - m_iScrollDistance, 0, 2.0f, vgui::AnimationController::INTERPOLATOR_LINEAR );
		break;
	case FN_DIR_DOWN:
		vgui::GetAnimationController()->RunAnimationCommand( this, "ypos", m_iStartY + m_iScrollDistance, 0, 2.0f, vgui::AnimationController::INTERPOLATOR_LINEAR );
		break;
	case FN_DIR_LEFT:
		vgui::GetAnimationController()->RunAnimationCommand( this, "xpos", m_iStartX - m_iScrollDistance, 0, 2.0f, vgui::AnimationController::INTERPOLATOR_LINEAR );
		break;
	case FN_DIR_RIGHT:
		vgui::GetAnimationController()->RunAnimationCommand( this, "xpos", m_iStartX + m_iScrollDistance, 0, 2.0f, vgui::AnimationController::INTERPOLATOR_LINEAR );
		break;
	}
}

//-----------------------------------------------------------------------------
// Purpose: Delete panel when floating number has faded out
//-----------------------------------------------------------------------------
void CFloatingAchievementNumber::OnThink()
{
	if ( gpGlobals->curtime > m_fStartTime + 1.0f )
	{
		if ( m_pNumberLabel->GetAlpha() >=  255 )
		{
			m_pNumberLabel->SetAlpha( 254 );
			vgui::GetAnimationController()->RunAnimationCommand( m_pNumberLabel, "alpha", 0, 0.0, 1.0f, vgui::AnimationController::INTERPOLATOR_LINEAR );
		}
		else if ( m_pNumberLabel->GetAlpha() <= 0 )
		{
			MarkForDeletion();
			SetVisible( false );
		}
	}
	else if ( gpGlobals->curtime < m_fStartTime )
	{
		// We transitioned while I was visible, and time is now less than my start time. Go away.
		MarkForDeletion();
		SetVisible( false );
	}
}

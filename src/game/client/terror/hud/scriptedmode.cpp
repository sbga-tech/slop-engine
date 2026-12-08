//========= Copyright © 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: Display times and scores for scavenge mode
//
//=============================================================================//

#include "cbase.h"
#include "hud.h"
#include "hudelement.h"
#include "hud_macros.h"
#include "iclientmode.h"
#include "vgui/ilocalize.h"
#include "terrorgamerules.h"
#include "vgui/isurface.h"
#include "vgui/ivgui.h"
#include "vgui_controls/animationcontroller.h"
#include "vgui_controls/label.h"
#include "game_controls/iconpanel.h"
#include "clientterrorplayerresource.h"
#include "fmtstr.h"

#include "matchmaking/left4dead/imatchext_l4d.h"

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"

#define MAX_HUD_ELEM NUM_HUD_SLOTS  // this should be the "other than USER" part of the Slots... hmmm...
// and we want the user slots for just hide/unhide... also hmmmm

//--------------------------------------------------------------------------------------------------------
class CHudScriptedMode : public vgui::EditablePanel, public CHudElement
{
	DECLARE_CLASS_SIMPLE( CHudScriptedMode, vgui::EditablePanel );

public:
	CHudScriptedMode( const char *pElementName );
	virtual void Init( void );
	virtual void LevelInit( void );
	virtual bool ShouldDraw( void );
	virtual void FireGameEvent( IGameEvent *event );
	virtual void OnTick( void );

protected:
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);
	virtual void PerformLayout();
	
private:
	bool  m_bReloadHUD;

	void  ChangeElemVis( int nElem, bool bNewVis );
	void  MoveElemDelta( int iElem, int dx, int dy, int dw, int dh);
	void  CheckMoveElemTo( int iElem, float x, float y, float w, float h);

	vgui::HFont m_hStringFont;
	vgui::HFont m_hDigitsFont;
	void  SetElemFont( int iElem, bool bIsNumber );

	const char *GetCoreElemString ( int iElem );
	const char *MakeTimeString( float flTime );

	char        m_tmpStr[128];

	vgui::Label *m_pElemLabel[MAX_HUD_ELEM];

	bool        m_bAutoBlink[MAX_HUD_ELEM];

	bool        m_bElemIsNumber[MAX_HUD_ELEM];
//	bool        m_bElemChanged[MAX_HUD_ELEM];  // someday should do dirty flag/etc

	// -1 means not blinking, else time blinks started, then auto-compute 1sec blink intervals?
	float		m_fElemLastBlink[MAX_HUD_ELEM];
	int			m_iElemBlinkState[MAX_HUD_ELEM];  // 0 is off, 1 is animing to red, -1 is animing back to white
	void        BlinkStateUpdate( int iElem );
	void		BlinkStateStartStop( int iElem, bool bStart );
};

//Precahce the sound effects
PRECACHE_REGISTER_BEGIN( GLOBAL, PrecacheHoldoutSounds )
PRECACHE_REGISTER_END()

DECLARE_HUDELEMENT_FLAGS( CHudScriptedMode, HUDELEMENT_SS_FULLSCREEN_ONLY );

//--------------------------------------------------------------------------------------------------------
// HUD element to show round time and score during a scavenge round
//--------------------------------------------------------------------------------------------------------
CHudScriptedMode::CHudScriptedMode( const char *pElementName ) : BaseClass( NULL, "HudScriptedMode" ), CHudElement( pElementName )
{
	vgui::Panel *pParent = GetFullscreenClientMode()->GetViewport();
	SetParent( pParent );

	SetHiddenBits( 0 );

	vgui::ivgui()->AddTickSignal( GetVPanel(), 0 );
}

//--------------------------------------------------------------------------------------------------------
void CHudScriptedMode::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	CEG_PROTECT_VIRTUAL( CHudScriptedMode_ApplySchemeSettings );

	// LoadControlSettings( "Resource/UI/HUD/HudHoldoutTimer.res" );
	LoadControlSettings( "Resource/UI/HUD/HudScriptedMode.res" );   // need a version of LoadControlSettings that doesnt stomp!

	BaseClass::ApplySchemeSettings( pScheme );

	SetFgColor( GetSchemeColor( "FgColor", pScheme ) );
	SetBgColor( GetSchemeColor( "BgColor", pScheme ) );

	m_hDigitsFont = pScheme->GetFont( "SurvivalNumbers" );
	m_hStringFont = pScheme->GetFont( "HudNumbers" );

	// Precache critical font characters, dampens severity of these runtime hitches
// 	wchar_t *pCommonChars = L"0123456789:";
// 	vgui::surface()->PrecacheFontCharacters( m_hDigitsFont, pCommonChars );

	char sLabelStr[] = "Elem00Data";
	for (int i=0; i<MAX_HUD_ELEM; i++)
	{
		sLabelStr[4] = '0' + ( i / 10 );
		sLabelStr[5] = '0' + ( i % 10 );
		m_pElemLabel[i] = dynamic_cast< vgui::Label* > ( FindChildByName( sLabelStr ) );
		if (m_pElemLabel[i])
		{
			m_bElemIsNumber[i] = true;
			m_pElemLabel[i]->SetFont( m_hDigitsFont );
			// m_bElemChanged[i] = true; // so we do one initial set once we get running
		}
		// @TODO: else disable this ID? be more robust!!!
	}

	LevelInit();
}

//--------------------------------------------------------------------------------------------------------
void CHudScriptedMode::PerformLayout( void )
{
	BaseClass::PerformLayout();
}

//--------------------------------------------------------------------------------------------------------
void CHudScriptedMode::Init( void )
{
	ListenForGameEvent( "round_start" );
	ListenForGameEvent( "round_end" );
	ListenForGameEvent( "player_connect_full" );

	ListenForGameEvent( "scriptedmode_reloadhud");
}

//--------------------------------------------------------------------------------------------------------
void CHudScriptedMode::LevelInit( void )
{
	CEG_PROTECT_VIRTUAL( CHudScriptedMode_LevelInit );

	m_bReloadHUD = true;

	for (int i=0; i<MAX_HUD_ELEM; i++)
	{
		// m_bElemChanged[i] = false;
		ChangeElemVis( i, false );
		m_fElemLastBlink[i] = -1.0f;
	}
}

//--------------------------------------------------------------------------------------------------------
bool CHudScriptedMode::ShouldDraw( void )
{
	return TerrorGameRules() && TerrorGameRules()->IsChallengeModeActive();
}

//--------------------------------------------------------------------------------------------------------
void CHudScriptedMode::FireGameEvent( IGameEvent *event )
{
	const char *eventname = event->GetName();
	if ( !eventname || !eventname[0] )
		return;

	if ( !Q_stricmp( "round_start", eventname ) )
	{
		InvalidateLayout( true, true );
	}
	else if ( !Q_stricmp( "round_end", eventname ) )
	{
//		OnRoundEnd();
	}
	else if ( !Q_stricmp( "player_connect_full", eventname ) )
	{
		int userid = event->GetInt( "userid" );
		C_BasePlayer *player = UTIL_PlayerByUserId( userid );
		if ( player && player->IsLocalPlayer( player ) )
			InvalidateLayout( true, true );
	}
	else if ( !Q_stricmp( "scriptedmode_reloadhud", eventname ) )
	{
		m_bReloadHUD = true;
		// InvalidateLayout( true, true );  // do we need this?
		Msg("Reload Scripted HUD!\n");
	}
}

//--------------------------------------------------------------------------------------------------------

////////////////////////////////////////////////////
// New genericized interface stuff

void CHudScriptedMode::ChangeElemVis( int iElem, bool bNewVis )
{
	vgui::Label *pElem = m_pElemLabel[iElem];

	if ( ( bNewVis && !pElem->IsVisible() ) || ( !bNewVis && pElem->IsVisible() ) )
	{	
		pElem->SetVisible( bNewVis );
		if ( !bNewVis || ( TerrorGameRules()->GetScriptedHUDFlags( iElem ) & HUD_FLAG_NOBG ) == 0 )
		{
			char sBGStr[] = "Elem00Im";    // so for elem 5, we use ElemBG05Im and ElemBG05Fl
			vgui::Panel *m_pBGElem;
			sBGStr[4] = '0' + ( iElem / 10 );
			sBGStr[5] = '0' + ( iElem % 10 );
			m_pBGElem = dynamic_cast< vgui::Panel* >( FindChildByName( sBGStr ) );
			if (m_pBGElem != NULL)
			{
				m_pBGElem->SetVisible( bNewVis );
				sBGStr[6] = 'F';
				sBGStr[7] = 'l';
				m_pBGElem = dynamic_cast< vgui::Panel* >( FindChildByName( sBGStr ) );
				m_pBGElem->SetVisible( bNewVis );
			}
		}
	}
//	else   // this happens at startup a lot - and since we double startup everything, feels better to keep it off for nw
//		Warning("Hey - trying to change elem vis on a HUD Panel (%d) that is already at that vis (%s)\n", iElem, bNewVis ? "true" : "false" );
}

// move elem To _needs_ to swap to a 0-1 model
// maybe some way to do it with vgui::scheme()->GetProportionalScaledValueEx( GetScheme(), 60 );
// for now, do a horrible hack w/GetParent() down in CheckMoveElemTo, but, ugh - dc

void CHudScriptedMode::MoveElemDelta( int iElem, int dx, int dy, int dw, int dh)
{
	int oldx, oldy, oldw, oldh;
	m_pElemLabel[iElem]->GetBounds( oldx, oldy, oldw, oldh );
//	Msg("Moving from %d %d %d %d by delta %d %d %d %d\n", oldx,oldy,oldw,oldh,dx,dy,dw,dh);

	m_pElemLabel[iElem]->SetPos( oldx + dx , oldy + dy );
	m_pElemLabel[iElem]->SetSize( oldw + dw , oldh + dh );

	if ( ( TerrorGameRules()->GetScriptedHUDFlags( iElem ) & HUD_FLAG_NOBG ) == 0 )
	{
		char sBGStr[] = "Elem00Im";    // so for elem 5, we use ElemBG05Im and ElemBG05Fl
		vgui::Panel *m_pBGElem;
		sBGStr[4] = '0' + ( iElem / 10 );
		sBGStr[5] = '0' + ( iElem % 10 );
		m_pBGElem = dynamic_cast< vgui::Panel* >( FindChildByName( sBGStr ) );
		m_pBGElem->GetBounds( oldx, oldy, oldw, oldh );
		m_pBGElem->SetPos( oldx + dx, oldy + dy );
		m_pBGElem->SetSize( oldw + dw , oldh + dh );
		if (m_pBGElem != NULL)
		{
			sBGStr[6] = 'F';
			sBGStr[7] = 'l';
			m_pBGElem = dynamic_cast< vgui::Panel* >( FindChildByName( sBGStr ) );
			m_pBGElem->GetBounds( oldx, oldy, oldw, oldh );
			m_pBGElem->SetPos( oldx + dx, oldy + dy );
			m_pBGElem->SetSize( oldw + dw , oldh + dh );
		}
	}
}

void CHudScriptedMode::CheckMoveElemTo( int iElem, float x, float y, float w, float h)
{
	if ( x == 0 && y == 0 && w == 0 && h == 0 )
		return;

	int oldx, oldy, oldw, oldh;
	m_pElemLabel[iElem]->GetBounds( oldx, oldy, oldw, oldh );

	// @todo: having to do this every time is horrible.
	//   we could store off the int version of last used to compare against, maybe?
	//   or just hook the network change event, 
	//   though we'd also need to hook window resize, since this catches both
	int parent_w = 0, parent_h = 0;
	m_pElemLabel[iElem]->GetParent()->GetSize( parent_w, parent_h );
	int newx = x * parent_w, neww = w * parent_w, newy = y * parent_h, newh = h * parent_h;

	if ( oldx != newx || oldy != newy || oldw != neww || oldh != newh )
	{
//		DevMsg("Want to move to %d %d %d %d from %f %f %f %f\n", newx, newy, neww, newh, x, y, w, h );
		MoveElemDelta( iElem, newx - oldx, newy - oldy, neww - oldw, newh - oldh );
	}
}

void CHudScriptedMode::BlinkStateStartStop( int iElem, bool bStart )
{
	if (bStart)
	{
		if (m_iElemBlinkState[iElem] != 0)
			Warning( "HUDBlinkStart on elem %d which is already blinking\n", iElem);
		m_iElemBlinkState[iElem] = 1;
		m_fElemLastBlink[iElem] = gpGlobals->curtime;
	}
	else
	{
		if (m_iElemBlinkState[iElem] == 0)
			Warning( "HUDBlinkStop on elem %d which is not blinking\n", iElem);
		vgui::GetAnimationController()->CancelAllAnimations();
		m_pElemLabel[iElem]->SetFgColor( Color ( 255, 255, 255, 255 ) );   // just in case a blink was in progress

//		if (m_iElemBlinkState[iElem] != -1)
//			vgui::GetAnimationController()->RunAnimationCommand( m_pElemLabel[iElem], "FgColor", Color(255, 255, 255, 255), 0, 0.1f, vgui::AnimationController::INTERPOLATOR_LINEAR );

		m_iElemBlinkState[iElem] = 0;
		m_fElemLastBlink[iElem] = 0.f;  // shouldnt be needed, but extra safety
	}
}

// right now this manages the sound too, probably want to change that
void CHudScriptedMode::BlinkStateUpdate( int iElem )
{
	const float invblinkper = 2.0f;  // this means 1s to go off, another to go back on, etc
	if (m_iElemBlinkState[iElem] == 0)
		return;

	float sincestart = gpGlobals->curtime - m_fElemLastBlink[iElem];
	int cycle_info = ((int)(invblinkper * sincestart));  // that constant is 

	if (cycle_info % 2 == 0)
	{
		if (m_iElemBlinkState[iElem] != 1)
		{
			vgui::GetAnimationController()->RunAnimationCommand( m_pElemLabel[iElem], "FgColor", Color(255,0,0,255), 0, 0.5f, vgui::AnimationController::INTERPOLATOR_LINEAR );
			m_iElemBlinkState[iElem] = 1;
			if ( (TerrorGameRules()->GetScriptedHUDFlags( iElem ) & HUD_FLAG_BEEP) != 0)
			{
				CLocalPlayerFilter filter;
				C_BaseEntity::EmitSound( filter, SOUND_FROM_LOCAL_PLAYER, "Survival.countdown" );
			}
		}
	}
	else
	{
		if (m_iElemBlinkState[iElem] != -1)
		{
			vgui::GetAnimationController()->RunAnimationCommand( m_pElemLabel[iElem], "FgColor", Color(255, 255, 255, 255), 0, 0.5f, vgui::AnimationController::INTERPOLATOR_ACCEL, 0.1f );
			m_iElemBlinkState[iElem] = -1;
		}
	}

}

void CHudScriptedMode::SetElemFont( int iElem, bool bIsNumber )
{
	if ( m_bElemIsNumber[iElem] && !bIsNumber )
	{
		m_pElemLabel[iElem]->SetFont( m_hStringFont );
		m_bElemIsNumber[iElem] = false;
	}
	else if ( !m_bElemIsNumber[iElem] && bIsNumber )
	{
		m_pElemLabel[iElem]->SetFont( m_hDigitsFont );
		m_bElemIsNumber[iElem] = true;
	}
}

const char * CHudScriptedMode::MakeTimeString( float flTime )
{
	int nWholePart = (int)floorf( flTime );
	int nFraction = (int)floorf( ( flTime - nWholePart + 0.005f ) * 100 );
	if ( nFraction > 99 )
	{
		++nWholePart;
		nFraction = 0;
	}
	int nMinutes = nWholePart / 60;
	int nSeconds = nWholePart % 60;
	V_snprintf(m_tmpStr, sizeof(m_tmpStr), "%02d:%02d", nMinutes, nSeconds );
	return m_tmpStr;
}

const char * CHudScriptedMode::GetCoreElemString( int iElem )
{
	int iFlags = TerrorGameRules()->GetScriptedHUDFlags( iElem );
	m_bAutoBlink[iElem] = false;
	switch (iFlags & HUD_FLAG_RAW_MASK)
	{
	case HUD_FLAG_RAW_INT: 
		{
			V_snprintf( m_tmpStr, sizeof(m_tmpStr), "%d", TerrorGameRules()->GetScriptedHUDInt( iElem ) );
			return m_tmpStr;
		}
	case HUD_FLAG_RAW_FLOAT: 
		if ( iFlags & HUD_FLAG_AS_TIME)
			return MakeTimeString( TerrorGameRules()->GetScriptedHUDFloat( iElem ) );
		else
		{
			V_snprintf( m_tmpStr, sizeof(m_tmpStr), "%f", TerrorGameRules()->GetScriptedHUDFloat( iElem ) );
			return m_tmpStr;
		}
	case HUD_FLAG_RAW_STRING: 
		return TerrorGameRules()->GetScriptedHUDStringSet( iElem );
	case HUD_FLAG_RAW_SPECIAL: 
		switch ( TerrorGameRules()->GetScriptedHUDInt( iElem ) )   // the int holds which special you want
		{
		case HUD_SPECIAL_TIMER0:
		case HUD_SPECIAL_TIMER1:
		case HUD_SPECIAL_TIMER2:
		case HUD_SPECIAL_TIMER3:
			{
				int timer_id = TerrorGameRules()->GetScriptedHUDInt( iElem ) - HUD_SPECIAL_TIMER0;    // counts on these being in order
				if ( TerrorGameRules()->GetScriptedHUDTimerMode( timer_id ) == SCRIPTED_TIMER_DISABLE )
					return "--:--";
				else
				{
					float timer_val = TerrorGameRules()->GetScriptedHUDTimer( timer_id );
					if (timer_val < 0 && ( ( iFlags & HUD_FLAG_ALLOWNEGTIMER ) == 0 ) )
						timer_val = 0;
					if (timer_val > 0 && timer_val < 10.0f && ( ( iFlags & HUD_FLAG_COUNTDOWN_WARN ) != 0 ) )
						m_bAutoBlink[iElem] = true;
					return MakeTimeString( timer_val );
				}
				break;
			}
		case HUD_SPECIAL_ROUNDTIME:
			return MakeTimeString( TerrorGameRules()->GetRoundElapsedTime() );
			// return "<RoundTime>";
		case HUD_SPECIAL_MAPNAME:
			{
				KeyValues *pMissionInfo = NULL;
				KeyValues *pChapterInfo = TerrorGameRules()->GetMissionCurrentMap( &pMissionInfo );
				if (!pMissionInfo || !pChapterInfo)
					return "<MapName?>";
				else
					return pChapterInfo->GetString( "map" );
			}
		case HUD_SPECIAL_MODENAME:
			{
				extern ConVar mp_gamemode;   // sigh
				return mp_gamemode.GetString(); 
			}
		case HUD_SPECIAL_COOLDOWN:
			{
				float flCooldownTarget = 0.f;
				flCooldownTarget = TerrorGameRules()->GetHoldoutCooldownEndTime();
				if ( flCooldownTarget != 0 && (flCooldownTarget >= gpGlobals->curtime ) )
				{
					float cdtime = flCooldownTarget - gpGlobals->curtime;
					if (cdtime > 0 && cdtime < 10.0f && ( ( iFlags & HUD_FLAG_COUNTDOWN_WARN) != 0 ) )
						m_bAutoBlink[iElem] = true;
					return MakeTimeString( cdtime );
				}
				else
				{
					if (m_iElemBlinkState[iElem] != 0)
					{	// cooldown ending, make special sound?
						BlinkStateStartStop( iElem, false );
						CLocalPlayerFilter filter;
						C_BaseEntity::EmitSound( filter, SOUND_FROM_LOCAL_PLAYER, "Scavenge.zero_time" );
					}
					return "Not in Cooldown";   // we really dont want to set all these every frame! ugh...
				}
			}
			break;
		default:
			return "Unknown Special";
		}
		break;
	}
	DevWarning("How did you add a non-existant HUD Element (slot %d flags %x)?!?\n", iElem, iFlags );
	return "";
}

void CHudScriptedMode::OnTick( void )
{
	if ( !TerrorGameRules() || !TerrorGameRules()->IsChallengeModeActive() )
		return;

	// need to do "has changed" type stuff! - we have the custom one for strings, but the rest is broken
	for ( int idx = 0; idx < MAX_HUD_ELEM; idx++ )	
	{
		int iFlags = TerrorGameRules()->GetScriptedHUDFlags( idx );
		bool vis = ( iFlags & HUD_FLAG_NOTVISIBLE ) == 0;
		if ( (iFlags & HUD_FLAG_TEAM_MASK) != 0 )
		{
			int iTeam = GetLocalPlayerTeam();
			if ( (iTeam == TEAM_SURVIVOR && ( ( iFlags & HUD_FLAG_TEAM_MASK ) != HUD_FLAG_TEAM_SURVIVORS ) ) ||
				(iTeam == TEAM_ZOMBIE && ( ( iFlags & HUD_FLAG_TEAM_MASK ) != HUD_FLAG_TEAM_INFECTED ) ) )
				vis = false;
		}
		if (vis != m_pElemLabel[idx]->IsVisible())
			ChangeElemVis( idx, vis );
		if (vis)  // if we are showing it, check for changes
		{
			const char *pszElemStr = GetCoreElemString( idx );

			if (iFlags & ( HUD_FLAG_PRESTR | HUD_FLAG_POSTSTR ) )
			{
				char tmp[256];
				SetElemFont( idx, false );
				if (iFlags & HUD_FLAG_PRESTR )
					V_snprintf( &tmp[0], sizeof(tmp), "%s%s", TerrorGameRules()->GetScriptedHUDStringSet(idx), pszElemStr);
				else    // (iFlags & HUD_FLAG_POSTSTR)
					V_snprintf( &tmp[0], sizeof(tmp), "%s%s", pszElemStr, TerrorGameRules()->GetScriptedHUDStringSet(idx) );
				m_pElemLabel[idx]->SetText( tmp );
			}
			else
			{
				int iRawType = iFlags & ( HUD_FLAG_RAW_MASK);
				SetElemFont( idx, (iRawType == HUD_FLAG_RAW_INT || iRawType == HUD_FLAG_RAW_FLOAT) );
				m_pElemLabel[idx]->SetText( pszElemStr );
			}

			if (iFlags & HUD_FLAG_ALIGN_MASK)
			{
				Label::Alignment align = Label::a_center;
				if ((iFlags & HUD_FLAG_ALIGN_MASK) == HUD_FLAG_ALIGN_LEFT)
					align = Label::a_west;
				else if ((iFlags & HUD_FLAG_ALIGN_MASK) == HUD_FLAG_ALIGN_RIGHT)
					align = Label::a_east;
				m_pElemLabel[idx]->SetContentAlignment( align );
			}

			// check placement? rather latch this, but oh well, this does work i suspect - even if a bit silly
			CheckMoveElemTo( idx, TerrorGameRules()->GetScriptedHUDPosX(idx), TerrorGameRules()->GetScriptedHUDPosY(idx),
							 TerrorGameRules()->GetScriptedHUDPosWidth(idx), TerrorGameRules()->GetScriptedHUDPosHeight(idx));
			
			if ( m_iElemBlinkState[ idx ] == 0 && ( m_bAutoBlink[idx] || ( ( iFlags & HUD_FLAG_BLINK ) != 0 ) ) )
				BlinkStateStartStop( idx , true );  // this is hacky, would like to know when flags change, really
			else if ( m_iElemBlinkState[ idx ] != 0 && !m_bAutoBlink[idx] && ( ( iFlags & HUD_FLAG_BLINK ) == 0 ) )
				BlinkStateStartStop( idx, false );
			BlinkStateUpdate( idx );
			// @TODO: how to do "timer done" for non-cooldown timers!
		}
	}
	m_bReloadHUD = false;
}
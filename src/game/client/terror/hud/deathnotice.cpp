// DeathNotice.cpp
// Copyright (c) 2007 Turtle Rock Studios, Inc.

#include "cbase.h"
#include "hudelement.h"
#include "hud_macros.h"
#include "iclientmode.h"
#include <vgui_controls/controls.h>
#include <vgui_controls/panel.h>
#include <vgui/isurface.h>
#include <vgui/ilocalize.h>
#include <keyvalues.h>

#include "terrorgamerules.h"
#include "clientterrorplayer.h"
#include "clientterrorplayerresource.h"
#include "zombiecolors.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

static ConVar hud_deathnotice_time( "hud_deathnotice_time", "6", 0 );
ConVar hud_deathnotice_speed( "hud_deathnotice_speed", "5" );
ConVar hud_deathnotice_sway( "hud_deathnotice_sway", "0" );
ConVar hud_deathnotice_fadein( "hud_deathnotice_fadein", "2" );
ConVar hud_deathnotice_fadeout( "hud_deathnotice_fadeout", "1" );
ConVar hud_deathnotice_floating( "hud_deathnotice_floating", "0", FCVAR_NONE, "Show floating death notices" );
ConVar hud_deathnotice_corner( "hud_deathnotice_corner", "0", FCVAR_NONE, "Show death notices in the top left (0) or top right (1)" );
ConVar hud_deathnotice_bots( "hud_deathnotice_bots", "1", FCVAR_NONE, "Show death notices for bots" );

// Player entries in a death notice
struct DeathNoticePlayer
{
	wchar_t		wszName[MAX_PLAYER_NAME_LENGTH];
	int			iEntIndex;
	Color		color;
};

// Contents of each entry in our list of death notices
struct DeathNoticeItem 
{
	DeathNoticePlayer   Attacker;
	DeathNoticePlayer   Victim;
	float		flDisplayTime;
	Vector		pos;
	bool		bIncap;
};

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CHudDeathNotice : public CHudElement, public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( CHudDeathNotice, vgui::Panel );
public:
	CHudDeathNotice( const char *pElementName );
	virtual ~CHudDeathNotice();

	void Init( void );
	void VidInit( void );
	virtual bool ShouldDraw( void );
	virtual void PaintFloatingDeathNotices( void );
	virtual void Paint( void );
	virtual void ApplySchemeSettings( vgui::IScheme *scheme );

	void RetireExpiredDeathNotices( void );
	
	void FireGameEvent( IGameEvent *event );

private:

	CPanelAnimationVarAliasType( float, m_flDeathNoticePadding, "DeathNoticePadding", "3", "proportional_float" );
	CPanelAnimationVarAliasType( float, m_flIconSize, "IconSize", "10", "proportional_float" );
	CPanelAnimationVar( float, m_flMaxDeathNotices, "MaxDeathNotices", "6" );
	CPanelAnimationVar( vgui::HFont, m_hTextFont, "TextFont", "default" );

	// Textures for death icons
	CHudTexture		*m_iconD_skull;  
	CHudTexture		*m_iconD_incap;

	CUtlVector<DeathNoticeItem> m_DeathNotices;
};

using namespace vgui;

DECLARE_HUDELEMENT( CHudDeathNotice );

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CHudDeathNotice::CHudDeathNotice( const char *pElementName ) :
	CHudElement( pElementName ), BaseClass( NULL, "HudDeathNotice" )
{
	vgui::Panel *pParent = GetClientMode()->GetViewport();
	SetParent( pParent );

	m_iconD_skull = NULL;
	m_iconD_incap = NULL;

	SetHiddenBits( HIDEHUD_MISCSTATUS );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CHudDeathNotice::~CHudDeathNotice()
{
	gameeventmanager->RemoveListener( this );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CHudDeathNotice::ApplySchemeSettings( IScheme *scheme )
{
	BaseClass::ApplySchemeSettings( scheme );
	SetPaintBackgroundEnabled( false );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CHudDeathNotice::Init( void )
{
	gameeventmanager->AddListener(this, "player_death", false );	
	gameeventmanager->AddListener(this, "player_incapacitated", false );	
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CHudDeathNotice::VidInit( void )
{
	m_iconD_skull = HudIcons().GetIcon( "d_skull_cs" );
	m_iconD_incap = HudIcons().GetIcon( "icon_arrow_plain" );
	m_DeathNotices.Purge();
}

//-----------------------------------------------------------------------------
// Purpose: Draw if we've got at least one death notice in the queue
//-----------------------------------------------------------------------------
bool CHudDeathNotice::ShouldDraw( void )
{
	C_CSPlayer *pPlayer = C_CSPlayer::GetLocalCSPlayer();

	if ( !pPlayer )
		return false;

	if ( TerrorGameRules() && !TerrorGameRules()->IsVersusMode() )
		return false;

	return ( CHudElement::ShouldDraw() && ( m_DeathNotices.Count() ) );
}

//-----------------------------------------------------------------------------
// Purpose: Show simple death notices floating in the world
//-----------------------------------------------------------------------------
void CHudDeathNotice::PaintFloatingDeathNotices()
{
	if ( !m_iconD_skull )
		return;

	if ( hud_deathnotice_time.GetFloat() == 0.0f )
		return;

	int iconWide;
	int iconTall;

	if( m_iconD_skull->bRenderUsingFont )
	{
		iconWide = surface()->GetCharacterWidth( m_iconD_skull->hFont, m_iconD_skull->cCharacterInFont );
		iconTall = surface()->GetFontTall( m_iconD_skull->hFont );
	}
	else
	{
		iconWide = iconTall = m_flIconSize;
	}

	int panelX, panelY;
	GetPos( panelX, panelY );

	int iCount = m_DeathNotices.Count();
	for ( int i = 0; i < iCount; i++ )
	{
		if ( m_DeathNotices[i].bIncap )		// don't show survivor incaps in floating mode
			continue;

		int screenX, screenY;
		if ( !GetVectorInScreenSpace( m_DeathNotices[i].pos, screenX, screenY ) )
			continue;
		screenX -= panelX;
		screenY -= panelY;

		// Get the local position for this notice
		int len = UTIL_ComputeStringWidth( m_hTextFont, m_DeathNotices[i].Victim.wszName );

		int textHeightOffset = (m_flIconSize - surface()->GetFontTall( m_hTextFont )) / 2;
		textHeightOffset = MAX( 0, textHeightOffset );

		int deathNoticeWidth = iconWide + len;
		int deathNoticeHeight = MAX( iconTall, surface()->GetFontTall( m_hTextFont ) );

		// Center death notice
		screenX -= deathNoticeWidth/2;
		screenY -= deathNoticeHeight/2;

		Color iconColor( ZOMBIE_COLOR_NORMAL );

		float remainingTime = m_DeathNotices[i].flDisplayTime - gpGlobals->curtime;
		float elapsedTime = hud_deathnotice_time.GetFloat() - remainingTime;
		float percent = remainingTime / hud_deathnotice_time.GetFloat();
		percent = clamp( percent, 0.0f, 1.0f );

		float speed = hud_deathnotice_speed.GetFloat();
		screenX += XRES(speed * sinf( percent * speed * hud_deathnotice_sway.GetFloat() ));
		screenY -= XRES(speed * 10.0f * (1-percent));

		float colorPercent = 1.0f;
		if ( elapsedTime < hud_deathnotice_fadein.GetFloat() && hud_deathnotice_fadein.GetFloat() > 0.0f )
		{
			colorPercent = elapsedTime/hud_deathnotice_fadein.GetFloat();
		}
		else if ( remainingTime < hud_deathnotice_fadeout.GetFloat() && hud_deathnotice_fadeout.GetFloat() > 0.0f )
		{
			colorPercent = remainingTime/hud_deathnotice_fadeout.GetFloat();
		}
		colorPercent = clamp( colorPercent, 0.0f, 1.0f );
		iconColor[3] *= colorPercent;

		// Draw death icon
		//If we're using a font char, this will ignore iconTall and iconWide
		m_iconD_skull->DrawSelf( screenX, screenY, iconWide, iconTall, iconColor );

		// Draw victim's name
		iconColor = m_DeathNotices[i].Victim.color;
		iconColor[3] *= colorPercent;
		surface()->DrawSetTextColor( iconColor );
		surface()->DrawSetTextPos( screenX + iconWide, screenY+textHeightOffset );
		surface()->DrawSetTextFont( m_hTextFont );	//reset the font, draw icon can change it
		surface()->DrawUnicodeString( m_DeathNotices[i].Victim.wszName );
	}

	// Now retire any death notices that have expired
	RetireExpiredDeathNotices();
}

//-----------------------------------------------------------------------------
// Purpose: This message handler may be better off elsewhere
//-----------------------------------------------------------------------------
void CHudDeathNotice::RetireExpiredDeathNotices( void )
{
	// Loop backwards because we might remove one
	int iSize = m_DeathNotices.Size();
	for ( int i = iSize-1; i >= 0; i-- )
	{
		if ( m_DeathNotices[i].flDisplayTime < gpGlobals->curtime )
		{
			m_DeathNotices.Remove(i);
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: Server's told us that someone's died
//-----------------------------------------------------------------------------
void CHudDeathNotice::FireGameEvent( IGameEvent *event )
{
	// we don't need to display and death messages for bots.
	if( event->GetBool( "victimisbot" ) && !hud_deathnotice_bots.GetBool() )
		return;
	
	C_TerrorPlayerResource *playerResource = TerrorPlayerResource();
	if (!playerResource)
		return;

	if ( hud_deathnotice_time.GetFloat() == 0 )
		return;

	if ( event->GetBool( "abort" ) )
		return;
	
	int victimIndex = 0;
	int victimTeam = TEAM_ZOMBIE;
	ZombieClassType victimZombieClass = NUM_ZOMBIE_CLASSES;
	const char *victimName = "";
	int victimUserID = event->GetInt( "userid" );
	if ( !victimUserID )
		return;

	// If we have a userid, then the dead guy was a player
	victimIndex = engine->GetPlayerForUserID( event->GetInt( "userid" ) );
	victimTeam = playerResource->GetTeam( victimIndex );
	victimName = playerResource->GetPlayerName( victimIndex );
	if ( !victimName )
		return;

	victimZombieClass = playerResource->GetZombieClass( victimIndex );

	// Do we have too many death messages in the queue?
	if ( m_DeathNotices.Count() > 0 &&
		m_DeathNotices.Count() >= (int)m_flMaxDeathNotices )
	{
		// Remove the oldest one in the queue, which will always be the first
		m_DeathNotices.Remove(0);
	}

	// Make a new death notice
	DeathNoticeItem deathMsg;
	deathMsg.Victim.iEntIndex = victimIndex;
	deathMsg.Victim.color = Color( ZOMBIE_COLOR_NORMAL );
	g_pVGuiLocalize->ConvertANSIToUnicode( victimName, deathMsg.Victim.wszName, sizeof( deathMsg.Victim.wszName ) );
	deathMsg.flDisplayTime = gpGlobals->curtime + hud_deathnotice_time.GetFloat();
	deathMsg.bIncap = !Q_strcmp( event->GetName(), "player_incapacitated" );

	bool isBot = event->GetBool( "victimisbot" );

	if ( victimTeam == TEAM_ZOMBIE )
	{
		switch ( victimZombieClass )
		{
		case ZOMBIE_SMOKER:
			deathMsg.Victim.color = Color( ZOMBIE_COLOR_SMOKER );
			if ( isBot )
			{
				wchar_t *str = g_pVGuiLocalize->Find( "L4D_class_smoker_name" );
				if ( str )
				{
					V_wcsncpy( deathMsg.Victim.wszName, str, sizeof( deathMsg.Victim.wszName ) );
				}
			}
			break;
		case ZOMBIE_BOOMER:
			deathMsg.Victim.color = Color( ZOMBIE_COLOR_BOOMER );
			if ( isBot )
			{
				wchar_t *str = g_pVGuiLocalize->Find( "L4D_class_boomer_name" );
				if ( str )
				{
					V_wcsncpy( deathMsg.Victim.wszName, str, sizeof( deathMsg.Victim.wszName ) );
				}
			}
			break;
		case ZOMBIE_HUNTER:
			deathMsg.Victim.color = Color( ZOMBIE_COLOR_HUNTER );
			if ( isBot )
			{
				wchar_t *str = g_pVGuiLocalize->Find( "L4D_class_hunter_name" );
				if ( str )
				{
					V_wcsncpy( deathMsg.Victim.wszName, str, sizeof( deathMsg.Victim.wszName ) );
				}
			}
			break;
		case ZOMBIE_TANK:
			deathMsg.Victim.color = Color( ZOMBIE_COLOR_TANK );
			if ( isBot )
			{
				wchar_t *str = g_pVGuiLocalize->Find( "L4D_class_tank_name" );
				if ( str )
				{
					V_wcsncpy( deathMsg.Victim.wszName, str, sizeof( deathMsg.Victim.wszName ) );
				}
			}
			break;
		default:
			deathMsg.Victim.color = Color( ZOMBIE_COLOR_NORMAL );
		}
	}
	else
	{
		Color GetClientColor( int clientIndex );
		deathMsg.Victim.color = GetClientColor( victimIndex );
	}

	// fill in attacker details
	int attackerIndex = 0;
	int attackerTeam = TEAM_ZOMBIE;
	ZombieClassType attackerZombieClass = NUM_ZOMBIE_CLASSES;
	const char *attackerName = "";
	int attackerUserID = event->GetInt( "attacker" );
	if ( attackerUserID )
	{
		// If we have a userid, then the dead guy was a player
		attackerIndex = engine->GetPlayerForUserID( event->GetInt( "attacker" ) );
		attackerTeam = playerResource->GetTeam( attackerIndex );
		attackerName = playerResource->GetPlayerName( attackerIndex );
		if ( attackerName )
		{
			attackerZombieClass = playerResource->GetZombieClass( attackerIndex );

			deathMsg.Attacker.iEntIndex = attackerIndex;
			deathMsg.Attacker.color = Color( ZOMBIE_COLOR_NORMAL );
			g_pVGuiLocalize->ConvertANSIToUnicode( attackerName, deathMsg.Attacker.wszName, sizeof( deathMsg.Attacker.wszName ) );

			bool isBot = event->GetBool( "attackerisbot" );

			if ( attackerTeam == TEAM_ZOMBIE )
			{
				switch ( attackerZombieClass )
				{
				case ZOMBIE_SMOKER:
					deathMsg.Attacker.color = Color( ZOMBIE_COLOR_SMOKER );
					if ( isBot )
					{
						wchar_t *str = g_pVGuiLocalize->Find( "L4D_class_smoker_name" );
						if ( str )
						{
							V_wcsncpy( deathMsg.Attacker.wszName, str, sizeof( deathMsg.Attacker.wszName ) );
						}
					}
					break;
				case ZOMBIE_BOOMER:
					deathMsg.Attacker.color = Color( ZOMBIE_COLOR_BOOMER );
					if ( isBot )
					{
						wchar_t *str = g_pVGuiLocalize->Find( "L4D_class_boomer_name" );
						if ( str )
						{
							V_wcsncpy( deathMsg.Attacker.wszName, str, sizeof( deathMsg.Attacker.wszName ) );
						}
					}
					break;
				case ZOMBIE_HUNTER:
					deathMsg.Attacker.color = Color( ZOMBIE_COLOR_HUNTER );
					if ( isBot )
					{
						wchar_t *str = g_pVGuiLocalize->Find( "L4D_class_hunter_name" );
						if ( str )
						{
							V_wcsncpy( deathMsg.Attacker.wszName, str, sizeof( deathMsg.Attacker.wszName ) );
						}
					}
					break;
				case ZOMBIE_TANK:
					deathMsg.Attacker.color = Color( ZOMBIE_COLOR_TANK );
					if ( isBot )
					{
						wchar_t *str = g_pVGuiLocalize->Find( "L4D_class_tank_name" );
						if ( str )
						{
							V_wcsncpy( deathMsg.Attacker.wszName, str, sizeof( deathMsg.Attacker.wszName ) );
						}
					}
					break;
				default:
					deathMsg.Attacker.color = Color( ZOMBIE_COLOR_NORMAL );
				}
			}
			else
			{
				Color GetClientColor( int clientIndex );
				deathMsg.Attacker.color = GetClientColor( attackerIndex );
			}
		}
		else
		{
			deathMsg.Attacker.iEntIndex = 0;
		}
	}
	else
	{
		deathMsg.Attacker.iEntIndex = 0;
	}

	deathMsg.pos.x = event->GetFloat( "victim_x" );
	deathMsg.pos.y = event->GetFloat( "victim_y" );
	deathMsg.pos.z = event->GetFloat( "victim_z" );

	// Add it to our list of death notices
	m_DeathNotices.AddToTail( deathMsg );
}

//-----------------------------------------------------------------------------
// Purpose: Paint death notices in the corner of the screen, showing killer and victim
//-----------------------------------------------------------------------------
void CHudDeathNotice::Paint()
{
	if ( hud_deathnotice_floating.GetBool() )
	{
		PaintFloatingDeathNotices();
		return;
	}

	if ( !m_iconD_skull || !m_iconD_incap )
		return;

	if ( hud_deathnotice_time.GetFloat() == 0.0f )
		return;

	int iconWide;
	int iconTall;

	if( m_iconD_skull->bRenderUsingFont )
	{
		iconWide = surface()->GetCharacterWidth( m_iconD_skull->hFont, m_iconD_skull->cCharacterInFont );
		iconTall = surface()->GetFontTall( m_iconD_skull->hFont );
	}
	else
	{
		iconWide = iconTall = m_flIconSize;
	}

	int panelX, panelY;
	GetPos( panelX, panelY );

	int iCount = m_DeathNotices.Count();
	int screenY = m_flDeathNoticePadding;
	for ( int i = 0; i < iCount; i++ )
	{
		// Get the local position for this notice
		int len = UTIL_ComputeStringWidth( m_hTextFont, m_DeathNotices[i].Victim.wszName );
		int attackerLen = 0;
		if ( m_DeathNotices[i].Attacker.iEntIndex )
		{
			attackerLen = UTIL_ComputeStringWidth( m_hTextFont, m_DeathNotices[i].Attacker.wszName );
		}

		int textHeightOffset = (m_flIconSize - surface()->GetFontTall( m_hTextFont )) / 2;
		textHeightOffset = MAX( 0, textHeightOffset );

		int deathNoticeWidth = iconWide + len + attackerLen;
		int deathNoticeHeight = MAX( iconTall, surface()->GetFontTall( m_hTextFont ) );

		// Center death notice
		int screenX = hud_deathnotice_corner.GetBool() ? GetWide() - ( deathNoticeWidth + m_flDeathNoticePadding ) : m_flDeathNoticePadding;

		Color iconColor( ZOMBIE_COLOR_NORMAL );

		float remainingTime = m_DeathNotices[i].flDisplayTime - gpGlobals->curtime;
		float elapsedTime = hud_deathnotice_time.GetFloat() - remainingTime;
		float percent = remainingTime / hud_deathnotice_time.GetFloat();
		percent = clamp( percent, 0.0f, 1.0f );

		float colorPercent = 1.0f;
		if ( elapsedTime < hud_deathnotice_fadein.GetFloat() && hud_deathnotice_fadein.GetFloat() > 0.0f )
		{
			colorPercent = elapsedTime/hud_deathnotice_fadein.GetFloat();
		}
		else if ( remainingTime < hud_deathnotice_fadeout.GetFloat() && hud_deathnotice_fadeout.GetFloat() > 0.0f )
		{
			colorPercent = remainingTime/hud_deathnotice_fadeout.GetFloat();
		}
		colorPercent = clamp( colorPercent, 0.0f, 1.0f );
		iconColor[3] *= colorPercent;

		// Draw death icon
		//If we're using a font char, this will ignore iconTall and iconWide
		if ( m_DeathNotices[i].bIncap )
		{
			m_iconD_incap->DrawSelf( screenX + attackerLen, screenY, iconWide, iconTall, iconColor );
		}
		else
		{
			m_iconD_skull->DrawSelf( screenX + attackerLen, screenY, iconWide, iconTall, iconColor );
		}

		// Draw victim's name
		iconColor = m_DeathNotices[i].Victim.color;
		iconColor[3] *= colorPercent;
		surface()->DrawSetTextColor( iconColor );
		surface()->DrawSetTextPos( screenX + iconWide + attackerLen, screenY+textHeightOffset );
		surface()->DrawSetTextFont( m_hTextFont );	//reset the font, draw icon can change it
		surface()->DrawUnicodeString( m_DeathNotices[i].Victim.wszName );

		// Draw attacker's name, if any
		if ( m_DeathNotices[i].Attacker.iEntIndex )
		{
			iconColor = m_DeathNotices[i].Attacker.color;
			iconColor[3] *= colorPercent;
			surface()->DrawSetTextColor( iconColor );
			surface()->DrawSetTextPos( screenX, screenY+textHeightOffset );
			surface()->DrawUnicodeString( m_DeathNotices[i].Attacker.wszName );
		}

		screenY += deathNoticeHeight + m_flDeathNoticePadding;
	}

	// Now retire any death notices that have expired
	RetireExpiredDeathNotices();
}
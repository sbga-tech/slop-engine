// Copyright 2005 Turtle Rock Studios, Inc.

#include "cbase.h"
#include "hud.h"
#include "hudelement.h"
#include "hud_macros.h"
#include "hud_numericdisplay.h"
#include "iclientmode.h"
#include "clientterrorplayer.h"

#include <vgui/ischeme.h>
#include <vgui/isurface.h>
#include <keyvalues.h>

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------
enum SplatterType_t
{
	BLOOD,
	MELEE_SLASH,
	MELEE_CLUB,
	MUD,
};
struct QueuedSplatter
{
	int count;
	float startTime;
	SplatterType_t type;
};

ConVar z_splatter_delay( "z_splatter_delay", "0.25" );
ConVar z_splatter_delay_melee( "z_splatter_delay_melee", "0.1" );

//-----------------------------------------------------------------------------
// Purpose: Draws the blood splatters
//-----------------------------------------------------------------------------
class CHudBlood : public vgui::Panel, public CHudElement
{
	DECLARE_CLASS_SIMPLE( CHudBlood, vgui::Panel );

public:
	CHudBlood( const char *pElementName );
	virtual void Init( void );
	virtual void LevelInit( void );

	void MsgFunc_Splatter( bf_read &msg );
	void MsgFunc_MeleeSlashSplatter( bf_read &msg );
	void MsgFunc_MeleeClubSplatter( bf_read &msg );
	void MsgFunc_MudSplatter( bf_read &msg );
	void MsgFunc_SplatterClear( bf_read &msg );

protected:
	virtual void Paint( void );

private:
	void UpdateQueuedSplatter( void );
	CUtlVector< QueuedSplatter > m_queuedSplatter;
};

DECLARE_HUDELEMENT_DEPTH( CHudBlood, 49 );
DECLARE_HUD_MESSAGE( CHudBlood, Splatter );
DECLARE_HUD_MESSAGE( CHudBlood, MeleeSlashSplatter );
DECLARE_HUD_MESSAGE( CHudBlood, MeleeClubSplatter );
DECLARE_HUD_MESSAGE( CHudBlood, MudSplatter );
DECLARE_HUD_MESSAGE( CHudBlood, SplatterClear );

using namespace vgui;

//-----------------------------------------------------------------------------
// Purpose: Constructor
//-----------------------------------------------------------------------------
CHudBlood::CHudBlood( const char *pElementName ) : CHudElement(pElementName), BaseClass(NULL, "HudBlood")
{
	vgui::Panel *pParent = GetClientMode()->GetViewport();
	SetParent( pParent );
	
	SetHiddenBits( 0 );
}

//-----------------------------------------------------------------------------
void CHudBlood::Init( void )
{
	HOOK_HUD_MESSAGE( CHudBlood, Splatter );
	HOOK_HUD_MESSAGE( CHudBlood, MeleeSlashSplatter );
	HOOK_HUD_MESSAGE( CHudBlood, MeleeClubSplatter );
	HOOK_HUD_MESSAGE( CHudBlood, MudSplatter );
	HOOK_HUD_MESSAGE( CHudBlood, SplatterClear );
}

//-----------------------------------------------------------------------------
void CHudBlood::LevelInit( void )
{
	m_queuedSplatter.RemoveAll();
}

#define MAX_QUEUED_SPLATTERS	16	// Maximum number of splatters that can be queued up

//-----------------------------------------------------------------------------
void CHudBlood::MsgFunc_Splatter( bf_read &msg )
{
	if ( UTIL_IsLowViolence() )
		return;

	if ( m_queuedSplatter.Count() >= MAX_QUEUED_SPLATTERS )
		return;

	int numSplatters = msg.ReadByte();

	QueuedSplatter splatter = { numSplatters, gpGlobals->curtime + z_splatter_delay.GetFloat(), BLOOD };
	m_queuedSplatter.AddToTail( splatter );
}

//-----------------------------------------------------------------------------
void CHudBlood::MsgFunc_MeleeSlashSplatter( bf_read &msg )
{
	if ( UTIL_IsLowViolence() )
		return;

	if ( m_queuedSplatter.Count() >= MAX_QUEUED_SPLATTERS )
		return;

	int numSplatters = msg.ReadByte();

	QueuedSplatter splatter = { numSplatters, gpGlobals->curtime + z_splatter_delay_melee.GetFloat(), MELEE_SLASH };
	m_queuedSplatter.AddToTail( splatter );
}

//-----------------------------------------------------------------------------
void CHudBlood::MsgFunc_MeleeClubSplatter( bf_read &msg )
{
	if ( UTIL_IsLowViolence() )
		return;

	if ( m_queuedSplatter.Count() >= MAX_QUEUED_SPLATTERS )
		return;

	int numSplatters = msg.ReadByte();

	QueuedSplatter splatter = { numSplatters, gpGlobals->curtime + z_splatter_delay_melee.GetFloat(), MELEE_CLUB };
	m_queuedSplatter.AddToTail( splatter );
}

//-----------------------------------------------------------------------------
void CHudBlood::MsgFunc_MudSplatter( bf_read &msg )
{
	if ( UTIL_IsLowViolence() )
		return;

	if ( m_queuedSplatter.Count() >= MAX_QUEUED_SPLATTERS )
		return;

	int numSplatters = msg.ReadByte();

	QueuedSplatter splatter = { numSplatters, gpGlobals->curtime + z_splatter_delay_melee.GetFloat(), MUD };
	m_queuedSplatter.AddToTail( splatter );
}

//-----------------------------------------------------------------------------
void CHudBlood::UpdateQueuedSplatter( void )
{
	if ( !m_queuedSplatter.Count() )
		return;

	ASSERT_LOCAL_PLAYER_RESOLVABLE();
	int nSlot = GET_ACTIVE_SPLITSCREEN_SLOT();
	ACTIVE_SPLITSCREEN_PLAYER_GUARD( nSlot );

	const QueuedSplatter &splatter = m_queuedSplatter[0];
	if ( splatter.startTime > gpGlobals->curtime )
		return;

	SplatterType_t type = splatter.type;

	int numSplatters = splatter.count;
	m_queuedSplatter.Remove( 0 );

	C_CSPlayer *player = ToCSPlayer(C_BasePlayer::GetLocalPlayer());
	if (player)
	{
		player->EmitSound( "Blood.Splat" );
	}

	for ( int i=0; i<numSplatters; ++i )
	{
		if ( type == MELEE_SLASH )
		{
			DispatchParticleEffect( "screen_blood_splatter_melee", vec3_origin, vec3_angle, NULL, false, nSlot );			
		}
		else if ( type == MELEE_CLUB )
		{
			DispatchParticleEffect( "screen_blood_splatter_melee_blunt", vec3_origin, vec3_angle, NULL, false, nSlot );			
		}
		else if ( type == MUD )
		{
			DispatchParticleEffect( "screen_mud_splatter", vec3_origin, vec3_angle, NULL, false, nSlot );			
		}
		else
		{
			DispatchParticleEffect( "screen_blood_splatter", vec3_origin, vec3_angle, NULL, false, nSlot );
		}
	}
}

//-----------------------------------------------------------------------------
void CHudBlood::MsgFunc_SplatterClear( bf_read &msg )
{
	m_queuedSplatter.RemoveAll();
}

//-----------------------------------------------------------------------------
// Purpose: draws the blood effects
//-----------------------------------------------------------------------------
void CHudBlood::Paint( void )
{
	C_TerrorPlayer *player = C_TerrorPlayer::GetLocalOrInEyeTerrorPlayer();
	
	if ( player == NULL )
	{
		return;
	}

	UpdateQueuedSplatter();
}

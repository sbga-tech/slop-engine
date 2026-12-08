// HealthPanel.cpp
// Copyright (c) 2007 Turtle Rock Studios, Inc.

// cbase must be the first include file in a .cpp file!!!
#include "cbase.h"

#include "healthpanel.h"
#include "terrorclient.h"
#include <vgui/isurface.h>

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar PainPillsDecayRate;

DECLARE_BUILD_FACTORY( HealthPanel );

ConVar cl_temp_health_pulse_rate( "cl_temp_health_pulse_rate", "2.5", FCVAR_NONE, "temp health pulses this many times per second" );
ConVar cl_temp_health_pulse_incap( "cl_temp_health_pulse_incap", "0", FCVAR_NONE, "incap health pulses in the same fashion as temp health" );
ConVar cl_temp_health_fade( "cl_temp_health_fade", "0", FCVAR_NONE, "temp health fades top to bottom" );

//--------------------------------------------------------------------------------------------------------
HealthPanel::HealthPanel( vgui::Panel *parent, const char *panelName ) : BaseClass( parent, panelName )
{
	m_healthBufferDecayStartTime = 0.0f;
	m_isLocalPlayer = false;
}

void HealthPanel::ApplySettings( KeyValues *inResourceData )
{
	m_bDrawMaterialHealthBars = inResourceData->GetBool( "new_material_style", false );

	SetTextureId( inResourceData->GetString( "healthbar_image_high", NULL ), m_healthBarsByLevel[HEALTH_HIGH] );
	SetTextureId( inResourceData->GetString( "healthbar_image_medium", NULL ), m_healthBarsByLevel[HEALTH_MEDIUM] );
	SetTextureId( inResourceData->GetString( "healthbar_image_low", NULL ), m_healthBarsByLevel[HEALTH_LOW] );
	SetTextureId( inResourceData->GetString( "healthbar_image_low", NULL ), m_healthBarsByLevel[HEALTH_CRITICAL] );
	SetTextureId( inResourceData->GetString( "healthbar_image_grey", NULL ), m_healthBarMonochrome );

	SetTextureId( inResourceData->GetString( "healthbar_image_high_ticks", NULL ), m_healthBarsByLevel_Ticks[HEALTH_HIGH] );
	SetTextureId( inResourceData->GetString( "healthbar_image_medium_ticks", NULL ), m_healthBarsByLevel_Ticks[HEALTH_MEDIUM] );
	SetTextureId( inResourceData->GetString( "healthbar_image_low_ticks", NULL ), m_healthBarsByLevel_Ticks[HEALTH_LOW] );
	SetTextureId( inResourceData->GetString( "healthbar_image_low_ticks", NULL ), m_healthBarsByLevel_Ticks[HEALTH_CRITICAL] );
	SetTextureId( inResourceData->GetString( "healthbar_image_grey_ticks", NULL ), m_healthBarMonochrome_Ticks );

	SetTextureId( "vgui/healthbar_white", m_healthBar );
	SetTextureId( "vgui/healthbar_grey", m_healthBarBackground );
	SetTextureId( "vgui/hud/s_healthbar_outline", m_healthBarOutline );

	BaseClass::ApplySettings( inResourceData );
}


//--------------------------------------------------------------------------------------------------------
int HealthPanel::GetTextureId( const char *filename ) const
{
	if ( !filename )
	{
		return -1;
	}

	int textureId = vgui::surface()->DrawGetTextureId( filename );
	if ( textureId == -1 ) // we didn't find it, so create a new one
	{
		textureId = vgui::surface()->CreateNewTextureID();	
		vgui::surface()->DrawSetTextureFile( textureId, filename, true, false );
	}
	return textureId;
}


//--------------------------------------------------------------------------------------------------------
void HealthPanel::SetTextureId( const char *filename, int &iMaterial) const
{
	iMaterial = GetTextureId( filename );
}


//--------------------------------------------------------------------------------------------------------
void HealthPanel::UpdateHealth( int health, int healthBuffer, int maxHealth, bool isGoingToDie, bool isIncapacitated, bool isLocalPlayer )
{
	if ( isIncapacitated )
	{
		if ( m_health != health )
		{
			m_healthBufferDecayStartTime = gpGlobals->realtime;
		}
	}
	else
	{
		if ( m_healthBuffer != healthBuffer )
		{
			m_healthBufferDecayStartTime = gpGlobals->realtime;
		}
	}
	m_health = health;
	m_healthBuffer = healthBuffer;
	m_maxHealth = maxHealth;
	m_isGoingToDie = isGoingToDie;
	m_isIncapacitated = isIncapacitated;
	m_isLocalPlayer = isLocalPlayer;
}


//--------------------------------------------------------------------------------------------------------
Color HealthPanel::GetCurrentHealthColor( void )
{
	if ( m_monochromeColor.a() != 0 )
	{
		return m_monochromeColor;
	}

	return GetHealthColor( GetHealthRange( m_isIncapacitated, m_isGoingToDie, m_health, m_maxHealth ) );
}


//--------------------------------------------------------------------------------------------------------
void HealthPanel::PaintHashedHealth( int x, int y, int wide, int tall, int health, int healthBuffer, float percent )
{
	Color color;
	if ( m_isIncapacitated )
	{
		color = GetHealthColor( HEALTH_LOW );

		for ( int i=0; i<3; ++i )
		{
			const float amplitude = 64.0f * color[i] / 255.0f;
			color[i] = color[i] - amplitude + amplitude * sin(gpGlobals->realtime * 2.0f);
		}
	}
	else
	{
		color = GetHealthColor( GetHealthRange( m_isIncapacitated, m_isGoingToDie, health, m_maxHealth ) );
	}

	if ( m_monochromeColor.a() != 0 )
	{
		color = m_monochromeColor;
	}

	if ( m_isLocalPlayer && (!m_isIncapacitated || cl_temp_health_pulse_incap.GetBool()) )
	{
		float pulseRate = cl_temp_health_pulse_rate.GetFloat();
		float pulsePercent = 0.5f + 0.5f * sinf( gpGlobals->realtime * M_PI * pulseRate );
		Color pulseColor( 255, 255, 255, 255 );
		for ( int i=0; i<3; ++i )
		{
			color[i] = Lerp( pulsePercent, color[i], pulseColor[i] );
		}
	}

	vgui::surface()->DrawSetColor( color );

	const float IdealHealthPerBar = 3;
	const int BarInterval = ceil( wide / 100.0f * IdealHealthPerBar );	// bar + gap
	const int MaxBars = wide / BarInterval;
	const float HealthPerBar = 100.0f / MaxBars;

	const float BarPercent = 0.5f;	// bar to gap ratio
	const int BarSize = BarInterval * BarPercent;

	float elapsedTime = gpGlobals->realtime - m_healthBufferDecayStartTime;
	float decayRate = ( m_isIncapacitated ) ? 1.0f : PainPillsDecayRate.GetFloat();
	float pillDecay = elapsedTime * decayRate;
	//if ( !m_isIncapacitated )
	{
		pillDecay = clamp( pillDecay, 0, 1 );
	}
	float decayedHealthBuffer = healthBuffer - pillDecay;

	float barStartHealth = 0;
	for ( int startX=x; startX<wide; startX+=BarInterval )
	{
		if ( barStartHealth + HealthPerBar > health + healthBuffer )
		{
			// last bar
			float barDecay = 1 - (health + decayedHealthBuffer - barStartHealth) / HealthPerBar;
			float startY = y + tall * barDecay;
			if ( m_isIncapacitated || !cl_temp_health_fade.GetBool() )
			{
				vgui::surface()->DrawFilledRect( startX, startY, startX + BarSize, y + tall );
			}
			else
			{
				vgui::surface()->DrawFilledRectFade( startX, startY, startX + BarSize, y + tall, 0, 255, false );
			}
			break;
		}
		else
		{
			if ( m_isIncapacitated || !cl_temp_health_fade.GetBool() )
			{
				vgui::surface()->DrawFilledRect( startX, y, startX + BarSize, y + tall );
			}
			else
			{
				vgui::surface()->DrawFilledRectFade( startX, y, startX + BarSize, y + tall, 0, 255, false );
			}
		}

		barStartHealth += HealthPerBar;
	}
}


//--------------------------------------------------------------------------------------------------------
bool HealthPanel::PaintRectangle( int iMaterial, int x, int y, int wide, int tall, Color color, float percent )
{
	if ( iMaterial == -1 )
		return false;

	vgui::surface()->DrawSetTexture( iMaterial );
	vgui::surface()->DrawSetColor( color );
	vgui::surface()->DrawTexturedSubRect( x, y, x + wide, y + tall, 0.0f, 0.0f, percent, 1.0f );

	return true;
}

//--------------------------------------------------------------------------------------------------------
int HealthPanel::GetBarMaterial( bool bTemporaryHealth )
{
	if ( m_monochromeColor.a() != 0 )
	{
		if ( bTemporaryHealth )
			return m_healthBarMonochrome_Ticks;
		else
			return m_healthBarMonochrome;
	}

	HealthRangeType range = GetHealthRange( m_isIncapacitated, m_isGoingToDie, m_health, m_maxHealth );

	if ( bTemporaryHealth )
		return m_healthBarsByLevel_Ticks[range];
	else
		return m_healthBarsByLevel[range];
}

//--------------------------------------------------------------------------------------------------------
void HealthPanel::PaintHealthBar( int iMaterial, float flMinPercent, float flMaxPercent )
{
	int x = 0;
	int y = 0;

	int wide, tall;
	GetSize( wide, tall );

	int iStartingX = (int)( x + ( wide * flMinPercent ) );
	int iEndingX = (int)( x + ( wide * flMaxPercent ) );

	if ( iMaterial == -1 )
	{
		vgui::surface()->DrawSetColor( GetCurrentHealthColor() );
		vgui::surface()->DrawFilledRect( iStartingX, y, iEndingX, y + tall );
		return;
	}

	if ( flMinPercent < 0.0f )
		flMinPercent = 0.0f;

	if ( flMaxPercent > 1.0f )
		flMaxPercent = 1.0f;

	vgui::surface()->DrawSetTexture( iMaterial );
	vgui::surface()->DrawSetColor( Color( 255, 255, 255, GetAlpha() ) );
	vgui::surface()->DrawTexturedSubRect( 
		iStartingX,
		y,
		iEndingX,
		y + tall,
		flMinPercent,
		0.0f,
		flMaxPercent,
		1.0f );
}

//--------------------------------------------------------------------------------------------------------
void HealthPanel::Paint( void )
{
	if ( m_health < 0 )
		return;

	if ( m_bDrawMaterialHealthBars )
	{

		if ( m_isIncapacitated )
		{
			float flPercent = (float)m_health / 300.0f;
			PaintHealthBar( GetBarMaterial( true ), 0.0f, flPercent );
		}
		else
		{
			float flHealthPercent = clamp( (float)m_health / (float)m_maxHealth, 0.0f, 1.0f );

			if ( m_health == 0 )
			{
				flHealthPercent = 0.0f;
			}

			if ( m_healthBuffer > 0 )
			{
				float flHealthBufferPercent = clamp( (float)m_healthBuffer  / (float)m_maxHealth, 0.0f, 1.0f );
				PaintHealthBar( GetBarMaterial( true ), flHealthPercent, flHealthPercent + flHealthBufferPercent );
			}

			if ( m_health > 0 )
			{
				PaintHealthBar( GetBarMaterial( false ), 0.0f, flHealthPercent );
			}
		}
	}
	else
	{
		// old style, still used in scoreboard, infected hud
		int wide, tall;
		GetSize( wide, tall );
		int alpha = GetAlpha();

		Color barColor( 255, 255, 255, alpha );
		if ( m_monochromeColor.a() == 0 )
		{
			PaintRectangle( m_healthBarBackground, 0, 0, wide, tall, barColor, 1.0f );
		}

		// Draw a border for living survivors
		Color healthColor = GetCurrentHealthColor();
		healthColor[3] = alpha;
		if ( m_health > 0 )
		{
			PaintRectangle( m_healthBarOutline, 0, 0, wide, tall, healthColor, 1.0f );
		}

		int x, y;
		x = y = m_inset;
		wide -= m_inset*2;
		tall -= m_inset*2;

		if ( m_isIncapacitated )
		{
			float drawnHealth = clamp( (float)m_health / 300.0f, 0.03f, 1.0f );
			PaintHashedHealth( x, y, wide, tall, 0, m_health/3, drawnHealth );
		}
		else
		{
			const float maxHealth = m_maxHealth;
			float healthBufferPercent = clamp( ( m_health + m_healthBuffer ) / maxHealth, 0.03f, 1.0f );
			float healthPercent = clamp( m_health / maxHealth, 0.03f, 1.0f );
			if ( m_health == 0 )
			{
				healthPercent = 0.0f;
			}

			if ( m_healthBuffer > 0 )
			{
				PaintHashedHealth( x, y, wide, tall, (m_isGoingToDie) ? 0 : m_health, (m_isGoingToDie) ? m_healthBuffer + 1 : m_healthBuffer, healthBufferPercent );
			}

			if ( !m_isGoingToDie )
			{
				int x1 = ( int )( wide * healthPercent );
				healthPercent = (float)x1/(float)wide; // re-calculate our percentage after rounding to int width

				PaintRectangle( m_healthBar, x, y, x1, tall, healthColor, healthPercent );
			}
		}
	}	
}
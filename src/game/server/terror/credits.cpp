// Credits.cpp
// Copyright 2006 Turtle Rock Studios, Inc.

#include "cbase.h"
#include "credits.h"
#include "fmtstr.h"
#include "filesystem.h"
#include "terrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

// DISABLED! until near product chsip. Credit location/placement has not yet been decided.
ConVar CreditsInterval( "z_credits_interval", "0", FCVAR_CHEAT );

//--------------------------------------------------------------------------------------------------------
BEGIN_DATADESC(CEnvCredits)
	DEFINE_INPUTFUNC( FIELD_VOID, "Start", InputStart ),
	DEFINE_THINKFUNC( CreditsThink ),
END_DATADESC()

LINK_ENTITY_TO_CLASS( env_credits, CEnvCredits );


//--------------------------------------------------------------------------------------------------------
void CEnvCredits::Spawn( void )
{
	SetSolid( SOLID_NONE );
	SetMoveType( MOVETYPE_NONE );
}


//--------------------------------------------------------------------------------------------------------
void CEnvCredits::InputStart( inputdata_t &inputdata )
{
	SetThink( &CEnvCredits::CreditsThink );
	SetNextThink( gpGlobals->curtime );

	m_credits.RemoveAll();

	CUtlVector< string_t > trsCredits;
	CUtlVector< string_t > contributorCredits;
	CUtlVector< string_t > valveCredits;

	KeyValues *credits = new KeyValues( "credits" );
	credits->LoadFromFile( filesystem, "credits.txt", "MOD" );

	KeyValues *sub = credits->FindKey( "Turtle Rock Studios", false );
	if ( sub )
	{
		for ( KeyValues *kv = sub->GetFirstSubKey(); kv; kv = kv->GetNextKey() )
		{
			trsCredits.AddToTail( AllocPooledString( kv->GetName() ) );
		}
	}

	sub = credits->FindKey( "Valve Contributors", false );
	if ( sub )
	{
		for ( KeyValues *kv = sub->GetFirstSubKey(); kv; kv = kv->GetNextKey() )
		{
			contributorCredits.AddToTail( AllocPooledString( kv->GetName() ) );
		}
	}

	sub = credits->FindKey( "Other Contributors", false );
	if ( sub )
	{
		for ( KeyValues *kv = sub->GetFirstSubKey(); kv; kv = kv->GetNextKey() )
		{
			contributorCredits.AddToTail( AllocPooledString( kv->GetName() ) );
		}
	}

	sub = credits->FindKey( "Valve", false );
	if ( sub )
	{
		for ( KeyValues *kv = sub->GetFirstSubKey(); kv; kv = kv->GetNextKey() )
		{
			string_t name = AllocPooledString( kv->GetName() );
			if ( !contributorCredits.HasElement( name ) )
			{
				valveCredits.AddToTail( name );
			}
		}
	}

	credits->deleteThis();

	// Now construct a pre-shuffled list
	while ( trsCredits.Count() || contributorCredits.Count() )
	{
		for ( int i=0; i<4; ++i )
		{
			if ( trsCredits.Count() )
			{
				int line = RandomInt( 0, trsCredits.Count()-1 );
				m_credits.AddToTail( trsCredits[ line ] );
				trsCredits.FastRemove( line );
			}
		}

		if ( contributorCredits.Count() )
		{
			int line = RandomInt( 0, contributorCredits.Count()-1 );
			m_credits.AddToTail( contributorCredits[ line ] );
			contributorCredits.FastRemove( line );
		}
	}

	while ( valveCredits.Count() )
	{
		int line = RandomInt( 0, valveCredits.Count()-1 );
		m_credits.AddToTail( valveCredits[ line ] );
		valveCredits.FastRemove( line );
	}
}


//--------------------------------------------------------------------------------------------------------
class StartAreaCheck
{
public:
	StartAreaCheck() : m_inStartArea( false )
	{
	}

	bool operator()( CTerrorPlayer *survivor )
	{
		if ( survivor->IsAlive() )
		{
			TerrorNavArea *area = (TerrorNavArea*)survivor->GetLastKnownArea();
			if ( area )
			{
				if ( area->HasSpawnAttributes( TerrorNavArea::SPAWN_CHECKPOINT ) )
				{
					m_inStartArea = true;
					return false; // can stop our scan now
				}
			}
		}

		return true;
	}

	bool m_inStartArea;
};


//--------------------------------------------------------------------------------------------------------
void CEnvCredits::ShowCreditLine( CTerrorPlayer *player )
{
	int line = player->GetCreditsIndex();
	if ( line < m_credits.Count() )
	{
		CSingleUserRecipientFilter filter( player );
		UserMessageBegin( filter, "CreditsLine" );
			WRITE_STRING( STRING( m_credits[line] ) );
		MessageEnd();
		player->SetCreditsIndex( line + 1 );
	}
}


//--------------------------------------------------------------------------------------------------------
class ShowCredits
{
	CEnvCredits *m_credits;
public:
	ShowCredits( CEnvCredits *credits ) : m_credits( credits )
	{
	}

	bool operator()( CTerrorPlayer *player )
	{
		m_credits->ShowCreditLine( player );
		return true;
	}
};


//--------------------------------------------------------------------------------------------------------
void CEnvCredits::CreditsThink( void )
{
	StartAreaCheck startAreaCheck;
	ForEachSurvivor( startAreaCheck );
	if ( !startAreaCheck.m_inStartArea )
	{
		return;
	}

	if ( CreditsInterval.GetFloat() <= 0.0f )
	{
		return;
	}

	SetNextThink( gpGlobals->curtime + CreditsInterval.GetFloat() );

	ShowCredits credits( this );
	ForEachTerrorPlayer( credits );
}


//--------------------------------------------------------------------------------------------------------

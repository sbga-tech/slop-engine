//========= Copyright (c) 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: HUD class for scripted mutations
//
//=============================================================================//

#include "cbase.h"
#include "terrorgamerules.h"
#include "scripthud.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#define RELEASE_IF_VALID( hScr, hType )   \
	do {                                  \
		if ( IsValid( hScr ) )            \
		{                                 \
			g_pScriptVM->Release##hType( hScr ); \
			hScr = INVALID_HSCRIPT;       \
		}                                 \
	} while (0)

//--------------------------------------------------------------------------------------------------------
CScriptHud::CScriptHud()
{
	m_scriptLevel = CDirector::MAP_SCRIPT;
}

//--------------------------------------------------------------------------------------------------------
void CScriptHud::SetScriptLevel( CDirector::ScriptLevels_t level )
{
	m_scriptLevel = level;
}

//--------------------------------------------------------------------------------------------------------
void CScriptHud::Reset( void )
{
	m_HUDUpdateTimer.Invalidate();
	m_hHUDTable = INVALID_HSCRIPT;
	m_hHUDUpdateFunc = INVALID_HSCRIPT;

	if ( TerrorGameRules() )
	{
		for ( int i = 0; i < NUM_HUD_SLOTS; i++ )
		{
			TerrorGameRules()->SetScriptedHUDFlags( i, HUD_FLAG_NOTVISIBLE );
		}
	}
}

//--------------------------------------------------------------------------------------------------------
void CScriptHud::TermScripts( void )
{
	if ( g_pScriptVM )
	{
		RELEASE_IF_VALID( m_hHUDUpdateFunc, Function );
		RELEASE_IF_VALID( m_hHUDTable, Scope );
	}
}

//--------------------------------------------------------------------------------------------------------
static bool ParseHelperTypeCheck( ScriptVariant_t vVal, VariantDataType_t eFt, const char *pKeyName )
{
	if ( vVal.GetType() == eFt )
		return true;
	Warning("Wrong field type (%s) for <%s> in HUD Table", VariantFieldTypeName( vVal.GetType() ), pKeyName );
	return false;
}

//--------------------------------------------------------------------------------------------------------
// live parse a HUD table single element
//--------------------------------------------------------------------------------------------------------
int CScriptHud::HUDParseElementData( HSCRIPT hElement, bool bForceUpdate )
{
	int iFlags = 0;
	int iSlot = HUD_SLOT_NONE;
	ScriptVariant_t vDataValue, vStaticString, vTmp;
	int fails = 0;

	if ( g_pScriptVM->GetValue( hElement, "slot", &vTmp) )
		if ( ParseHelperTypeCheck( vTmp, FIELD_INTEGER, "slot") )
			iSlot = vTmp;
	if ( iSlot == HUD_SLOT_NONE )
	{
		DevWarning("Cant parse a HUD Element without a Slot\n");
		return -1;
	}

	if ( g_pScriptVM->GetValue( hElement, "flags", &vTmp) )
		ParseHelperTypeCheck( vTmp, FIELD_INTEGER, "flags") ? iFlags = vTmp : fails++;

	if ( g_pScriptVM->GetValue( hElement, "dataval", &vDataValue ) )
	{
		switch (vDataValue.GetType())	
		{
		case FIELD_INTEGER: 
			if ( (iFlags & HUD_FLAG_RAW_MASK) == HUD_FLAG_RAW_INT)
				if (TerrorGameRules()->GetScriptedHUDInt( iSlot ) == (int)vDataValue )
					break;  // didnt change
			iFlags = ( iFlags & ~HUD_FLAG_RAW_MASK) | HUD_FLAG_RAW_INT;
			iFlags |= HUD_FLAG_RAW_INT;    
			TerrorGameRules()->SetScriptedHUDInt( iSlot, vDataValue ); 
			break;
		case FIELD_CSTRING: 
			if ( (iFlags & HUD_FLAG_RAW_MASK) == HUD_FLAG_RAW_STRING)
				if (V_strncmp(TerrorGameRules()->GetScriptedHUDStringSet( iSlot ), (const char *)vDataValue, V_strlen( (const char *)vDataValue ) ) == 0 )
					break;
			iFlags = ( iFlags & ~HUD_FLAG_RAW_MASK) | HUD_FLAG_RAW_STRING; 
			iFlags |= HUD_FLAG_RAW_STRING;
			TerrorGameRules()->SetScriptedHUDStringSet( iSlot, vDataValue ); 
			break;
		case FIELD_FLOAT:   
			if ( (iFlags & HUD_FLAG_RAW_MASK) == HUD_FLAG_RAW_FLOAT)
				if (TerrorGameRules()->GetScriptedHUDFloat( iSlot ) == (float)vDataValue )
					break;  // didnt change
			iFlags = ( iFlags & ~HUD_FLAG_RAW_MASK) | HUD_FLAG_RAW_FLOAT;  
			iFlags |= HUD_FLAG_RAW_FLOAT;
			TerrorGameRules()->SetScriptedHUDFloat( iSlot, vDataValue ); 
			break;
		default: 
			DevWarning("Illegal type <%s> in dataval field\n", VariantFieldTypeName( vDataValue.GetType() ) ); 
			fails++;
			break;
		}
	}
	else if ( g_pScriptVM->GetValue( hElement, "special", &vDataValue ) )
	{
		TerrorGameRules()->SetScriptedHUDInt( iSlot, vDataValue ); 
		iFlags |= HUD_FLAG_RAW_SPECIAL;  // specials use int slot
	}

	if ( g_pScriptVM->GetValue( hElement, "staticstring", &vStaticString ) )
	{
		if (V_strncmp(TerrorGameRules()->GetScriptedHUDStringSet( iSlot ), (const char *)vStaticString, V_strlen( (const char *)vStaticString) ) != 0 )
			TerrorGameRules()->SetScriptedHUDStringSet( iSlot, vStaticString ); 
		if ( ( iFlags & ( HUD_FLAG_PRESTR | HUD_FLAG_POSTSTR ) ) == 0 )
			iFlags |= HUD_FLAG_PRESTR;  // default to pre if no specification
	}

	if (fails != 0)
		iFlags |= HUD_FLAG_NOTVISIBLE;
	if ( iFlags != TerrorGameRules()->GetScriptedHUDFlags( iSlot ) )
		TerrorGameRules()->SetScriptedHUDFlags( iSlot, iFlags );
	return fails == 0 ? iSlot : -1;
}   

//--------------------------------------------------------------------------------------------------------
bool CScriptHud::HUDSetLayout( HSCRIPT hHUDTable )
{
	m_hHUDTable = g_pScriptVM->ReferenceScope( hHUDTable );
	m_hHUDUpdateFunc = TheDirector->GetScriptScope( m_scriptLevel )->LookupFunction("UpdateHUDTable", true);
	
	m_HUDUpdateTimer.Invalidate();
	HUDFrameUpdate();   // how do we make this a forceUpdate?

	IGameEvent *pEvent = NULL;
	pEvent = gameeventmanager->CreateEvent( "scriptedmode_reloadhud" );
	gameeventmanager->FireEvent( pEvent );

	return true;
}

//--------------------------------------------------------------------------------------------------------
void CScriptHud::HUDSetPosition( int iSlot, float x, float y, float w, float h )
{
	TerrorGameRules()->SetScriptedHUDPosX( iSlot, x );
	TerrorGameRules()->SetScriptedHUDPosY( iSlot, y );
	TerrorGameRules()->SetScriptedHUDPosWidth( iSlot, w );
	TerrorGameRules()->SetScriptedHUDPosHeight( iSlot, h );
//	TerrorGameRules()->SetScriptedHUDFlags( iSlot, TerrorGameRules()->GetScriptedHUDFlags( iSlot ) | HUD_FLAG_MOVED );
}

//--------------------------------------------------------------------------------------------------------
void CScriptHud::HUDFrameUpdate( void )
{
	if ( m_hHUDTable == INVALID_HSCRIPT )
		return;

	if ( m_HUDUpdateTimer.HasStarted() && !m_HUDUpdateTimer.IsElapsed() )
		return;

	ScriptVariant_t vFieldTable;
	if ( !g_pScriptVM->GetValue( m_hHUDTable, "Fields", &vFieldTable ) )
	{
		DevWarning("Hey, you are trying to FrameUpdate the HUD but there isn't a .Fields in your HUDTable\n");
		return;
	}
	HSCRIPT hFieldTable = vFieldTable;

	// every 1/4 second we'll do a hud update check - dont bother real time cause networking it all breaks us
	// and then... do we have a 
	if (m_hHUDUpdateFunc)
	{
		ScriptVariant_t retval;
		if ( TheDirector->GetScriptScope( m_scriptLevel )->Call( m_hHUDUpdateFunc, &retval, m_hHUDTable ) != SCRIPT_DONE )
			DevWarning("Couldnt call Scripted HUD Table Update Function!\n");
	}

	ScriptVariant_t vKey, vValue;
	bool iSlotUsed[NUM_HUD_SLOTS];
	int nIter = 0;
	int num_entries = g_pScriptVM->GetNumTableEntries( hFieldTable );

	for ( int j = 0; j < NUM_HUD_SLOTS; j++ )
		iSlotUsed[j] = false;

	for( int i = 0; i < num_entries; i++ )
	{
		nIter = g_pScriptVM->GetKeyValue( hFieldTable, nIter, &vKey, &vValue);
		if ( vValue.GetType() != FIELD_HSCRIPT )
			Warning( "Your HUD Table has something in it that isnt a table! [key %s type %s]\n" , (const char *)vKey, VariantFieldTypeName( vValue.GetType() ) );
		else 
		{
			int iSlot = HUDParseElementData( vValue );
			if (iSlot == -1)
				Warning( "Error parsing HUD table element named %s\n", (const char *)vKey );
			else if (iSlotUsed[iSlot])
				Warning( "Error: You used slot %d more than once in your HUD Table (key %s)\n", iSlot, (const char *)vKey );
			else
				iSlotUsed[iSlot]=true;
		}
		g_pScriptVM->ReleaseValue( vKey );	
		g_pScriptVM->ReleaseValue( vValue );
	}
	for ( int k = 0; k < NUM_HUD_SLOTS; k++ )
		if (!iSlotUsed[k])
		{
			int iFlags = TerrorGameRules()->GetScriptedHUDFlags(k);
			if ( (iFlags & HUD_FLAG_NOTVISIBLE) == 0)
				TerrorGameRules()->SetScriptedHUDFlags( k, iFlags | HUD_FLAG_NOTVISIBLE );
		}
	m_HUDUpdateTimer.Start( 0.2f );
}

//--------------------------------------------------------------------------------------------------------
void CScriptHud::HUDRefresh( void )
{
	HUDFrameUpdate();
}

//--------------------------------------------------------------------------------------------------------
void CScriptHud::HUDManageTimers( int iTimerId, int iOp, float fNewBase )
{
	if ( !TerrorGameRules() )
		return;
	switch (iOp)
	{
	case SCRIPTED_TIMER_DISABLE:	
		TerrorGameRules()->SetScriptedHUDTimerAdd( iTimerId, 0.0f );
	case SCRIPTED_TIMER_STOP:       
		TerrorGameRules()->SetScriptedHUDTimerMode( iTimerId, iOp ); 
		break; 
	case SCRIPTED_TIMER_SET:     // this is a client-side-only set, doesnt set a mode... can we avoid this?
		TerrorGameRules()->SetScriptedHUDTimerAdd( iTimerId, fNewBase );
		break; 
	case SCRIPTED_TIMER_COUNTUP: 
	case SCRIPTED_TIMER_COUNTDOWN: 
		if (fNewBase)
			TerrorGameRules()->SetScriptedHUDTimerAdd( iTimerId, fNewBase );
		TerrorGameRules()->SetScriptedHUDTimerMode( iTimerId, iOp ); 
		break; 
	default:
		TerrorGameRules()->SetScriptedHUDTimerAdd( iTimerId, fNewBase );
		break;
	}
}

//--------------------------------------------------------------------------------------------------------
float CScriptHud::HUDReadTimer( int iTimerId )
{
	if (TerrorGameRules())
	{
		if ( iTimerId >= HUD_SPECIAL_TIMER0 && iTimerId <= HUD_SPECIAL_TIMER3 )
			return TerrorGameRules()->GetScriptedHUDTimer( iTimerId );
		else if ( iTimerId == HUD_SPECIAL_COOLDOWN )
		{
			float flEndTime = TerrorGameRules()->GetHoldoutCooldownEndTime();
			float flTimeLeft = flEndTime - gpGlobals->curtime;
			if (flEndTime >= 0.0f && flTimeLeft > 0.0f)
				return flTimeLeft;
		}
	}
	return 0.0f;	// we didnt find it or bad input or timer inactive, so return 0
}

//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: Represent survivor item inventory as characters in a symbol font
//
//=============================================================================//

#include "cbase.h"
#include "vgui/ilocalize.h"
#include "itemdisplay.h"
#include "tier3/tier3.h"

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"

// These are characters in the L4D_Icons font
static const char CHARACTER_FIRST_AID	= '!';
static const char CHARACTER_PAIN_PILLS	= '\"';
static const char CHARACTER_PIPE_BOMB	= '$';
static const char CHARACTER_MOLOTOV		= '#';

//-----------------------------------------------------------------------------
const wchar_t *CItemDisplay::GetItemString( bool bHasFirstAid, bool bHasPainPills, bool bHasPipebomb, bool bHasMolotov )
{
	int items = 0;
	char itemsText[16];
	if ( bHasFirstAid )
	{
		itemsText[items++] = CHARACTER_FIRST_AID;
	}

	if ( bHasPainPills )
	{
		if ( items )
		{
			itemsText[items++] = ' ';
		}
		itemsText[items++] = CHARACTER_PAIN_PILLS;
	}

	if ( bHasPipebomb )
	{
		if ( items )
		{
			itemsText[items++] = ' ';
		}
		itemsText[items++] = CHARACTER_PIPE_BOMB;
	}
	else if ( bHasMolotov )
	{
		if ( items )
		{
			itemsText[items++] = ' ';
		}
		itemsText[items++] = CHARACTER_MOLOTOV;
	}
	itemsText[items] = '\0';

	g_pVGuiLocalize->ConvertANSIToUnicode( itemsText, m_unicodeItemString, sizeof( m_unicodeItemString ) );

	return m_unicodeItemString;
}


// Copyright 2005 Turtle Rock Studios, Inc.

#include "cbase.h"
#include <ctype.h>
#include "hud.h"
#include "hudelement.h"
#include "hud_macros.h"
#include "hud_numericdisplay.h"
#include "iclientmode.h"
#include "c_cs_player.h"
#include "vguimatsurface/imatsystemsurface.h"
#include "materialsystem/imaterial.h"
#include "materialsystem/imesh.h"
#include "materialsystem/imaterialvar.h"
#include "c_playerresource.h"
#include "con_nprint.h"

#include <vgui/ischeme.h>
#include <vgui/isurface.h>
#include <vgui/ilocalize.h>
#include <keyvalues.h>
#include <vgui_controls/animationcontroller.h>
#include <vgui_controls/editablepanel.h>
#include <vgui_controls/label.h>
#include <vgui_controls/richtext.h>
#include "terror/zombiecolors.h"
#include "c_cs_playerresource.h"
#include "buy_presets/buy_presets.h"
#include "terrorshared.h"
#include "vgui/ivgui.h"
#include "bot/shared_util.h"
#include "engine/ienginesound.h"
#include "hud_basechat.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

static bool s_shouldShowMessagePanel = false;
enum
{
	MessageLineLength = 256,
};


//-----------------------------------------------------------------------------------------------------------------------------
//-----------------------------------------------------------------------------------------------------------------------------
class HudMessageCloseLabel : public vgui::RichText
{
	DECLARE_CLASS_SIMPLE( HudMessageCloseLabel, vgui::RichText );

public:
	HudMessageCloseLabel( vgui::Panel *parent );

	void UpdateText( void );

protected:
	virtual void ApplySchemeSettings(vgui::IScheme *scheme);
	virtual void PerformLayout( void );

private:
	virtual void OnThink( void );

	void ResetText( void );
	void InsertText( Color c, const wchar_t *text );
	void InsertText( Color c, const char *text );
	void GetTextSize( int &wide, int &tall );

	wchar_t m_text[256];
	int m_remainingLen;
	wchar *m_textEnd;

	Color m_normalColor;
	Color m_keyColor;
	Color m_invalidColor;

	CBaseHudChat *m_pChatElement;
	bool m_isChatWindowOpen;

	vgui::HFont m_font;
};


//-----------------------------------------------------------------------------------------------------------------------------
HudMessageCloseLabel::HudMessageCloseLabel( vgui::Panel *parent ) : BaseClass( parent, "MessageCloseLabel" )
{
	m_isChatWindowOpen = false;
}


//-----------------------------------------------------------------------------------------------------------------------------
void HudMessageCloseLabel::ResetText( void )
{
	m_text[0] = 0;
	m_remainingLen = ARRAYSIZE( m_text );
	m_textEnd = m_text;
	SetText( L"" );
}


//-----------------------------------------------------------------------------------------------------------------------------
void HudMessageCloseLabel::InsertText( Color c, const wchar_t *text )
{
	InsertColorChange( c );
	InsertString( text );
#ifdef WIN32
	m_textEnd += V_snwprintf( m_textEnd, m_remainingLen, L"%s", text );
#else
	m_textEnd += V_snwprintf( m_textEnd, m_remainingLen, L"%S", text );
#endif
}


//-----------------------------------------------------------------------------------------------------------------------------
void HudMessageCloseLabel::InsertText( Color c, const char *text )
{
	InsertColorChange( c );
	InsertString( text );
#ifdef WIN32
	m_textEnd += V_snwprintf( m_textEnd, m_remainingLen, L"%hs", text );
#else
	m_textEnd += V_snwprintf( m_textEnd, m_remainingLen, L"%s", text );
#endif
}


//-----------------------------------------------------------------------------------------------------------------------------
void HudMessageCloseLabel::GetTextSize( int &wide, int &tall )
{
	vgui::surface()->GetTextSize( m_font, m_text, wide, tall );
}


//-----------------------------------------------------------------------------------------------------------------------------
void HudMessageCloseLabel::UpdateText( void )
{
	ResetText();

	if ( !m_isChatWindowOpen )
	{
		InsertText( m_normalColor, L"Press " );

		const char *key = engine->Key_LookupBinding( "hide_message_panel" );
		if ( key )
		{
			InsertText( m_keyColor, key );
		}
		else
		{
			InsertText( m_invalidColor, "< not bound >" );
		}

		InsertText( m_normalColor, L" to close" );
	}

	InvalidateLayout();
}


//-----------------------------------------------------------------------------------------------------------------------------
void HudMessageCloseLabel::OnThink( void )
{
	if ( !m_pChatElement )
	{
		return;
	}

	bool isOpen = ( m_pChatElement->GetMessageMode() != MM_NONE );
	if ( isOpen != m_isChatWindowOpen )
	{
		m_isChatWindowOpen = isOpen;
		UpdateText();
		InvalidateLayout( true );
	}
}


//-----------------------------------------------------------------------------------------------------------------------------
void HudMessageCloseLabel::ApplySchemeSettings( vgui::IScheme *scheme )
{
	m_pChatElement = CBaseHudChat::GetHudChat();

	BaseClass::ApplySchemeSettings( scheme );

	m_normalColor = Color( 255, 255, 255, 255 );
	m_keyColor = Color( 255, 255, 0, 255 );
	m_invalidColor = Color( 255, 0, 0, 255 );

	m_font = scheme->GetFont( "HudHintText", true );
	SetFont( m_font );

	SetBorder( NULL );
	SetBgColor( Color( 0, 0, 0, 0 ) );
	SetVerticalScrollbar( false );
	SetDrawOffsets( 0, 0 );

	UpdateText();
}


//-----------------------------------------------------------------------------------------------------------------------------
void HudMessageCloseLabel::PerformLayout( void )
{
	BaseClass::PerformLayout();

	Panel *parent = GetParent();
	if ( !parent )
	{
		return;
	}

	int parentWide, parentTall;
	parent->GetSize( parentWide, parentTall );

	int wide, tall;
	GetTextSize( wide, tall );

	const int offsetX = vgui::scheme()->GetProportionalScaledValue( 5 );
	const int offsetY = 2;

	SetBounds( parentWide - wide - offsetX, offsetY, wide + offsetX, tall + offsetY );
}


//-----------------------------------------------------------------------------------------------------------------------------
//-----------------------------------------------------------------------------------------------------------------------------
class HudMessageLabel : public vgui::Label
{
	DECLARE_CLASS_SIMPLE( HudMessageLabel, vgui::Label );

public:
	HudMessageLabel( vgui::Panel *parent, Color fgColor, const char *text );
	virtual void ApplySchemeSettings( vgui::IScheme *scheme );

	bool IsBlank( void ) const { return m_isBlank; }

private:
	bool m_isBlank;
};


//-----------------------------------------------------------------------------------------------------------------------------
HudMessageLabel::HudMessageLabel( vgui::Panel *parent, Color fgColor, const char *text ) : Label( parent, "line", text )
{
	SetFgColor( fgColor );
	m_isBlank = true;
	while ( *text )
	{
		if ( V_isgraph( *text ) )
		{
			m_isBlank = false;
		}
		++text;
	}
}


//-----------------------------------------------------------------------------------------------------------------------------
void HudMessageLabel::ApplySchemeSettings( vgui::IScheme *scheme )
{
	Color fg = GetFgColor();
	BaseClass::ApplySchemeSettings( scheme );
	SetFgColor( fg );

	bool proportional = false;
	const char *str = scheme->GetResourceString( "MessageTextProportional" );
	if ( str && atoi(str) )
	{
		proportional = true;
	}

	SetBgColor( Color( 0, 0, 0, 0 ) );
	SetFont( scheme->GetFont( "MessageText", proportional ) );

	SetContentAlignment( vgui::Label::a_northwest );
	SizeToContents();
	InvalidateLayout();
}


//-----------------------------------------------------------------------------------------------------------------------------
class CHudMessagePanel : public vgui::Label, public CHudElement
{
	DECLARE_CLASS_SIMPLE( CHudMessagePanel, vgui::Label );
	virtual ~CHudMessagePanel();

public:
	CHudMessagePanel( const char *pElementName );
	virtual bool ShouldDraw( void );
	virtual void OnTick( void );
	virtual void Init( void );
	virtual void PerformLayout( void );
	virtual void ApplySchemeSettings( vgui::IScheme *scheme );

	void MsgFunc_MessageText( bf_read &msg );

	void ResetText( void );
	void InsertText( Color c, const char *text );

	HudMessageCloseLabel *m_closeLabel;

private:
	CUtlVector< HudMessageLabel * > m_lines;
	vgui::HFont m_font;

	CPanelAnimationVarAliasType( int, m_offsetX, "text_xpos", "4", "proportional_int" );
	CPanelAnimationVarAliasType( int, m_offsetY, "text_ypos", "4", "proportional_int" );
	CPanelAnimationVarAliasType( int, m_spacing, "text_spacing", "1", "proportional_int" );
};


//-----------------------------------------------------------------------------------------------------------------------------
//-----------------------------------------------------------------------------------------------------------------------------
DECLARE_HUDELEMENT_DEPTH( CHudMessagePanel, 51 );
DECLARE_HUD_MESSAGE( CHudMessagePanel, MessageText );


//-----------------------------------------------------------------------------------------------------------------------------
CHudMessagePanel::CHudMessagePanel( const char *pElementName ) : CHudElement(pElementName), BaseClass(NULL, "HudMessagePanel", "")
{
	vgui::Panel *pParent = GetClientMode()->GetViewport();
	SetParent( pParent );
	s_shouldShowMessagePanel = false;
	m_closeLabel = new HudMessageCloseLabel( this );

	SetHiddenBits( 0 );
}


//-----------------------------------------------------------------------------------------------------------------------------
CHudMessagePanel::~CHudMessagePanel()
{
}


//-----------------------------------------------------------------------------------------------------------------------------
void CHudMessagePanel::ApplySchemeSettings( vgui::IScheme *scheme )
{
	BaseClass::ApplySchemeSettings( scheme );
	SetFgColor( Color( 255, 255, 255, 255 ) );
	SetBgColor( scheme->GetColor( "TransparentLightBlack", Color( 0, 0, 0, 0 ) ) );
}


//-----------------------------------------------------------------------------------------------------------------------------
void CHudMessagePanel::PerformLayout( void )
{
	BaseClass::PerformLayout();

	int fullWide, fullTall;
	GetSize( fullWide, fullTall );

	bool prune = false;
	int nextY = m_offsetY;
	for ( int i=0; i<m_lines.Count(); ++i )
	{
		Label *line = m_lines[i];
		int textTall = vgui::surface()->GetFontTall( line->GetFont() );

		int x, y, wide, tall;
		line->GetBounds( x, y, wide, tall );

		x = m_offsetX;
		y = nextY;

		line->SetBounds( x, y, fullWide - 2*m_offsetX, textTall );
		nextY += textTall + m_spacing;

		if ( y + textTall >= fullTall - m_offsetY )
		{
			prune = true;
		}
	}

	if ( prune || (m_lines.Count() && m_lines[0]->IsBlank()) )
	{
		m_lines[0]->MarkForDeletion();
		m_lines.Remove( 0 );
		InvalidateLayout();
	}
}


//-----------------------------------------------------------------------------------------------------------------------------
void CHudMessagePanel::Init( void )
{
	HOOK_HUD_MESSAGE( CHudMessagePanel, MessageText );

	// Make sure we get ticked...
	vgui::ivgui()->AddTickSignal( GetVPanel() );
}


//-----------------------------------------------------------------------------------------------------------------------------
bool CHudMessagePanel::ShouldDraw( void )
{
	if ( !s_shouldShowMessagePanel )
	{
		ResetText();
	}
	return s_shouldShowMessagePanel;
}


//-----------------------------------------------------------------------------------------------------------------------------
void CHudMessagePanel::ResetText( void )
{
	if ( !m_lines.Count() )
		return;

	for ( int i=0; i<m_lines.Count(); ++i )
	{
		m_lines[i]->MarkForDeletion();
	}
	m_lines.RemoveAll();
	InvalidateLayout();
}


//-----------------------------------------------------------------------------------------------------------------------------
void CHudMessagePanel::InsertText( Color c, const char *text )
{
	HudMessageLabel *line = new HudMessageLabel( this, c, text );
	m_lines.AddToTail( line );
	s_shouldShowMessagePanel = true;
	InvalidateLayout();
	m_closeLabel->InvalidateLayout();
}


//-----------------------------------------------------------------------------------------------------------------------------
void CHudMessagePanel::OnTick( void )
{
}


//-----------------------------------------------------------------------------------------------------------------------------
void CHudMessagePanel::MsgFunc_MessageText( bf_read &msg )
{
	if ( !msg.GetNumBitsLeft() )
	{
		// empty message is a reset
		ResetText();
		s_shouldShowMessagePanel = false;
		return;
	}

	// read the color
	Color fg( 255, 255, 255, 255 );
	fg[0] = msg.ReadByte();
	fg[1] = msg.ReadByte();
	fg[2] = msg.ReadByte();

	// read the string
	char text[256];
	msg.ReadString( text, sizeof(text) );

	if ( fg == Color( 0, 0, 0, 255 ) )
	{
		fg = GetFgColor();
	}

	char *curPos = text;
	while ( *curPos )
	{
		char *newline = curPos;
		while ( *newline && *newline != '\n' )
		{
			++newline;
		}

		char oldTerminator = *newline;
		*newline = 0;

		InsertText( fg, curPos );
		Msg( "%s\n", curPos );

		*newline = oldTerminator;
		curPos = newline;
		if ( oldTerminator )
			++curPos;
	}

	m_closeLabel->UpdateText();
}


//-----------------------------------------------------------------------------------------------------------------------------
CON_COMMAND( hide_message_panel, "Hides the message panel" )
{
	s_shouldShowMessagePanel = false;
}


//-----------------------------------------------------------------------------------------------------------------------------
void UTIL_MessageText( CBasePlayer *player, const char *text, Color color )
{
	if ( C_BasePlayer::IsLocalPlayer( player ) )
	{
		ACTIVE_SPLITSCREEN_PLAYER_GUARD_ENT( player );

		CHudMessagePanel *pMessagePanel = GET_HUDELEMENT( CHudMessagePanel );
		if ( pMessagePanel )
		{
			color[3] = 255;
			if ( color == Color( 0, 0, 0, 255 ) )
			{
				color = pMessagePanel->GetFgColor();
			}

			pMessagePanel->InsertText( color, text );
			Msg( "%s", text );

			pMessagePanel->m_closeLabel->UpdateText();
		}
	}
}


//-----------------------------------------------------------------------------------------------------------------------------

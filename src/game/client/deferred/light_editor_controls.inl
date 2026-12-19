// Swarm's left tool window drives the map override inspector rather than opening a VMF.
enum EditorTool { TOOL_SELECT, TOOL_TRANSLATE, TOOL_ROTATE };

class CBakePreviewButton : public Button
{
public:
	explicit CBakePreviewButton( Panel *owner ) : Button( owner, "BakePreview", "Bake preview", owner, "bake" )
	{
		SetBounds( 10, 217, 140, 25 );
		SetTextInset( 15, 0 );
		GetTooltip()->SetText( "Save edits, bake GI and refresh lighting without restarting the map." );
	}

	void OnThink() override
	{
		Button::OnThink();
		const bool busy = LightEditor::BakeBusy();
		if ( IsEnabled() == busy )
		{
			SetEnabled( !busy );
			SetText( busy ? "Baking..." : "Bake preview" );
		}
	}

	void Paint() override
	{
		Button::Paint();
		const int x = 14, y = GetTall() / 2;
		surface()->DrawSetColor( 255, 217, 96, 255 );
		surface()->DrawOutlinedCircle( x, y, 4, 16 );
		for ( int i = -1; i <= 1; ++i )
			for ( int j = -1; j <= 1; ++j )
			{
				if ( !i && !j ) continue;
				const int d = i * j ? 4 : 6;
				surface()->DrawLine( x + i * d, y + j * d, x + i * ( d + 2 ), y + j * ( d + 2 ) );
			}
	}
};

class CLightControls : public Frame
{
	DECLARE_CLASS_SIMPLE( CLightControls, Frame );
public:
	CLightControls( Panel *parent, CLightInspector *inspector )
		: BaseClass( parent, "LightEditorControls", false, false ), m_Inspector( inspector )
	{
		m_Icons = new CheckButton( this, "check_editor_enable", "Show light icons" );
		m_Mode[TOOL_SELECT] = new RadioButton( this, "action_select", "Select lights (X)" );
		m_Mode[TOOL_TRANSLATE] = new RadioButton( this, "action_translate", "Translate (V)" );
		m_Mode[TOOL_ROTATE] = new RadioButton( this, "action_rotate", "Rotate (C)" );
		LoadControlSettings( "resource/deferred/lighteditor_controls.res", "GAME" );
		DisableFadeEffect();
		new CBakePreviewButton( this );
		( new Button( this, "CreatePoint", "Create point", this, "light" ) )->SetBounds( 10, 133, 140, 24 );
		( new Button( this, "CreateSpot", "Create spot", this, "light_spot" ) )->SetBounds( 10, 161, 140, 24 );
		( new Button( this, "CreateSun", "Create directional", this, "light_directional" ) )->SetBounds( 10, 189, 140, 24 );
		SetTitle( "Main controls", false );
		SetSizeable( false );
		SetCloseButtonVisible( false );
		SetMenuButtonVisible( false );
		SetMinimizeButtonVisible( false );
		SetVisible( true );
		m_Icons->SetSelected( true );
		SetTool( TOOL_SELECT );
	}

	void SetTool( EditorTool mode )
	{
		m_Mode[mode]->SetSelected( true );
		GetParent()->RequestFocus();
	}
	EditorTool Tool() const
	{
		if ( m_Mode[TOOL_ROTATE]->IsSelected() ) return TOOL_ROTATE;
		return m_Mode[TOOL_TRANSLATE]->IsSelected() ? TOOL_TRANSLATE : TOOL_SELECT;
	}
	bool Icons() const { return m_Icons->IsSelected(); }

protected:
	void OnCommand( const char *command ) override
	{
		if ( !V_stricmp( command, "bake" ) )
		{
			m_Inspector->SetVisible( true );
			m_Inspector->Action( command );
		}
		else if ( !V_stricmp( command, "light" ) || !V_stricmp( command, "light_spot" ) ||
			!V_stricmp( command, "light_directional" ) )
		{
			m_Inspector->SetVisible( true );
			if ( m_Inspector->FieldsReady() && LightEditor::Create( command ) )
			{
				m_Icons->SetSelected( true );
				SetTool( TOOL_TRANSLATE );
			}
		}
		else if ( !V_stricmp( command, "toggleprops" ) )
		{
			m_Inspector->HideMenus();
			m_Inspector->SetVisible( !m_Inspector->IsVisible() );
			GetParent()->RequestFocus();
		}
		else if ( !V_stricmp( command, "editglobal" ) )
		{
			m_Inspector->SetVisible( true );
			for ( const EditorLight_t &l : LightEditor::Lights() )
				if ( !V_stricmp( l.classname, "light_environment" ) ) { m_Inspector->Choose( l.id ); return; }
			for ( const EditorLight_t &l : LightEditor::Lights() )
				if ( l.IsDirectional() ) { m_Inspector->Choose( l.id ); return; }
		}
		else if ( !V_stricmp( command, "save" ) || !V_stricmp( command, "reload" ) ||
			!V_stricmp( command, "exit" ) || !V_stricmp( command, "hide" ) )
		{
			m_Inspector->SetVisible( true );
			m_Inspector->Action( command );
		}
		else BaseClass::OnCommand( command );
	}
private:
	CLightInspector *m_Inspector;
	CheckButton *m_Icons;
	RadioButton *m_Mode[3];
};

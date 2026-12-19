// Interactive session. The map and the last successful save survive rejected edits and failed reloads.
namespace LightEditor
{
bool Active() { return s_Active; }
bool Dirty() { return s_Dirty; }
int Selected() { return s_Selected; }
const CUtlVector<EditorLight_t> &Lights() { return s_Map.lights; }

static int Index( int id )
{
	FOR_EACH_VEC( s_Map.lights, i )
		if ( s_Map.lights[i].id == id ) return i;
	return -1;
}

bool Select( int id )
{
	if ( !Active() || ( id != -1 && Index( id ) < 0 ) ) return false;
	s_Selected = id;
	RefreshPanel();
	return true;
}

static bool Valid( const EditorLight_t &l, bool added )
{
	for ( int i = 0; i < 3; ++i )
		if ( !( fabsf( l.origin[i] ) < 32768 && fabsf( l.angles[i] ) <= 36000 &&
			l.color[i] >= 0 && l.color[i] <= 255 ) ) return false;
	if ( !( l.brightness >= 0 && l.brightness <= 1e9f && l.radius >= 0 && l.radius <= 1e6f ) ||
		l.shadow < -1 || l.shadow > 1 || l.volumetric < -1 || l.volumetric > 1 ) return false;
	if ( l.IsSpot() && !( !added && l.innerCone == 180 && l.outerCone == 180 ) &&
		!( l.innerCone >= 0 && l.outerCone >= l.innerCone && l.outerCone > 0 && l.outerCone <= 90 ) ) return false;
	return !l.cookie[0] || ( l.IsSpot() && l.outerCone < 90 && LightOverrides::ValidCookie( l.cookie ) );
}

bool Apply( const EditorLight_t &light )
{
	const int i = Index( light.id );
	if ( !Active() || BakeBusy() || i < 0 || V_strcmp( s_Map.lights[i].classname, light.classname ) ) return false;
	if ( light.IsBeam() )
	{
		s_Map.lights[i].enabled = light.enabled;
		s_Dirty = true;
		RefreshDisabledBeams();
		RefreshPanel();
		return true;
	}
	if ( !Valid( light, s_Map.sources[i].added ) ) return false;
	if ( light.cookie[0] && V_stricmp( light.cookie, s_Map.lights[i].cookie ) &&
		IsErrorTexture( materials->FindTexture( light.cookie, TEXTURE_GROUP_OTHER, false ) ) )
	{
		Warning( "Light editor: no such texture: %s\n", light.cookie );
		return false;
	}
	const SourceLight &src = s_Map.sources[i];
	EditorLight_t &stored = s_Map.lights[i];
	stored = light;
	if ( src.added )
	{
		if ( stored.shadow < 0 ) stored.shadow = src.shadow;
		if ( stored.volumetric < 0 ) stored.volumetric = src.volumetric;
	}
	Convert( stored, src, s_Map.runtime[i] );
	s_Dirty = true;
	DeferredLights().Invalidate();
	RefreshPanel();
	return true;
}

bool Visible( const EditorLight_t &light )
{
	// Test the camera-facing edge of the 16-unit editor sprite, not the inside of the lamp housing.
	const Vector &eye = MainViewOrigin( 0 );
	Vector ray = light.origin - eye;
	const float distance = VectorNormalize( ray );
	if ( distance <= 8 ) return true;
	trace_t tr;
	UTIL_TraceLine( eye, light.origin - ray * 8, MASK_VISIBLE, C_BasePlayer::GetLocalPlayer( 0 ),
		COLLISION_GROUP_NONE, &tr );
	return !tr.DidHit();
}

bool MoveToAim()
{
	const int i = Index( Selected() );
	if ( i < 0 || Lights()[i].IsBeam() ) return false;
	EditorLight_t l = Lights()[i];
	l.origin = LightPlacement();
	return Apply( l );
}

bool Create( const char *classname )
{
	if ( !Active() || BakeBusy() || !LightOverrides::IsCreatableLight( classname ) ) return false;
	if ( s_Map.nextId >= MAX_MAP_ENTITIES )
	{
		Warning( "Light editor: no BSP entity ordinals available for added lights\n" );
		return false;
	}
	EditorLight_t light = {};
	V_strncpy( light.classname, classname, sizeof( light.classname ) );
	const bool spot = light.IsSpot(), directional = light.IsDirectional();
	light.id = s_Map.nextId;
	light.origin = LightPlacement( directional ? 0.0f : spot ? 96.0f : 48.0f );
	light.angles = MainViewAngles( GET_ACTIVE_SPLITSCREEN_SLOT() );
	light.color.Init( 255, 255, 255 );
	light.enabled = true;
	light.brightness = spot || directional ? 300.0f : 200.0f;
	light.shadow = spot || directional;
	if ( !directional ) light.radius = spot ? 512.0f : 384.0f;
	if ( spot )
	{
		light.innerCone = 20.0f;
		light.outerCone = 40.0f;
	}
	if ( !Valid( light, true ) ) return false;
	AppendAddedLight( s_Map, light );
	++s_Map.nextId;
	s_Dirty = true;
	DeferredLights().Invalidate();
	return Select( light.id );
}

bool Reload()
{
	if ( BakeBusy() || !engine->IsInGame() || !ShadowMapsDX12_PacketsActive() ) return false;
	CUtlVector<char> entities;
	if ( !ReadEntities( entities ) )
	{
		Warning( "Light editor: unable to read the original BSP entity lump\n" );
		return false;
	}
	KeyValues::AutoDelete overrides( "LightOverrides" );
	const char *map = engine->GetLevelName();
	if ( !LightOverrides::Load( filesystem, "MOD", map, entities.Base(), entities.Count(), overrides ) ) return false;
	MapLights next;
	if ( !Import( entities.Base(), overrides, next, false ) )
	{
		Warning( "Light editor: invalid light references in override file\n" );
		return false;
	}
	if ( !Active() && !BeginCamera() ) return false;
	LightOverrides::Identity( entities.Base(), entities.Count(), s_EntityCRC );
	s_Map.Swap( next );
	s_Active = true;
	RefreshDisabledBeams();
	s_Dirty = false;
	if ( Index( s_Selected ) < 0 ) s_Selected = -1;
	int spots = 0, directions = 0, beams = 0;
	for ( const EditorLight_t &l : Lights() )
	{
		spots += l.IsSpot();
		directions += l.IsDirectional();
		beams += l.IsBeam();
	}
	Msg( "Light editor: %s, %d directional, %d point, %d spot, %d beams; %s\n", map, directions,
		Lights().Count() - spots - directions - beams, spots, beams,
		overrides->GetFirstTrueSubKey() ? "overrides loaded" : "original" );
	DeferredLights().Invalidate();
	RefreshPanel();
	return true;
}

static void AddChanges( KeyValues *root, const EditorLight_t &l, const SourceLight &src )
{
	KeyValues::AutoDelete row( "light" );
	const EditorLight_t &base = src.original;
	const bool added = src.added;
	if ( added ) row->SetInt( "_added", 1 );
	if ( added || l.origin != base.origin )
		row->SetString( "origin", CFmtStr( "%.9g %.9g %.9g", l.origin.x, l.origin.y, l.origin.z ) );
	// A moved targeted spot must keep the preview orientation, not turn back towards its former target.
	if ( added || l.angles != base.angles || ( l.origin != base.origin && ( l.IsSpot() || l.IsDirectional() ) ) )
	{
		row->SetString( "angles", CFmtStr( "%.9g %.9g %.9g", -l.angles.x, l.angles.y, l.angles.z ) );
		if ( !added )
		{
			row->SetInt( "angle", 0 );
			row->SetString( "pitch", CFmtStr( "%.9g", -l.angles.x ) );
		}
	}
	if ( added || l.color != base.color || l.brightness != base.brightness )
	{
		CFmtStr color( "%.9g %.9g %.9g %.9g", l.color.x, l.color.y, l.color.z, l.brightness );
		row->SetString( "_light", color );
		if ( !added )
		{
			row->SetString( "_lightHDR", color );
			row->SetInt( "_lightscaleHDR", 1 );
		}
	}
	if ( ( added && !l.IsDirectional() ) || l.radius != base.radius )
		row->SetString( "_distance", CFmtStr( "%.9g", l.radius ) );
	if ( ( added && l.IsSpot() ) || l.innerCone != base.innerCone || l.outerCone != base.outerCone )
	{
		row->SetString( "_inner_cone", CFmtStr( "%.9g", l.innerCone ) );
		row->SetString( "_cone", CFmtStr( "%.9g", l.outerCone ) );
	}
	if ( added || !l.enabled ) row->SetInt( "_disabled", !l.enabled );
	if ( l.volumetric >= 0 ) row->SetInt( "_volumetric", l.volumetric );
	if ( l.shadow >= 0 ) row->SetInt( "_shadowmap", l.shadow ? 1 : ( l.IsDirectional() ? 0 : 2 ) );
	if ( *l.cookie ) row->SetString( "_cookie", l.cookie );
	if ( !row->GetFirstValue() ) return;
	row->SetInt( "id", l.id );
	row->SetString( "classname", l.classname );
	root->AddSubKey( row.Detach() );
}

static bool WriteDraft( const char *path, CUtlBuffer &text )
{
	const char *mount = "DEFAULT_WRITE_PATH";
	filesystem->CreateDirHierarchy( "maps", mount );
	CFmtStr temp( "%s.tmp", path ), backup( "%s.bak", path );
	// Write the exact bytes the baker embeds. Text-mode CRLF conversion changes the on-disk byte count.
	FileHandle_t file = filesystem->Open( temp, "wb", mount );
	if ( file == FILESYSTEM_INVALID_HANDLE ) return false;
	const int written = filesystem->Write( text.Base(), text.TellPut(), file );
	filesystem->Close( file );
	if ( written != text.TellPut() ) return false;
	const bool replace = filesystem->FileExists( path, mount );
	if ( replace )
	{
		if ( filesystem->FileExists( backup, mount ) ) filesystem->RemoveFile( backup, mount );
		if ( !filesystem->RenameFile( path, backup, mount ) ) return false;
	}
	if ( !filesystem->RenameFile( temp, path, mount ) )
	{
		if ( replace ) filesystem->RenameFile( backup, path, mount );
		return false;
	}
	if ( replace ) filesystem->RemoveFile( backup, mount );
	return true;
}

bool Save()
{
	if ( !Active() || BakeBusy() ) return false;
	KeyValues::AutoDelete root( "LightOverrides" );
	root->SetInt( "version", 1 );
	root->SetString( "entityCRC", s_EntityCRC );
	FOR_EACH_VEC( s_Map.lights, i ) AddChanges( root, Lights()[i], s_Map.sources[i] );
	CUtlBuffer text( 0, 0, CUtlBuffer::TEXT_BUFFER );
	root->RecursiveSaveToFile( text, 0 );
	char path[MAX_PATH];
	LightOverrides::Path( engine->GetLevelName(), path, sizeof( path ) );
	if ( text.TellPut() > LightOverrides::kMaxBytes || !LightOverrides::Validate( root, s_EntityCRC ) )
	{
		Warning( "Light editor: cannot serialize the current edits for %s\n", path );
		return false;
	}
	if ( !WriteDraft( path, text ) )
	{
		Warning( "Light editor: failed to save %s\n", path );
		return false;
	}
	s_Bake.draftCRC = CRC32_ProcessSingleBuffer( text.Base(), text.TellPut() );
	Msg( "Light editor: saved %s\n", path );
	s_Dirty = false;
	RefreshPanel();
	return true;
}

void Close()
{
	if ( !Active() ) return;
	CancelBake();
	s_Active = s_Dirty = false;
	RefreshDisabledBeams();
	s_Selected = -1;
	ShowPanel( false );
	EndCamera();
	MapLights empty;
	s_Map.Swap( empty );
	DeferredLights().Invalidate();
	Msg( "Light editor: closed\n" );
}
}

CON_COMMAND_F( light_editor, "Open the light inspector; 'light_editor preview' starts without UI", FCVAR_CHEAT )
{
	if ( !LightEditor::Active() && !LightEditor::Reload() ) return;
	if ( !V_stricmp( args[1], "preview" ) ) return;
	if ( enginevgui->IsGameUIVisible() ) engine->ClientCmd_Unrestricted( "gameui_hide" );
	else if ( engine->Con_IsVisible() ) engine->ClientCmd_Unrestricted( "hideconsole" );
	LightEditor::ShowPanel( true );
}
CON_COMMAND_F( light_editor_close, "Leave light preview and restore map lighting", FCVAR_CHEAT )
{
	if ( LightEditor::Active() ) LightEditor::RequestPanelClose();
}
CON_COMMAND_F( light_editor_save, "Save edited properties to maps/<map>_light_overrides.txt", FCVAR_CHEAT )
{
	if ( LightEditor::Active() && LightEditor::CommitPanelEdits() ) LightEditor::Save();
}
CON_COMMAND_F( light_editor_pick, "Select a map light under the crosshair", FCVAR_CHEAT )
{
	if ( LightEditor::Active() && LightEditor::CommitPanelEdits() ) LightEditor::Pick();
}
CON_COMMAND_F( light_editor_move, "Move the selected light to the aimed surface", FCVAR_CHEAT )
{
	if ( LightEditor::Active() && LightEditor::CommitPanelEdits() ) LightEditor::MoveToAim();
}
CON_COMMAND_F( light_editor_create, "Create a point, spot or directional light at the crosshair", FCVAR_CHEAT )
{
	const char *name = args[1];
	const char *classname = !V_stricmp( name, "point" ) ? "light" : !V_stricmp( name, "spot" ) ? "light_spot" :
		!V_stricmp( name, "directional" ) ? "light_directional" : NULL;
	if ( args.ArgC() != 2 || !classname )
	{
		Warning( "Usage: light_editor_create point|spot|directional\n" );
		return;
	}
	if ( !LightEditor::Active() && !LightEditor::Reload() ) return;
	if ( LightEditor::CommitPanelEdits() && LightEditor::Create( classname ) )
		Msg( "Light editor: created %s %d\n", classname, LightEditor::Selected() );
}
CON_COMMAND_F( light_editor_select, "Select a light by editor entity ordinal", FCVAR_CHEAT )
{
	if ( args.ArgC() == 2 && LightEditor::Active() && LightEditor::CommitPanelEdits() &&
		!LightEditor::Select( atoi( args[1] ) ) ) Warning( "Unknown map light %s\n", args[1] );
}
CON_COMMAND_F( light_editor_set, "Set enabled, origin, angles, color, brightness, radius, cone, shadow, volumetric or cookie", FCVAR_CHEAT )
{
	using namespace LightEditor;
	const int i = Index( Selected() );
	if ( i < 0 || !CommitPanelEdits() ) return;
	EditorLight_t l = Lights()[i];
	const char *key = args[1];
	if ( l.IsBeam() && V_stricmp( key, "enabled" ) )
	{
		Warning( "Light editor: spotlight beams support only enabled 0 or 1.\n" );
		return;
	}
	const int count = args.ArgC() - 2;
	bool ok = true;
	if ( count == 1 && !V_stricmp( key, "cookie" ) && l.IsSpot() && V_strlen( args[2] ) < sizeof( l.cookie ) )
		V_strncpy( l.cookie, V_stricmp( args[2], "none" ) ? args[2] : "", sizeof( l.cookie ) );
	else
	{
		float v[3] = {};
		for ( int j = 0; j < MIN( count, 3 ); ++j )
		{
			if ( !LightOverrides::Numbers( args[j + 2], 1, -1e9, 1e9 ) ) { ok = false; break; }
			v[j] = atof( args[j + 2] );
		}
		if ( count == 3 && !V_stricmp( key, "origin" ) ) l.origin.Init( v[0], v[1], v[2] );
		else if ( count == 3 && !V_stricmp( key, "angles" ) ) l.angles.Init( v[0], v[1], v[2] );
		else if ( count == 3 && !V_stricmp( key, "color" ) ) l.color.Init( v[0], v[1], v[2] );
		else if ( count == 1 && !V_stricmp( key, "brightness" ) ) l.brightness = v[0];
		else if ( count == 1 && !V_stricmp( key, "radius" ) && !l.IsDirectional() ) l.radius = v[0];
		else if ( count == 2 && !V_stricmp( key, "cone" ) && l.IsSpot() ) { l.innerCone = v[0]; l.outerCone = v[1]; }
		else if ( count == 1 && !V_stricmp( key, "enabled" ) && ( v[0] == 0 || v[0] == 1 ) ) l.enabled = v[0] != 0;
		else if ( count == 1 && !V_stricmp( key, "shadow" ) && v[0] == (int)v[0] ) l.shadow = (int)v[0];
		else if ( count == 1 && !V_stricmp( key, "volumetric" ) && v[0] == (int)v[0] ) l.volumetric = (int)v[0];
		else ok = false;
	}
	if ( !ok || !Apply( l ) ) Warning( "Light editor: invalid %s for %s %d\n", key, l.classname, l.id );
}

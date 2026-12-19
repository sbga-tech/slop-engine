#include "vgui_controls/FocusNavGroup.h"
// In-game light inspector and world-space editing guides. The guide HUD never takes input.
#include "light_editor.h"
#include "cdll_client_int.h"
#include "ienginevgui.h"
#include "view.h"
#include "iviewrender.h"
#include "view_shared.h"
#include "datacache/imdlcache.h"
#include "engine/ivmodelinfo.h"
#include "engine/ivmodelrender.h"
#include "filesystem.h"
#include "iclientrenderable.h"
#include "ivrenderview.h"
#include "materialsystem/imaterial.h"
#include "materialsystem/imaterialsystem.h"
#include "materialsystem/imesh.h"
#include "materialsystem/MaterialSystemUtil.h"
#include "model_types.h"
#include "studio.h"
#include "tier2/renderutils.h"
#include "mathlib/vmatrix.h"
#include "vgui/IInput.h"
#include "vgui/IScheme.h"
#include "vgui/ISurface.h"
#include "vgui_controls/Button.h"
#include "vgui_controls/ComboBox.h"
#include "vgui_controls/EditablePanel.h"
#include "vgui_controls/Frame.h"
#include "vgui_controls/CheckButton.h"
#include "vgui_controls/RadioButton.h"
#include "inputsystem/iinputsystem.h"
#include "vgui_controls/Label.h"
#include "vgui_controls/ListPanel.h"
#include "vgui_controls/TextEntry.h"
#include "vgui_controls/Tooltip.h"
#include <float.h>
#include <stdlib.h>

namespace
{
using namespace vgui;

const Color kInk( 14, 19, 25, 245 );
const Color kText( 229, 237, 243, 255 );
const Color kSubtle( 169, 190, 207, 255 );
const Color kAccent( 105, 218, 236, 255 );
const Color kWarning( 255, 192, 105, 255 );
const Color kAxes[] = { Color( 255, 101, 92, 255 ), Color( 140, 234, 113, 255 ), Color( 109, 165, 255, 255 ) };
constexpr float kWorldLimit = 32768.0f;
constexpr float kMarkerHalfExtent = 8.0f;

int Unit( int value )
{
	return scheme()->GetProportionalScaledValue( value );
}

const EditorLight_t *FindLight( int id )
{
	if ( id < 0 )
		return nullptr;
	const auto &lights = LightEditor::Lights();
	FOR_EACH_VEC( lights, i )
	{
		if ( lights[i].id == id )
			return &lights[i];
	}
	return nullptr;
}

const char *ShortType( const EditorLight_t &light )
{
	if ( light.IsBeam() )
		return !V_stricmp( light.classname, "beam_spotlight" ) ? "Beam" : "Point beam";
	if ( light.IsSpot() )
		return "Spot";
	if ( light.IsDirectional() )
		return !V_stricmp( light.classname, "light_environment" ) ? "Environment" : "Directional";
	return "Point";
}

Color LightColor( const Vector &rgb, int minimum = 0, int alpha = 255 )
{
	return Color( clamp( RoundFloatToInt( rgb.x ), minimum, 255 ),
		clamp( RoundFloatToInt( rgb.y ), minimum, 255 ), clamp( RoundFloatToInt( rgb.z ), minimum, 255 ), alpha );
}

bool ParseNumbers( const char *text, float *values, int count, float low, float high )
{
	for ( int i = 0; i < count; ++i )
	{
		char *end;
		const double value = strtod( text, &end );
		if ( end == text || !( value >= low && value <= high ) || ( *end && !V_isspace( *end ) ) )
			return false;
		values[i] = static_cast<float>( value );
		text = end;
	}
	while ( V_isspace( *text ) )
		++text;
	return !*text;
}

struct ScreenPoint_t
{
	float x, y, depth;
};

class CEditorProjection
{
public:
	CEditorProjection( int wide, int tall )
		: m_Matrix( engine->WorldToScreenMatrix() ), m_HalfWide( 0.5f * wide ), m_HalfTall( 0.5f * tall ),
		  m_FocalPixels( m_HalfTall * Vector( m_Matrix[1][0], m_Matrix[1][1], m_Matrix[1][2] ).Length() )
	{
	}

	bool Project( const Vector &p, ScreenPoint_t &out ) const
	{
		out.depth = DotRow( 3, p );
		if ( out.depth < 1.0f )
			return false;
		const float invW = 1.0f / out.depth;
		out.x = m_HalfWide * ( 1.0f + DotRow( 0, p ) * invW );
		out.y = m_HalfTall * ( 1.0f - DotRow( 1, p ) * invW );
		return true;
	}

	bool OnScreen( const ScreenPoint_t &p, float margin = 0.0f ) const
	{
		return p.x >= -margin && p.x < 2.0f * m_HalfWide + margin &&
			p.y >= -margin && p.y < 2.0f * m_HalfTall + margin;
	}

	float MarkerRadius( const ScreenPoint_t &p, const EditorLight_t &light ) const
	{
		const float radius = clamp( kMarkerHalfExtent * m_FocalPixels / p.depth, static_cast<float>( Unit( 6 ) ),
			static_cast<float>( Unit( 24 ) ) );
		return light.IsBeam() ? 1.5f * radius : radius;
	}

	float MarkerExtent( const ScreenPoint_t &p, float radius ) const { return radius * p.depth / m_FocalPixels; }

private:
	float DotRow( int row, const Vector &p ) const
	{
		return m_Matrix[row][0] * p.x + m_Matrix[row][1] * p.y + m_Matrix[row][2] * p.z + m_Matrix[row][3];
	}

	const VMatrix &m_Matrix;
	float m_HalfWide, m_HalfTall, m_FocalPixels;
};

struct AxisHandle_t
{
	float x, y, dx, dy, unitsPerPixel;
};

bool ProjectAxis( const CEditorProjection &projection, const Vector &origin, const ScreenPoint_t &center,
	int axis, int size, AxisHandle_t &handle )
{
	Vector probe = origin;
	const float step = clamp( center.depth * 0.08f, 2.0f, 96.0f );
	probe[axis] += step;
	ScreenPoint_t end;
	if ( !projection.Project( probe, end ) )
		return false;
	const float dx = end.x - center.x, dy = end.y - center.y;
	const float length = sqrtf( dx * dx + dy * dy );
	if ( length < 2.0f )
		return false;
	handle = { center.x + size * dx / length, center.y + size * dy / length, dx / length, dy / length, step / length };
	return true;
}

// Swarm-style local rotation rings. The tangent and picking threshold come from the rendered segments.
struct RotationRing
{
	enum { Segments = 64 };
	int x[Segments + 1], y[Segments + 1];

	RotationRing( const ScreenPoint_t &center, const QAngle &angles, int axis )
	{
		const int a = ( axis + 1 ) % 3, b = ( axis + 2 ) % 3;
		const Vector &right = MainViewRight( 0 ), &up = MainViewUp( 0 );
		matrix3x4_t basis;
		AngleMatrix( angles, basis );
		Vector first, second;
		MatrixGetColumn( basis, a, first );
		MatrixGetColumn( basis, b, second );
		const float radius = Unit( 58 );
		for ( int i = 0; i <= Segments; ++i )
		{
			float s, c;
			SinCos( DEG2RAD( i * ( 360.0f / Segments ) ), &s, &c );
			const Vector offset = ( first * c + second * s ) * radius;
			x[i] = RoundFloatToInt( center.x + DotProduct( offset, right ) );
			y[i] = RoundFloatToInt( center.y - DotProduct( offset, up ) );
		}
	}

	bool Hit( int mx, int my, float &best, AxisHandle_t &handle ) const
	{
		bool found = false;
		for ( int i = 0; i < Segments; ++i )
		{
			const float dx = x[i + 1] - x[i], dy = y[i + 1] - y[i];
			const float lenSq = dx * dx + dy * dy;
			if ( lenSq < 1 ) continue;
			const float u = mx - x[i], v = my - y[i];
			const float t = clamp( ( u * dx + v * dy ) / lenSq, 0.0f, 1.0f );
			const float d = Square( u - t * dx ) + Square( v - t * dy );
			if ( d >= best ) continue;
			best = d;
			const float len = sqrtf( lenSq );
			handle = { 0, 0, dx / len, dy / len, RAD2DEG( 1.0f / Unit( 58 ) ) };
			found = true;
		}
		return found;
	}
};

// Two projected basis vectors give the screen-to-world Jacobian of the plane drag.
struct PlaneHandle
{
	int a, b;
	float ux, uy, vx, vy, inverse;
	float U( float x, float y ) const { return ( x * vy - y * vx ) * inverse; }
	float V( float x, float y ) const { return ( y * ux - x * uy ) * inverse; }

	bool Project( const CEditorProjection &projection, const Vector &origin, const ScreenPoint_t &center, int axis )
	{
		a = ( axis + 1 ) % 3;
		b = ( axis + 2 ) % 3;
		AxisHandle_t u, v;
		if ( !ProjectAxis( projection, origin, center, a, 1, u ) || !ProjectAxis( projection, origin, center, b, 1, v ) )
			return false;
		ux = u.dx / u.unitsPerPixel;
		uy = u.dy / u.unitsPerPixel;
		vx = v.dx / v.unitsPerPixel;
		vy = v.dy / v.unitsPerPixel;
		const float det = ux * vy - uy * vx;
		if ( fabsf( det ) * u.unitsPerPixel * v.unitsPerPixel < 0.2f ) return false;
		inverse = 1.0f / det;
		return true;
	}

	bool Hit( float x, float y ) const
	{
		const float u = U( x, y ) * sqrtf( ux * ux + uy * uy );
		const float v = V( x, y ) * sqrtf( vx * vx + vy * vy );
		return u >= Unit( 8 ) && u <= Unit( 21 ) && v >= Unit( 8 ) && v <= Unit( 21 );
	}

	void Draw( const ScreenPoint_t &center ) const
	{
		const float du = 1.0f / sqrtf( ux * ux + uy * uy ), dv = 1.0f / sqrtf( vx * vx + vy * vy );
		int x[5], y[5];
		for ( int i = 0; i < 5; ++i )
		{
			const float u = du * Unit( i == 1 || i == 2 ? 21 : 8 );
			const float v = dv * Unit( i == 2 || i == 3 ? 21 : 8 );
			x[i] = RoundFloatToInt( center.x + u * ux + v * vx );
			y[i] = RoundFloatToInt( center.y + u * uy + v * vy );
		}
		surface()->DrawPolyLine( x, y, 5 );
	}
};

void DrawCaption( HFont font, const char *text, int x, int y )
{
	wchar_t wideText[160];
	V_UTF8ToUnicode( text, wideText, sizeof( wideText ) );
	int wide, tall;
	surface()->GetTextSize( font, wideText, wide, tall );
	surface()->DrawSetColor( kInk );
	surface()->DrawFilledRect( x - 4, y - 2, x + wide + 4, y + tall + 2 );
	surface()->DrawSetTextFont( font );
	surface()->DrawSetTextColor( kText );
	surface()->DrawSetTextPos( x, y );
	surface()->DrawPrintText( wideText, static_cast<int>( V_wcslen( wideText ) ) );
}

void DrawWorldLine( const CEditorProjection &projection, const Vector &start, const Vector &end )
{
	ScreenPoint_t a, b;
	if ( !projection.Project( start, a ) || !projection.Project( end, b ) )
		return;
	surface()->DrawLine( RoundFloatToInt( a.x ), RoundFloatToInt( a.y ),
		RoundFloatToInt( b.x ), RoundFloatToInt( b.y ) );
}

void DrawCone( const CEditorProjection &projection, const EditorLight_t &light, const Vector &forward,
	const Vector &right, const Vector &up, float length, float degrees )
{
	const float angle = DEG2RAD( clamp( degrees, 0.0f, 90.0f ) );
	const float radius = length * sinf( angle );
	const Vector center = light.origin + forward * ( length * cosf( angle ) );
	Vector ring[16];
	for ( int i = 0; i < ARRAYSIZE( ring ); ++i )
	{
		const float phase = DEG2RAD( i * ( 360.0f / ARRAYSIZE( ring ) ) );
		ring[i] = center + radius * ( cosf( phase ) * right + sinf( phase ) * up );
	}
	for ( int i = 0; i < ARRAYSIZE( ring ); ++i )
	{
		DrawWorldLine( projection, ring[i], ring[( i + 1 ) % ARRAYSIZE( ring )] );
		if ( i % 4 == 0 )
			DrawWorldLine( projection, light.origin, ring[i] );
	}
}

void DrawDirection( const CEditorProjection &projection, const EditorLight_t &light )
{
	if ( !light.IsSpot() && !light.IsDirectional() )
		return;
	Vector forward, right, up;
	AngleVectors( light.angles, &forward, &right, &up );
	const float length = light.IsSpot() && light.radius > 0.0f ? clamp( light.radius, 12.0f, 220.0f ) : 96.0f;
	const Vector end = light.origin + length * forward;
	const Vector barb = end - forward * ( length * 0.16f );
	const float barbWidth = length * 0.08f;
	surface()->DrawSetColor( LightColor( light.color, 120 ) );
	DrawWorldLine( projection, light.origin, end );
	DrawWorldLine( projection, end, barb + right * barbWidth );
	DrawWorldLine( projection, end, barb - right * barbWidth );
	if ( light.IsSpot() )
	{
		DrawCone( projection, light, forward, right, up, length, light.outerCone );
		if ( light.innerCone > 0.0f && light.innerCone < light.outerCone )
		{
			surface()->DrawSetColor( LightColor( light.color, 120, 140 ) );
			DrawCone( projection, light, forward, right, up, length, light.innerCone );
		}
	}
}

#include "light_editor_markers.inl"

int EditorTexture( const char *material )
{
	const int id = surface()->CreateNewTextureID();
	surface()->DrawSetTextureFile( id, material, true, false );
	return id;
}

void Sprite( int texture, const ScreenPoint_t &p, int radius, Color tint )
{
	const int x = RoundFloatToInt( p.x ), y = RoundFloatToInt( p.y );
	surface()->DrawSetColor( tint );
	surface()->DrawSetTexture( texture );
	surface()->DrawTexturedRect( x - radius, y - radius, x + radius, y + radius );
}

const EditorLight_t *FindMarker( const CEditorProjection &projection, const CLightMarkerAssets *markers,
	const CViewSetup &camera, int x, int y )
{
	const EditorLight_t *best = nullptr;
	float bestDepth = FLT_MAX;
	float bestDistance = FLT_MAX;
	const auto &lights = LightEditor::Lights();
	FOR_EACH_VEC( lights, i )
	{
		const auto &light = lights[i];
		ScreenPoint_t p;
		if ( !projection.Project( light.origin, p ) || p.depth <= camera.zNear || p.depth >= camera.zFar ||
			!projection.OnScreen( p, Unit( 64 ) ) )
			continue;
		const float radius = projection.MarkerRadius( p, light );
		float dx = x - p.x, dy = y - p.y;
		const float reach = markers ? markers->ModelReach( light ) : 0.0f;
		if ( reach > 0.0f )
		{
			// Include the visible model housing and its forward tip, not just the entity origin.
			Vector forward;
			AngleVectors( light.angles, &forward );
			ScreenPoint_t tip;
			const float scale = projection.MarkerExtent( p, radius ) / kMarkerHalfExtent;
			if ( projection.Project( light.origin + forward * ( reach * scale ), tip ) )
			{
				const float tx = tip.x - p.x, ty = tip.y - p.y;
				const float lengthSq = Square( tx ) + Square( ty );
				if ( lengthSq > 0.0f )
				{
					const float t = clamp( ( dx * tx + dy * ty ) / lengthSq, 0.0f, 1.0f );
					dx -= t * tx;
					dy -= t * ty;
				}
			}
		}
		const float distance = Square( dx ) + Square( dy );
		if ( distance > Square( radius ) )
			continue;
		if ( ( distance < bestDistance || ( distance == bestDistance && p.depth < bestDepth ) ) &&
			LightEditor::Visible( light ) )
		{
			best = &light;
			bestDistance = distance;
			bestDepth = p.depth;
		}
	}
	return best;
}

class CLightInspector : public Frame
{
	DECLARE_CLASS_SIMPLE( CLightInspector, Frame );

public:
	CLightInspector( Panel *parent ) : BaseClass( parent, "LightEditorProperties", false, false )
	{
		m_Enabled = new CheckButton( this, "Enabled", "Enabled" );
		m_Enabled->AddActionSignalTarget( this );
		m_State = MakeLabel( "" );
		m_Selection = MakeLabel( "" );
		m_Notice = MakeLabel( "" );
		m_Hint = MakeLabel( "X select / V move / C rotate / Del disable" );
		m_List = new ListPanel( this, "LightList" );
		LoadControlSettings( "resource/deferred/lighteditor_properties.res", "GAME" );
		SetTitle( "Properties", false );
		DisableFadeEffect();
		SetCloseButtonVisible( false );
		SetMinimizeButtonVisible( false );
		SetMenuButtonVisible( false );
		SetSizeable( false );
		SetVisible( true );
		m_List->SetMultiselectEnabled( false );
		m_List->SetEmptyListText( "No authored lights" );
		m_List->AddActionSignalTarget( this );
		m_List->AddColumnHeader( 0, "id", "ID", 42, ListPanel::COLUMN_FIXEDSIZE );
		m_List->AddColumnHeader( 1, "type", "Type", 96, ListPanel::COLUMN_FIXEDSIZE );
		m_List->AddColumnHeader( 2, "origin", "Location", 160, ListPanel::COLUMN_RESIZEWITHWINDOW );
		m_List->SetColumnSortable( 2, false );
		m_List->SetSortColumn( 0 );

		static const char *const labels[] = {
			"Position XYZ (HU)", "Pitch Yaw Roll (deg)", "Color RGB (0-255)", "HDR Brightness",
			"Radius (HU; 0 auto)", "Cone In / Out (deg)", "Cookie (texture path)"
		};
		for ( int i = 0; i < kFieldCount; ++i )
		{
			m_Labels[i] = MakeLabel( labels[i] );
			m_Fields[i] = new TextEntry( this, labels[i] );
			m_Fields[i]->SetMaximumCharCount( i == kCookie ? MAX_PATH - 1 : 80 );
			m_Fields[i]->SendNewLine( true );
			m_Fields[i]->SetTabPosition( i + 1 );
			m_Fields[i]->AddActionSignalTarget( this );
		}
		m_Fields[kBrightness]->GetTooltip()->SetText( "Effective HDR brightness in Hammer light units." );
		m_Fields[kCone]->GetTooltip()->SetText( "Inner and outer half-angles in degrees, separated by a space." );
		m_Fields[kCookie]->GetTooltip()->SetText( "Source texture path without extension; empty means no cookie." );
		m_Modes = MakeLabel( "Shadow / Volumetric" );
		m_Shadow = MakeMode( "Shadow" );
		m_Volumetric = MakeMode( "Volumetric" );
		m_Shadow->GetTooltip()->SetText( "Shadowing: Map retains the original map setting." );
		m_Volumetric->GetTooltip()->SetText( "Volumetrics: Map retains the original map setting." );
		m_World[0] = MakeButton( "Pick at Aim", "pick" );
		m_World[1] = MakeButton( "Move to Aim", "move" );
		m_World[2] = MakeButton( "Aim from view", "orient" );
		m_Actions[0] = MakeButton( "Apply", "apply" );
		m_Actions[1] = MakeButton( "Save", "save" );
		m_Actions[2] = MakeButton( "Reload", "reload" );
		m_Actions[3] = MakeButton( "Exit", "exit" );
		m_Actions[4] = MakeButton( "Reset Fields", "reset" );
		m_Confirm = MakeButton( "Discard", "confirm" );
		m_Cancel = MakeButton( "Cancel", "cancel" );
		SetConfirmation( kNone );
	}

	void Action( const char *command ) { OnCommand( command ); }
	void ToggleEnabled()
	{
		const EditorLight_t *l = FindLight( m_EditId );
		if ( !l || !FieldsReady() ) return;
		EditorLight_t edit = *l;
		edit.enabled = !edit.enabled;
		if ( !LightEditor::Apply( edit ) && l->IsBeam() )
		{
			m_Enabled->SetSelected( m_EnabledBaseline );
			Reject( "Could not change the beam's enabled state." );
		}
	}

	void Reset()
	{
		m_Rows.Purge();
		m_List->RemoveAll();
		m_EditId = -1;
		ReadSelection( nullptr );
		SetConfirmation( kNone );
	}

	void Refresh()
	{
		const auto &lights = LightEditor::Lights();
		const bool rebuild = m_Rows.Count() != lights.Count();
		if ( rebuild )
		{
			m_List->RemoveAll();
			m_Rows.SetCount( lights.Count() );
		}
		const int selected = LightEditor::Selected();
		const EditorLight_t *light = nullptr;
		int row = m_List->InvalidItemID();
		FOR_EACH_VEC( lights, i )
		{
			const auto &item = lights[i];
			LightRow_t &listRow = m_Rows[i];
			if ( rebuild )
			{
				KeyValues *data = new KeyValues( "Light" );
				data->SetInt( "id", item.id );
				data->SetString( "type", CFmtStr( "%s%s", ShortType( item ), item.enabled ? "" : " (off)" ) );
				WriteLocation( data, item.origin );
				listRow = { item.origin, m_List->AddItem( data, static_cast<uintp>( item.id ), false, false ), item.enabled };
				data->deleteThis();
			}
			else if ( item.origin != listRow.origin || item.enabled != listRow.enabled )
			{
				WriteLocation( m_List->GetItem( listRow.id ), item.origin );
				m_List->GetItem( listRow.id )->SetString( "type",
					CFmtStr( "%s%s", ShortType( item ), item.enabled ? "" : " (off)" ) );
				listRow.enabled = item.enabled;
				m_List->ApplyItemChanges( listRow.id );
				listRow.origin = item.origin;
			}
			if ( item.id == selected )
			{
				light = &item;
				row = listRow.id;
			}
		}
		if ( rebuild )
		{
			m_List->SortList();
			m_List->InvalidateLayout( true );
		}
		if ( light && !m_List->IsItemSelected( row ) )
		{
			m_List->SetSingleSelectedItem( row );
			m_List->ScrollToItem( row );
		}
		else if ( !light )
		{
			m_List->ClearSelectedItems();
		}
		if ( !light || !HasDraft() )
			ReadSelection( light );
		UpdateStatus();
	}

	bool Choose( int id )
	{
		if ( id == LightEditor::Selected() )
			return true;
		if ( FieldsReady() && LightEditor::Select( id ) )
			return true;
		Refresh();
		return false;
	}

	bool Pending() const { return HasDraft(); }

	bool FieldsReady()
	{
		return !HasDraft() || Reject( "Apply or reset the pending fields first." );
	}

	void HideMenus()
	{
		m_Shadow->HideMenu();
		m_Volumetric->HideMenu();
	}

	bool Commit()
	{
		if ( !HasDraft() )
			return true;
		const EditorLight_t *current = FindLight( m_EditId );
		if ( !current )
			return Reject( "The source light changed. Reset the fields to continue." );
		EditorLight_t edit = *current;
		edit.enabled = m_Enabled->IsSelected();
		float values[3];
		char text[MAX_PATH];
		if ( Changed( kOrigin, text ) )
		{
			if ( !ParseNumbers( text, values, 3, -kWorldLimit, kWorldLimit ) ||
				fabsf( values[0] ) >= kWorldLimit || fabsf( values[1] ) >= kWorldLimit ||
				fabsf( values[2] ) >= kWorldLimit )
				return Reject( "Position: enter X Y Z within the map bounds." );
			edit.origin.Init( values[0], values[1], values[2] );
		}
		if ( Changed( kAngles, text ) )
		{
			if ( !ParseNumbers( text, values, 3, -36000.0f, 36000.0f ) )
				return Reject( "Angles: enter Pitch Yaw Roll in degrees." );
			edit.angles.Init( values[0], values[1], values[2] );
		}
		if ( Changed( kRGB, text ) )
		{
			if ( !ParseNumbers( text, values, 3, 0.0f, 255.0f ) )
				return Reject( "Color needs three values from 0 to 255: R G B." );
			edit.color.Init( values[0], values[1], values[2] );
		}
		if ( Changed( kBrightness, text ) && !ParseNumbers( text, &edit.brightness, 1, 0.0f, 1e9f ) )
			return Reject( "Brightness: enter a value from 0 to 1 billion." );
		if ( Changed( kRadius, text ) && !ParseNumbers( text, &edit.radius, 1, 0.0f, 1e6f ) )
			return Reject( "Radius: enter 0 for auto, or up to 1 million HU." );
		if ( Changed( kCone, text ) )
		{
			if ( !ParseNumbers( text, values, 2, 0.0f, 90.0f ) || values[1] <= 0.0f || values[0] > values[1] )
				return Reject( "Cone: inner <= outer; outer must be above 0 and at most 90." );
			edit.innerCone = values[0];
			edit.outerCone = values[1];
		}
		if ( Changed( kCookie, text ) )
			V_strncpy( edit.cookie, text, sizeof( edit.cookie ) );
		edit.shadow = ModeValue( m_Shadow );
		edit.volumetric = ModeValue( m_Volumetric );
		if ( !LightEditor::Apply( edit ) )
			return Reject( "Preview rejected the values. Check the cookie path and cone." );
		ReadSelection( FindLight( LightEditor::Selected() ) );
		m_Notice->SetText( "Applied to preview. Save writes the map override." );
		UpdateStatus();
		return true;
	}

	void RequestClose()
	{
		if ( LightEditor::Dirty() || HasDraft() )
		{
			LightEditor::ShowPanel( true );
			SetConfirmation( kExit );
		}
		else
		{
			LightEditor::Close();
		}
	}

protected:
	void ApplySchemeSettings( IScheme *settings ) override
	{
		BaseClass::ApplySchemeSettings( settings );
		const HFont bold = settings->GetFont( "DefaultBold", false );
		m_Enabled->SetFont( bold );
		m_Selection->SetFont( bold );
		m_Selection->SetFgColor( kText );
		m_Notice->SetFgColor( kWarning );
		m_Hint->SetFgColor( kSubtle );
	}

	void PerformLayout() override
	{
		BaseClass::PerformLayout();
		const int pad = 10, gap = 4, line = clamp( ( GetTall() - 103 ) / 14, 20, 28 );
		const int wide = GetWide() - 2 * pad;
		const int label = MIN( 132, wide / 2 );
		m_State->SetBounds( pad, 29, wide - 103, line );
		m_Enabled->SetBounds( pad + wide - 103, 29, 103, line );
		const int listTop = 29 + line + gap;
		const int fields = m_BeamSelection ? kRGB : kFieldCount;
		const int rows = fields + ( m_BeamSelection ? 5 : 6 );
		const int listHeight = MAX( 42, GetTall() - listTop - pad - gap * 4 - rows * line );
		m_List->SetBounds( pad, listTop, wide, listHeight );
		m_List->SetColumnHeaderHeight( line );
		int y = listTop + listHeight + gap;
		m_Selection->SetBounds( pad, y, wide, line );
		y += line;
		for ( int i = 0; i < fields; ++i, y += line )
		{
			m_Labels[i]->SetBounds( pad, y, label, line );
			const int swatch = i == kRGB ? line + gap : 0;
			m_Fields[i]->SetBounds( pad + label, y + 1, wide - label - swatch, line - 2 );
			if ( i == kRGB )
				m_SwatchY = y;
		}
		if ( m_BeamSelection )
		{
			m_World[0]->SetBounds( pad, y, wide, line );
		}
		else
		{
			m_Modes->SetBounds( pad, y, label, line );
			const int half = ( wide - label - gap ) / 2;
			m_Shadow->SetBounds( pad + label, y + 1, half, line - 2 );
			m_Volumetric->SetBounds( pad + label + half + gap, y + 1, half, line - 2 );
			y += line + gap;
			LayoutRow( m_World, ARRAYSIZE( m_World ), pad, y, wide, line, gap );
		}
		y += line + gap;
		if ( m_BeamSelection )
			LayoutRow( m_Actions + 1, 3, pad, y, wide, line, gap );
		else
			LayoutRow( m_Actions, ARRAYSIZE( m_Actions ), pad, y, wide, line, gap );
		m_Confirm->SetBounds( pad, y, wide / 2 - gap, line );
		m_Cancel->SetBounds( pad + wide / 2, y, wide / 2, line );
		m_Notice->SetBounds( pad, y + line, wide, line );
		m_Hint->SetBounds( pad, y + 2 * line, wide, line );
	}

	void PaintBackground() override
	{
		BaseClass::PaintBackground();
		if ( m_EditId >= 0 && !m_BeamSelection )
		{
			const int x = GetWide() - 31;
			const int y = m_SwatchY + 2;
			surface()->DrawSetColor( m_Swatch );
			surface()->DrawFilledRect( x, y, x + 20, y + 17 );
			surface()->DrawSetColor( kSubtle );
			surface()->DrawOutlinedRect( x, y, x + 20, y + 17 );
		}
	}

	void OnKeyCodePressed( KeyCode code ) override
	{
		if ( m_BeamSelection && code == KEY_DELETE )
			ToggleEnabled();
		else
			BaseClass::OnKeyCodePressed( code );
	}

	void OnCommand( const char *command ) override
	{
		if ( !V_strcmp( command, "exit" ) )
			RequestClose();
		else if ( !V_strcmp( command, "hide" ) )
			LightEditor::ShowPanel( false );
		else if ( !V_strcmp( command, "apply" ) )
			Commit();
		else if ( !V_strcmp( command, "cancel" ) )
			SetConfirmation( kNone );
		else if ( !V_strcmp( command, "reset" ) )
		{
			ReadSelection( FindLight( LightEditor::Selected() ) );
			m_Notice->SetText( "Fields reset to the current preview." );
			UpdateStatus();
		}
		else if ( !V_strcmp( command, "bake" ) )
		{
			if ( !LightEditor::BakeBusy() ) SetConfirmation( kBake );
		}
		else if ( !V_strcmp( command, "reload" ) )
		{
			if ( HasDraft() || LightEditor::Dirty() )
				SetConfirmation( kReload );
			else
				Reload();
		}
		else if ( !V_strcmp( command, "confirm" ) )
		{
			if ( m_Confirmation == kExit )
				LightEditor::Close();
			else if ( m_Confirmation == kReload )
				Reload();
			else if ( m_Confirmation == kBake && Commit() )
			{
				SetConfirmation( kNone );
				if ( LightEditor::BakePreview() ) m_Notice->SetText( "You can move the camera during the bake." );
				else m_Notice->SetText( LightEditor::s_Bake.message );
			}
		}
		else if ( !V_strcmp( command, "save" ) )
		{
			if ( Commit() )
			{
				const bool saved = LightEditor::Save();
				m_Notice->SetText( saved ? "Map override saved." : "Save failed. Preview and edits are kept." );
			}
		}
		else if ( !V_strcmp( command, "pick" ) )
		{
			if ( FieldsReady() )
				m_Notice->SetText( LightEditor::Pick() ? "Selected at crosshair." : "No light near the crosshair." );
		}
		else if ( !V_strcmp( command, "move" ) )
		{
			if ( !m_BeamSelection && FieldsReady() )
			{
				const bool moved = LightEditor::MoveToAim();
				m_Notice->SetText( moved ? "Moved to crosshair hit." : "No valid surface at crosshair." );
			}
		}
		else if ( !V_strcmp( command, "orient" ) )
		{
			if ( !FieldsReady() )
				return;
			const EditorLight_t *light = FindLight( LightEditor::Selected() );
			if ( light && !light->IsBeam() )
			{
				EditorLight_t edit = *light;
				edit.angles = MainViewAngles( 0 );
				if ( LightEditor::Apply( edit ) )
					m_Notice->SetText( "Direction matched to the camera." );
			}
		}
		else
			BaseClass::OnCommand( command );
	}

private:
	enum { kOrigin, kAngles, kRGB, kBrightness, kRadius, kCone, kCookie, kFieldCount };
	enum Confirmation_t { kNone, kReload, kExit, kBake };

	MESSAGE_FUNC( OnItemSelected, "ItemSelected" )
	{
		if ( m_List->GetSelectedItemsCount() )
			Choose( static_cast<int>( m_List->GetItemUserData( m_List->GetSelectedItem( 0 ) ) ) );
	}
	MESSAGE_FUNC( OnTextChanged, "TextChanged" ) { UpdateStatus(); }
	MESSAGE_FUNC_PTR( OnEnabledChanged, "CheckButtonChecked", panel )
	{
		if ( m_BeamSelection && m_Enabled->IsSelected() != m_EnabledBaseline )
			ToggleEnabled();
		UpdateStatus();
	}
	MESSAGE_FUNC( OnTextNewLine, "TextNewLine" ) { Commit(); }

	Label *MakeLabel( const char *text )
	{
		Label *label = new Label( this, "LightLabel", text );
		label->SetMouseInputEnabled( false );
		return label;
	}

	Button *MakeButton( const char *text, const char *command )
	{
		return new Button( this, command, text, this, command );
	}

	ComboBox *MakeMode( const char *name )
	{
		ComboBox *mode = new ComboBox( this, name, 3, false );
		mode->AddItem( "Map", nullptr );
		mode->AddItem( "Off", nullptr );
		mode->AddItem( "On", nullptr );
		mode->AddActionSignalTarget( this );
		return mode;
	}

	static int ModeValue( ComboBox *mode )
	{
		const int id = mode->GetActiveItem();
		return id == mode->GetItemIDFromRow( 2 ) ? 1 : id == mode->GetItemIDFromRow( 1 ) ? 0 : -1;
	}

	static void LayoutRow( Button *const *buttons, int count, int x, int y, int wide, int tall, int gap )
	{
		for ( int i = 0; i < count; ++i )
		{
			const int left = x + i * ( wide + gap ) / count;
			buttons[i]->SetBounds( left, y, x + ( i + 1 ) * ( wide + gap ) / count - left - gap, tall );
		}
	}

	static void WriteLocation( KeyValues *data, const Vector &position )
	{
		char value[64];
		V_snprintf( value, sizeof( value ), "%.0f  %.0f  %.0f", position.x, position.y, position.z );
		data->SetString( "origin", value );
	}

	void SetField( int i, const char *text )
	{
		V_strncpy( m_Baseline[i], text, sizeof( m_Baseline[i] ) );
		m_Fields[i]->SetText( text );
	}

	void SetBeamSelection( bool beam )
	{
		if ( m_BeamSelection == beam )
			return;
		m_BeamSelection = beam;
		m_Fields[kOrigin]->SetEditable( !beam );
		m_Fields[kAngles]->SetEditable( !beam );
		for ( int i = kRGB; i < kFieldCount; ++i )
		{
			m_Labels[i]->SetVisible( !beam );
			m_Fields[i]->SetVisible( !beam );
		}
		m_Modes->SetVisible( !beam );
		m_Shadow->SetVisible( !beam );
		m_Volumetric->SetVisible( !beam );
		m_World[1]->SetVisible( !beam );
		m_World[2]->SetVisible( !beam );
		m_Hint->SetText( beam ? "Authored pose (read-only) / Del toggles Enabled" :
			"X select / V move / C rotate / Del disable" );
		if ( m_Confirmation == kNone )
			SetConfirmation( kNone );
		InvalidateLayout();
	}

	void ReadSelection( const EditorLight_t *light )
	{
		m_EditId = light ? light->id : -1;
		const bool beam = light && light->IsBeam();
		SetBeamSelection( beam );
		const bool spot = light && light->IsSpot();
		const bool directional = light && light->IsDirectional();
		for ( int i = 0; i < kFieldCount; ++i )
			m_Fields[i]->SetEnabled( light && ( i != kAngles || beam || spot || directional ) &&
				( ( i != kCone && i != kCookie ) || spot ) && ( i != kRadius || !directional ) );
		m_Shadow->SetEnabled( light != nullptr );
		m_Enabled->SetEnabled( light != nullptr );
		m_EnabledBaseline = light && light->enabled;
		if ( m_Enabled->IsSelected() != m_EnabledBaseline )
			m_Enabled->SetSelected( m_EnabledBaseline );
		m_Volumetric->SetEnabled( light != nullptr );
		m_World[1]->SetEnabled( light && !beam );
		m_World[2]->SetEnabled( spot || directional );
		m_ModeBaseline[0] = light ? light->shadow : -1;
		m_ModeBaseline[1] = light ? light->volumetric : -1;
		m_Shadow->ActivateItemByRow( m_ModeBaseline[0] + 1 );
		m_Volumetric->ActivateItemByRow( m_ModeBaseline[1] + 1 );
		if ( !light )
		{
			m_Selection->SetText( "Select a light in the scene or list" );
			for ( int i = 0; i < kFieldCount; ++i )
				SetField( i, "" );
			return;
		}
		char text[128];
		V_snprintf( text, sizeof( text ), "#%d  %s  |  Hammer ID %d", light->id, light->classname, light->hammerId );
		m_Selection->SetText( text );
		V_snprintf( text, sizeof( text ), "%.6g %.6g %.6g", light->origin.x, light->origin.y, light->origin.z );
		SetField( kOrigin, text );
		V_snprintf( text, sizeof( text ), "%.6g %.6g %.6g", light->angles.x, light->angles.y, light->angles.z );
		SetField( kAngles, beam || spot || directional ? text : "" );
		if ( beam )
			return;
		V_snprintf( text, sizeof( text ), "%.6g %.6g %.6g", light->color.x, light->color.y, light->color.z );
		SetField( kRGB, text );
		V_snprintf( text, sizeof( text ), "%.6g", light->brightness );
		SetField( kBrightness, text );
		V_snprintf( text, sizeof( text ), "%.6g", light->radius );
		SetField( kRadius, directional ? "" : text );
		V_snprintf( text, sizeof( text ), "%.6g %.6g", light->innerCone, light->outerCone );
		SetField( kCone, spot ? text : "" );
		SetField( kCookie, spot ? light->cookie : "" );
		m_Swatch = LightColor( light->color );
	}

	bool Changed( int field, char ( &text )[MAX_PATH] ) const
	{
		m_Fields[field]->GetText( text, sizeof( text ) );
		return V_strcmp( text, m_Baseline[field] ) != 0;
	}

	bool HasDraft() const
	{
		if ( m_EditId < 0 || m_BeamSelection )
			return false;
		if ( m_Enabled->IsSelected() != m_EnabledBaseline ) return true;
		char text[MAX_PATH];
		for ( int i = 0; i < kFieldCount; ++i )
		{
			if ( Changed( i, text ) )
				return true;
		}
		return m_ModeBaseline[0] != ModeValue( m_Shadow ) || m_ModeBaseline[1] != ModeValue( m_Volumetric );
	}

	void UpdateStatus()
	{
		const bool draft = HasDraft();
		const bool dirty = LightEditor::Dirty();
		char text[96];
		V_snprintf( text, sizeof( text ), "%d lights  |  %s", LightEditor::Lights().Count(),
			draft ? "Fields pending" : dirty ? "Unsaved" : "Saved" );
		m_State->SetText( text );
		m_State->SetFgColor( draft || dirty ? kWarning : kSubtle );
		m_Actions[0]->SetEnabled( draft );
		m_Actions[4]->SetEnabled( draft );
		char rgb[MAX_PATH];
		float values[3];
		if ( m_EditId >= 0 && !m_BeamSelection )
		{
			m_Fields[kRGB]->GetText( rgb, sizeof( rgb ) );
			if ( ParseNumbers( rgb, values, 3, 0.0f, 255.0f ) )
			{
				m_Swatch = LightColor( Vector( values[0], values[1], values[2] ) );
				Repaint();
			}
		}
	}

	bool Reject( const char *message )
	{
		m_Notice->SetText( message );
		return false;
	}

	void SetConfirmation( Confirmation_t mode )
	{
		m_Confirmation = mode;
		for ( int i = 0; i < ARRAYSIZE( m_Actions ); ++i )
			m_Actions[i]->SetVisible( mode == kNone && ( !m_BeamSelection || ( i >= 1 && i <= 3 ) ) );
		m_Confirm->SetVisible( mode != kNone );
		m_Cancel->SetVisible( mode != kNone );
		m_Confirm->SetText( mode == kBake ? "Save and bake" : mode == kExit ? "Discard and Exit" : "Discard and Reload" );
		m_Notice->SetText( mode == kNone ? ( m_BeamSelection ? "Save to keep edits." :
			"Enter to apply. Save to keep edits." ) : mode == kBake ?
			"Save edits and refresh lighting in place?" : "Discard unsaved edits?" );
	}

	void Reload()
	{
		const bool loaded = LightEditor::Reload();
		SetConfirmation( kNone );
		if ( loaded )
		{
			ReadSelection( FindLight( LightEditor::Selected() ) );
			UpdateStatus();
		}
		m_Notice->SetText( loaded ? "Reloaded the saved override." : "Reload failed. Preview and edits are kept." );
	}

	Label *m_State, *m_Selection, *m_Notice, *m_Hint, *m_Modes;
	CheckButton *m_Enabled;
	bool m_EnabledBaseline = false;
	bool m_BeamSelection = false;
	Label *m_Labels[kFieldCount];
	TextEntry *m_Fields[kFieldCount];
	ComboBox *m_Shadow, *m_Volumetric;
	Button *m_World[3], *m_Actions[5], *m_Confirm, *m_Cancel;
	ListPanel *m_List;
	struct LightRow_t
	{
		Vector origin;
		int id;
		bool enabled;
	};
	CUtlVector<LightRow_t> m_Rows;
	char m_Baseline[kFieldCount][MAX_PATH] = {};
	int m_ModeBaseline[2] = { -1, -1 };
	int m_EditId = -1;
	int m_SwatchY = 0;
	Color m_Swatch;
	Confirmation_t m_Confirmation = kNone;
};

#include "light_editor_controls.inl"

// VGUI asks the top-level popup for the focused leaf. A plain Panel always returns null.
class CLightEditorInput : public EditablePanel
{
	DECLARE_CLASS_SIMPLE( CLightEditorInput, EditablePanel );

public:
	explicit CLightEditorInput( VPANEL parent ) : BaseClass( nullptr, "LightEditorInput" )
	{
		SetParent( parent );
		SetPaintBackgroundEnabled( false );
		SetPaintBorderEnabled( false );
		SetPaintEnabled( false );
		SetCursor( dc_arrow );
		MakePopup( false );
		SetMouseInputEnabled( true );
		SetKeyBoardInputEnabled( true );
		m_Inspector = new CLightInspector( this );
		m_Controls = new CLightControls( this, m_Inspector );
		SetVisible( false );
	}
	void RequestFocus( int direction = 0 ) override
	{
		// EditablePanel skips popups as sub-focus targets. A click back in the scene must explicitly
		// release the previous edit field before movement keys can steer the camera again.
		if ( !direction ) GetFocusNavGroup().SetCurrentFocus( 0, 0 );
		BaseClass::RequestFocus( direction );
	}

	void Show()
	{
		OnThink();
		SetVisible( true );
		MoveToFront();
		surface()->CalculateMouseVisible();
		RequestFocus();
		Refresh();
	}

	void Hide( bool reset )
	{
		StopDrag();
		m_Inspector->HideMenus();
		SetVisible( false );
		surface()->CalculateMouseVisible();
		m_HiddenPending = !reset && Pending();
		if ( reset )
		{
			m_Inspector->SetVisible( true );
			m_Controls->SetTool( TOOL_SELECT );
			m_Inspector->Reset();
		}
	}

	void Refresh()
	{
		if ( m_DragAxis < 0 )
			m_Inspector->Refresh();
	}

	bool Pending() const { return m_Inspector->Pending(); }
	bool HiddenPending() const { return m_HiddenPending; }
	void RequestClose() { m_Inspector->RequestClose(); }
	bool HoveringWorld() { return IsVisible() && input()->GetMouseOver() == GetVPanel(); }
	EditorTool Tool() const { return m_Controls->Tool(); }
	bool Icons() const { return m_Controls->Icons(); }
	CLightMarkerAssets &Markers() { return m_Markers; }
	void Escape()
	{
		StopDrag();
		m_Inspector->HideMenus();
		LightEditor::Select( -1 );
		RequestFocus();
	}

	int CameraButtons()
	{
		if ( m_DragAxis >= 0 || ( !m_Looking && input()->GetFocus() != GetVPanel() ) ) return 0;
		int keys = 0;
		if ( input()->IsKeyDown( KEY_W ) ) keys |= IN_FORWARD;
		if ( input()->IsKeyDown( KEY_S ) ) keys |= IN_BACK;
		if ( input()->IsKeyDown( KEY_A ) ) keys |= IN_MOVELEFT;
		if ( input()->IsKeyDown( KEY_D ) ) keys |= IN_MOVERIGHT;
		if ( input()->IsKeyDown( KEY_SPACE ) || input()->IsKeyDown( KEY_E ) ) keys |= IN_JUMP;
		if ( input()->IsKeyDown( KEY_LCONTROL ) || input()->IsKeyDown( KEY_Q ) ) keys |= IN_DUCK;
		if ( input()->IsKeyDown( KEY_LSHIFT ) || input()->IsKeyDown( KEY_RSHIFT ) ) keys |= IN_SPEED;
		return keys;
	}

protected:
	void OnThink() override
	{
		if ( m_Looking )
		{
			if ( !engine->IsActiveApp() || !input()->IsMouseDown( MOUSE_RIGHT ) ||
				engine->Con_IsVisible() || enginevgui->IsGameUIVisible() )
				StopDrag();
			else
			{
				int x, y;
				input()->GetCursorPos( x, y );
				if ( x != m_DragX || y != m_DragY )
				{
					LightEditor::Look( ( m_DragX - x ) * 0.15f, ( y - m_DragY ) * 0.15f );
					input()->SetCursorPos( m_DragX, m_DragY );
				}
			}
		}
		int wide, tall;
		surface()->GetScreenSize( wide, tall );
		if ( wide == GetWide() && tall == GetTall() )
			return;
		SetBounds( 0, 0, wide, tall );
		m_Controls->SetPos( 5, MAX( 0, ( tall - m_Controls->GetTall() ) / 2 ) );
		const int w = clamp( wide / 4, 326, 420 );
		const int h = MIN( tall - 10, MAX( 475, tall * 4 / 5 ) );
		m_Inspector->SetBounds( wide - w - 5, ( tall - h ) / 2, w, h );
	}

	void OnMousePressed( MouseCode code ) override
	{
		if ( m_Looking || m_DragAxis >= 0 ) return;
		RequestFocus();
		int x, y;
		input()->GetCursorPos( x, y );
		if ( code == MOUSE_RIGHT )
		{
			m_Looking = true;
			m_DragX = x;
			m_DragY = y;
			SetCursor( dc_none );
			input()->SetMouseCapture( GetVPanel() );
			return;
		}
		if ( code != MOUSE_LEFT ) return;
		if ( !Icons() ) return;
		const CEditorProjection projection( GetWide(), GetTall() );
		if ( const EditorLight_t *light = FindLight( LightEditor::Selected() ) )
		{
			ScreenPoint_t center;
			if ( !light->IsBeam() && Tool() != TOOL_SELECT && projection.Project( light->origin, center ) &&
				LightEditor::Visible( *light ) )
			{
				const int size = Unit( 40 ), radius = Unit( 9 );
				float best = static_cast<float>( radius * radius );
				AxisHandle_t handle = {};
				int axis = -1;
				for ( int i = 0; Tool() == TOOL_TRANSLATE && i < 3; ++i )
				{
					AxisHandle_t candidate;
					if ( !ProjectAxis( projection, light->origin, center, i, size, candidate ) )
						continue;
					const float dx = candidate.x - x, dy = candidate.y - y;
					const float distance = dx * dx + dy * dy;
					if ( distance < best )
					{
						best = distance;
						handle = candidate;
						axis = i;
					}
				}
				m_Rotating = false;
				m_PlaneDrag = false;
				if ( axis < 0 && Tool() == TOOL_TRANSLATE )
				{
					for ( int i = 0; i < 3; ++i )
					{
						if ( !m_Plane.Project( projection, light->origin, center, i ) ||
							!m_Plane.Hit( x - center.x, y - center.y ) ) continue;
						m_PlaneDrag = true;
						axis = i;
						break;
					}
				}
				if ( Tool() == TOOL_ROTATE && ( light->IsSpot() || light->IsDirectional() ) &&
					Square( x - center.x ) + Square( y - center.y ) > Square( (float)Unit( 14 ) ) )
				{
					best = Square( (float)Unit( 5 ) );
					for ( int i = 0; i < 3; ++i )
						if ( RotationRing( center, light->angles, i ).Hit( x, y, best, handle ) ) axis = i;
					m_Rotating = axis >= 0;
				}
				if ( axis >= 0 )
				{
					if ( m_Inspector->FieldsReady() )
					{
						m_DragAxis = axis;
						m_DragId = light->id;
						m_DragOrigin = light->origin;
						m_DragAngles = light->angles;
						m_DragX = x;
						m_DragY = y;
						m_Handle = handle;
						input()->SetMouseCapture( GetVPanel() );
					}
					return;
				}
			}
		}
		if ( const CViewSetup *camera = view->GetPlayerViewSetup( 0 ) )
			if ( const EditorLight_t *light = FindMarker( projection, &m_Markers, *camera, x, y ) )
				m_Inspector->Choose( light->id );
	}

	void OnCursorMoved( int x, int y ) override
	{
		if ( m_DragAxis < 0 )
			return;
		const EditorLight_t *light = FindLight( m_DragId );
		if ( !light )
			return;
		if ( m_PlaneDrag )
		{
			EditorLight_t edit = *light;
			const float dx = x - m_DragX, dy = y - m_DragY;
			edit.origin[m_Plane.a] = m_DragOrigin[m_Plane.a] + m_Plane.U( dx, dy );
			edit.origin[m_Plane.b] = m_DragOrigin[m_Plane.b] + m_Plane.V( dx, dy );
			for ( int i = 0; i < 3; ++i )
			{
				if ( i == m_DragAxis ) continue;
				if ( input()->IsKeyDown( KEY_LSHIFT ) || input()->IsKeyDown( KEY_RSHIFT ) )
					edit.origin[i] = 8.0f * RoundFloatToInt( edit.origin[i] / 8.0f );
				edit.origin[i] = clamp( edit.origin[i], -kWorldLimit + 1.0f, kWorldLimit - 1.0f );
			}
			if ( edit.origin != light->origin ) LightEditor::Apply( edit );
			return;
		}
		const float pixels = m_Handle.dx * ( x - m_DragX ) + m_Handle.dy * ( y - m_DragY );
		const float distance = pixels * m_Handle.unitsPerPixel;
		if ( m_Rotating )
		{
			float angle = distance;
			if ( input()->IsKeyDown( KEY_LSHIFT ) || input()->IsKeyDown( KEY_RSHIFT ) )
				angle = 15.0f * RoundFloatToInt( angle / 15.0f );
			Vector axis( 0, 0, 0 );
			axis[m_DragAxis] = 1;
			matrix3x4_t original, rotation, rotated;
			AngleMatrix( m_DragAngles, original );
			MatrixBuildRotationAboutAxis( axis, angle, rotation );
			ConcatTransforms( original, rotation, rotated );
			EditorLight_t edit = *light;
			MatrixAngles( rotated, edit.angles );
			if ( edit.angles != light->angles ) LightEditor::Apply( edit );
			return;
		}
		float coordinate = m_DragOrigin[m_DragAxis] + distance;
		if ( input()->IsKeyDown( KEY_LSHIFT ) || input()->IsKeyDown( KEY_RSHIFT ) )
			coordinate = 8.0f * RoundFloatToInt( coordinate / 8.0f );
		coordinate = clamp( coordinate, -kWorldLimit + 1.0f, kWorldLimit - 1.0f );
		if ( coordinate != light->origin[m_DragAxis] )
		{
			EditorLight_t edit = *light;
			edit.origin[m_DragAxis] = coordinate;
			LightEditor::Apply( edit );
		}
	}

	void OnMouseReleased( MouseCode code ) override
	{
		if ( code == ( m_Looking ? MOUSE_RIGHT : MOUSE_LEFT ) )
			StopDrag();
	}

	void OnMouseCaptureLost() override { StopDrag(); }

	void OnKeyCodePressed( KeyCode code ) override
	{
		if ( input()->GetFocus() != GetVPanel() || m_DragAxis >= 0 || m_Looking )
			return BaseClass::OnKeyCodePressed( code );
		switch ( code )
		{
		case KEY_X: m_Controls->SetTool( TOOL_SELECT ); break;
		case KEY_V: m_Controls->SetTool( TOOL_TRANSLATE ); break;
		case KEY_C: m_Controls->SetTool( TOOL_ROTATE ); break;
		case KEY_DELETE: m_Inspector->ToggleEnabled(); break;
		default: BaseClass::OnKeyCodePressed( code ); break;
		}
	}

private:
	void StopDrag()
	{
		if ( m_DragAxis < 0 && !m_Looking ) return;
		if ( m_Looking )
		{
			m_Looking = false;
			SetCursor( dc_arrow );
		}
		m_DragAxis = -1;
		if ( input()->GetMouseCapture() == GetVPanel() )
			input()->SetMouseCapture( 0 );
		if ( LightEditor::Active() )
			Refresh();
	}

	CLightInspector *m_Inspector;
	CLightControls *m_Controls;
	CLightMarkerAssets m_Markers;
	int m_DragAxis = -1, m_DragId = -1, m_DragX = 0, m_DragY = 0;
	PlaneHandle m_Plane = {};
	bool m_PlaneDrag = false;
	Vector m_DragOrigin;
	QAngle m_DragAngles;
	bool m_Rotating = false, m_Looking = false;
	AxisHandle_t m_Handle = {};
	bool m_HiddenPending = false;
};

// Independent of marker visibility, inspector focus and the optional controls popup.
class CBakeProgress final : public Panel
{
	DECLARE_CLASS_SIMPLE( CBakeProgress, Panel );
public:
	CBakeProgress() : BaseClass( nullptr, "LightBakeProgress" )
	{
		SetParent( enginevgui->GetPanel( PANEL_TOOLS ) );
		SetPaintBackgroundEnabled( false );
		SetPaintBorderEnabled( false );
		SetMouseInputEnabled( false );
		SetKeyBoardInputEnabled( false );
		SetZPos( 30 );
	}

	void ApplySchemeSettings( IScheme *settings ) override
	{
		BaseClass::ApplySchemeSettings( settings );
		m_Font = settings->GetFont( "Default", true );
	}

	void OnThink() override
	{
		if ( !LightEditor::Active() || ( !LightEditor::BakeBusy() && Plat_FloatTime() >= LightEditor::s_Bake.showUntil ) )
		{
			SetVisible( false );
			return;
		}
		int w, h;
		surface()->GetScreenSize( w, h );
		const int width = MIN( w - 16, Unit( 284 ) );
		const int height = surface()->GetFontTall( m_Font ) + Unit( 21 );
		SetBounds( ( w - width ) / 2, Unit( 8 ), width, height );
	}

	void Paint() override
	{
		const auto &bake = LightEditor::s_Bake;
		const bool busy = LightEditor::BakeBusy();
		const unsigned percent = bake.progress.percent;
		const bool success = percent == 100;
		const int pad = Unit( 8 ), width = GetWide() - 2 * pad;
		const int bottom = GetTall() - Unit( 6 ), top = bottom - Unit( 4 );
		surface()->DrawSetColor( kInk );
		surface()->DrawFilledRect( 0, 0, GetWide(), GetTall() );
		const char *status = busy ? bake.progress.label : bake.message;
		DrawCaption( m_Font, status, pad, Unit( 5 ) );
		char value[32];
		if ( busy || success ) V_snprintf( value, sizeof( value ), "%u%%", percent );
		else V_strncpy( value, "Lighting unchanged", sizeof( value ) );
		wchar_t text[32];
		V_UTF8ToUnicode( value, text, sizeof( text ) );
		int tw, th;
		surface()->GetTextSize( m_Font, text, tw, th );
		DrawCaption( m_Font, value, GetWide() - pad - tw, Unit( 5 ) );
		surface()->DrawSetColor( 52, 66, 76, 255 );
		surface()->DrawFilledRect( pad, top, pad + width, bottom );
		surface()->DrawSetColor( busy ? kAccent : success ? Color( 139, 222, 134, 255 ) : kWarning );
		surface()->DrawFilledRect( pad, top, pad + width * percent / 100, bottom );
	}

private:
	HFont m_Font = INVALID_FONT;
};

CBakeProgress *s_BakeProgress;

class CLightEditorGuides : public Panel
{
	DECLARE_CLASS_SIMPLE( CLightEditorGuides, Panel );

public:
	CLightEditorGuides( VPANEL parent, CLightEditorInput *editor )
		: BaseClass( nullptr, "LightEditorGuides" ), m_Editor( editor )
	{
		SetParent( parent );
		SetProportional( true );
		SetPaintBackgroundEnabled( false );
		SetPaintBorderEnabled( false );
		SetKeyBoardInputEnabled( false );
		SetMouseInputEnabled( false );
		SetZPos( 25 );
		m_Select = EditorTexture( "deferred/editor_select" );
	}

	~CLightEditorGuides() override
	{
		surface()->DestroyTextureID( m_Select );
	}

protected:
	void ApplySchemeSettings( IScheme *settings ) override
	{
		BaseClass::ApplySchemeSettings( settings );
		m_Font = settings->GetFont( "Default", true );
	}

	void OnThink() override
	{
		int wide, tall;
		surface()->GetScreenSize( wide, tall );
		if ( wide != GetWide() || tall != GetTall() )
			SetBounds( 0, 0, wide, tall );
	}

	void Paint() override
	{
		if ( !LightEditor::Active() || !m_Editor->Icons() || engine->Con_IsVisible() || enginevgui->IsGameUIVisible() )
			return;
		const int wide = GetWide(), tall = GetTall();
		const CEditorProjection projection( wide, tall );
		const int selected = LightEditor::Selected();
		const EditorLight_t *selection = FindLight( selected );
		int x = wide / 2, y = tall / 2;
		const bool open = m_Editor->IsVisible();
		const bool hover = m_Editor->HoveringWorld();
		if ( hover )
			input()->GetCursorPos( x, y );
		const CViewSetup *camera = view->GetPlayerViewSetup( 0 );
		const EditorLight_t *target = camera && ( hover || !open ) ?
			FindMarker( projection, &m_Editor->Markers(), *camera, x, y ) : nullptr;
		if ( target && target != selection )
			Highlight( projection, *target, false );
		if ( selection && LightEditor::Visible( *selection ) )
		{
			DrawDirection( projection, *selection );
			Highlight( projection, *selection, true );
			ScreenPoint_t center;
			if ( !selection->IsBeam() && open && m_Editor->Tool() != TOOL_SELECT &&
				projection.Project( selection->origin, center ) )
				DrawHandles( projection, *selection, center );
		}
		if ( open )
			DrawCaption( m_Font, engine->GetLevelName(), 12, tall - 25 );
		if ( !open )
			DrawCaption( m_Font, LightEditor::Dirty() || m_Editor->HiddenPending() ?
				"Aim mode / Unsaved edits  |  light_editor: controls  |  light_editor_pick: select" :
				"Aim mode  |  light_editor: controls  |  light_editor_pick: select", Unit( 14 ), Unit( 37 ) );
	}

private:
	void Highlight( const CEditorProjection &projection, const EditorLight_t &light, bool selected )
	{
		ScreenPoint_t center;
		if ( !projection.Project( light.origin, center ) || !projection.OnScreen( center ) )
			return;
		const int size = RoundFloatToInt( projection.MarkerRadius( center, light ) );
		const Color tint = light.enabled ? Color( 128, 255, 64, 255 ) : Color( 255, 128, 64, 255 );
		Sprite( m_Select, center, size + 3, selected ? tint : kText );
		char text[64];
		V_snprintf( text, sizeof( text ), "#%d %s%s", light.id, ShortType( light ), selected ? " / selected" : "" );
		const int x = MIN( RoundFloatToInt( center.x ) + size + 8, GetWide() - Unit( 148 ) );
		DrawCaption( m_Font, text, x, RoundFloatToInt( center.y ) + size + 7 );
	}

	void DrawHandles( const CEditorProjection &projection, const EditorLight_t &light, const ScreenPoint_t &center )
	{
		const int size = Unit( 40 );
		if ( m_Editor->Tool() == TOOL_ROTATE )
		{
			if ( !light.IsSpot() && !light.IsDirectional() ) return;
			for ( int axis = 0; axis < 3; ++axis )
			{
				RotationRing ring( center, light.angles, axis );
				surface()->DrawSetColor( kAxes[axis] );
				surface()->DrawPolyLine( ring.x, ring.y, RotationRing::Segments + 1 );
				for ( int i = 0; i <= RotationRing::Segments; ++i ) { ++ring.x[i]; ++ring.y[i]; }
				surface()->DrawPolyLine( ring.x, ring.y, RotationRing::Segments + 1 );
			}
			return;
		}
		for ( int axis = 0; axis < 3; ++axis )
		{
			PlaneHandle plane;
			if ( plane.Project( projection, light.origin, center, axis ) )
			{
				int mx, my;
				input()->GetCursorPos( mx, my );
				surface()->DrawSetColor( plane.Hit( mx - center.x, my - center.y ) ? Color( 255, 235, 40, 255 ) : kAxes[axis] );
				plane.Draw( center );
			}
			AxisHandle_t handle;
			if ( !ProjectAxis( projection, light.origin, center, axis, size, handle ) )
				continue;
			const int x = RoundFloatToInt( handle.x ), y = RoundFloatToInt( handle.y );
			const int cx = RoundFloatToInt( center.x ), cy = RoundFloatToInt( center.y );
			surface()->DrawSetColor( kAxes[axis] );
			const int tip = Unit( 10 );
			for ( int j = -1; j <= 1; ++j )
				surface()->DrawLine( cx + j * handle.dy, cy - j * handle.dx, x + j * handle.dy, y - j * handle.dx );
			for ( int j = 1; j <= tip; ++j )
			{
				const float tx = x - handle.dx * j, ty = y - handle.dy * j, half = j * 0.5f;
				surface()->DrawLine( tx + handle.dy * half, ty - handle.dx * half,
					tx - handle.dy * half, ty + handle.dx * half );
			}
		}
	}

	CLightEditorInput *m_Editor;
	int m_Select;
	HFont m_Font = INVALID_FONT;
};

// Both panels and all draft state are owned by the client/VGUI thread.
CLightEditorInput *s_LightEditorInput;
CLightEditorGuides *s_LightEditorGuides;

// The engine tools root outlives the client VGUI interfaces.
void DestroyLightEditorPanels()
{
	delete s_BakeProgress;
	s_BakeProgress = nullptr;
	delete s_LightEditorGuides;
	s_LightEditorGuides = nullptr;
	delete s_LightEditorInput;
	s_LightEditorInput = nullptr;
}
}

// Engine handles Escape before VGUI. Watch its edge here, not in a field's key handler.
static void UpdateEditorWindows()
{
	if ( LightEditor::BakeBusy() || Plat_FloatTime() < LightEditor::s_Bake.showUntil )
	{
		if ( !s_BakeProgress ) s_BakeProgress = new CBakeProgress;
		if ( !s_BakeProgress->IsVisible() ) s_BakeProgress->SetVisible( true );
	}
	static bool returning;
	static int previousEscape = inputsystem->GetButtonPressedTick( KEY_ESCAPE );
	const int escape = inputsystem->GetButtonPressedTick( KEY_ESCAPE );
	const bool menu = enginevgui->IsGameUIVisible() || engine->Con_IsVisible();
	if ( !LightEditor::Active() || !s_LightEditorInput ) returning = false;
	else if ( menu )
	{
		if ( s_LightEditorInput->IsVisible() )
		{
			s_LightEditorInput->Hide( false );
			returning = true;
		}
	}
	else if ( returning )
	{
		returning = false;
		s_LightEditorInput->Show();
	}
	else if ( escape != previousEscape )
	{
		s_LightEditorInput->Escape();
	}
	previousEscape = escape;
}

int LightEditor::CameraButtons()
{
	return s_LightEditorInput->CameraButtons();
}

bool LightEditor::PanelVisible()
{
	return s_LightEditorInput && s_LightEditorInput->IsVisible();
}

void LightEditor::DrawSceneMarkers( const CViewSetup &camera )
{
	if ( !Active() || !s_LightEditorInput || !s_LightEditorInput->Icons() ||
		engine->Con_IsVisible() || enginevgui->IsGameUIVisible() )
		return;
	int wide, tall;
	vgui::surface()->GetScreenSize( wide, tall );
	if ( wide > 0 && tall > 0 )
		s_LightEditorInput->Markers().Draw( camera, CEditorProjection( wide, tall ) );
}

bool LightEditor::Pick()
{
	if ( !Active() )
		return false;
	const CViewSetup *camera = view->GetPlayerViewSetup( 0 );
	if ( !camera || camera->m_bOrtho )
		return false;
	int wide, tall;
	vgui::surface()->GetScreenSize( wide, tall );
	if ( wide <= 0 || tall <= 0 )
		return false;
	const CEditorProjection projection( wide, tall );
	const auto *markers = s_LightEditorInput ? &s_LightEditorInput->Markers() : nullptr;
	const EditorLight_t *light = FindMarker( projection, markers, *camera, wide / 2, tall / 2 );
	Select( light ? light->id : -1 );
	return light != nullptr;
}

void LightEditor::ShowPanel( bool show )
{
	if ( !Active() )
	{
		if ( s_LightEditorInput )
		{
			s_LightEditorInput->Hide( true );
			s_LightEditorGuides->SetVisible( false );
		}
		return;
	}
	if ( !s_LightEditorInput )
	{
		// Direct children of PANEL_CLIENTDLL are filtered by split-screen message context. This is a
		// fullscreen tool, like the console and performance overlays, not a per-player HUD element.
		const vgui::VPANEL parent = enginevgui->GetPanel( PANEL_TOOLS );
		s_LightEditorInput = new CLightEditorInput( parent );
		s_LightEditorGuides = new CLightEditorGuides( parent, s_LightEditorInput );
	}
	s_LightEditorGuides->SetVisible( true );
	if ( show )
		s_LightEditorInput->Show();
	else
		s_LightEditorInput->Hide( false );
}

void LightEditor::RefreshPanel()
{
	if ( s_LightEditorInput && Active() )
		s_LightEditorInput->Refresh();
}

bool LightEditor::CommitPanelEdits()
{
	if ( !s_LightEditorInput || !s_LightEditorInput->Pending() )
		return true;
	Warning( "Light editor: use Apply or Reset Fields in the inspector before issuing a command.\n" );
	return false;
}

void LightEditor::RequestPanelClose()
{
	if ( !Active() )
		return;
	if ( !s_LightEditorInput && Dirty() )
	{
		Warning( "Light editor: unsaved changes. Use light_editor_save or open light_editor to discard.\n" );
		return;
	}
	if ( s_LightEditorInput )
		s_LightEditorInput->RequestClose();
	else
		Close();
}

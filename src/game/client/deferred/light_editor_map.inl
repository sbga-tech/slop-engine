// Map light import and conversion. Keep authored defaults separate from editable values for sparse saves.
#include "light_overrides.h"
#include "mapentities_shared.h"
#include "shadowmap_scene.h"
#include "mathlib/lightdesc.h"
#include "tier1/utldict.h"
#include "materialsystem/itexture.h"

namespace LightEditor
{
using SourceLight = MapLight::Source;

// Client thread. The three arrays share indices; added IDs start at the pristine BSP entity count.
struct MapLights
{
	CUtlVector<SourceLight> sources;
	CUtlVector<EditorLight_t> lights;
	CUtlVector<DeferredLight_t> runtime;
	int nextId = 0;
	void Swap( MapLights &other )
	{
		sources.Swap( other.sources );
		lights.Swap( other.lights );
		runtime.Swap( other.runtime );
		V_swap( nextId, other.nextId );
	}
};
static MapLights s_Map;
static CUtlVector<DeferredLight_t> s_BakedCookies;
static CUtlVector<EditorLight_t> s_BakedEdits;
static bool s_Active, s_Dirty;
static int s_Selected = -1;
static char s_EntityCRC[9];

// Authored beam helpers are visual effects, not emitters. Cache only disabled sources on the client thread.
struct DisabledBeam
{
	int hammerId;
	bool point;
	Vector origin, axis;
};
static CUtlVector<DisabledBeam> s_DisabledBeams;

static void RefreshDisabledBeams()
{
	s_DisabledBeams.RemoveAll();
	for ( const EditorLight_t &light : s_Active ? s_Map.lights : s_BakedEdits )
	{
		if ( light.enabled || !light.IsBeam() ) continue;
		DisabledBeam &beam = s_DisabledBeams[s_DisabledBeams.AddToTail()];
		beam.hammerId = light.hammerId;
		beam.point = !V_strcmp( light.classname, "point_spotlight" );
		beam.origin = light.origin;
		AngleVectors( light.angles, &beam.axis );
	}
}

bool HasDisabledBeams() { return s_DisabledBeams.Count() != 0; }

bool BeamDisabled( const char *classname, int hammerId, const Vector &origin, const Vector &axis )
{
	const bool point = !V_strcmp( classname, "point_spotlight" );
	for ( const DisabledBeam &beam : s_DisabledBeams )
	{
		if ( point != beam.point ) continue;
		if ( hammerId > 0 && beam.hammerId > 0 )
		{
			if ( hammerId == beam.hammerId ) return true;
			continue;
		}
		// Unnumbered map helpers: the same one-unit, two-degree tolerance as baked beam pairing.
		if ( origin.DistToSqr( beam.origin ) <= 1.0f && DotProduct( axis, beam.axis ) >= 0.99939083f )
			return true;
	}
	return false;
}

static void ReadOverrideProperties( KeyValues *row, EditorLight_t &light )
{
	MapLight::ReadProperties( row, light );
	light.enabled = !row->GetBool( "_disabled" );
	light.radius = row->GetFloat( "_distance", light.radius );
	light.volumetric = row->GetInt( "_volumetric", -1 );
	if ( row->FindKey( "_shadowmap" ) ) light.shadow = row->GetInt( "_shadowmap" ) == 1 ? 1 : 0;
	V_strncpy( light.cookie, row->GetString( "_cookie" ), sizeof( light.cookie ) );
}

static bool MatchesBake( const EditorLight_t &l, const SourceLight &src )
{
	const EditorLight_t *baked = src.added ? NULL : &src.original;
	for ( const EditorLight_t &edit : s_BakedEdits )
		if ( edit.id == l.id ) { baked = &edit; break; }
	return baked && baked->enabled && !V_strcmp( l.classname, baked->classname ) &&
		l.origin == baked->origin && l.angles == baked->angles &&
		l.color == baked->color && l.brightness == baked->brightness && l.radius == baked->radius &&
		l.innerCone == baked->innerCone && l.outerCone == baked->outerCone &&
		l.shadow == baked->shadow && l.volumetric == baked->volumetric && !baked->cookie[0];
}

static void Convert( const EditorLight_t &l, const SourceLight &src, DeferredLight_t &dst )
{
	if ( l.IsBeam() )
	{
		dst.omit = true;
		return;
	}
	MapLight::ToRuntime( l, src, dst );
	if ( l.enabled && ShadowMapsDX12_Active() && !l.cookie[0] )
	{
		// Don't double a light already in the lightmaps. Changed baked-only sources get a live preview;
		// their previous baked contribution can only be subtracted by a rebake.
		const bool runtime = RuntimeSource( l.id, dst.runtimeRadius, dst.primarySun );
		if ( MatchesBake( l, src ) ) dst.omit = !runtime;
		else dst.runtimeRadius = 0;
	}
}

static void AppendLight( MapLights &map, const SourceLight &src, const EditorLight_t &light )
{
	map.sources.AddToTail( src );
	map.lights.AddToTail( light );
	Convert( light, src, map.runtime[map.runtime.AddToTail()] );
}

static void AppendAddedLight( MapLights &map, const EditorLight_t &light )
{
	SourceLight src = {};
	src.original = light;
	src.added = true;
	src.shadow = light.IsSpot() || light.IsDirectional();
	src.attenuation.Init( 1, 0, light.IsDirectional() ? 0.0f : LightOverrides::kAddedQuadraticAttn );
	src.scale = 1 + 10000 * src.attenuation.z;
	src.endFade = -1;
	src.capDist = 1.0e22f;
	AppendLight( map, src, light );
}

static bool Import( const char *data, KeyValues *overrides, MapLights &out, bool editsOnly )
{
	CUtlMap<int, KeyValues *> edits( DefLessFunc( int ) );
	for ( KeyValues *row = overrides->GetFirstTrueSubKey(); row; row = row->GetNextTrueSubKey() )
		edits.Insert( row->GetInt( "id" ), row );
	if ( editsOnly && !edits.Count() ) return true;

	CUtlVector<const char *> blocks;
	CUtlDict<Vector, int> targets( k_eDictCompareTypeCaseSensitive );
	char key[MAPKEY_MAXLENGTH], value[MAPKEY_MAXLENGTH];
	while ( ( data = MapEntity_ParseToken( data, key ) ) != NULL )
	{
		if ( V_strcmp( key, "{" ) ) return false;
		blocks.AddToTail( data );
		if ( MapEntity_ExtractValue( data, "targetname", key ) && *key && targets.Find( key ) == targets.InvalidIndex() &&
			MapEntity_ExtractValue( data, "origin", value ) )
		{
			Vector pos;
			UTIL_StringToVector( pos.Base(), value );
			targets.Insert( key, pos );
		}
		// VRAD reads key/value pairs: a quoted brace in a value cannot start or end an entity.
		while ( ( data = MapEntity_ParseToken( data, key ) ) && V_strcmp( key, "}" ) )
		{
			data = MapEntity_ParseToken( data, value );
			if ( !data ) return false;
		}
		if ( !data ) return false;
	}
	if ( !LightOverrides::ValidateOrdinals( overrides, blocks.Count(), out.nextId ) ) return false;
	int matched = 0;
	FOR_EACH_VEC( blocks, id )
	{
		const int edit = edits.Find( id );
		KeyValues *row = edit == edits.InvalidIndex() ? NULL : edits[edit];
		if ( editsOnly && !row ) continue;
		const char *block = blocks[id];
		if ( !MapEntity_ExtractValue( block, "classname", value ) || !LightOverrides::IsLight( value ) ) continue;
		if ( row && V_strcmp( row->GetString( "classname" ), value ) ) return false;
		SourceLight src;
		MapLight::Init( src, id, value );
		EditorLight_t &base = src.original;
		KeyValues::AutoDelete kv( "light" );
		while ( ( block = MapEntity_ParseToken( block, key ) ) && V_strcmp( key, "}" ) )
		{
			block = MapEntity_ParseToken( block, value );
			if ( !block ) return false;
			kv->SetString( key, value );
		}
		base.hammerId = kv->GetInt( "hammerid" );
		if ( base.IsBeam() )
		{
			// Unlike VRAD light_spot, these entities use ordinary Source angles (no pitch inversion).
			UTIL_StringToVector( base.origin.Base(), kv->GetString( "origin", "0 0 0" ) );
			UTIL_StringToVector( base.angles.Base(), kv->GetString( "angles", "0 0 0" ) );
			UTIL_StringToVector( base.color.Base(), kv->GetString( "rendercolor", "255 255 255" ) );
			base.brightness = kv->GetFloat( "renderamt", 255 );
			base.radius = kv->GetFloat( "spotlightlength", 500 );
			EditorLight_t beam = base;
			if ( row )
			{
				++matched;
				beam.enabled = !row->GetBool( "_disabled" );
			}
			AppendLight( out, src, beam );
			continue;
		}
		const int target = targets.Find( kv->GetString( "target" ) );
		MapLight::ReadEntity( kv, target == targets.InvalidIndex() ? NULL : &targets[target], src );
		EditorLight_t light = base;
		if ( row )
		{
			++matched;
			ReadOverrideProperties( row, light );
		}
		AppendLight( out, src, light );
	}
	for ( int id = blocks.Count(); id < out.nextId; ++id )
	{
		KeyValues *row = edits[edits.Find( id )];
		EditorLight_t light = {};
		light.id = id;
		V_strncpy( light.classname, row->GetString( "classname" ), sizeof( light.classname ) );
		ReadOverrideProperties( row, light );
		AppendAddedLight( out, light );
		++matched;
	}
	return matched == edits.Count();
}

void SetBakedOverrides( KeyValues *overrides, const char *entities )
{
	MapLights baked;
	s_BakedCookies.RemoveAll();
	s_BakedEdits.RemoveAll();
	if ( !Import( entities, overrides, baked, true ) )
		Warning( "Invalid baked light references\n" );
	else
	{
		s_BakedEdits.Swap( baked.lights );
		for ( const DeferredLight_t &light : baked.runtime )
			if ( !light.omit && light.cookie[0] ) s_BakedCookies.AddToTail( light );
	}
	if ( Active() )
	{
		FOR_EACH_VEC( s_Map.lights, i )
			Convert( s_Map.lights[i], s_Map.sources[i], s_Map.runtime[i] );
	}
	else RefreshDisabledBeams();
	DeferredLights().Invalidate();
}
}

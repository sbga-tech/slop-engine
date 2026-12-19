// Map light import and conversion. Keep authored defaults separate from editable values for sparse saves.
#include "light_overrides.h"
#include "mapentities_shared.h"
#include "shadowmap_scene.h"
#include "mathlib/lightdesc.h"
#include "tier1/utldict.h"
#include "materialsystem/itexture.h"

bool EditorLight_t::IsBeam() const { return LightOverrides::IsBeam( classname ); }

namespace LightEditor
{
struct SourceLight
{
	EditorLight_t original;
	Vector attenuation;
	float scale, exponent, startFade, endFade, capDist;
	bool volumetric, shadow, added;
};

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

static bool ReadColor( const char *text, EditorLight_t &light )
{
	float c[8] = {};
	int n = sscanf( text, "%f %f %f %f %f %f %f %f", &c[0], &c[1], &c[2], &c[3], &c[4], &c[5], &c[6], &c[7] );
	if ( n != 1 && n != 3 && n != 4 && n != 8 ) return false;
	const float *rgb = c + ( n == 8 ? 4 : 0 );
	if ( rgb[0] < 0 || rgb[1] < 0 || rgb[2] < 0 || rgb[3] < 0 ) return false;
	light.color.Init( rgb[0], n == 1 ? rgb[0] : rgb[1], n == 1 ? rgb[0] : rgb[2] );
	light.brightness = n >= 4 ? rgb[3] : 255.0f;
	return true;
}

static void ReadFalloff( KeyValues *kv, SourceLight &src )
{
	src.scale = 1;
	src.exponent = kv->GetFloat( "_exponent" );
	src.startFade = 0;
	src.endFade = -1;
	src.capDist = 1.0e22f;
	src.attenuation.Init( 1, 0, 0 );
	if ( src.original.IsDirectional() ) return;
	const float d50 = kv->GetFloat( "_fifty_percent_distance" );
	if ( d50 > 0 )
	{
		float d0 = kv->GetFloat( "_zero_percent_distance" );
		if ( d0 < d50 ) d0 = 2 * d50;
		LightDesc_t desc;
		desc.SetupNewStyleAttenuation( d50, d0 );
		src.attenuation.Init( desc.m_Attenuation0, desc.m_Attenuation1, desc.m_Attenuation2 );
		if ( kv->GetInt( "_hardfalloff" ) )
		{
			src.startFade = 0.75f * d0 + 0.25f * d50;
			src.endFade = d0;
		}
		else if ( desc.m_Attenuation2 != 0 )
		{
			const float peak = -0.5f * desc.m_Attenuation1 / desc.m_Attenuation2;
			if ( peak > 0 )
			{
				src.capDist = src.startFade = peak;
				src.endFade = 10 * peak;
			}
		}
	}
	else
	{
		src.original.radius = kv->GetFloat( "_distance" );
		src.attenuation.Init( kv->GetFloat( "_constant_attn" ), kv->GetFloat( "_linear_attn" ),
			kv->GetFloat( "_quadratic_attn" ) );
		for ( int i = 0; i < 3; ++i )
			if ( src.attenuation[i] < EQUAL_EPSILON ) src.attenuation[i] = 0;
		if ( src.attenuation.IsZero() ) src.attenuation.x = 1;
		src.scale = DotProduct( src.attenuation, Vector( 1, 100, 10000 ) );
	}
}

static void ReadProperties( KeyValues *kv, EditorLight_t &light )
{
	if ( kv->FindKey( "origin" ) ) UTIL_StringToVector( light.origin.Base(), kv->GetString( "origin" ) );
	if ( kv->FindKey( "angles" ) || kv->FindKey( "angle" ) || kv->FindKey( "pitch" ) )
	{
		QAngle angles;
		UTIL_StringToVector( angles.Base(), kv->GetString( "angles", "0 0 0" ) );
		const float pitch = kv->GetFloat( "pitch" ), yaw = kv->GetFloat( "angle" );
		light.angles.Init( -( pitch ? pitch : angles.x ), yaw ? yaw : angles.y, angles.z );
	}
	if ( ReadColor( kv->GetString( "_lightHDR" ), light ) || ReadColor( kv->GetString( "_light" ), light ) )
		light.brightness *= kv->GetFloat( "_lightscaleHDR", 1 );
	if ( light.IsSpot() )
	{
		light.innerCone = kv->GetFloat( "_inner_cone", light.innerCone );
		light.outerCone = kv->GetFloat( "_cone", light.outerCone );
	}
}

static void ReadOverrideProperties( KeyValues *row, EditorLight_t &light )
{
	ReadProperties( row, light );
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
	dst.id = l.id + 1;
	dst.origin = l.origin;
	dst.angles = l.angles;
	for ( int c = 0; c < 3; ++c ) dst.color[c] = powf( l.color[c] / 255.0f, 2.2f );
	dst.intensity = l.brightness * src.scale / 255.0f;
	dst.directional = l.IsDirectional();
	dst.spot = l.IsSpot() && l.outerCone < 180;
	dst.innerCone = l.innerCone;
	dst.outerCone = l.outerCone;
	dst.volumetric = l.volumetric < 0 ? src.volumetric : l.volumetric != 0;
	dst.shadow = l.shadow < 0 ? src.shadow : l.shadow != 0;
	dst.attenuation = src.attenuation;
	dst.exponent = src.exponent;
	dst.startFade = src.startFade;
	dst.endFade = src.endFade;
	dst.capDist = src.capDist;
	dst.radius = l.radius;
	if ( !dst.directional && dst.radius < 1 )
	{
		dworldlight_t world = {};
		world.intensity = dst.color * dst.intensity;
		world.constant_attn = src.attenuation.x;
		world.linear_attn = src.attenuation.y;
		world.quadratic_attn = src.attenuation.z;
		dst.radius = ShadowMapScene_EffectiveRadius( world, true );
		if ( dst.endFade > 0 ) dst.radius = MIN( dst.radius, dst.endFade );
	}
	V_strncpy( dst.cookie, l.cookie, sizeof( dst.cookie ) );
	dst.omit = !l.enabled;
	dst.primarySun = false;
	dst.runtimeRadius = 0;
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
		SourceLight src = {};
		EditorLight_t &base = src.original;
		base.id = id;
		base.enabled = true;
		V_strncpy( base.classname, value, sizeof( base.classname ) );
		base.origin.Init();
		base.angles.Init();
		base.color.Init();
		base.volumetric = base.shadow = -1;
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
		ReadProperties( kv, base );
		if ( base.IsSpot() )
		{
			if ( !base.innerCone ) base.innerCone = 10;
			base.outerCone = MAX( base.innerCone, base.outerCone );
			if ( base.innerCone != 180 || base.outerCone != 180 )
			{
				base.innerCone = MIN( base.innerCone, 90.0f );
				base.outerCone = MIN( base.outerCone, 90.0f );
			}
		}
		const int target = targets.Find( kv->GetString( "target" ) );
		if ( target != targets.InvalidIndex() ) VectorAngles( targets[target] - base.origin, base.angles );
		src.volumetric = kv->GetBool( "_volumetric" );
		src.shadow = kv->GetInt( "_shadowmap", base.IsSpot() || base.IsDirectional() ? 1 : 0 ) == 1;
		ReadFalloff( kv, src );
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

#include "map_light.h"
#include "light_overrides.h"
#include "mathlib/lightdesc.h"
#include "mathlib/mathlib.h"
#include "shadowmap_scene.h"
#include "tier1/KeyValues.h"
#include "tier0/memdbgon.h"

bool EditorLight_t::IsBeam() const { return LightOverrides::IsBeam( classname ); }

namespace MapLight
{
// Missing trailing components are zero, as in the game's own key parsing.
static void StringToVector( float *out, const char *text )
{
	out[0] = out[1] = out[2] = 0.0f;
	sscanf( text, "%f %f %f", &out[0], &out[1], &out[2] );
}

void Init( Source &src, int id, const char *classname )
{
	src = Source();
	EditorLight_t &light = src.original;
	light.id = id;
	light.enabled = true;
	V_strncpy( light.classname, classname, sizeof( light.classname ) );
	light.origin.Init();
	light.angles.Init();
	light.color.Init();
	light.volumetric = light.shadow = -1;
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

static void ReadFalloff( KeyValues *kv, Source &src )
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

void ReadProperties( KeyValues *kv, EditorLight_t &light )
{
	if ( kv->FindKey( "origin" ) ) StringToVector( light.origin.Base(), kv->GetString( "origin" ) );
	if ( kv->FindKey( "angles" ) || kv->FindKey( "angle" ) || kv->FindKey( "pitch" ) )
	{
		QAngle angles;
		StringToVector( angles.Base(), kv->GetString( "angles", "0 0 0" ) );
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

void ReadEntity( KeyValues *kv, const Vector *target, Source &src )
{
	EditorLight_t &light = src.original;
	ReadProperties( kv, light );
	if ( light.IsSpot() )
	{
		if ( !light.innerCone ) light.innerCone = 10;
		light.outerCone = MAX( light.innerCone, light.outerCone );
		if ( light.innerCone != 180 || light.outerCone != 180 )
		{
			light.innerCone = MIN( light.innerCone, 90.0f );
			light.outerCone = MIN( light.outerCone, 90.0f );
		}
	}
	if ( target ) VectorAngles( *target - light.origin, light.angles );
	src.volumetric = kv->GetBool( "_volumetric" );
	src.shadow = kv->GetInt( "_shadowmap", light.IsSpot() || light.IsDirectional() ? 1 : 0 ) == 1;
	ReadFalloff( kv, src );
}

void ToRuntime( const EditorLight_t &l, const Source &src, DeferredLight_t &dst )
{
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
}

void WriteRecords( const DeferredLight_t &src, dworldlight_t &world, DX12LightingSelectedLight &selected )
{
	Vector forward;
	AngleVectors( src.angles, &forward );
	memset( &world, 0, sizeof(world) );
	world.origin=src.origin;
	world.intensity=src.color*src.intensity;
	world.normal=forward;
	world.cluster=-1;
	world.type=src.spot ? emit_spotlight : emit_point;
	world.style=0;
	world.stopdot=cosf( DEG2RAD( ShadowMap_SpotInnerConeDegrees( src.innerCone, src.outerCone ) ) );
	world.stopdot2=cosf( DEG2RAD( src.outerCone ) );
	world.exponent=src.exponent > 0.0f ? src.exponent : 1.0f;
	world.radius=src.radius;
	const bool legacy=src.attenuation==vec3_origin;
	world.constant_attn=src.attenuation.x;
	world.linear_attn=src.attenuation.y;
	world.quadratic_attn=legacy ? 1.0f : src.attenuation.z;
	world.owner=src.id;
	memset( &selected, 0, sizeof(selected) );
	selected.lightId=0xffffffffu;
	selected.type=src.spot ? DX12_SHADOW_LIGHT_SPOT : DX12_SHADOW_LIGHT_POINT;
	selected.origin[0]=src.origin.x; selected.origin[1]=src.origin.y; selected.origin[2]=src.origin.z;
	selected.direction[0]=forward.x; selected.direction[1]=forward.y; selected.direction[2]=forward.z;
	selected.radiance[0]=world.intensity.x; selected.radiance[1]=world.intensity.y; selected.radiance[2]=world.intensity.z;
	selected.constantAttn=world.constant_attn; selected.linearAttn=world.linear_attn;
	selected.quadraticAttn=world.quadratic_attn; selected.exponent=world.exponent;
	selected.innerConeCos=world.stopdot; selected.outerConeCos=world.stopdot2;
	selected.attenuationRadius=src.radius;
	selected.startFade=legacy ? src.radius*0.8f : src.startFade;
	selected.endFade=legacy ? src.radius : src.endFade;
	selected.capDist=src.capDist;
}
} // namespace MapLight

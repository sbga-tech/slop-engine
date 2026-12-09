// Surface property wrapper: the stock table for the shared fields, the shim's 2019 table for the
// fields 2019 added and its own parser for the keys the stock parser does not know.

#include <stdlib.h>

#include "shim_surfaceprops.h"

namespace vps
{

// Just enough of the KeyValues text reader for surfaceproperties: quoted names and values,
// braces, // comments.
class CSurfaceTextScanner
{
public:
	explicit CSurfaceTextScanner( const char *pText ) : m_p( pText ? pText : "" ) {}

	bool Next( char *pOut, int outSize )
	{
		Skip();
		if ( !*m_p )
		{
			return false;
		}

		if ( *m_p == '{' || *m_p == '}' )
		{
			pOut[0] = *m_p++;
			pOut[1] = '\0';
			return true;
		}

		if ( *m_p == '"' )
		{
			m_p++;
			int nLength = 0;
			while ( *m_p && *m_p != '"' )
			{
				if ( nLength < outSize - 1 )
				{
					pOut[nLength++] = *m_p;
				}
				m_p++;
			}
			if ( *m_p == '"' )
			{
				m_p++;
			}
			pOut[nLength] = '\0';
			return true;
		}

		int nLength = 0;
		while ( *m_p && !V_isspace( (unsigned char)*m_p ) && *m_p != '{' && *m_p != '}' && *m_p != '"' )
		{
			if ( nLength < outSize - 1 )
			{
				pOut[nLength++] = *m_p;
			}
			m_p++;
		}
		pOut[nLength] = '\0';
		return nLength > 0;
	}

private:
	void Skip()
	{
		for ( ;; )
		{
			while ( *m_p && V_isspace( (unsigned char)*m_p ) )
			{
				m_p++;
			}
			if ( m_p[0] == '/' && m_p[1] == '/' )
			{
				while ( *m_p && *m_p != '\n' )
				{
					m_p++;
				}
				continue;
			}
			break;
		}
	}

	const char *m_p;
};

int CPhysicsSurfacePropsShim::ParseSurfaceData( const char *pFilename, const char *pTextfile )
{
	int nResult = m_pStock->ParseSurfaceData( pFilename, pTextfile );
	ParseExtraKeys( pTextfile );
	RebuildTable();
	return nResult;
}

void CPhysicsSurfacePropsShim::ParseExtraKeys( const char *pText )
{
	CSurfaceTextScanner scanner( pText );
	char name[512];
	char token[512];

	while ( scanner.Next( name, sizeof( name ) ) )
	{
		if ( name[0] == '{' || name[0] == '}' )
		{
			continue;
		}

		if ( !scanner.Next( token, sizeof( token ) ) )
		{
			break;
		}

		if ( strcmp( token, "{" ) != 0 )
		{
			continue;
		}

		SurfaceExtraProps block;
		while ( scanner.Next( token, sizeof( token ) ) )
		{
			if ( strcmp( token, "}" ) == 0 )
			{
				break;
			}

			char value[512];
			if ( !scanner.Next( value, sizeof( value ) ) )
			{
				break;
			}

			if ( !V_stricmp( token, "base" ) )
			{
				V_strncpy( block.base, value, sizeof( block.base ) );
				block.setFlags |= SurfaceExtraProps::kBase;
			}
			else if ( !V_stricmp( token, "penetrationmodifier" ) )
			{
				block.penetrationModifier = (float)atof( value );
				block.setFlags |= SurfaceExtraProps::kPenetration;
			}
			else if ( !V_stricmp( token, "damagemodifier" ) )
			{
				block.damageModifier = (float)atof( value );
				block.setFlags |= SurfaceExtraProps::kDamage;
			}
			else if ( !V_stricmp( token, "damagelosspercentperpenetration" ) )
			{
				block.damageLossPercentPerPenetration = (float)atof( value );
				block.setFlags |= SurfaceExtraProps::kDamageLoss;
			}
			else if ( !V_stricmp( token, "hidetargetid" ) )
			{
				block.hidetargetid = atoi( value ) != 0;
				block.setFlags |= SurfaceExtraProps::kHideTargetId;
			}
		}

		int index = m_Extras.Find( name );
		if ( index == m_Extras.InvalidIndex() )
		{
			index = m_Extras.Insert( name );
		}
		SurfaceExtraProps &entry = m_Extras[index];
		if ( block.setFlags & SurfaceExtraProps::kBase )
		{
			V_strncpy( entry.base, block.base, sizeof( entry.base ) );
			entry.setFlags |= SurfaceExtraProps::kBase;
		}
		if ( block.setFlags & SurfaceExtraProps::kPenetration )
		{
			entry.penetrationModifier = block.penetrationModifier;
			entry.setFlags |= SurfaceExtraProps::kPenetration;
		}
		if ( block.setFlags & SurfaceExtraProps::kDamage )
		{
			entry.damageModifier = block.damageModifier;
			entry.setFlags |= SurfaceExtraProps::kDamage;
		}
		if ( block.setFlags & SurfaceExtraProps::kDamageLoss )
		{
			entry.damageLossPercentPerPenetration = block.damageLossPercentPerPenetration;
			entry.setFlags |= SurfaceExtraProps::kDamageLoss;
		}
		if ( block.setFlags & SurfaceExtraProps::kHideTargetId )
		{
			entry.hidetargetid = block.hidetargetid;
			entry.setFlags |= SurfaceExtraProps::kHideTargetId;
		}
	}
}

void CPhysicsSurfacePropsShim::ResolveExtras( const char *pName, SurfaceExtraProps &resolved, int depth ) const
{
	if ( depth > 32 )
	{
		return;
	}

	int index = m_Extras.Find( pName );
	if ( index == m_Extras.InvalidIndex() )
	{
		if ( V_stricmp( pName, "default" ) != 0 )
		{
			ResolveExtras( "default", resolved, depth + 1 );
		}
		return;
	}

	const SurfaceExtraProps &entry = m_Extras[index];
	if ( ( entry.setFlags & SurfaceExtraProps::kBase ) && entry.base[0] )
	{
		ResolveExtras( entry.base, resolved, depth + 1 );
	}
	else if ( V_stricmp( pName, "default" ) != 0 )
	{
		ResolveExtras( "default", resolved, depth + 1 );
	}

	if ( entry.setFlags & SurfaceExtraProps::kPenetration )
	{
		resolved.penetrationModifier = entry.penetrationModifier;
	}
	if ( entry.setFlags & SurfaceExtraProps::kDamage )
	{
		resolved.damageModifier = entry.damageModifier;
	}
	if ( entry.setFlags & SurfaceExtraProps::kDamageLoss )
	{
		resolved.damageLossPercentPerPenetration = entry.damageLossPercentPerPenetration;
	}
	if ( entry.setFlags & SurfaceExtraProps::kHideTargetId )
	{
		resolved.hidetargetid = entry.hidetargetid;
	}
}

void CPhysicsSurfacePropsShim::ApplyExtras( const SurfaceExtraProps &extras, surfacedata_t &data ) const
{
	data.game.penetrationModifier = extras.penetrationModifier;
	data.game.damageModifier = extras.damageModifier;
	data.game.hidetargetid = extras.hidetargetid;
	data.game.damageLossPercentPerPenetration = extras.damageLossPercentPerPenetration;
}

void CPhysicsSurfacePropsShim::RebuildTable()
{
	int nCount = m_pStock->SurfacePropCount();
	m_Data.SetCount( nCount );

	m_nShadowIndex = 0;
	for ( int i = 0; i < nCount; i++ )
	{
		surfacedata_t &data = m_Data[i];
		memset( &data, 0, sizeof( data ) );

		const char *pName = m_pStock->GetPropName( i );
		if ( !V_strcmp( pName, "$MATERIAL_INDEX_SHADOW" ) )
		{
			m_nShadowIndex = i;
		}

		const stock::surfacedata_t *pStock = m_pStock->GetSurfaceData( i );
		data.physics.friction = pStock->physics.friction;
		data.physics.elasticity = pStock->physics.elasticity;
		data.physics.density = pStock->physics.density;
		data.physics.thickness = pStock->physics.thickness;
		data.physics.dampening = pStock->physics.dampening;

		data.audio.reflectivity = pStock->audio.reflectivity;
		data.audio.hardnessFactor = pStock->audio.hardnessFactor;
		data.audio.roughnessFactor = pStock->audio.roughnessFactor;
		data.audio.roughThreshold = pStock->audio.roughThreshold;
		data.audio.hardThreshold = pStock->audio.hardThreshold;
		data.audio.hardVelocityThreshold = pStock->audio.hardVelocityThreshold;

		// 2019 split the step sounds into walk and run; the stock pair serves both.
		data.sounds.walkStepLeft = pStock->sounds.stepleft;
		data.sounds.runStepLeft = pStock->sounds.stepleft;
		data.sounds.walkStepRight = pStock->sounds.stepright;
		data.sounds.runStepRight = pStock->sounds.stepright;
		data.sounds.impactSoft = pStock->sounds.impactSoft;
		data.sounds.impactHard = pStock->sounds.impactHard;
		data.sounds.scrapeSmooth = pStock->sounds.scrapeSmooth;
		data.sounds.scrapeRough = pStock->sounds.scrapeRough;
		data.sounds.bulletImpact = pStock->sounds.bulletImpact;
		data.sounds.rolling = pStock->sounds.rolling;
		data.sounds.breakSound = pStock->sounds.breakSound;
		data.sounds.strainSound = pStock->sounds.strainSound;

		data.game.maxSpeedFactor = pStock->game.maxSpeedFactor;
		data.game.jumpFactor = pStock->game.jumpFactor;
		data.game.material = pStock->game.material;
		data.game.climbable = pStock->game.climbable;

		// The game precaches the sound script hashes itself; nothing is looked up here.
		data.soundhandles.walkStepLeft = SOUNDEMITTER_INVALID_HASH;
		data.soundhandles.walkStepRight = SOUNDEMITTER_INVALID_HASH;
		data.soundhandles.runStepLeft = SOUNDEMITTER_INVALID_HASH;
		data.soundhandles.runStepRight = SOUNDEMITTER_INVALID_HASH;
		data.soundhandles.impactSoft = SOUNDEMITTER_INVALID_HASH;
		data.soundhandles.impactHard = SOUNDEMITTER_INVALID_HASH;
		data.soundhandles.scrapeSmooth = SOUNDEMITTER_INVALID_HASH;
		data.soundhandles.scrapeRough = SOUNDEMITTER_INVALID_HASH;
		data.soundhandles.bulletImpact = SOUNDEMITTER_INVALID_HASH;
		data.soundhandles.rolling = SOUNDEMITTER_INVALID_HASH;
		data.soundhandles.breakSound = SOUNDEMITTER_INVALID_HASH;
		data.soundhandles.strainSound = SOUNDEMITTER_INVALID_HASH;

		SurfaceExtraProps extras;
		ResolveExtras( pName, extras, 0 );
		ApplyExtras( extras, data );
	}
}

surfacedata_t *CPhysicsSurfacePropsShim::GetSurfaceData( int surfaceDataIndex )
{
	if ( m_Data.Count() == 0 )
	{
		RebuildTable();
	}

	// The stock table never answers NULL: its reserved shadow index selects the shadow entry and any other index
	// it does not hold (-1 from GetSurfaceIndex on an unknown name, reserved indices) selects "default" at 0.
	if ( surfaceDataIndex == kMaterialIndexShadow )
	{
		return &m_Data[m_nShadowIndex];
	}
	if ( surfaceDataIndex < 0 || surfaceDataIndex >= m_Data.Count() )
	{
		return &m_Data[0];
	}

	return &m_Data[surfaceDataIndex];
}

} // namespace vps

// Adaptive ambient probe grid (public/hprobe_bsp.h) for pbr_model_ps51 ENHANCED (PBR-only; no legacy shader includes it).
// Backend-owned pixel-stage space 4: DX12ProbeConstantsV1 plus the ten descriptors of DX12_PROBE_TABLE_COUNT
// (ishaderapidx12lighting.h). Probe_Decode runs once per pixel; Probe_Irradiance / Probe_IrradianceSoft then evaluate any
// direction (N, -N for backlight, the subsurface-softened N) at the same normal-biased sample point.
//
// Coverage means the resident brick provided enough visible, valid interpolation weight. The quad variant
// also distinguishes an absent brick from a covered domain that rejected all usable corners.
// Irradiance is the normalized diffuse E / pi in the engine's linear cube units, exactly what the ambient cube holds:
// multiply by the diffuse color only.
#ifndef PBR_PROBE_HLSLI
#define PBR_PROBE_HLSLI

cbuffer DX12ProbeConstantsV1 : register( b0, space4 )
{
	float4 cProbeOrigin;     // xyz grid origin, w 1 / spacing
	uint4 cProbeBricks;      // xyz indirection brick dims, w 1 = a grid is bound
	float4 cProbeAtlas;      // xyz 1 / atlas texels, w fixed bias (0.25 * finest spacing, continuous across LODs)
	uint4 cProbeAtlasBricks; // xyz atlas bricks, w 1 for v6 directional clearance
};
Texture3D<uint> ProbeIndirection : register( t0, space4 );
Texture3D<float3> ProbeDC : register( t1, space4 );
Texture3D<float4> ProbeBands[6] : register( t2, space4 );
Texture3D<float> ProbeValidity : register( t8, space4 );
Texture3D<uint4> ProbeFreeDistance : register( t9, space4 );
SamplerState ProbeLinear : register( s0, space4 );

// E(n) = dc + sum_k band[k - 1] * Y_k(n), k = 1..8, with band[k - 1] = 4 * dc * s_k per color channel.
struct ProbeSH
{
	float3 dc;
	float3 band[8];
};

// Reconstruct one colour channel from the normalized SNORM bands, after any validity normalization.
void Probe_DecodeBands( inout ProbeSH sh, uint c, float4 low, float4 high )
{
	[unroll] for ( uint k = 0; k < 4; ++k )
	{
		sh.band[k][c] = 4.0 * sh.dc[c] * low[k];
		sh.band[4 + k][c] = 4.0 * sh.dc[c] * high[k];
	}
}

// Real SH basis of hprobe_bsp.h: Y1 y, Y2 z, Y3 x (x 0.488603); Y4 xy, Y5 yz, Y7 xz (x 1.092548); Y6 (3z^2 - 1) x 0.315392; Y8 (x^2 - y^2) x 0.546274.
float3 Probe_L1( ProbeSH sh, float3 n )
{
	return sh.band[0] * ( 0.488603 * n.y ) + sh.band[1] * ( 0.488603 * n.z ) + sh.band[2] * ( 0.488603 * n.x );
}
float3 Probe_L2( ProbeSH sh, float3 n )
{
#if defined( PBR_LEAN )
	// Eliminates the three high-band texture reads in both quad decode paths.
	return 0.0;
#else
	return sh.band[3] * ( 1.092548 * n.x * n.y ) + sh.band[4] * ( 1.092548 * n.y * n.z ) +
		sh.band[5] * ( 0.315392 * ( 3.0 * n.z * n.z - 1.0 ) ) + sh.band[6] * ( 1.092548 * n.x * n.z ) +
		sh.band[7] * ( 0.546274 * ( n.x * n.x - n.y * n.y ) );
#endif
}
float3 Probe_Irradiance( ProbeSH sh, float3 n )
{
	return max( sh.dc + Probe_L1( sh, n ) + Probe_L2( sh, n ), 0.0 );
}
// Subsurface-softened lobe: the l = 1 band halved, the l = 2 band quartered.
float3 Probe_IrradianceSoft( ProbeSH sh, float3 n )
{
	return max( sh.dc + 0.5 * Probe_L1( sh, n ) + 0.25 * Probe_L2( sh, n ), 0.0 );
}

// DC and bands are stored premultiplied by validity (invalid texels are zero), so the hardware-filtered values
// divide by the filtered validity. The 5x5x5 probes of a brick duplicate their edges, so the clamped local
// coordinate never filters across bricks.
bool Probe_FreeVisible( uint packed, float3 delta )
{
	[unroll] for ( uint axis = 0; axis < 3; ++axis )
	{
		const float distance = abs( delta[axis] );
		const uint side = axis * 2 + ( delta[axis] < 0.0 ? 1 : 0 );
		const float freeDistance = float( ( packed >> ( side * 4 ) ) & 15u ) / 15.0;
		if ( distance > freeDistance )
			return false;
	}
	return true;
}

// The corner index is the octant from that probe into this cell. In the dominant sector a sample past the
// first blocker gets zero weight. Approach that bound from the clear side, including across sector edges, so
// switching dominant axis does not pop an occluded probe into the interpolation.
float Probe_SectorWeight( uint3 packed, uint corner, float3 delta )
{
	const float3 clearance = float3( ( packed >> ( corner * 4u ) ) & 15u ) / 15.0;
	const float3 d = abs( delta );
	const float depth = max( max( d.x, d.y ), d.z );
	const float3 margin = max( depth - d, clearance - depth );
	const float3 weight = clearance == 1.0 ? 1.0 : saturate( margin * 4.0 );
	return min( min( weight.x, weight.y ), weight.z );
}

// The indirection is addressed at the finest level; the selected atlas brick always has four
// cells per axis. Streamed windows are aligned to the largest leaf, just like the full grid.
float3 Probe_Local( float3 grid, float3 brick, inout uint slot, out float stepSize )
{
	const uint level = slot >> 20;
	slot &= 0xfffffu;
	const uint side = 1u << level;
	stepSize = float( side );
	const uint3 origin = uint3( brick ) & ~( side - 1u );
	return clamp( ( grid - float3( origin ) * 4.0 ) / stepSize, 0.0, 4.0 );
}

// Both corner walks are loops, not unrolled: unrolled, the fallback's 8 x 9 loads were hoisted together and set the
// model shader's register peak (GTX 1050, c1m2 foliage: about 2 ms of the opaque renderables, same result).
bool Probe_Decode( float3 positionWS, float3 normalWS, out ProbeSH sh, out bool brickResident )
{
	sh = (ProbeSH)0;
	brickResident = false;
	bool covered = false;
	float3 grid = ( positionWS + normalWS * cProbeAtlas.w - cProbeOrigin.xyz ) * cProbeOrigin.w;
	float3 brick = floor( grid * 0.25 );
	[branch] if ( cProbeBricks.w != 0 && all( brick >= 0.0 ) && all( brick < float3( cProbeBricks.xyz ) ) )
	{
		uint slot = ProbeIndirection.Load( int4( int3( brick ), 0 ) );
		[branch] if ( slot != 0xffffffffu )
		{
			brickResident = true;
			float stepSize;
			float3 local = Probe_Local( grid, brick, slot, stepSize );
			uint3 atlasBricks = cProbeAtlasBricks.xyz;
			uint3 atlasBrick = uint3( slot % atlasBricks.x, ( slot / atlasBricks.x ) % atlasBricks.y, slot / ( atlasBricks.x * atlasBricks.y ) );
			uint3 base = uint3( min( floor( local ), 3.0 ) );
			float3 fraction = local - float3( base );
			uint3 atlasBase = atlasBrick * 5u;
			// One free-distance read per corner; the fallback reuses the mask instead of reloading.
			uint visibleMask = 0;
			[loop] for ( uint corner = 0; corner < 8; ++corner )
			{
				const uint3 offset = uint3( corner & 1u, ( corner >> 1u ) & 1u, corner >> 2u );
				const float3 delta = fraction - float3( offset );
				const uint3 depth = ProbeFreeDistance.Load( int4( atlasBase + base + offset, 0 ) ).xyz;
				if ( cProbeAtlasBricks.w != 0 ? Probe_SectorWeight( depth, corner, delta ) > 0.0 :
				    Probe_FreeVisible( depth.x, delta ) )
					visibleMask |= 1u << corner;
			}
			const bool allVisible = visibleMask == 0xFFu;
			float3 uvw = ( float3( atlasBase ) + local + 0.5 ) * cProbeAtlas.xyz;
			[branch] if ( allVisible )
			{
				const float validity = ProbeValidity.SampleLevel( ProbeLinear, uvw, 0 );
				[branch] if ( validity >= 0.25 )
				{
					const float scale = 1.0 / validity;
					sh.dc = ProbeDC.SampleLevel( ProbeLinear, uvw, 0 ) * scale;
					[unroll] for ( uint c = 0; c < 3; ++c )
					{
						float4 low = ProbeBands[2 * c].SampleLevel( ProbeLinear, uvw, 0 ) * scale;
						float4 high = ProbeBands[2 * c + 1].SampleLevel( ProbeLinear, uvw, 0 ) * scale;
						Probe_DecodeBands( sh, c, low, high );
					}
					covered = true;
				}
			}
			[branch] if ( !allVisible )
			{
				float weightSum = 0.0;
				float3 dc = 0.0;
				float4 low[3];
				float4 high[3];
				[unroll] for ( uint c = 0; c < 3; ++c )
				{
					low[c] = 0.0;
					high[c] = 0.0;
				}
				uint remaining = visibleMask;
				[loop] while ( remaining != 0 )
				{
					const uint corner = firstbitlow( remaining );
					remaining &= remaining - 1u;
					const uint3 offset = uint3( corner & 1u, ( corner >> 1u ) & 1u, corner >> 2u );
					const float3 weights = float3( offset ) * fraction + ( 1.0 - float3( offset ) ) * ( 1.0 - fraction );
					const float trilinear = weights.x * weights.y * weights.z;
					const uint3 coordinate = atlasBase + base + offset;
					if ( trilinear == 0.0 )
						continue;
					const float weight = trilinear * ProbeValidity.Load( int4( coordinate, 0 ) );
					if ( weight <= 0.0 )
						continue;
					weightSum += weight;
					dc += ProbeDC.Load( int4( coordinate, 0 ) ) * weight;
					[unroll] for ( uint c = 0; c < 3; ++c )
					{
						low[c] += ProbeBands[2 * c].Load( int4( coordinate, 0 ) ) * weight;
						high[c] += ProbeBands[2 * c + 1].Load( int4( coordinate, 0 ) ) * weight;
					}
				}
				[branch] if ( weightSum > 1e-4 )
				{
					sh.dc = dc / weightSum;
					[unroll] for ( uint c = 0; c < 3; ++c )
					{
						low[c] /= weightSum;
						high[c] /= weightSum;
						Probe_DecodeBands( sh, c, low[c], high[c] );
					}
					covered = true;
				}
			}
		}
	}
	return covered;
}

bool Probe_Decode( float3 positionWS, float3 normalWS, out ProbeSH sh )
{
	bool brickResident;
	return Probe_Decode( positionWS, normalWS, sh, brickResident );
}

#if defined( PBR_PROBE_QUAD )
// Pixel stage: one decode per 2x2 quad. The probe field is far lower frequency than a pixel and the four lanes of a quad
// lie on one triangle, so the quad samples it once at its centre; each lane still evaluates the SH for its own normal.
// Every per-corner step is split across the lanes (lane q takes corners 2q and 2q + 1) and recombined with quad
// operations. A cell whose corners are clear of geometry takes the seven hardware-filtered SH samples. Near geometry
// the lanes instead weight their two corners individually and reduce the result. Both paths are quad-uniform.
float3 Probe_QuadSum( float3 v ) { v += QuadReadAcrossX( v ); return v + QuadReadAcrossY( v ); }
float4 Probe_QuadSum( float4 v ) { v += QuadReadAcrossX( v ); return v + QuadReadAcrossY( v ); }
float Probe_QuadSum( float v ) { v += QuadReadAcrossX( v ); return v + QuadReadAcrossY( v ); }
uint Probe_QuadAnd( uint v ) { v &= QuadReadAcrossX( v ); return v & QuadReadAcrossY( v ); }

// The resident cell around a finest-grid position: its lowest atlas texel, the position inside it, the atlas
// coordinate of that position and the cell size in finest cells.
struct ProbeCell
{
	uint3 texel;
	float3 fraction;
	float3 uvw;
	float stepSize;
};
bool Probe_Cell( float3 grid, out ProbeCell cell )
{
	cell = (ProbeCell)0;
	const float3 brick = floor( grid * 0.25 );
	[branch] if ( cProbeBricks.w == 0 || any( brick < 0.0 ) || any( brick >= float3( cProbeBricks.xyz ) ) )
		return false;
	uint slot = ProbeIndirection.Load( int4( int3( brick ), 0 ) );
	[branch] if ( slot == 0xffffffffu )
		return false;
	const float3 local = Probe_Local( grid, brick, slot, cell.stepSize );
	const uint3 atlasBricks = cProbeAtlasBricks.xyz;
	// The slot is at most 20 bits. Bias to the centre of its unit interval so float division
	// cannot cross a cell boundary. Two independent quotients replace integer divides and moduli.
	const uint2 yz = uint2( ( float( slot ) + 0.5 ) / float2( atlasBricks.x, atlasBricks.x * atlasBricks.y ) );
	const uint3 atlasBase = 5u * uint3( slot - yz.x * atlasBricks.x, yz.x - yz.y * atlasBricks.y, yz.y );
	const uint3 base = uint3( min( floor( local ), 3.0 ) );
	cell.texel = atlasBase + base;
	cell.fraction = local - float3( base );
	cell.uvw = ( float3( atlasBase ) + local + 0.5 ) * cProbeAtlas.xyz;
	return true;
}
uint3 Probe_Corner( uint corner )
{
	return uint3( corner & 1u, ( corner >> 1u ) & 1u, corner >> 2u );
}

// Weighted SH of one quad, before the division by the total weight. The bands are multiplied by their probe's DC, so
// the weights blend the irradiance of the probes. Blending DC and the DC-normalized bands apart multiplies two means:
// between a probe beside a surface and its brighter neighbour that overshoots (c1m2 truck side: by a quarter), by an
// amount that follows the position in the cell and so prints the lattice on a wall that crosses its planes.
struct ProbeSums
{
	float3 dc;
	float4 low[3], high[3];
};
// Keep each lane's partial sum until the fallback has contributed too. Both sector samples
// share a single reduction of the 27 SH components; the hardware-filtered path needs none.
void Probe_GatherLane( ProbeCell cell, uint quadLane, float2 weights, inout ProbeSums lane )
{
	[loop] for ( uint k = 0; k < 2; ++k )
	{
		if ( weights[k] == 0.0 )
			continue;
		const int4 coordinate = int4( cell.texel + Probe_Corner( 2u * quadLane + k ), 0 );
		const float3 dc = ProbeDC.Load( coordinate ) * weights[k];
		lane.dc += dc;
		[unroll] for ( uint c = 0; c < 3; ++c )
		{
			lane.low[c] += ProbeBands[2 * c].Load( coordinate ) * dc[c];
			lane.high[c] += ProbeBands[2 * c + 1].Load( coordinate ) * dc[c];
		}
	}
}
void Probe_ReduceQuad( inout ProbeSums sums )
{
	sums.dc = Probe_QuadSum( sums.dc );
	[unroll] for ( uint c = 0; c < 3; ++c )
	{
		sums.low[c] = Probe_QuadSum( sums.low[c] );
		sums.high[c] = Probe_QuadSum( sums.high[c] );
	}
}
// Hardware filtering can only multiply the two means. That is the blend of the probes where they agree: every corner
// clear of geometry for a whole spacing in every direction (which also makes it valid: a missing reference has all
// depth words zero).
void Probe_Filtered( float3 uvw, float weight, inout ProbeSums sums )
{
	const float3 dc = ProbeDC.SampleLevel( ProbeLinear, uvw, 0 ) * weight;
	sums.dc += dc;
	[unroll] for ( uint c = 0; c < 3; ++c )
	{
		sums.low[c] += ProbeBands[2 * c].SampleLevel( ProbeLinear, uvw, 0 ) * dc[c];
		sums.high[c] += ProbeBands[2 * c + 1].SampleLevel( ProbeLinear, uvw, 0 ) * dc[c];
	}
}

// v6 sectors. Sector clearance bounds a whole pyramid, and a surface's own triangles sit in every sector that reaches
// it: at the surface only a square around each probe passes, which prints the probe lattice on a flat wall. The lookup
// therefore runs one finest cell out along the vertex normal, where a wall's cell holds none of the wall. Nothing in
// it depends on the camera, so a static surface is lit the same from every view.
// That step can cross a thin blocker standing just in front of the surface (a truss under a canvas roof). The probes
// between the receiver plane and the sample stand on the receiver's side of such a blocker and do not see the sample:
// the share of them that does scales the lookup. What it leaves open takes the corners in front of the receiver at
// half a cell, visibility unknown, weighted toward the darker ones so that light never arrives through a thin wall.
// Returns the weight the sums are divided by, zero when no probe was admitted: an unfilled share stays dark.
float Probe_GatherSectors( float3 origin, float3 normal, uint quadLane, inout ProbeSums sums, inout bool brickResident )
{
	const float target = 0.25;
	float support = 0.0;
	ProbeCell cell;
	[branch] if ( Probe_Cell( origin + normal, cell ) )
	{
		brickResident = true;
		float2 weights;
		float between = 0.0, seen = 0.0;
		uint open = 1u;
		[unroll] for ( uint k = 0; k < 2; ++k )
		{
			const uint corner = 2u * quadLane + k;
			const uint3 offset = Probe_Corner( corner );
			const float3 delta = cell.fraction - float3( offset );
			const uint3 depth = ProbeFreeDistance.Load( int4( cell.texel + offset, 0 ) ).xyz;
			const float visibility = Probe_SectorWeight( depth, corner, delta );
			open &= all( depth == 0xffffffffu ) ? 1u : 0u;
			const float3 tri = 1.0 - abs( delta );
			const float trilinear = tri.x * tri.y * tri.z;
			weights[k] = trilinear * visibility;
			// Height of the corner above the receiver plane in finest cells; the sample is at one.
			const float height = 1.0 - dot( delta, normal ) * cell.stepSize;
			const float inner = any( depth != 0u ) && height > 0.0 ? trilinear * saturate( 1.0 - height ) : 0.0;
			between += inner;
			seen += inner * visibility;
		}
		[branch] if ( Probe_QuadAnd( open ) != 0 )
		{
			Probe_Filtered( cell.uvw, target, sums );
			return target;
		}
		const float sum = Probe_QuadSum( weights.x + weights.y );
		[branch] if ( sum > 1e-4 )
		{
			const float nearSum = Probe_QuadSum( between );
			support = min( nearSum > 1e-6 ? sum * Probe_QuadSum( seen ) / nearSum : sum, target );
			Probe_GatherLane( cell, quadLane, weights * ( support / sum ), sums );
		}
	}
	[branch] if ( support < target )
	{
		[branch] if ( Probe_Cell( origin + normal * 0.5, cell ) )
		{
			brickResident = true;
			float2 admitted, biased;
			[unroll] for ( uint k = 0; k < 2; ++k )
			{
				const uint3 offset = Probe_Corner( 2u * quadLane + k );
				const float3 delta = cell.fraction - float3( offset );
				const int4 coordinate = int4( cell.texel + offset, 0 );
				const float3 tri = 1.0 - abs( delta );
				// Corners from a quarter to half a cell above the receiver plane fade in.
				const float height = 0.5 - dot( delta, normal ) * cell.stepSize;
				admitted[k] = tri.x * tri.y * tri.z * ProbeValidity.Load( coordinate ) * saturate( 4.0 * height - 1.0 );
				const float luminance = dot( ProbeDC.Load( coordinate ), float3( 0.2126, 0.7152, 0.0722 ) );
				biased[k] = admitted[k] / max( luminance * luminance, 1e-12 );
			}
			const float total = Probe_QuadSum( biased.x + biased.y );
			[branch] if ( total > 0.0 )
			{
				const float amount = min( Probe_QuadSum( admitted.x + admitted.y ), target - support );
				Probe_GatherLane( cell, quadLane, biased * ( amount / total ), sums );
				support += amount;
			}
		}
	}
	if ( support == 0.0 )
		return 0.0;
	Probe_ReduceQuad( sums );
	return target;
}

// Legacy axial data (v4/v5): six rays can miss a sloping surface, so it keeps the receiver-plane test and a single
// retry toward the eye. Returns the weight the sums are divided by.
float Probe_GatherAxial( float3 origin, float3 normal, float3 toEye, uint quadLane, inout ProbeSums sums, inout bool brickResident )
{
	const float eyeDistance = length( toEye );
	const float normalBias = cProbeAtlas.w * cProbeOrigin.w;
	const float3 eyeDir = eyeDistance > 0.0 ? toEye / eyeDistance : 0.0;
	const float eyeLimit = eyeDistance * cProbeOrigin.w * 0.5;
	float advance = 0.0;
	[loop] for ( uint attempt = 0; attempt < 2u; ++attempt )
	{
		ProbeCell cell;
		[branch] if ( !Probe_Cell( origin + normal * normalBias + eyeDir * advance, cell ) )
			break;
		brickResident = true;
		const float planeOffset = normalBias + advance * dot( eyeDir, normal );
		float2 weights;
		uint open = 1u;
		[unroll] for ( uint k = 0; k < 2; ++k )
		{
			const uint3 offset = Probe_Corner( 2u * quadLane + k );
			const float3 delta = cell.fraction - float3( offset );
			const uint depth = ProbeFreeDistance.Load( int4( cell.texel + offset, 0 ) ).x;
			open &= depth == 0xffffffu ? 1u : 0u;
			const float distance = planeOffset - dot( delta, normal ) * cell.stepSize;
			const float3 tri = 1.0 - abs( delta );
			weights[k] = tri.x * tri.y * tri.z *
			    ( Probe_FreeVisible( depth, delta ) ? smoothstep( 0.5 * normalBias, normalBias, distance ) : 0.0 );
		}
		[branch] if ( Probe_QuadAnd( open ) != 0 )
		{
			Probe_Filtered( cell.uvw, 1.0, sums );
			return 1.0;
		}
		const float sum = Probe_QuadSum( weights.x + weights.y );
		[branch] if ( sum > 1e-4 )
		{
			Probe_GatherLane( cell, quadLane, weights, sums );
			Probe_ReduceQuad( sums );
			return sum;
		}
		if ( advance >= eyeLimit )
			break;
		advance = min( eyeLimit, cell.stepSize );
	}
	return 0.0;
}

// quadLane: ( x & 1 ) | ( ( y & 1 ) << 1 ) of the pixel's SV_Position, the D3D quad lane order.
bool Probe_DecodeQuad( float3 positionWS, float3 normalWS, float3 toEyeWS, uint quadLane, out ProbeSH sh, out bool brickResident )
{
	sh = (ProbeSH)0;
	brickResident = false;
	const float3 origin = ( Probe_QuadSum( positionWS ) * 0.25 - cProbeOrigin.xyz ) * cProbeOrigin.w;
	const float3 normal = Probe_QuadSum( normalWS ) * 0.25;
	ProbeSums sums = (ProbeSums)0;
	float support;
	[branch] if ( cProbeAtlasBricks.w != 0 )
		support = Probe_GatherSectors( origin, normal, quadLane, sums, brickResident );
	else
		support = Probe_GatherAxial( origin, normal, Probe_QuadSum( toEyeWS ) * 0.25, quadLane, sums, brickResident );
	if ( support == 0.0 )
		return false;
	sh.dc = sums.dc / support;
	const float scale = 4.0 / support;
	[unroll] for ( uint c = 0; c < 3; ++c )
	{
		[unroll] for ( uint k = 0; k < 4; ++k )
		{
			sh.band[k][c] = sums.low[c][k] * scale;
			sh.band[4 + k][c] = sums.high[c][k] * scale;
		}
	}
	return true;
}
#endif
#endif

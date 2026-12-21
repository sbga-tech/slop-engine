// Opaque and forward PBR use the same replacement weight and march budget. Water has its own Fresnel gate.
#ifndef SSR_ADAPTIVE_HLSLI
#define SSR_ADAPTIVE_HLSLI

float SSR_Peak( float3 value )
{
	return max( value.x, max( value.y, value.z ) );
}

// Estimate both sides of the replacement: a weak response can still remove a bright cubemap highlight.
// At grazing angles and on strongly reflective metals, retain the broader lobe for longer.
float SSR_ReplacementWeight( float roughness, float NdotV, float3 F0, float3 response, float3 environment )
{
	float grazing = 1.0 - smoothstep( 0.08, 0.30, NdotV );
	float metallic = smoothstep( 0.08, 0.40, SSR_Peak( F0 ) );
	float extension = 0.30 * max( grazing, metallic );
	float lobe = 1.0 - smoothstep( 0.45 + extension, 0.60 + extension, roughness );
	float contribution = max( SSR_Peak( abs( response ) ), SSR_Peak( abs( environment ) ) );
	return lobe * smoothstep( 0.001, 0.004, contribution );
}

uint SSR_MarchSteps( uint budget, float roughness, bool adaptive )
{
	float reduction = adaptive ? 0.5 * smoothstep( 0.25, 0.45, roughness ) : 0.0;
	return max( 1u, uint( ceil( float( budget ) * ( 1.0 - reduction ) ) ) );
}

float3 SSR_BudgetColor( bool active, float roughness, uint budget, bool adaptive )
{
	bool reduced = SSR_MarchSteps( budget, roughness, adaptive ) < budget;
	return !active ? 0.0 : ( reduced ? float3( 0, 0, 1 ) : float3( 0, 1, 0 ) );
}

#endif

// The temporal providers use unmodified screen motion. Only the blur excludes camera travel along
// the previous optical axis. Removing that displacement changes previous clip W, not clip X or Y.
float2 BlurVelocity( float4 motion, float2 uv, float viewModelStrength, float forwardTravel )
{
	if ( motion.w >= 1.5 )
		return motion.xy * viewModelStrength;
	float fraction = forwardTravel * motion.z; // displacement / previous clip W
	return ( motion.xy - ( uv - 0.5 ) * fraction ) / max( 1 - fraction, 1e-5 );
}

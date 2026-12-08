
#if !defined ( ENV_DOF_CONTROLLER_H )
#define ENV_DOF_CONTROLLER_H
#ifdef _WIN32
#pragma once
#endif

struct DOFControlSettings_t
{
	// Near plane
	float	flNearBlurDepth;
	float	flNearBlurRadius;
	float	flNearFocusDistance;
	// Far plane
	float	flFarBlurDepth;
	float	flFarBlurRadius;
	float	flFarFocusDistance;
};

//-----------------------------------------------------------------------------
// Purpose: Entity that controls depth of field postprocessing
//-----------------------------------------------------------------------------
class CEnvDOFController : public CPointEntity
{
	DECLARE_CLASS( CEnvDOFController, CPointEntity );
public:
	DECLARE_DATADESC();
	DECLARE_SERVERCLASS();

	void	Spawn( void );
	int		UpdateTransmitState( void );
	void	UpdateParamBlend( void );

	// Inputs
	void	InputSetNearBlurDepth( inputdata_t &inputdata );
	void	InputSetNearFocusDepth( inputdata_t &inputdata );
	void	InputSetFarFocusDepth( inputdata_t &inputdata );
	void	InputSetFarBlurDepth( inputdata_t &inputdata );
	void	InputSetNearBlurRadius( inputdata_t &inputdata );
	void	InputSetFarBlurRadius( inputdata_t &inputdata );
	//void	InputBlendTonemapScale( inputdata_t &inputdata );

	void	SetControllerState( DOFControlSettings_t setting );

private:
	float	m_flBlendEndTime;			// Time at which the blend ends
	float	m_flBlendStartTime;			// Time at which the blend started

	CNetworkVar( bool, m_bDOFEnabled );
	CNetworkVar( float, m_flNearBlurDepth );
	CNetworkVar( float, m_flNearFocusDepth );
	CNetworkVar( float, m_flFarFocusDepth );
	CNetworkVar( float, m_flFarBlurDepth );
	CNetworkVar( float, m_flNearBlurRadius );
	CNetworkVar( float, m_flFarBlurRadius );
};

#endif//  ENV_DOF_CONTROLLER_H

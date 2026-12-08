//========= Copyright © Valve Corporation, All rights reserved. ====
//
//=============================================================================

#if !defined( C_POINTSCRIPTUSETARGET_H_ )
#define C_POINTSCRIPTUSETARGET_H_ 

class C_PointScriptUseTarget : public C_BaseEntity
{
public:
	DECLARE_CLASS( C_PointScriptUseTarget, C_BaseEntity );
	DECLARE_CLIENTCLASS();

	C_PointScriptUseTarget();

	const char * GetUseString( void ) const
	{
		return m_sUseString;
	}

	const char * GetUseSubString( void ) const
	{
		return m_sUseSubString;
	}

	float GetPreviousProgressPercent( void ) const
	{
		return m_flPreviousProgressPercent;
	}

	float CanShowBuildPanel( void ) const
	{
		return m_bCanShowBuildPanel;
	}
private:
	char m_sUseString[64];
	char m_sUseSubString[64];
	float m_flPreviousProgressPercent;
	bool m_bCanShowBuildPanel;

	//CNetworkHandle( C_PointScriptUseTarget, m_hScriptUseTarget );
};

#endif //C_POINTSCRIPTUSETARGET_H_  
//-----------------------------------------------------------------------------
// An entity that represents a possible item location in a map. Scripts can 
// search for these entities and use them to spawn objects for different game modes
//-----------------------------------------------------------------------------
#include "cbase.h"

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"

enum
{
	ITEM_RARITY_COMMON,
	ITEM_RARITY_OCCASIONAL,
	ITEM_RARITY_SCARCE,
};

const int MAX_REPLACE_PARMS = 10;

class CInfoItemPosition : public CPointEntity
{
public:
	DECLARE_CLASS( CInfoItemPosition, CPointEntity );
	DECLARE_DATADESC();
	DECLARE_ENT_SCRIPTDESC();

	CInfoItemPosition();
	virtual ~CInfoItemPosition() {}

	void Spawn();
	void InputSetGroup( inputdata_t &inputdata );
	void InputSetRarity( inputdata_t &inputdata );

	void SetGroup( int group ) { m_group = group; }
	int GetGroup( void ) { return m_group; }

	void SetRarity( int rarity ) { m_rarity = rarity; }
	int GetRarity( void ) { return m_rarity; }

	const char *GetReplaceParm( const int idx );

private:
	string_t	m_iszReplaceParm[MAX_REPLACE_PARMS];

	int m_group;
	char m_rarity;
};


LINK_ENTITY_TO_CLASS( info_item_position, CInfoItemPosition );

BEGIN_DATADESC( CInfoItemPosition )
	DEFINE_KEYFIELD( m_group, FIELD_INTEGER, "group" ),
	DEFINE_KEYFIELD( m_rarity, FIELD_INTEGER, "rarity" ),
	DEFINE_INPUTFUNC( FIELD_INTEGER, "SetGroup", InputSetGroup ),
	DEFINE_INPUTFUNC( FIELD_INTEGER, "SetRarity", InputSetRarity ),

	DEFINE_KEYFIELD( m_iszReplaceParm[0], FIELD_STRING, "Replace01"),
	DEFINE_KEYFIELD( m_iszReplaceParm[1], FIELD_STRING, "Replace02"),
	DEFINE_KEYFIELD( m_iszReplaceParm[2], FIELD_STRING, "Replace03"),
	DEFINE_KEYFIELD( m_iszReplaceParm[3], FIELD_STRING, "Replace04"),
	DEFINE_KEYFIELD( m_iszReplaceParm[4], FIELD_STRING, "Replace05"),
	DEFINE_KEYFIELD( m_iszReplaceParm[5], FIELD_STRING, "Replace06"),
	DEFINE_KEYFIELD( m_iszReplaceParm[6], FIELD_STRING, "Replace07"),
	DEFINE_KEYFIELD( m_iszReplaceParm[7], FIELD_STRING, "Replace08"),
	DEFINE_KEYFIELD( m_iszReplaceParm[8], FIELD_STRING, "Replace09"),
	DEFINE_KEYFIELD( m_iszReplaceParm[9], FIELD_STRING, "Replace10"),
END_DATADESC()


//----------------------------------------------------------------------------------------------------
CInfoItemPosition::CInfoItemPosition()
{
	SetGroup( 0 );
	SetRarity( ITEM_RARITY_COMMON );
}

//----------------------------------------------------------------------------------------------------
void CInfoItemPosition::Spawn()
{
	BaseClass::Spawn();
}

//----------------------------------------------------------------------------------------------------
void CInfoItemPosition::InputSetGroup( inputdata_t &inputdata )
{
	SetGroup( inputdata.value.Int() );
}

//----------------------------------------------------------------------------------------------------
void CInfoItemPosition::InputSetRarity( inputdata_t &inputdata )
{
	SetRarity( inputdata.value.Int() );
}

//----------------------------------------------------------------------------------------------------
const char *CInfoItemPosition::GetReplaceParm( const int idx )
{
	if ( idx >= 0 && idx < MAX_REPLACE_PARMS )
	{
		const char *pParm = STRING( m_iszReplaceParm[idx] );
		if ( pParm && pParm[0] )
			return pParm;
	}
	return NULL;
}


BEGIN_ENT_SCRIPTDESC( CInfoItemPosition, CBaseEntity, "info_item_position" )
	DEFINE_SCRIPTFUNC( SetGroup, "Set the group number for this item position" )
	DEFINE_SCRIPTFUNC( GetGroup, "Get the group number for this item position" )
	DEFINE_SCRIPTFUNC( SetRarity, "Set the rarity for this item position" )
	DEFINE_SCRIPTFUNC( GetRarity, "Get the rarity for this item position" )
	DEFINE_SCRIPTFUNC( GetReplaceParm, "Get a replacement parameter by index" )
END_SCRIPTDESC()

//========= Copyright © 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: Hud element to display progress for scavenge item collection
//
//=============================================================================//

#ifndef SCAVENGE_PROGRESS_H
#define SCAVENGE_PROGRESS_H

#include "hudelement.h"
#include "vgui_controls/editablepanel.h"

//--------------------------------------------------------------------------------------------------------
class CHudScavengeProgress : public vgui::EditablePanel, public CHudElement
{
	DECLARE_CLASS_SIMPLE( CHudScavengeProgress, vgui::EditablePanel );

public:
	CHudScavengeProgress( const char *pElementName );
	virtual void LevelInit( void );
	virtual bool ShouldDraw( void );
	virtual void FireGameEvent( IGameEvent *event );
	virtual void OnTick( void );
	void ShowScavengeProgress( bool bShow );

protected:
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);
	
private:
	void SetScavengeItemsCollected( int nItemsCollected );
	void SetScavengeItemsGoal( int nItemsGoal );
	void OnScavengeItemsCollectedChanged( void );
	void OnScavengeItemsGoalChanged( void );

	int m_nScavengeItemsCollected;
	int m_nScavengeItemsGoal;
	bool m_bFinaleInProgress;
	bool m_bShowScavengeProgress;
};

#endif
#ifndef _HUD_TEAMMATE_IN_PERIL_NOTICE_H_
#define _HUD_TEAMMATE_IN_PERIL_NOTICE_H_

#include "hudelement.h"
#include <vgui_controls/panel.h>

class CHudTeamMateInPerilNotice : public CHudElement, public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( CHudTeamMateInPerilNotice, vgui::Panel );

public:
	CHudTeamMateInPerilNotice( const char *pElementName );
	~CHudTeamMateInPerilNotice();

	void Init( void );
	bool ShouldDraw( void );

	void Paint( void );

	void FireGameEvent( IGameEvent *event );

protected:
	void ApplySchemeSettings( vgui::IScheme *pScheme );

private:
	float m_lastPerilTime;
	vgui::Label* m_lblPerilMessage;
	vgui::Label* m_lblPerilUse;

	vgui::Label* m_lbl360Use_Header;
	vgui::Label* m_lbl360Use_Button;
	vgui::Label* m_lbl360Use_Footer;
};

#endif // _HUD_TEAMMATE_IN_PERIL_NOTICE_H_
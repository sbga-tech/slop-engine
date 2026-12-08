#include "vgui_controls/imagepanel.h"
#include "vflyoutmenu.h"

using namespace L4D360UI;
using namespace vgui;

//-----------------------------------------------------------------------------
// Purpose: Same as an image panel, but closes flyouts on click (most of the menu backgrounds are image panels)
//-----------------------------------------------------------------------------
class L4DMenuBackground : public ImagePanel
{
	DECLARE_CLASS_SIMPLE( L4DMenuBackground, ImagePanel );
public:
	L4DMenuBackground(Panel *parent, const char *name) : BaseClass( parent, name ) {}
	virtual void OnMousePressed( vgui::MouseCode code )
	{
		if( FlyoutMenu::GetActiveMenu() )
			FlyoutMenu::CloseActiveMenu( FlyoutMenu::GetActiveMenu()->GetNavFrom() );

		BaseClass::OnMousePressed( code );
	}
};
DECLARE_BUILD_FACTORY( L4DMenuBackground );

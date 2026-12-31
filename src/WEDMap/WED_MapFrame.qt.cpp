#include "WED_MapFrame.h"
struct WED_MapFrame::Widgets { };
WED_MapFrame::WED_MapFrame(XWin * window, GUI_Commander * parent, const vector<Tool>& tools) : mWindow(window), mWidgets(new Widgets), mTools(tools), mTool(-1) { }
WED_MapFrame::~WED_MapFrame() { delete mWidgets; }
void	WED_MapFrame::ShowTool(int n) { }
void	WED_MapFrame::Sync(void) { }
void	WED_MapFrame::EndEdit(bool save) { }
bool	WED_MapFrame::HasTypedValue(void) const { return false; }
void	WED_MapFrame::Rebuild(void) { }

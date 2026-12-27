/*
 * Copyright (c) 2007, Laminar Research.
 *
 * Permission is hereby granted, free of charge, to any person obtaining a
 * copy of this software and associated documentation files (the "Software"),
 * to deal in the Software without restriction, including without limitation
 * the rights to use, copy, modify, merge, publish, distribute, sublicense,
 * and/or sell copies of the Software, and to permit persons to whom the
 * Software is furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
 * THE SOFTWARE.
 *
 */

#include "WED_PropertyPane.h"
#include "WED_Colors.h"
#include "GUI_Resources.h"
#include "GUI_Fonts.h"
#include "WED_Menus.h"

WED_PropertyPane::WED_PropertyPane(
						GUI_Commander *			inCommander,
						IResolver *				resolver,
						const char **			col_names,
						int *					def_col_widths,
						GUI_Broadcaster *		archive_broadcaster) :
	GUI_Commander(inCommander),
	mTextTable(this,12,0),
	mPropertyTable(resolver, col_names, def_col_widths, 1, 1, 1)
{
	int bounds[4] = { 0, 0, 100, 100 };
	mScroller = new GUI_ScrollerPane(1,1);
	mScroller->SetParent(this);
	mScroller->Show();
	mScroller->SetSticky(1,1,1,1);

	mTextTable.SetProvider(&mPropertyTable);
	mTextTable.SetGeometry(&mPropertyTable);

	mTextTable.SetColors(
				WED_Color_RGBA(wed_Table_Gridlines),
				WED_Color_RGBA(wed_Table_Select),
				WED_Color_RGBA(wed_Table_Text),
				WED_Color_RGBA(wed_Table_SelectText),
				WED_Color_RGBA(wed_Table_Drag_Insert),
				WED_Color_RGBA(wed_Table_Drag_Into));
	mTextTable.SetTextFieldColors(
				WED_Color_RGBA(wed_TextField_Text),
				WED_Color_RGBA(wed_TextField_Hilite),
				WED_Color_RGBA(wed_TextField_Bkgnd),
				WED_Color_RGBA(wed_TextField_FocusRing));

	mTable = new GUI_Table(0);
	mTable->SetGeometry(&mPropertyTable);
	mTable->SetContent(&mTextTable);
	mTable->SetParent(mScroller);
	mTable->Show();
	mScroller->PositionInContentArea(mTable);
	mScroller->SetContent(mTable);
	mTextTable.SetParentTable(mTable);

	mTextTableSide.SetProvider(&mPropertyTable);
	mTextTableSide.SetGeometry(&mPropertyTable);

	mTextTableSide.SetImage("sider.png");
	mTextTableSide.SetColors(
			WED_Color_RGBA(wed_Table_Gridlines),
			WED_Color_RGBA(wed_Header_Text));

	mSide = new GUI_Side;
	const char *str ="Left Hand Driving";
	bounds[2] = GUI_MeasureRange(font_UI_Basic, str, str + strlen(str)) + 6;  // first column can be narrow, as full content can be seen by clicking on it
	mSide->SetBounds(bounds);
	mSide->SetGeometry(&mPropertyTable);
	mSide->SetSide(&mTextTableSide);
	mSide->SetParent(this);
	mSide->Show();
	mSide->SetSticky(1,1,0,1);
	mSide->SetTable(mTable);

	#if BENTODO
		this is real arbitrary - would be nice if we did not have to just KNOW all the braodcaster reelatoinships outside the impls
	#endif

	mTextTableSide.AddListener(mSide);		// Header listens to text table to know when to refresh on col resize
	mTextTableSide.AddListener(mTable);		// Table listense to text table header to announce scroll changes (and refresh) on col resize
	mTextTable.AddListener(mTable);				// Table listens to text table to know when content changes in a resizing way
	mPropertyTable.AddListener(mTable);			// Table listens to actual property content to know when data itself changes
//	main_splitter->AlignContents();

	this->PackPane(mSide, gui_Pack_Left);
	this->PackPane(mScroller, gui_Pack_Center);

	mScroller->PositionSidePane(mSide);

	archive_broadcaster->AddListener(&mPropertyTable);

}

WED_PropertyPane::~WED_PropertyPane()
{
}

int		WED_PropertyPane::MouseMove(int x, int y)
{
	int b[4];
	GetBounds(b);
	if(b[2] - b[0] > 0 && b[2] - b[0] < 100)
	{
		DispatchHandleCommand(wed_autoOpenPropPane);
	}
	return 1;
}

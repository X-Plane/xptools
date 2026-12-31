#ifndef WED_MapFrame_H
#define WED_MapFrame_H

#include <functional>

class	GUI_Commander;
class	IPropertyObject;
class	XWin;

// The widgets round the map: a grid of tools, the options of the current one, and the buttons that tilt the view. Knows no document and no WED_Map.
// Qt widgets, but no Qt in this header.
// - Make it before the first panel of `window`, and call ShowTool then: no tool is the current one at first.
// - Delete it before the options of the tools, `window` and `parent`. What is typed is lost then, so call EndEdit(true) before.
// - The widgets belong to the window and can stay longer. They do nothing any more then.
class WED_MapFrame {
public:
	struct Tool { string name; char key; IPropertyObject * options; };		// no name: no button. key 0: none. options can be null

			WED_MapFrame(XWin * window, GUI_Commander * parent, const vector<Tool>& tools);
			~WED_MapFrame();
			WED_MapFrame(const WED_MapFrame&) = delete;
			WED_MapFrame& operator=(const WED_MapFrame&) = delete;

	std::function<void(int tool)>			on_tool;		// clicked, also if it is the current one
	std::function<void(float x, float y)>	on_tilt;		// 0, 0: from above

	void	ShowTool(int n);			// marks it and shows its options. Doesn't call on_tool. Ends an open edit with its value
	void	Sync(void);					// something may have changed: values, lists, which options there are
	void	SyncLater(void);			// the same from the event loop, once for many calls. For changes of the document, which can come in the middle of one
	void	EndEdit(bool save);
	bool	HasTypedValue(void) const;

private:

	struct Widgets;

	void	Rebuild(void);				// only from the event loop: Qt may still use an option before that

	XWin *			mWindow;
	Widgets *		mWidgets;
	vector<Tool>	mTools;
	int				mTool;				// the current one, or -1
};

#endif /* WED_MapFrame_H */

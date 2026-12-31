/*
 * Copyright (c) 2004, Laminar Research.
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
#ifndef XWIN_H
#define XWIN_H

#include <stdint.h>
#include <memory>

typedef void * xmenu;
struct XWinQtImpl;			// XWin.qt.h. No Qt headers here: their macros and names must stay out of the rest of WED.
struct XMenuModel;			// XMenuModel.h
class QToolBar;
class QWidget;

struct XDragItem { string mime; vector<char> data; };		// the same thing in another format per item

// What is being dragged over a window. Valid only during the callback that gets it. Text ("text/plain") is UTF-8.
class XDragData {
public:
	virtual					~XDragData() {}
	virtual bool			Has(const string& mime) const = 0;
	virtual vector<char>	Get(const string& mime) const = 0;
	virtual vector<string>	Files() const = 0;
};

#define	BUTTON_DIM 16

enum {
	xwin_style_thin				= 0,			// Thin window - just a rectangle
	xwin_style_movable			= 1,			// Movable - but no machinery to resize
	xwin_style_resizable		= 2,			// The works: resize, maximize, minimize, zoom, etc.
	xwin_style_modal			= 4,			// Modal - don't let the user have access to what's behind until they deal with this!
	xwin_style_visible			= 8,			// Start visible?
	xwin_style_centered			= 16,			// Center on screen
	xwin_style_fullscreen		= 32,			// start in full screen mode
	xwin_style_popup			= 64			// popup-window style, i.e. no menubar on Lin/Win
};

// The first side of a panel, see AddPanel
enum { xwin_panel_left, xwin_panel_right };

// What became of a key, see KeyPanel. unused: nothing took it, or nothing that says so, as a text field with Return.
enum { xwin_key_no_panel, xwin_key_refused, xwin_key_unused, xwin_key_used };

class	XWin
{

public:

	typedef void *	XContext;		// the QPainter of the window
	XWin(int default_dnd);
	XWin(
		int		default_dnd,
		const char * 	inTitle,
		int		inAttributes,
		int		inX,
		int		inY,
		int		inWidth,
		int		inHeight);

	virtual					~XWin();

	// Manipulators, etc.
			void			SetTitle(const char * inTitle);
			void			SetFilePath(const char * inFilePath,bool modified);
			void			MoveTo(int inX, int inY);
			void			Resize(int inWidth, int inHeight);			// the client size. The window isn't maximized after it.
			void			Maximize(void);								// a hidden window: when it is shown
			bool			WaitsForMaximize(void) const;				// it is to be maximized, but the system hasn't given it the width of the screen yet. Stays true if a dock leaves less than that.
			bool			HadInput(void) const;						// the user has pressed a button or a key in it or in one of its panels, so these can be as he wants them
			bool			IsFullScreen(void) const;
			bool			IsMaximized(void) const;					// also while it is minimized, if it was before. Or it has the full screen, as after the green button of a Mac
			void			ForceRefresh(void);
			void			UpdateNow(void);
			void			SetTimerInterval(double seconds);

			void			GetBounds(int * outX, int * outY);			// Of the content. "Matched" to Resize if there is nothing round it
			void			GetClientSize(int * w, int * h);			// Under the menu bar, with the docked panels and all else round the content. "Matched" to Resize
			void			GetWindowLoc(int * outX, int * outY);		// "Matched" to MoveTo
			void			GetMouseLoc(int * outX, int * outY);
			void			SetVisible(bool visible);
			bool			GetVisible(void) const;
			bool			GetActive(void) const;
#if APL
			float			GetRetinaBounds(int fbuf[4]);  // returns if its a retina display
#endif
			void			GetDesktop(int bounds[4]);  // absolute maximum size - encompassing all moniors or displays

			int				TrackPopupCommands(xmenu in_menu, int mouse_x, int mouse_y, int button, int current);

	// Callbacks
	virtual	void			Timer(void) { }
	virtual	bool			Closed(void)=0;		// return false to stop
	virtual	void			Resized(int inWidth, int inHeight) { }

	virtual	void			Update(XContext ctx) { }
	virtual	void			Activate(void) { }		// it is the active window now. Can come again without another one in between.
	virtual	void			ClickDown(int inX, int inY, int inButton) { }
	virtual	void			ClickUp(int inX, int inY, int inButton) { }
	virtual	void			ClickDrag(int inX, int inY, int inButton) { }	// 0 = left
	virtual	void			ClickMove(int inX, int inY) { }	// 0 = left
	virtual	void			MouseWheel(int inX, int inY, int inDelta, int inAxis) { }	// 0 = up-down
	virtual	void			DragEnter(int inX, int inY) { }
	virtual	void			DragOver(int inX, int inY) { }
	virtual	void			DragLeave(void) { }
	virtual	void			ReceiveFiles(const vector<string>& inFiles, int inX, int inY) { }
	virtual	int				KeyPressed(uint32_t inKey, long msg, long p1, long p2) { return 0; }
	virtual	int				HandleMenuCmd(xmenu inMenu, int inCommand) { return 0; }

			xmenu			GetMenuBar(void);
			void			DrawMenuBar(void);

	// Menu API
	static	xmenu			CreateMenu(xmenu parent, int item, const char * inTitle);
	static	int				AppendMenuItem(xmenu menu, const char * inTitle);
	static	int				AppendSeparator(xmenu menu);
	static	void			CheckMenuItem(xmenu menu, int item, bool inCheck);
	static	void			EnableMenuItem(xmenu menu, int item, bool inEnable);

			// Only for use inside ClickDown or ClickDrag. Waits until the mouse has moved far enough away from (x, y) to be
			// a drag (true), or until release, Escape or loss of focus (false). False at once if there was no real click.
			bool			TrackDragClick(int x, int y, int button);

			bool			IsDoubleClick(void) const;		// only inside ClickDown: this press makes a double-click
			void			SendClickDown(int x, int y, int button, bool is_double);	// calls ClickDown

	static	int				CountPresses(void);				// ClickDowns so far, in all windows and with the present one

	static	bool			IsBusy(void);					// a gesture callback or nested loop is on the stack, in any window
			// Busy as long as this exists, so closes and quits wait: for a gesture that isn't made with the real mouse.
			// Don't let go of it while a native panel is open: see XWin.qt.h.
	static	std::shared_ptr<void>	HoldBusy(void);
	static	bool			IsDialogActive(void);			// a QDialog is the active window. Its texts, not the document, are what the user edits.
	static	bool			IsKeyDown(int vk);				// GUI_VK_*
	static	int				LiveModifiers(void);			// gui_*Flag
			bool			HasKnownPosition(void) const;	// false on Wayland: GetWindowLoc means nothing there
			// Changes a place for MoveTo and Resize so that the window is entirely on one screen, unless it covers more than one.
			void			LimitToScreen(int& x, int& y, int& width, int& height) const;
			void			SetCursorShape(int cursor);		// gui_Cursor_*
			// For windows made of Qt widgets: replaces the content by widget, which gets all input itself, so none of the callbacks for mouse,
			// keys, drags and drawing are called. Resized, Activate, Closed, Timer and the menus are as ever. The window owns widget.
			// The first field gets the focus.
			void			SetWidget(QWidget * widget);
			void			PaintText(XContext ctx, int w, int h, const char * utf8);	// from Update; fills the area first

			// Replaces the menus of this window. The models are copied. The content keeps its size; the window grows if needed.
			// visible = false gives the window only the shortcuts.
			void			SetMenuBarModel(const vector<XMenuModel *>& menus, bool visible);

			// Widgets round the content, for windows that draw with OpenGL. The window owns them. Call both before AddPanel, once.
			// left: beside the content, as high as it, as wide as it wants. corner: over the content's top right corner. Either can be null.
			void			AddContentTools(QWidget * left, QWidget * corner);
			// A bar across the whole window, above panels and content. The user can't move or hide it. id names it in the layout. Fill it before, so that the least
			// height of the window counts it.
			void			AddTopBar(const char * id, QToolBar * bar);

			// Panels round the content, for windows that draw with OpenGL. The user can move, float and close them, and show and hide
			// them with buttons at the left and right edge of the window.
			// The window keeps its size and the content gets what is left, as Resized tells. id names the panel in the layout.
			// If the panel gets the focus as a whole, it goes to widget, or to what XQt_SetPanelFocus says.
			// Escape that no widget in the panel uses gives the focus to the content. In a QLineEdit with a clear button and a text it clears that first.
			// width 0: as wide as the widget likes. The widest one counts for all at this side. A new one goes below the last one there.
			// share: its part of the height at this side; 0: what the others leave.
			// behind: the id of a panel. This one becomes a tab with it, and that one stays in front. Side, width and share don't count then.
			// keeps_width: if the user puts it beside another panel, or another one beside it, it gets at least `width`, as far as there is room.
			void			AddPanel(const char * id, const char * title, int side, int width, QWidget * widget, double share = 0, const char * behind = nullptr, bool keeps_width = false);	// the window owns widget
			// Else a wide panel, or the layout of a larger window, may leave nothing of it. If panels below each other need more height than the window has, they
			// get less than that. The window doesn't grow for them.
			void			SetMinContentSize(int width, int height);
			void			ShowAllPanels(void);						// back to where they were added, closed ones too, with sizes for the window as it is now
			// Only in a window that is shown, as panels have no sizes before that. If those docked at this side are wider than the content with its tools, they get 2/5 of what both have,
			// or `least` if that is more, but not more than half. For that the other side gives what it has more than at first.
			void			LeaveRoomForContent(int side, int least);
			string			GetPanelLayout(void) const;
			// False if it can't be read. The panels are all there then. Not for a maximized window that is still hidden: Qt can keep a copy of the layout then, and crashes at the next one.
			bool			SetPanelLayout(const string& layout);

			// Runs a popup menu at (x, y) and returns the index of the item, or -1 if it was dismissed. current is the item to
			// put under (x, y), on the Mac only; -1 for none. As after any callback, check that this window still exists.
			int				TrackPopupModel(const XMenuModel& menu, int x, int y, int current);

			// For automation. Points and pictures are of the whole window here, with its menu bar and docked panels: y down from its
			// top left corner, in window points on every screen.
			void			GetContentRect(int bounds[4], int& w, int& h);			// left, top, right, bottom; and the size of the window
			void			GrabWindow(int& w, int& h, vector<unsigned char>& rgba);	// draws it now. Rows from the bottom up.
			// A click (1 point) or drag outside of the content, with gui_*Flag. button: 0 left, 1 right. Only an OpenGL widget in a panel takes
			// drags and the right button. False if it isn't possible: a popup or dialog is open, or it could open one or start a drag and drop.
			bool			MousePanel(const vector<pair<int, int> >& points, int button, int flags);
			// As if typed into the panel that has the focus, shortcuts of the menus too. key: GUI_KEY_* or a character; vk: GUI_VK_*; flags: gui_*Flag.
			// no_panel: the content has it, so nothing was sent. refused: a popup or dialog is open, or it could open one, or
			// it is a key with gui_ControlFlag and this window isn't active, as Qt would run the shortcut of the window that is.
			int				KeyPanel(uint32_t key, int vk, int flags);
	static	bool			IsSynthetic(void);				// inside MousePanel or KeyPanel: open no popup and no dialog now, as it could run an event loop in there
			bool			LeaveContent(int vk, int flags);	// Tab on the content, if the XWin has no use for it. True if the focus went on
			void			FocusContent(void);				// as a click on it does. Before a ClickDown that doesn't come from Qt.

	// For the menus of SetMenuBarModel. Is this command allowed? ioName is empty; if it still is, the label doesn't change.
	virtual bool			MenuQuery(int cmd, string& ioName, int& ioCheck) { return false; }
	virtual void			MenuPicked(int cmd) { }			// only right after MenuQuery allowed it
	// The user has clicked the button of a panel, which now appears or goes. It takes no focus, so end an open edit here.
	virtual void			PanelButton(void) { }
	// An arrow key that is the shortcut of a refused command: does KeyPressed get it? Any other refused shortcut is dropped.
	virtual bool			WantsRefusedArrows(void) { return false; }
	// False if keys only move things here. Input methods then leave them alone; Plasma's takes a held key to offer accents.
	virtual bool			HasTextInput(void) { return true; }

	// Asked when the mouse rests. Return 1 to show msg until the mouse leaves bounds (left, top, right, bottom).
	virtual int				CalcHelpTip(int x, int y, int bounds[4], string& msg) { return 0; }

	// Only for use inside ClickDown or ClickDrag. Drags the items until they are dropped or the user cancels, and returns what
	// was done with them: one gui_Drag_* or gui_Drag_None. ClickUp follows once the ClickDown or ClickDrag has returned.
	// Operations here and below use the gui_Drag_* bits.
			int				StartDrag(const vector<XDragItem>& items, int allowed_ops);

	// Drags over a window with default_dnd = 0, also those from other programs. Return the one operation that a drop at (x, y) would
	// carry out or, for DataDrop, that it did. A drop that has done a whole move itself may call it gui_Drag_Copy, as in GUI_Pane.h.
	// Always enter first, and then either leave or drop, not both. Another WED's private types are not in the data.
	virtual int				DataDragEnter(const XDragData& d, int x, int y, int allowed) { return 0; }
	virtual int				DataDragOver (const XDragData& d, int x, int y, int allowed) { return 0; }
	virtual void			DataDragLeave(void) { }
	virtual int				DataDrop     (const XDragData& d, int x, int y, int allowed) { return 0; }

			XWinQtImpl *	mImpl;

};

#endif

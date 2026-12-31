#ifndef XWIN_QT_H
#define XWIN_QT_H

// The Qt window behind an XWin. Private to src/UI, the *.qt.cpp files that use it, and the tests.

#include "XWin.h"
#include "XQtApp.qt.h"
#include <QMainWindow>
#include <QMenu>
#include <QPointer>
#include <QTimer>

class QDockWidget;
class QEventLoop;
class QKeyEvent;
class QOpenGLWidget;
class QToolBar;
class QWheelEvent;

// Qt leaves no OpenGL context current when it deletes a window that used OpenGL, and it does so at the very end of ~QWidget.
// The destructor of a base class that comes first runs after that.
struct XWinQtLast { ~XWinQtLast(void) { XQt_MakeSharedCurrent(); } };

// The XWin can be deleted inside any of its own callbacks, also by a nested event loop in there. This object then stays, without
// an owner, until none of its functions is on the stack any more. deleteLater() alone doesn't give that: a nested loop may
// carry it out while the callback that started the loop is still running. So these rules hold here and for all code that is
// added, such as OpenGL drawing, popup menus, drags and alerts:
// - A function that calls owner, or runs a nested event loop for a window, starts with an XWinQtKeep.
// - Check owner and ready before calling a callback: the XWin may be gone, or still under construction.
// - After EVERY such call or loop, check that owner is still there before using it.
// - A nested event loop, processEvents() too, also gets an XWinQtBusy. If it is a popup, a drag or a dialog, make that an XWinQtLoop.
// - Don't show, create or resize another window from GLDraw, as Qt may make its context current. If you must, put an
//   XWinQtBusy round it.
// - If a nested loop may have taken the release of the mouse button, call LoseGrab() after it, or LoseAnyGrab() if the loop
//   doesn't belong to a window (alerts, file pickers, native dialogs). A popup of Qt needs none: XWinQtAppFilter does it when it opens.
// - While XWin::IsBusy(), delete no XWin or pane from a timer: XWinQtKeep protects only this object, not theirs.
// - No XWinQtBusy from a timer while a native panel is open, so no UpdateNow() either: its end wakes the outer loops, and on the
//   Mac that ends the panel as if cancelled.
// - Other top-level Qt objects, such as menus without a parent and dialogs, must be gone before XQt_Shutdown().
// - After XQt_Shutdown() mImpl is null. Destructors of XWin's subclasses must check it before they use it.
//
// One button gesture at a time, over all windows. Every ClickDown is followed by exactly one ClickUp, and only after ClickDown
// or ClickDrag has returned. A release that arrives while one of them runs is remembered and handled by Settle().
struct XWinQtImpl : private XWinQtLast, public QMainWindow {

					XWinQtImpl(XWin * inOwner, int default_dnd, const char * title, int attributes, int width, int height);

	// Installs the widget that fills the window; this object then handles its input. Do it before the window is shown if the
	// widget draws with OpenGL.
	void			SetContent(QWidget * widget);
	void			SetWidget(QWidget * widget);			// the same for one that handles its input itself, see XWin.h
	void			ShowWindow(void);
	void			SetSize(int width, int height);			// the client size, see XWin.h
	int				BarHeight(int width) const;				// of the menu bar, if the window is this wide
	void			Detach(void);							// from ~XWin
	static void		DeleteAll(void);						// from XQt_Shutdown: also those that wait for deleteLater()

	void			Begin(void);							// starts the callbacks
	void			SendSize(void);
	void			SendKey(uint32_t ch, int vk, int flags);
	bool			LeaveContent(int vk, int flags);	// Tab, once the XWin had no use for it
	void			RequestClose(void);

	// XWinPanels.qt.cpp
	struct Panel {
		QDockWidget *		dock;
		QAction *			button;			// in the strip of the side where it was docked last
		int					width;			// what it gets in the first layout
		double				share;			// of the height at its side there. 0: what the others leave
		bool				behind;			// added as a tab behind another one, whose size counts
		bool				keeps_width;	// beside another one it gets at least `width`
		QRect				before = QRect();	// where NotePanels saw it last
		Qt::DockWidgetArea	area_before = Qt::NoDockWidgetArea;	// at the last NotePanels. None if it wasn't docked
	};
	// Raise it when WED gets another panel or bar: stored layouts are then forgotten. In one that doesn't name the panel, Qt gives it any width it likes.
	enum { layout_version = 6 };
	bool			HasMoreThanContent(void) const;			// below the menu bar: panels, tools or a bar
	void			SetLeastHeight(void);					// of the window, from that of the content
	void			PanelsChanged(void);					// or the window's size: gives the content its size now, and tells the XWin
	void			ShowAsAtFirst(void);					// as they were added, with sizes for the window as it is now
	void			SizePanels(void);						// only the sizes. All are docked where they were added
	void			NotePanels(void);						// before the user moves one
	void			AskToSettle(void);						// if one was moved: SettleMove comes soon, from the event loop
	void			SettleMove(void);						// once Qt is done with it: the map gives or gets the width, not the panels beside it
	void			SettlePanels(bool restored = false);	// what is behind another tab gets hidden, and the focus goes to what can be seen

	// XWinPanelStrip.qt.cpp
	void			AddFixedBar(const char * id, Qt::ToolBarArea area, QToolBar * bar);		// one that the user can't move or hide
	QAction *		AddPanelButton(QDockWidget * dock);			// for a new one
	void			PlaceButton(const Panel& p);				// in the strip at the side of the panel
	void			PutButton(const Panel& p, bool right);
	bool			IsAtSide(const Panel& p) const;				// at the left or right, not at the top or bottom

	void			Press(const QPoint& where, Qt::MouseButton inQtButton, int inButton, bool is_double, bool release_lost, quint64 time);
	void			Move(const QPoint& where);
	void			Release(const QPoint& where, Qt::MouseButton inQtButton);
	void			LoseGrab(void);							// the release will not come any more
	static void		LoseAnyGrab(void);						// the same for the gesture in any window, if there is one
	static QWidget *	DialogParent(void);					// the window that a dialog has to stay in front of, or null
	void			Settle(void);
	void			Finish(void);
	bool			InCallback(void) const { return state == pressing || in_drag; }		// ClickDown or ClickDrag is on the stack

	XWin *			owner;
	int				kept = 0;				// number of XWinQtKeep
	QWidget *		content = nullptr;		// the central widget, or in that, with what AddContentTools got
	bool			has_widget = false;		// content is from SetWidget
	bool			ready = false;			// false until the event loop runs, as the XWin may still be under construction
	bool			showing = false;		// inside ShowWindow
	bool			exposed = false;		// has been on the screen
	bool			had_input = false;		// a press or a key came to it or one of its panels, floating ones too
	const bool		file_drops;
	const bool		resizable;
	int				size[2];				// of the content: as last asked for, or as reported by Qt
	vector<Panel>	panels;
	QDockWidget *	moved = nullptr;		// docked or detached since the last SettleMove
	QByteArray		first_layout;			// saveState() with all panels where they were added. For their places, not their sizes
	QToolBar *		strips[2] = { nullptr, nullptr };		// left and right, if there are panels
	QToolBar *		top_bar = nullptr;
	int				sent_size[2] = { -1, -1 };
	int				last_active = 0;		// the highest is the window that was active last, 0 = never
	int				mouse[2] = { 0, 0 };	// last known position in the content, y down
	int				wheel[2] = { 0, 0 };	// parts of a notch, per axis
	QTimer			timer;

	// The gesture
	enum { idle, pressing, active }	state = idle;
	int				button = -1;				// as WED knows it
	Qt::MouseButton	qt_button = Qt::NoButton;	// the real one; not the same for a Control-click on the Mac
	Qt::MouseButton	first_button = Qt::NoButton;	// of the last press that WED got, if it can begin a double-click
	quint64			first_time = 0;				// when that was, on the clock of the events
	bool			double_click = false;		// inside ClickDown for the second press of a double-click
	bool			in_drag = false;			// inside ClickDrag
	bool			release_seen = false;		// the release came during a callback
	bool			fake_up = false;			// the release will not come, but a callback is still running
	bool			close_pending = false;		// close as soon as nothing is busy
	bool			in_closed = false;			// inside Closed
	bool			drag_inside = false;		// the XWin was told that a drag has entered, and not yet that it left or dropped
	QEventLoop *	drag_click = nullptr;		// TrackDragClick waits in it
	QPoint			drag_start;
	QPointer<QMenu>	popup;					// TrackPopupModel waits in it, or it is the hierarchy's context menu, which nobody waits in

protected:

	bool			event(QEvent * e) override;
	void			closeEvent(QCloseEvent * e) override;
	bool			eventFilter(QObject * object, QEvent * e) override;
#if IBM
	bool			nativeEvent(const QByteArray& type, void * message, qintptr * result) override;
#endif

private:

	void			ContentResized(void);
	bool			ContentEvent(QEvent * e);		// input. True if handled
	void			KeyEvent(QKeyEvent * e);
	void			FileDrag(QEvent * e);
	void			DataDrag(QEvent * e);
	void			HelpTip(const QPoint& where, const QPoint& global);
};

// The window of an XWin that a widget is in, also if the widget's panel floats. Null if there is none.
XWinQtImpl *	XQt_WindowAround(QWidget * widget);

// What gets the focus at a click on the panel's title or on an empty place in it. `panel` is what AddPanel got, and takes it itself if this isn't called.
// Don't use a focus proxy for that: Tab stops at a widget that has one, and then misses the search field above the list.
void			XQt_SetPanelFocus(QWidget * panel, QWidget * takes);

// For a press that has just reached the widget: true if its release won't come. Qt moves the focus before it delivers a press. If that ends an edit which shows
// a modal dialog, the user has let go meanwhile, and neither Qt nor the widget hears of that.
bool			XQt_IsReleaseLost(const QWidget * widget, const QMouseEvent * press);

// How far a wheel or a trackpad went. A notch is QWheelEvent::DefaultDeltasPerStep.
QPoint			XQt_WheelDelta(const QWheelEvent * e);

// Keeps the object alive while this exists, even if its XWin is deleted.
class XWinQtKeep {
public:
	explicit		 XWinQtKeep(XWinQtImpl * im) : mImpl(im) { ++mImpl->kept; }
					~XWinQtKeep(void)	{ if (--mImpl->kept == 0 && !mImpl->owner) mImpl->deleteLater(); }
	XWinQtKeep(const XWinQtKeep&) = delete;
	XWinQtKeep& operator=(const XWinQtKeep&) = delete;
private:
	XWinQtImpl *	mImpl;
};

// Put one round every nested event loop, and round callbacks that a close or quit may not interrupt. Its end also wakes the loops
// outside of it, as one of them may have been told to end in the meantime.
class XWinQtBusy {
public:
					 XWinQtBusy(void);
					~XWinQtBusy(void);			// lets waiting close and quit requests go ahead, from the event loop
	static QOpenGLWidget *	drawing;		// the widget whose XWinQtCanvas::Draw runs, the innermost. Its context is current again after ~XWinQtBusy.
	XWinQtBusy(const XWinQtBusy&) = delete;
	XWinQtBusy& operator=(const XWinQtBusy&) = delete;
};

// For the loop of a popup, a drag or a dialog. While one runs there are no menu commands, also not from shortcuts: on the Mac
// those come through. In a plain mouse gesture they do go to the XWin, as GUI_Commander keeps them until the button is up.
class XWinQtLoop : public XWinQtBusy {
public:
					 XWinQtLoop(void);
					~XWinQtLoop(void);
	static bool		IsRunning(void);
};

// Asks the application to quit as soon as nothing is busy. Only while something is.
void				XWinQt_QuitLater(void);

#endif

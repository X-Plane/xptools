// What an XWin has round its content: panels, which are QDockWidgets, tools and a bar. Their layout, and the size of the window with them.

#include "XWin.qt.h"
#include "XQtKeys.qt.h"
#include "GUI_Defs.h"
#include "AssertUtils.h"

#include <QAbstractButton>
#include <QAbstractEventDispatcher>
#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDockWidget>
#include <QGridLayout>
#include <QImage>
#include <QKeyEvent>
#include <QLayout>
#include <QMenuBar>
#include <QMouseEvent>
#include <QOpenGLWidget>
#include <QPixmap>
#include <QPointer>
#include <QScopedValueRollback>
#include <QTabBar>
#include <QToolBar>
#include <QToolButton>
#include <QWindow>
#include <algorithm>
#include <utility>
#include <private/qmainwindowlayout_p.h>

// On Wayland, Qt moves a panel with a drag, so a nested event loop runs inside one of these events. Elsewhere this does no harm.
class XWinQtDock : public QDockWidget {
public:
	XWinQtDock(XWinQtImpl * im) : QDockWidget(im), mImpl(im) { }

	QPointer<QWidget>	takes_focus;		// when we get it. Not a focus proxy of Qt: Tab would stop there too, and miss what is before this one
protected:
	bool	event(QEvent * e) override
	{
		if (e->type() == QEvent::MouseButtonPress || e->type() == QEvent::NonClientAreaMouseButtonPress) mImpl->NotePanels();		// a drag can begin
		// A floating panel that is active for the first time. Qt would choose the first widget for Tab.
		if (e->type() == QEvent::WindowActivate && QApplication::activeWindow() == this && !focusWidget() && takes_focus) takes_focus->setFocus(Qt::ActiveWindowFocusReason);
		if (e->type() != QEvent::MouseMove || !(static_cast<QMouseEvent *>(e)->buttons() & Qt::LeftButton))
		{
			if (!e->isInputEvent()) return QDockWidget::event(e);
			XWinQtKeep keep(mImpl);
			bool result = QDockWidget::event(e);
			mImpl->AskToSettle();		// a drag that ends outside of the window makes no LayoutRequest
			return result;
		}
		XWinQtKeep keep(mImpl);			// also keeps us, a child
		XWinQtLoop running;
		bool looped = false;
		auto wakes = QObject::connect(QAbstractEventDispatcher::instance(), &QAbstractEventDispatcher::awake, [&looped] { looped = true; });
		bool result = QDockWidget::event(e);
		QObject::disconnect(wakes);
		if (looped)											// a drag
		{
			XQtKeyTracker::Get().Clear();					// Qt keeps its keys to itself
			// Qt then grabs the mouse as if the drag only began, and the next click, wherever it is, would do no more than end that
			if (QGuiApplication::platformName().startsWith("wayland")) releaseMouse();
			mImpl->AskToSettle();
		}
		return result;
	}
	void	focusInEvent(QFocusEvent * e) override		{ if (takes_focus) takes_focus->setFocus(e->reason()); }
private:
	XWinQtImpl *	mImpl;
};

void	XQt_SetPanelFocus(QWidget * panel, QWidget * takes)
{
	if (XWinQtDock * dock = dynamic_cast<XWinQtDock *>(panel->parentWidget())) dock->takes_focus = takes;
}

XWinQtImpl *	XQt_WindowAround(QWidget * widget)
{
	for (; widget; widget = widget->parentWidget())
		if (XWinQtImpl * im = dynamic_cast<XWinQtImpl *>(widget)) return im;
	return nullptr;
}

int		XWinQtImpl::BarHeight(int width) const
{
	QMenuBar * bar = qobject_cast<QMenuBar *>(menuWidget());
	if (!bar) return 0;
	bar->ensurePolished();				// else a new one doesn't know its font yet
	return bar->heightForWidth(width);	// 0 on the Mac
}

void	XWinQtImpl::PanelsChanged(void)
{
	XWinQtKeep keep(this);
	for (const Panel& p : panels)
		PlaceButton(p);
	// Else Qt does it later, and for a hidden window only when it is shown
	layout()->invalidate();
	layout()->activate();
	if (centralWidget() != content) centralWidget()->layout()->setGeometry(centralWidget()->rect());
	size[0] = content->width();
	size[1] = content->height();
	if (ready) SendSize();
}

bool	XWinQtImpl::HasMoreThanContent(void) const
{
	return !panels.empty() || top_bar || centralWidget() != content;
}

void	XWinQtImpl::SetLeastHeight(void)
{
	const int least = content->minimumHeight();
	centralWidget()->setMinimumHeight(least);			// else what is beside the content could ask for more, and lie on what is below it
	setMinimumHeight(least + BarHeight(width()) + (top_bar ? top_bar->sizeHint().height() : 0));		// else Qt takes that of all panels together, and makes the window higher
}

void	XWin::AddContentTools(QWidget * left, QWidget * corner)
{
	XWinQtImpl * im = mImpl;
	XWinQtKeep keep(im);
	DebugAssert(im->centralWidget() == im->content);
	const bool had_focus = im->focusWidget() == im->content;
	QWidget * box = new QWidget;
	QGridLayout * grid = new QGridLayout(box);
	grid->setContentsMargins(0, 0, 0, 0);
	grid->setSpacing(0);
	grid->setColumnStretch(1, 1);
	im->takeCentralWidget();							// else setCentralWidget deletes it
	grid->addWidget(im->content, 0, 1);
	if (left)
	{
		QSizePolicy policy = left->sizePolicy();
		policy.setHorizontalPolicy(QSizePolicy::Fixed);	// else a wide panel leaves it only its least width, and that isn't what it wants
		left->setSizePolicy(policy);
		grid->addWidget(left, 0, 0);
	}
	if (corner)
	{
		grid->addWidget(corner, 0, 1, Qt::AlignTop | Qt::AlignRight);
		corner->raise();
	}
	im->setCentralWidget(box);
	box->show();										// now, as a hidden one gets no room
	if (had_focus) im->content->setFocus();
	if (im->content->minimumHeight()) im->SetLeastHeight();
	im->PanelsChanged();
}

void	XWin::AddTopBar(const char * id, QToolBar * bar)
{
	XWinQtImpl * im = mImpl;
	XWinQtKeep keep(im);
	DebugAssert(!im->top_bar && im->panels.empty());	// first_layout has to name it
	im->AddFixedBar(id, Qt::TopToolBarArea, im->top_bar = bar);
	bar->show();
	if (im->content->minimumHeight()) im->SetLeastHeight();
	im->PanelsChanged();
}

// Another tab is in front of it. Qt moves it out of sight then, and that is also how Qt itself knows it. (A floating one can really be there.)
static bool	IsCovered(const QDockWidget * dock)
{
	return !dock->isHidden() && !dock->isFloating() && dock->geometry().right() < 0;
}

// Qt leaves a covered panel visible and the focus where it was, so keys would go to what nobody can see, and Tab would walk in there. Here its
// widget is hidden, and the panel in front gets the focus. If a tab bar of Qt's had it that is no use any more, the content does.
// Never call this from visibilityChanged itself: Qt is in the middle of its layout there, and an editor that loses the focus saves.
void	XWinQtImpl::SettlePanels(bool restored)
{
	XWinQtKeep keep(this);
	if (restored) moved = nullptr;			// all has the size that was stored
	if (!owner) return;
	for (const Panel& p : panels)
		if (!IsCovered(p.dock)) p.dock->widget()->setVisible(true);		// first, as only then it can take the focus

	QWidget * focus = focusWidget();
	QTabBar * bar = qobject_cast<QTabBar *>(focus);
	QWidget * next = !focus || (bar && bar->parentWidget() == this && (restored || bar->count() < 2)) ? content : nullptr;
	for (const Panel& p : panels)
		if (IsCovered(p.dock) && p.dock->isAncestorOf(focus))
		{
			next = content;
			for (QDockWidget * dock : tabifiedDockWidgets(p.dock))
				if (!dock->isHidden() && !IsCovered(dock)) next = static_cast<XWinQtDock *>(dock)->takes_focus;
		}
	if (next) next->setFocus();
	if (!owner) return;

	for (const Panel& p : panels)
		if (IsCovered(p.dock)) p.dock->widget()->setVisible(false);
}

// Qt's own layout. While a panel is dragged, and until it has arrived, it keeps a copy of the state from before, and sets no sizes.
static QMainWindowLayout *	LayoutOf(XWinQtImpl * im)
{
	return static_cast<QMainWindowLayout *>(im->layout());
}

// Where a docked panel ends up, also if it is still on its way there. Empty for one behind another tab.
static QRect	PlaceOf(XWinQtImpl * im, QDockWidget * dock)
{
	const QMainWindowLayoutState& state = LayoutOf(im)->layoutState;
	const QList<int> path = state.indexOf(dock);
	return dock->isHidden() || dock->isFloating() || path.isEmpty() ? QRect() : state.itemRect(path);
}

static bool	ShareColumn(const QRect& a, const QRect& b)		{ return a.left() <= b.right() && b.left() <= a.right(); }
static bool	AreBeside(const QRect& a, const QRect& b)		{ return !ShareColumn(a, b) && a.top() <= b.bottom() && b.top() <= a.bottom(); }

void	XWinQtImpl::NotePanels(void)
{
	if (LayoutOf(this)->savedState.isValid()) return;		// in a drag
	for (Panel& p : panels)
	{
		QRect at = PlaceOf(this, p.dock);
		for (QDockWidget * tab : tabifiedDockWidgets(p.dock))
			if (at.isEmpty()) at = PlaceOf(this, tab);
		p.area_before = at.isEmpty() ? Qt::NoDockWidgetArea : dockWidgetArea(p.dock);
		if (!at.isEmpty()) p.before = at;					// else it keeps the last one it had
	}
}

void	XWinQtImpl::AskToSettle(void)
{
	if (moved) QCoreApplication::postEvent(this, new QEvent(QEvent::LayoutRequest));
}

// Qt gives a panel that is dropped above or below others the height that it had, but if that doesn't fit, as after it was beside them, only its least one, and
// all others give the same for it. Then it shares the height of one next to it, as they were added, and the others keep theirs.
static void	ShareHeight(XWinQtImpl * im, QDockWidget * dock, QList<QDockWidget *>& docks, QList<int>& heights)
{
	const int line = LayoutOf(im)->layoutState.dockAreaLayout.sep;
	const QRect at = PlaceOf(im, dock);
	if (at.isEmpty() || !im->tabifiedDockWidgets(dock).isEmpty() || at.height() > dock->minimumSizeHint().height() + 2 * line) return;
	const Qt::DockWidgetArea side = im->dockWidgetArea(dock);
	const XWinQtImpl::Panel * arrived = nullptr, * next = nullptr;
	QList<QRect> column;
	int next_height = 0, both = at.height();			// what it and the one next to it have, once the others have theirs again
	for (const XWinQtImpl::Panel& p : im->panels)
	{
		if (p.dock == dock) arrived = &p;
		const QRect r = im->dockWidgetArea(p.dock) == side ? PlaceOf(im, p.dock) : QRect();
		if (p.dock == dock || r.isEmpty() || !ShareColumn(r, at)) continue;
		if (std::any_of(column.begin(), column.end(), [&](const QRect& c) { return AreBeside(c, r); })) continue;		// one of a row is enough
		const int height = p.area_before == side ? p.before.height() : r.height();
		column << r;
		docks << p.dock;
		heights << height;
		both += r.height() - height;
		if ((abs(r.top() - at.bottom()) <= line + 1 || abs(at.top() - r.bottom()) <= line + 1) && height > next_height)
		{
			next = &p;
			next_height = height;
		}
	}
	both += next_height;
	if (!next || at.height() == arrived->before.height()) { docks.clear(); return; }	// the least height can also be the user's
	const double a = arrived->share, b = next->share;
	const int gets = max(1, int(both * (a && b ? a / (a + b) : a ? a : b ? 1 - b : 0.5)));
	heights[docks.indexOf(next->dock)] = max(1, both - gets);
	docks << dock;
	heights << gets;
}

// Qt gives a panel that is dropped beside another one half of that one's width, and what a panel leaves to the one beside it. Here all panels keep their widths
// and the map gives or gets the difference.
void	XWinQtImpl::SettleMove(void)
{
	if (!owner || !moved || LayoutOf(this)->savedState.isValid()) return;
	QDockWidget * const dock = std::exchange(moved, nullptr);
	if (!dock->isFloating()) dock->raise();			// docked by its title or button, Qt has it behind the tab that is in front
	QList<QDockWidget *> column;
	QList<int> heights;
	if (!dock->isFloating()) ShareHeight(this, dock, column, heights);
	QDockAreaLayout& area = LayoutOf(this)->layoutState.dockAreaLayout;
	auto width_of = [&](Qt::DockWidgetArea side)
	{
		const QDockAreaLayoutInfo& info = area.docks[side == Qt::LeftDockWidgetArea ? QInternal::LeftDock : QInternal::RightDock];
		return info.isEmpty() ? 0 : info.rect.width();
	};
	const int all = width_of(Qt::LeftDockWidgetArea) + area.centralWidgetRect.width() + width_of(Qt::RightDockWidgetArea);
	const bool at_left = !dock->isFloating() && dockWidgetArea(dock) == Qt::LeftDockWidgetArea;
	const Qt::DockWidgetArea sides[2] = { at_left ? Qt::RightDockWidgetArea : Qt::LeftDockWidgetArea, at_left ? Qt::LeftDockWidgetArea : Qt::RightDockWidgetArea };	// its own one last: it gets what the other leaves
	for (Qt::DockWidgetArea side : sides)
	{
		struct Place { const Panel * p; QRect at; int width; };
		vector<Place> places;
		int arrived = -1;
		for (const Panel& p : panels)
		{
			const QRect at = dockWidgetArea(p.dock) == side ? PlaceOf(this, p.dock) : QRect();
			if (at.isEmpty()) continue;
			int width = p.before.isValid() ? p.before.width() : at.width();
			bool tab = false;
			for (const Panel& other : panels)				// as a tab it takes the width of those that were there
				if (p.dock == dock && !other.dock->isHidden() && tabifiedDockWidgets(dock).contains(other.dock))
				{
					tab = true;
					if (other.before.isValid()) width = other.before.width();
				}
			if (p.dock == dock && !tab) arrived = int(places.size());
			places.push_back({ &p, at, width });
		}

		bool beside = false;
		if (arrived >= 0)
			for (size_t n = 0; n < places.size(); ++n)
			{
				Place& a = places[arrived], & b = places[n];
				if (!AreBeside(a.at, b.at)) continue;
				beside = true;
				if (a.p->area_before == side && b.p->area_before == side && AreBeside(a.p->before, b.p->before)) continue;		// they were before, so these widths are the user's
				for (Place * place : { &a, &b })
					if (place->p->keeps_width) place->width = max(place->width, place->p->width);
			}

		// What lies above or below several columns follows them
		auto spans = [&](const Place& place)
		{
			for (const Place& a : places)
				for (const Place& b : places)
					if (ShareColumn(place.at, a.at) && ShareColumn(place.at, b.at) && !ShareColumn(a.at, b.at)) return true;
			return false;
		};
		// One width for each column. Who was there says it, not who arrives.
		vector<Place> columns;
		for (size_t n = 0; n < places.size(); ++n)
		{
			Place column = places[n];
			if (spans(column)) continue;
			bool others = false;
			for (size_t a = 0; a < places.size(); ++a)
			{
				if (a == n || int(a) == arrived || !ShareColumn(places[a].at, column.at) || spans(places[a])) continue;
				column.width = others || int(n) != arrived ? min(column.width, places[a].width) : places[a].width;
				others = true;
			}
			if (int(n) == arrived && !others && !beside) continue;		// alone at its side: as Qt has it
			columns.push_back(column);
		}

		if (beside)
		{
			// The map gives down to its least width, with the tools beside it, then the others, and at last the one that keeps its width
			int over = area.centralWidgetItem->minimumSize().width() + width_of(sides[0]) - all - area.sep;
			vector<Place *> row;
			for (Place& c : columns)
				if (c.p->dock == dock || AreBeside(c.at, places[arrived].at))
				{
					bool counted = false;
					for (const Place * r : row) counted |= ShareColumn(r->at, c.at);
					if (!counted) over += c.width + area.sep;
					row.push_back(&c);
				}
			for (int pass = 0; pass < 3; ++pass)			// 0: what the one that keeps its width has more than it needs
				for (Place * c : row)
				{
					if (over <= 0 || c->p->keeps_width != (pass != 1)) continue;
					const int least = pass ? c->p->dock->minimumSizeHint().width() : c->p->width;
					const int gives = max(0, min(over, c->width - least));
					for (Place * r : row)
						if (r != c && ShareColumn(r->at, c->at)) r->width -= gives;
					c->width -= gives;
					over -= gives;
				}
		}

		// Qt adds up a row at each of its panels, and the last one says how wide the side is
		std::stable_partition(columns.begin(), columns.end(), [&](const Place& c) { return arrived < 0 || (c.p->dock != dock && !AreBeside(c.at, places[arrived].at)); });
		QList<QDockWidget *> docks;
		QList<int> widths;
		for (const Place& c : columns) { docks << c.p->dock; widths << max(1, c.width); }
		resizeDocks(docks, widths, Qt::Horizontal);
	}
	if (!column.isEmpty()) resizeDocks(column, heights, Qt::Vertical);
	PanelsChanged();
}

void	XWin::AddPanel(const char * id, const char * title, int side, int width, QWidget * widget, double share, const char * behind, bool keeps_width)
{
	XWinQtImpl * im = mImpl;
	XWinQtKeep keep(im);				// the windows become active and inactive in here, and the XWin hears that
	QDockWidget * front = nullptr;
	for (const XWinQtImpl::Panel& p : im->panels)
		if (behind && p.dock->objectName() == QString::fromUtf8(behind)) front = p.dock;
	DebugAssert(!behind || front);
	const Qt::DockWidgetArea area = front ? im->dockWidgetArea(front) : side == xwin_panel_left ? Qt::LeftDockWidgetArea : Qt::RightDockWidgetArea;
	XWinQtDock * dock = new XWinQtDock(im);
	dock->setObjectName(QString::fromUtf8(id));		// the layout knows it by this
	dock->setWindowTitle(QString::fromUtf8(title));
	dock->setWidget(widget);
	// A click on what takes no focus itself, the title too, gives it to the panel. So it also ends an edit in WED's own panes.
	dock->setFocusPolicy(Qt::ClickFocus);
	dock->takes_focus = widget;
	QSizePolicy policy = widget->sizePolicy();
	policy.setRetainSizeWhenHidden(true);			// SettlePanels hides it, and the panel must not change its size with that
	widget->setSizePolicy(policy);
	// Docked, it can get less than its least size if there is no more, see SetMinContentSize. Else it would lie on the next panel, or end outside of the window.
	auto constrain = [dock](bool floating)
	{
		dock->layout()->setSizeConstraint(floating ? QLayout::SetMinimumSize : QLayout::SetNoConstraint);
		if (!floating) dock->setMinimumSize(0, 0);		// that was set for it
	};
	QObject::connect(dock, &QDockWidget::topLevelChanged, dock, constrain);
	constrain(false);
	QObject::connect(dock, &QDockWidget::topLevelChanged, im, [im, dock](bool floating)
	{
		if (floating) im->NotePanels();		// still as they were. In a drag they were noted at the press
		im->moved = dock;
		im->AskToSettle();
	});
	if (QAbstractButton * button = dock->findChild<QAbstractButton *>("qt_dockwidget_floatbutton"))
		QObject::connect(button, &QAbstractButton::pressed, im, [im] { im->NotePanels(); });
	im->addDockWidget(area, dock);
	dock->show();						// now, as a hidden one gets no room
	if (front)
	{
		im->tabifyDockWidget(front, dock);
		front->raise();
	}
	if (im->panels.empty())
		QObject::connect(im, &QMainWindow::tabifiedDockWidgetActivated, im, [im] { im->SettlePanels(); });		// now, before the next key
	// For what comes without a LayoutRequest to the window, see event()
	QObject::connect(dock, &QDockWidget::visibilityChanged, im, [im] { im->SettlePanels(); }, Qt::QueuedConnection);
	im->panels.push_back({ dock, im->AddPanelButton(dock), width ? width : dock->sizeHint().width(), share, front != nullptr, keeps_width });
	im->SizePanels();
	im->PanelsChanged();
	im->first_layout = im->saveState(XWinQtImpl::layout_version);
}

void	XWin::SetMinContentSize(int width, int height)
{
	mImpl->content->setMinimumSize(width, height);
	mImpl->SetLeastHeight();
}

void	XWinQtImpl::SizePanels(void)
{
	for (Qt::DockWidgetArea area : { Qt::LeftDockWidgetArea, Qt::RightDockWidgetArea })
	{
		QList<QDockWidget *> docks;
		QList<int> heights;
		int width = 0, others = 0;
		double rest = 1;
		for (const Panel& p : panels)
			if (!p.behind && dockWidgetArea(p.dock) == area)
			{
				docks << p.dock;
				width = max(width, p.width);
				rest -= p.share;
				others += !p.share;
			}
		for (const Panel& p : panels)
			if (docks.contains(p.dock)) heights << max(1, int((p.share ? p.share : rest / others) * content->height()));
		resizeDocks(docks, QList<int>(docks.size(), width), Qt::Horizontal);
		resizeDocks(docks, heights, Qt::Vertical);
	}
}

void	XWinQtImpl::ShowAsAtFirst(void)
{
	restoreState(first_layout, layout_version);
	SizePanels();
}

void	XWin::LeaveRoomForContent(int side, int least)
{
	XWinQtImpl * im = mImpl;
	XWinQtKeep keep(im);
	struct Side { QList<QDockWidget *> docks; QRect all; int first = 0; } sides[2];
	for (const XWinQtImpl::Panel& p : im->panels)
		if (!p.dock->isHidden() && !p.dock->isFloating() && !IsCovered(p.dock))
			for (int s : { xwin_panel_left, xwin_panel_right })
				if (im->dockWidgetArea(p.dock) == (s == xwin_panel_left ? Qt::LeftDockWidgetArea : Qt::RightDockWidgetArea))
				{
					Side& to = sides[s != side];
					to.docks << p.dock;
					to.all |= p.dock->geometry();
					to.first = max(to.first, p.width);
				}
	const int width = sides[0].all.width(), other = sides[1].all.width();
	int both = width + im->centralWidget()->width();		// the tools too: they are part of the map
	if (width * 2 <= both) return;
	int gives = max(0, min(2 * least - both, other - sides[1].first));
	if (both + gives < 2 * least) gives = 0;				// not enough even so
	both += gives;
	const int gets[2] = { least * 2 <= both ? max(least, both * 2 / 5) : both * 2 / 5, other - gives };
	QList<QDockWidget *> docks;
	QList<int> widths;
	for (int s = 0; s < 2; ++s)
		for (QDockWidget * dock : sides[s].docks)
		{
			docks << dock;
			widths << dock->width() * gets[s] / sides[s].all.width();		// they can also be beside each other
		}
	im->resizeDocks(docks, widths, Qt::Horizontal);
	im->PanelsChanged();
}

void	XWin::ShowAllPanels(void)
{
	XWinQtImpl * im = mImpl;			// an editor that loses the focus saves, and this XWin may be gone then
	XWinQtKeep keep(im);
	im->ShowAsAtFirst();
	im->PanelsChanged();
	im->SettlePanels(true);
}

// Qt's state, and what it doesn't know: "|id" for each panel at the top or bottom that has its button at the right
string	XWin::GetPanelLayout(void) const
{
	string layout = mImpl->saveState(XWinQtImpl::layout_version).toBase64().toStdString();
	for (const XWinQtImpl::Panel& p : mImpl->panels)
		if (!mImpl->IsAtSide(p) && mImpl->strips[1]->actions().contains(p.button)) layout += "|" + p.dock->objectName().toStdString();
	return layout;
}

bool	XWin::SetPanelLayout(const string& layout)
{
	XWinQtImpl * im = mImpl;
	XWinQtKeep keep(im);
	const QStringList parts = QString::fromStdString(layout).split('|');
	if (!im->restoreState(QByteArray::fromBase64(parts[0].toLatin1(), QByteArray::AbortOnBase64DecodingErrors), XWinQtImpl::layout_version)) return false;
	for (const XWinQtImpl::Panel& p : im->panels)
		if (!im->IsAtSide(p)) im->PutButton(p, parts.indexOf(p.dock->objectName(), 1) > 0);
	// Qt also takes data that ends too early, if that is between two of its parts. It then forgets the panels or bars.
	bool complete = true;
	for (const XWinQtImpl::Panel& p : im->panels)	complete &= im->dockWidgetArea(p.dock) != Qt::NoDockWidgetArea;
	for (QToolBar * strip : im->strips)				complete &= !strip || im->toolBarArea(strip) != Qt::NoToolBarArea;
	if (im->top_bar)								complete &= im->toolBarArea(im->top_bar) == Qt::TopToolBarArea;
	if (!complete) im->ShowAsAtFirst();
	im->PanelsChanged();
	im->SettlePanels(true);
	return complete;
}

void	XWin::GetClientSize(int * w, int * h)
{
	int width = mImpl->size[0], height = mImpl->size[1];
	if (mImpl->HasMoreThanContent())
	{
		width = mImpl->width();
		height = mImpl->height() - mImpl->BarHeight(width);
	}
	if (w) *w = width;
	if (h) *h = height;
}

//---------------------------------------------------------------------------------------------------------------------------------------
// AUTOMATION
//---------------------------------------------------------------------------------------------------------------------------------------

void	XWin::GetContentRect(int bounds[4], int& w, int& h)
{
	const QRect r(mImpl->content->mapTo(mImpl, QPoint(0, 0)), mImpl->content->size());
	bounds[0] = r.x();
	bounds[1] = r.y();
	bounds[2] = r.x() + r.width();
	bounds[3] = r.y() + r.height();
	w = mImpl->width();
	h = mImpl->height();
}

void	XWin::GrabWindow(int& w, int& h, vector<unsigned char>& rgba)
{
	XWinQtImpl * im = mImpl;
	XWinQtKeep keep(im);				// this calls GLDraw
	const QImage image = im->grab().toImage()
		.scaled(im->width(), im->height(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
		.convertToFormat(QImage::Format_RGBA8888).flipped(Qt::Vertical);
	XQt_MakeSharedCurrent();			// frameSwapped doesn't come here
	w = image.width();
	h = image.height();
	rgba.assign(image.constBits(), image.constBits() + image.sizeInBytes());
}

static Qt::KeyboardModifiers	QtModifiers(int flags)
{
	Qt::KeyboardModifiers modifiers;
	modifiers.setFlag(Qt::ShiftModifier,	flags & gui_ShiftFlag);
	modifiers.setFlag(Qt::ControlModifier,	flags & gui_ControlFlag);
	modifiers.setFlag(Qt::AltModifier,		flags & gui_OptionAltFlag);
	return modifiers;
}

// A popup gets the mouse and the keys from then on, and that of a menu can run an event loop inside the click. A new kind of widget that opens a popup or drags has to be added here.
static bool	OpensPopup(const QWidget * widget)
{
	for (const QWidget * w = widget; w; w = w->parentWidget())
	{
		if (qobject_cast<const QComboBox *>(w) || qobject_cast<const QMenuBar *>(w)) return true;
		const QToolButton * button = qobject_cast<const QToolButton *>(w);
		if (!button) continue;
		const QAction * action = button->defaultAction();
		if (button->menu() || (action && action->menu()) || button->actions().size() > (action ? 1 : 0)) return true;	// Qt makes a menu of the other actions
	}
	return false;
}

static bool	sSynthetic = false;

bool	XWin::IsSynthetic(void)
{
	return sSynthetic;
}

// Qt's window gets the events, as from the system. So Qt finds the widget, moves the focus and keeps track of the button by itself.
bool	XWin::MousePanel(const vector<pair<int, int> >& points, int button, int flags)
{
	XWinQtImpl * im = mImpl;
	XWinQtKeep keep(im);
	if (points.empty() || !im->windowHandle() || QApplication::activePopupWidget() || QApplication::activeModalWidget()) return false;
	QWidget * first = im->childAt(points[0].first, points[0].second);
	// Elsewhere a drag can start a drag and drop, and the right button opens a menu. Both can run an event loop in here.
	if ((points.size() > 1 || button) && (first == im->content || !qobject_cast<QOpenGLWidget *>(first))) return false;
	if (OpensPopup(first)) return false;
	QScopedValueRollback<bool> now(sSynthetic, true);

	const Qt::KeyboardModifiers modifiers = QtModifiers(flags);
	const Qt::MouseButton pressed = button ? Qt::RightButton : Qt::LeftButton;
	auto send = [&](QEvent::Type type, const pair<int, int>& p, Qt::MouseButtons down)
	{
		if (!im->windowHandle()) return;			// an event before this one can have closed the window
		const QPoint where(p.first, p.second);
		QMouseEvent e(type, where, im->mapToGlobal(where), type == QEvent::MouseMove ? Qt::NoButton : pressed, down, modifiers);
		QCoreApplication::sendEvent(im->windowHandle(), &e);
	};
	// A real mouse gets there first. Without that, Qt sends the menu event of a right press to the widget where the last click was.
	send(QEvent::MouseMove, points.front(), Qt::NoButton);
	send(QEvent::MouseButtonPress, points.front(), pressed);
	for (size_t n = 1; n < points.size(); ++n)
		send(QEvent::MouseMove, points[n], pressed);
	send(QEvent::MouseButtonRelease, points.back(), Qt::NoButton);
	// In a window that isn't active, a panel hears only later that it has got the focus
	if (XWinQtDock * dock = dynamic_cast<XWinQtDock *>(im->focusWidget()))
		if (dock->takes_focus) dock->takes_focus->setFocus(Qt::MouseFocusReason);
	return true;
}

// Qt's application looks for a shortcut first with such an event, and then sends the key on to the parents of the widget, as for a real one.
int		XWin::KeyPanel(uint32_t key, int vk, int flags)
{
	XWinQtImpl * im = mImpl;
	XWinQtKeep keep(im);
	QPointer<QWidget> target(im->focusWidget());
	if (!target || target == im->content) return xwin_key_no_panel;
	const bool types = key >= ' ' && key != GUI_KEY_DELETE;
	if (QApplication::activePopupWidget() || QApplication::activeModalWidget() || OpensPopup(target)) return xwin_key_refused;
	if (types && flags & gui_OptionAltFlag) return xwin_key_refused;		// opens a menu of the menu bar. With Control it is AltGr, and types a character that nobody asked for
	// Qt runs the shortcut of the window that is active, or that a floating panel belongs to which is active (qshortcut_widgets.cpp)
	const QWidget * active = QApplication::activeWindow();
	if (active && active->windowType() == Qt::Tool && active->parentWidget()) active = active->parentWidget()->window();
	if (flags & gui_ControlFlag && active != im) return xwin_key_refused;

	static const struct { int vk; Qt::Key key; } keys[] = {
		{ GUI_VK_RETURN,	Qt::Key_Return },	{ GUI_VK_ESCAPE,	Qt::Key_Escape },	{ GUI_VK_TAB,	Qt::Key_Tab },
		{ GUI_VK_BACK,		Qt::Key_Backspace },{ GUI_VK_DELETE,	Qt::Key_Delete },	{ GUI_VK_F2,	Qt::Key_F2 },
		{ GUI_VK_LEFT,		Qt::Key_Left },		{ GUI_VK_RIGHT,		Qt::Key_Right },	{ GUI_VK_UP,	Qt::Key_Up },
		{ GUI_VK_DOWN,		Qt::Key_Down },		{ GUI_VK_HOME,		Qt::Key_Home },		{ GUI_VK_END,	Qt::Key_End },
		{ GUI_VK_PRIOR,		Qt::Key_PageUp },	{ GUI_VK_NEXT,		Qt::Key_PageDown },
	};
	QString text;
	int code = 0;
	if (types)
	{
		const char32_t c = key;
		text = QString::fromUcs4(&c, 1);
		code = text.toUpper().at(0).unicode();			// so Qt names them
	}
	else
		for (const auto& k : keys)
			if (k.vk == vk) code = k.key;
	if (code == Qt::Key_Tab && flags & gui_ShiftFlag) code = Qt::Key_Backtab;
	if (!code) return xwin_key_unused;

	QScopedValueRollback<bool> now(sSynthetic, true);
	QKeyEvent down(QEvent::KeyPress, code, QtModifiers(flags), text);
	QCoreApplication::sendEvent(target, &down);
	if (target)
	{
		QKeyEvent up(QEvent::KeyRelease, code, QtModifiers(flags), text);
		QCoreApplication::sendEvent(target, &up);
	}
	else
		XQtKeyTracker::Get().Clear();
	return down.isAccepted() ? xwin_key_used : xwin_key_unused;
}

bool	XWin::LeaveContent(int vk, int flags)
{
	return mImpl->LeaveContent(vk, flags);
}

void	XWin::FocusContent(void)
{
	XWinQtKeep keep(mImpl);				// GUI_QtFocus hears it
	mImpl->content->setFocus(Qt::MouseFocusReason);
}

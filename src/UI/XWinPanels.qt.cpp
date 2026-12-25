// The panels of an XWin: QDockWidgets round the content, their layout, and the size of the window with them.

#include "XWin.qt.h"
#include "XQtKeys.qt.h"

#include <QAbstractEventDispatcher>
#include <QDockWidget>
#include <QLayout>
#include <QMenuBar>
#include <QMouseEvent>
#include <QToolBar>

static const int	kLayoutVersion = 1;			// raise it when WED gets other panels, and stored layouts are forgotten

// On Wayland, Qt moves a panel with a drag, so a nested event loop runs inside one of these events. Elsewhere this does no harm.
class XWinQtDock : public QDockWidget {
public:
	XWinQtDock(XWinQtImpl * im) : QDockWidget(im), mImpl(im) { }
protected:
	bool	event(QEvent * e) override
	{
		if (e->type() != QEvent::MouseMove || !(static_cast<QMouseEvent *>(e)->buttons() & Qt::LeftButton))
			return QDockWidget::event(e);
		XWinQtKeep keep(mImpl);			// also keeps us, a child
		XWinQtLoop running;
		bool looped = false;
		auto wakes = QObject::connect(QAbstractEventDispatcher::instance(), &QAbstractEventDispatcher::awake, [&looped] { looped = true; });
		bool result = QDockWidget::event(e);
		QObject::disconnect(wakes);
		if (looped) XQtKeyTracker::Get().Clear();		// a drag. Qt keeps its keys to itself.
		return result;
	}
private:
	XWinQtImpl *	mImpl;
};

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
	size[0] = content->width();
	size[1] = content->height();
	if (ready) SendSize();
}

void	XWin::AddPanel(const char * id, const char * title, int side, int width, QWidget * widget)
{
	XWinQtImpl * im = mImpl;
	XWinQtKeep keep(im);				// the windows become active and inactive in here, and the XWin hears that
	QDockWidget * dock = new XWinQtDock(im);
	dock->setObjectName(QString::fromUtf8(id));		// the layout knows it by this
	dock->setWindowTitle(QString::fromUtf8(title));
	dock->setWidget(widget);
	im->addDockWidget(side == xwin_panel_left ? Qt::LeftDockWidgetArea : Qt::RightDockWidgetArea, dock);
	dock->show();						// now, as a hidden one gets no room
	im->resizeDocks({ dock }, { width }, Qt::Horizontal);
	im->AddPanelButton(dock);
	im->PanelsChanged();
	im->first_layout = im->saveState(kLayoutVersion);
}

void	XWin::ShowAllPanels(void)
{
	XWinQtImpl * im = mImpl;
	XWinQtKeep keep(im);
	if (im->restoreState(im->first_layout, kLayoutVersion)) im->PanelsChanged();
}

string	XWin::GetPanelLayout(void) const
{
	return mImpl->saveState(kLayoutVersion).toBase64().toStdString();
}

bool	XWin::SetPanelLayout(const string& layout)
{
	XWinQtImpl * im = mImpl;
	XWinQtKeep keep(im);
	if (!im->restoreState(QByteArray::fromBase64(QByteArray::fromStdString(layout), QByteArray::AbortOnBase64DecodingErrors), kLayoutVersion)) return false;
	// Qt also takes data that ends too early, if that is between two of its parts. It then forgets the panels or strips.
	bool complete = true;
	for (const XWinQtImpl::Panel& p : im->panels)	complete &= im->dockWidgetArea(p.dock) != Qt::NoDockWidgetArea;
	for (QToolBar * strip : im->strips)				complete &= !strip || im->toolBarArea(strip) != Qt::NoToolBarArea;
	if (!complete) im->restoreState(im->first_layout, kLayoutVersion);
	im->PanelsChanged();
	return complete;
}

void	XWin::GetClientSize(int * w, int * h)
{
	int width = mImpl->size[0], height = mImpl->size[1];
	if (!mImpl->panels.empty())
	{
		width = mImpl->width();
		height = mImpl->height() - mImpl->BarHeight(width);
	}
	if (w) *w = width;
	if (h) *h = height;
}
